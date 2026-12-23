#include <kr/content/mine_sites.hpp>
#include <kr/data/house_footprint.hpp>
#include <kr/mapdoc/resize.hpp>
#include <kr/mapdoc/stroke.hpp>

#include <algorithm>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace kr::mapdoc {

    namespace {

        // The new bounds: where an old position lands and whether it is still on the map.
        struct Bounds {
            std::int32_t dx = 0;
            std::int32_t dy = 0;
            std::int32_t width = 0;
            std::int32_t height = 0;

            Bounds() = default;
            Bounds(const sim::Terrain& old, const MapResize& by)
                : dx(by.left), dy(by.top), width(old.width() + by.left + by.right),
                  height(old.height() + by.top + by.bottom) {}

            [[nodiscard]] sim::TilePos moved(sim::TilePos tile) const noexcept {
                return {tile.x + dx, tile.y + dy};
            }
            [[nodiscard]] bool holds(sim::TilePos tile) const noexcept {
                const sim::TilePos at = moved(tile);
                return at.x >= 0 && at.x < width && at.y >= 0 && at.y < height;
            }
            [[nodiscard]] sim::TilePos onto(sim::TilePos tile) const noexcept {
                const sim::TilePos at = moved(tile);
                return {std::clamp(at.x, 0, width - 1), std::clamp(at.y, 0, height - 1)};
            }
            // Camera starts, march targets, reveal centres and computer start positions count in
            // vertices, so the last column and row, which are no tiles, are places for them too.
            [[nodiscard]] bool holdsVertex(sim::TilePos vertex) const noexcept {
                const sim::TilePos at = moved(vertex);
                return at.x >= 0 && at.x <= width && at.y >= 0 && at.y <= height;
            }
            [[nodiscard]] sim::TilePos ontoVertex(sim::TilePos vertex) const noexcept {
                const sim::TilePos at = moved(vertex);
                return {std::clamp(at.x, 0, width), std::clamp(at.y, 0, height)};
            }
        };

        bool keepsHouse(const Bounds& bounds, const content::MissionHouse& house,
                        const data::HouseTypeTable& houses) {
            bool inside = bounds.holds({house.x, house.y});
            if (house.type < houses.types.size()) {
                data::forEachFootprintTile(houses.types[house.type], house.x, house.y,
                                           [&](data::FootprintTile tile, data::HousePlanTile) {
                                               inside = inside && bounds.holds({tile.x, tile.y});
                                           });
            }
            return inside;
        }

        void resizeTerrain(content::OriginalMap& map, const content::OriginalMap& old, const Bounds& bounds,
                           const EditRules& rules) {
            const sim::Terrain& source = old.terrain;
            sim::Terrain terrain(bounds.width, bounds.height);
            // Vertices first: a kind write clears the base override and mine sites of the tiles around it.
            for (std::int32_t y = 0; y <= bounds.height; ++y) {
                for (std::int32_t x = 0; x <= bounds.width; ++x) {
                    const std::int32_t ox = std::clamp(x - bounds.dx, 0, source.width());
                    const std::int32_t oy = std::clamp(y - bounds.dy, 0, source.height());
                    sim::TerrainKind kind = source.kindAt(ox, oy);
                    sim::TerrainKind ground = source.groundAt(ox, oy);
                    std::uint8_t height = source.heightAt(ox, oy);
                    std::uint8_t target = source.targetAt(ox, oy);
                    if (ox != x - bounds.dx || oy != y - bounds.dy) {
                        // A mountain or coal is not ground to go on with, and a picked tile picture has no
                        // corners of its own to draw from.
                        if (isMountainKind(kind)) {
                            height = target;
                        }
                        if (keepsGroundKind(kind) || kind == sim::TerrainKind::Custom) {
                            kind = plainGround(ground);
                        }
                        ground = kind;
                        target = height;
                    }
                    terrain.setVertexKind(x, y, kind);
                    terrain.setVertexHeight(x, y, height);
                    terrain.setVertexGround(x, y, ground);
                    terrain.setVertexTarget(x, y, target);
                }
            }

            const auto tiles =
                static_cast<std::size_t>(bounds.width) * static_cast<std::size_t>(bounds.height);
            data::SavedTerrainLook look;
            if (!old.look.looks.empty()) {
                look.looks.assign(tiles, data::TileLook{.baseTile = data::kNoSavedLook});
            }
            if (!old.look.styles.empty()) {
                look.styles.assign(tiles, 0);
            }
            for (std::int32_t y = 0; y < bounds.height; ++y) {
                for (std::int32_t x = 0; x < bounds.width; ++x) {
                    const std::int32_t ox = x - bounds.dx;
                    const std::int32_t oy = y - bounds.dy;
                    if (!source.containsTile(ox, oy)) {
                        terrain.setMineSite(x, y,
                                            content::mineSiteOfTile(terrain, x, y, rules.sim.terrainKinds,
                                                                    rules.import.tileDefinitions));
                        continue;
                    }
                    terrain.setTileObject(x, y, source.objectAt(ox, oy));
                    terrain.setTileOverlay(x, y, source.overlayAt(ox, oy));
                    terrain.setRoadOwner(x, y, source.roadOwnerAt(ox, oy));
                    terrain.setTileLock(x, y, source.lockAt(ox, oy));
                    terrain.setTileBase(x, y, source.tileBaseAt(ox, oy));
                    terrain.setMineSite(x, y, source.mineSiteAt(ox, oy));
                    terrain.setDeposit(x, y, source.depositAt(ox, oy));
                    if (!look.looks.empty()) {
                        look.looks[terrain.tileIndex(x, y)] = old.look.looks[source.tileIndex(ox, oy)];
                    }
                    if (!look.styles.empty()) {
                        look.styles[terrain.tileIndex(x, y)] = old.look.styles[source.tileIndex(ox, oy)];
                    }
                }
            }
            if (!old.look.kindSnapshot.empty()) {
                for (std::int32_t y = 0; y <= bounds.height; ++y) {
                    for (std::int32_t x = 0; x <= bounds.width; ++x) {
                        const std::int32_t ox = x - bounds.dx;
                        const std::int32_t oy = y - bounds.dy;
                        look.kindSnapshot.push_back(source.containsVertex(ox, oy)
                                                        ? old.look.kindSnapshot[source.vertexIndex(ox, oy)]
                                                        : static_cast<std::uint8_t>(terrain.kindAt(x, y)));
                    }
                }
            }
            terrain.clearTileWrites();
            terrain.clearVertexWrites();
            map.terrain = std::move(terrain);
            map.look = std::move(look);
        }

        // One layer's vertex beyond the old edge, from the edge vertex: a mountain or coal is not ground to
        // go on with, and a surface height of its own does not reach there.
        void extendVertex(LayerContent& to, std::int32_t x, std::int32_t y, const LayerContent& from,
                          std::int32_t ox, std::int32_t oy) {
            auto cover = from.cover(ox, oy);
            auto ground = from.ground(ox, oy);
            auto height = from.groundHeight(ox, oy);
            const auto surface = from.surfaceHeight(ox, oy);
            const bool plainCover =
                cover && *cover != kNoCover && !keepsGroundKind(*cover) && *cover != sim::TerrainKind::Custom;
            if (surface && cover && !isMountainKind(*cover)) {
                const bool constant = surface->constant || (height && height->constant);
                const int sum =
                    surface->constant ? surface->value : surface->value + (height ? height->value : 0);
                height = LayerHeight{.value = static_cast<std::int16_t>(std::clamp(sum, -255, 255)),
                                     .constant = constant};
            }
            if (plainCover) {
                ground = cover;
            } else if (cover && *cover != kNoCover) {
                cover = kNoCover;
                if (ground) {
                    ground = plainGround(*ground);
                }
            } else if (ground && (keepsGroundKind(*ground) || *ground == sim::TerrainKind::Custom)) {
                ground = plainGround(*ground);
            }
            to.setCover(x, y, cover);
            to.setGround(x, y, ground);
            to.setGroundHeight(x, y, height);
        }

        LayerContent resizedContent(const LayerContent& from, const Bounds& bounds) {
            LayerContent to(bounds.width, bounds.height);
            for (std::int32_t y = 0; y <= bounds.height; ++y) {
                for (std::int32_t x = 0; x <= bounds.width; ++x) {
                    const std::int32_t ox = std::clamp(x - bounds.dx, 0, from.width());
                    const std::int32_t oy = std::clamp(y - bounds.dy, 0, from.height());
                    if (ox != x - bounds.dx || oy != y - bounds.dy) {
                        extendVertex(to, x, y, from, ox, oy);
                        continue;
                    }
                    to.setGround(x, y, from.ground(ox, oy));
                    to.setCover(x, y, from.cover(ox, oy));
                    to.setGroundHeight(x, y, from.groundHeight(ox, oy));
                    to.setSurfaceHeight(x, y, from.surfaceHeight(ox, oy));
                }
            }
            for (std::int32_t y = 0; y < bounds.height; ++y) {
                for (std::int32_t x = 0; x < bounds.width; ++x) {
                    const std::int32_t ox = x - bounds.dx;
                    const std::int32_t oy = y - bounds.dy;
                    if (ox < 0 || oy < 0 || ox >= from.width() || oy >= from.height()) {
                        continue;
                    }
                    to.setObject(x, y, from.object(ox, oy));
                    to.setStyle(x, y, from.style(ox, oy));
                    to.setDeposit(x, y, from.deposit(ox, oy));
                    if (const TilePicture* picture = from.picture(ox, oy)) {
                        to.setPicture(x, y, *picture);
                    }
                }
            }
            return to;
        }

        // The base has plain ground only where a map's own heights lie, so its margin goes on as the edge.
        LayerBase resizedBase(const LayerBase& from, std::int32_t width, std::int32_t height,
                              const Bounds& bounds) {
            LayerBase to;
            for (std::int32_t y = 0; y <= bounds.height; ++y) {
                for (std::int32_t x = 0; x <= bounds.width; ++x) {
                    const std::int32_t ox = std::clamp(x - bounds.dx, 0, width);
                    const std::int32_t oy = std::clamp(y - bounds.dy, 0, height);
                    const auto i = static_cast<std::size_t>(oy) * static_cast<std::size_t>(width + 1) +
                                   static_cast<std::size_t>(ox);
                    to.kinds.push_back(from.kinds[i]);
                    to.heights.push_back(from.heights[i]);
                }
            }
            return to;
        }

        // Also renumbers the march orders for the groups that are left.
        void resizeGroups(content::OriginalMap& map, const Bounds& bounds) {
            std::vector<content::MissionGroup> groups;
            std::vector<std::optional<std::size_t>> place; // by the old index
            for (content::MissionGroup& group : map.groups) {
                std::erase_if(group.members, [&](const auto& member) { return !bounds.holds(member.tile); });
                if (group.members.empty()) {
                    place.emplace_back();
                    continue;
                }
                for (auto& member : group.members) {
                    member.tile = bounds.moved(member.tile);
                }
                group.unitsPerRow =
                    static_cast<std::uint8_t>(std::min<std::size_t>(group.unitsPerRow, group.members.size()));
                place.emplace_back(groups.size());
                groups.push_back(std::move(group));
            }
            map.groups = std::move(groups);
            std::erase_if(map.groupOrders, [&](const content::MissionGroupOrder& order) {
                return order.group >= place.size() || !place[order.group] || !bounds.holdsVertex(order.tile);
            });
            for (content::MissionGroupOrder& order : map.groupOrders) {
                order.group = *place[order.group];
                order.tile = bounds.moved(order.tile);
            }
        }

        void resizeAi(content::MissionAiSetups& setups, const Bounds& bounds) {
            const auto place = [](sim::TilePos at, std::uint16_t& x, std::uint16_t& y) {
                x = static_cast<std::uint16_t>(at.x);
                y = static_cast<std::uint16_t>(at.y);
            };
            const auto move = [&](std::uint16_t& x, std::uint16_t& y) { place(bounds.onto({x, y}), x, y); };
            for (std::optional<data::AiSetup>& setup : setups) {
                if (!setup) {
                    continue;
                }
                place(bounds.ontoVertex({setup->startX, setup->startY}), setup->startX, setup->startY);
                std::erase_if(setup->defence, [&](const data::AiDefencePosition& position) {
                    return !bounds.holds({position.x, position.y});
                });
                for (data::AiDefencePosition& position : setup->defence) {
                    move(position.x, position.y);
                }
                for (data::AiAttack& attack : setup->attacks) {
                    move(attack.x, attack.y);
                }
            }
        }

        void resizeEvents(data::MissionEvents& events, const Bounds& bounds) {
            const auto move = [&](data::EventTile& tile) {
                if (!bounds.holds({tile.x, tile.y})) {
                    return false;
                }
                const sim::TilePos at = bounds.moved({tile.x, tile.y});
                tile = {static_cast<std::uint16_t>(at.x), static_cast<std::uint16_t>(at.y)};
                return true;
            };
            for (data::MissionEvent& event : events.events) {
                std::erase_if(event.actions, [&](data::EventAction& action) {
                    if (auto* walk = std::get_if<data::WalkAction>(&action)) {
                        return !move(walk->group) || !move(walk->to);
                    }
                    if (auto* attack = std::get_if<data::AttackHouseAction>(&action)) {
                        return !move(attack->group) || !move(attack->house);
                    }
                    if (auto* halt = std::get_if<data::HaltAction>(&action)) {
                        return !move(halt->group);
                    }
                    if (auto* unit = std::get_if<data::AttackUnitAction>(&action)) {
                        return !move(unit->group);
                    }
                    return false;
                });
            }
            std::erase_if(events.events,
                          [](const data::MissionEvent& event) { return event.actions.empty(); });
        }

    }

    ResizeLoss resizeLoss(const content::MapDocument& document, const MapResize& by,
                          const data::HouseTypeTable& houses) {
        const content::OriginalMap& map = document.map;
        const Bounds bounds(map.terrain, by);
        ResizeLoss loss;
        for (const content::MissionHouse& house : map.houses) {
            loss.houses += keepsHouse(bounds, house, houses) ? 0 : 1;
        }
        for (const content::MissionUnit& unit : map.units) {
            loss.units += bounds.holds(unit.tile) ? 0 : 1;
        }
        for (const content::MissionGroup& group : map.groups) {
            for (const auto& member : group.members) {
                loss.units += bounds.holds(member.tile) ? 0 : 1;
            }
        }
        for (std::size_t player = 0; player < document.meta.locations.size(); ++player) {
            const std::optional<sim::TilePos>& start = map.centerScreens[player];
            loss.starts += start && !bounds.holdsVertex(*start) ? 1 : 0;
        }
        for (const content::MissionField& field : map.fields) {
            loss.fields += bounds.holds(field.tile) ? 0 : 1;
        }
        for (const content::MissionClearUp& clearUp : map.clearUps) {
            loss.reveals += clearUp.all || bounds.holdsVertex(clearUp.at) ? 0 : 1;
        }
        for (const content::MissionGroupOrder& order : map.groupOrders) {
            const bool groupStays = order.group < map.groups.size() &&
                                    std::ranges::any_of(
                                        map.groups[order.group].members,
                                        [&](const auto& member) { return bounds.holds(member.tile); });
            loss.marchOrders += groupStays && bounds.holdsVertex(order.tile) ? 0 : 1;
        }
        for (const content::MissionHouse& house : map.houses) {
            loss.flags +=
                house.rallyPoint && keepsHouse(bounds, house, houses) && !bounds.holds(*house.rallyPoint) ? 1
                                                                                                          : 0;
        }
        for (const std::optional<data::AiSetup>& setup : map.aiSetups) {
            if (!setup) {
                continue;
            }
            loss.movedAiPositions += bounds.holdsVertex({setup->startX, setup->startY}) ? 0 : 1;
            for (const data::AiDefencePosition& position : setup->defence) {
                loss.defencePositions += bounds.holds({position.x, position.y}) ? 0 : 1;
            }
            for (const data::AiAttack& attack : setup->attacks) {
                // Only an attack on a position goes where it says.
                loss.movedAiPositions +=
                    attack.target == data::AiAttackTarget::Position && !bounds.holds({attack.x, attack.y})
                        ? 1
                        : 0;
            }
        }
        return loss;
    }

    content::MapDocument resizedMap(const content::MapDocument& document, const MapResize& by,
                                    const EditRules& rules) {
        content::MapDocument resized = document;
        content::OriginalMap& map = resized.map;
        const Bounds bounds(document.map.terrain, by);
        resizeTerrain(map, document.map, bounds, rules);

        std::erase_if(map.houses, [&](const content::MissionHouse& house) {
            return !keepsHouse(bounds, house, rules.sim.houseTypes);
        });
        for (content::MissionHouse& house : map.houses) {
            const sim::TilePos at = bounds.moved({house.x, house.y});
            house.x = at.x;
            house.y = at.y;
            if (house.rallyPoint) {
                house.rallyPoint = bounds.holds(*house.rallyPoint)
                                       ? std::optional(bounds.moved(*house.rallyPoint))
                                       : std::nullopt;
            }
        }
        std::erase_if(map.units, [&](const content::MissionUnit& unit) { return !bounds.holds(unit.tile); });
        for (content::MissionUnit& unit : map.units) {
            unit.tile = bounds.moved(unit.tile);
        }
        resizeGroups(map, bounds);
        // Row-major order survives, as every field moves by the same amount.
        std::erase_if(map.fields,
                      [&](const content::MissionField& field) { return !bounds.holds(field.tile); });
        for (content::MissionField& field : map.fields) {
            field.tile = bounds.moved(field.tile);
        }
        for (std::optional<sim::TilePos>& start : map.centerScreens) {
            if (start) {
                start = bounds.holdsVertex(*start) ? std::optional(bounds.moved(*start)) : std::nullopt;
            }
        }
        // A reveal of the whole map has no centre.
        std::erase_if(map.clearUps, [&](const content::MissionClearUp& clearUp) {
            return !clearUp.all && !bounds.holdsVertex(clearUp.at);
        });
        for (content::MissionClearUp& clearUp : map.clearUps) {
            if (!clearUp.all) {
                clearUp.at = bounds.moved(clearUp.at);
            }
        }
        resizeAi(map.aiSetups, bounds);
        resizeEvents(map.events, bounds);
        return resized;
    }

    LayerStack resizedLayers(const LayerStack& stack, const MapResize& by) {
        Bounds bounds;
        bounds.dx = by.left;
        bounds.dy = by.top;
        bounds.width = stack.width + by.left + by.right;
        bounds.height = stack.height + by.top + by.bottom;
        LayerStack resized{.width = bounds.width,
                           .height = bounds.height,
                           .base = std::make_shared<const LayerBase>(
                               resizedBase(*stack.base, stack.width, stack.height, bounds)),
                           .layers = {}};
        for (const auto& layer : stack.layers) {
            resized.layers.push_back(
                std::make_shared<Layer>(Layer{.name = layer->name,
                                              .hidden = layer->hidden,
                                              .full = layer->full,
                                              .content = resizedContent(layer->content, bounds)}));
        }
        return resized;
    }

}
