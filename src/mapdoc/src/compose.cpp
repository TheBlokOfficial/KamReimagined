#include <kr/content/mine_sites.hpp>
#include <kr/data/house_footprint.hpp>
#include <kr/mapdoc/compose.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <tuple>
#include <vector>

namespace kr::mapdoc {

    namespace {

        std::uint8_t clampHeight(int height) noexcept {
            return static_cast<std::uint8_t>(std::clamp(height, 0, 255));
        }

        int applied(int below, const LayerHeight& height) noexcept {
            return height.constant ? height.value : clampHeight(below + height.value);
        }

        void addHeights(HeightSums& sums, const LayerContent& content, std::int32_t x, std::int32_t y) {
            if (const auto value = content.groundHeight(x, y)) {
                sums.ground = applied(sums.ground, *value);
                sums.surface = value->constant ? value->value : clampHeight(sums.surface + value->value);
            }
            if (const auto value = content.surfaceHeight(x, y)) {
                sums.surface = applied(sums.surface, *value);
            }
        }

        VertexState vertexOf(const LayerStack& stack, std::size_t index, std::int32_t x, std::int32_t y) {
            auto ground = static_cast<sim::TerrainKind>(stack.base->kinds[index]);
            sim::TerrainKind cover = kNoCover;
            HeightSums sums{.ground = stack.base->heights[index], .surface = stack.base->heights[index]};
            // The layers that gave the ground and the cover, counted from 1; 0 is the base.
            std::size_t groundLayer = 0;
            std::size_t coverLayer = 0;
            for (std::size_t i = 0; i < stack.layers.size(); ++i) {
                const Layer& layer = *stack.layers[i];
                if (layer.hidden) {
                    continue;
                }
                if (const auto value = layer.content.ground(x, y)) {
                    ground = *value;
                    groundLayer = i + 1;
                }
                if (const auto value = layer.content.cover(x, y)) {
                    cover = *value;
                    coverLayer = i + 1;
                }
                addHeights(sums, layer.content, x, y);
            }

            const bool covered = cover != kNoCover;
            const sim::TerrainKind kind = covered ? cover : ground;
            const std::size_t kindLayer = covered ? coverLayer : groundLayer;
            // Ground under a cover is kept as stored only where the cover's layer or one above gave it: an
            // imported mountain may have rock under it, while a mountain painted over lower rock must not
            // uncover rock when dug.
            const sim::TerrainKind under = !covered                   ? kind
                                           : groundLayer < coverLayer ? plainGround(ground)
                                                                      : ground;
            const bool ownSurface =
                kindLayer != 0 && stack.layers[kindLayer - 1]->content.surfaceHeight(x, y).has_value();
            const bool splitTarget = isMountainKind(kind) || ownSurface;
            return {.height = static_cast<std::uint8_t>(sums.surface),
                    .kind = static_cast<std::uint8_t>(kind),
                    .ground = static_cast<std::uint8_t>(under),
                    .target = static_cast<std::uint8_t>(splitTarget ? sums.ground : sums.surface)};
        }

        bool isSown(const content::MapDocument& document, sim::TilePos tile) {
            const auto& fields = document.map.fields; // row-major
            const auto found = std::ranges::lower_bound(
                fields, std::tuple{tile.y, tile.x}, {},
                [](const content::MissionField& field) { return std::tuple{field.tile.y, field.tile.x}; });
            return found != fields.end() && found->tile == tile;
        }

        // A kind write clears the base override of the tiles around it, which a field draws its crop with.
        void setKindKeepingFields(content::MapDocument& document, std::int32_t x, std::int32_t y,
                                  sim::TerrainKind kind) {
            sim::Terrain& terrain = document.map.terrain;
            std::array<std::uint8_t, 4> bases{};
            const auto forEachSown = [&](auto&& visit) {
                for (std::size_t i = 0; i < bases.size(); ++i) {
                    const std::int32_t tx = x - static_cast<std::int32_t>(i % 2);
                    const std::int32_t ty = y - static_cast<std::int32_t>(i / 2);
                    if (terrain.containsTile(tx, ty) && isSown(document, {tx, ty})) {
                        visit(tx, ty, bases[i]);
                    }
                }
            };
            forEachSown([&](std::int32_t tx, std::int32_t ty, std::uint8_t& base) {
                base = terrain.tileBaseAt(tx, ty);
            });
            terrain.setVertexKind(x, y, kind);
            forEachSown([&](std::int32_t tx, std::int32_t ty, std::uint8_t& base) {
                terrain.setTileBase(tx, ty, base);
            });
        }

        sim::TerrainDirtyMask writeComposedVertex(const LayerStack& stack, content::MapDocument& document,
                                                  std::int32_t x, std::int32_t y) {
            sim::Terrain& terrain = document.map.terrain;
            const VertexState state = vertexOf(stack, terrain.vertexIndex(x, y), x, y);
            sim::TerrainDirtyMask mask = sim::TerrainDirtyMask::None;
            if (terrain.heightAt(x, y) != state.height) {
                terrain.setVertexHeight(x, y, state.height);
                mask |= sim::TerrainDirtyMask::Height;
            }
            if (terrain.kindAt(x, y) != static_cast<sim::TerrainKind>(state.kind)) {
                setKindKeepingFields(document, x, y, static_cast<sim::TerrainKind>(state.kind));
                mask |= sim::TerrainDirtyMask::Kind;
            }
            // The ground is not drawn; it is marked so that a display world copies it.
            if (terrain.groundAt(x, y) != static_cast<sim::TerrainKind>(state.ground)) {
                terrain.setVertexGround(x, y, static_cast<sim::TerrainKind>(state.ground));
                mask |= sim::TerrainDirtyMask::Kind;
            }
            if (terrain.targetAt(x, y) != state.target) {
                terrain.setVertexTarget(x, y, state.target);
                mask |= sim::TerrainDirtyMask::Height;
            }
            return mask;
        }

        template <typename Visitor>
        void forEachPlanTile(const content::MissionHouse& house, const EditRules& rules, Visitor&& visit) {
            const auto& types = rules.sim.houseTypes.types;
            const auto type = std::ranges::find(types, house.type, &data::HouseTypeDefinition::id);
            if (type == types.end()) {
                return;
            }
            data::forEachFootprintTile(
                *type, house.x, house.y,
                [&](data::FootprintTile tile, data::HousePlanTile) { visit(sim::TilePos{tile.x, tile.y}); });
        }

        // `inHousePlan` is asked only for a tile that would get an object.
        template <typename InPlan>
        sim::TerrainDirtyMask writeComposedTile(const LayerStack& stack, content::MapDocument& document,
                                                const EditRules& rules, std::int32_t x, std::int32_t y,
                                                InPlan&& inHousePlan) {
            sim::Terrain& terrain = document.map.terrain;
            std::uint8_t object = sim::Terrain::kNoObject;
            std::uint8_t style = 0;
            std::uint8_t deposit = sim::kDepositNone;
            const TilePicture* picture = nullptr;
            for (const auto& layer : stack.layers) {
                if (layer->hidden) {
                    continue;
                }
                const LayerContent& content = layer->content;
                object = content.object(x, y).value_or(object);
                style = content.style(x, y).value_or(style);
                deposit = content.deposit(x, y).value_or(deposit);
                if (const TilePicture* own = content.picture(x, y)) {
                    picture = own;
                }
            }

            const std::array corners{terrain.kindAt(x, y), terrain.kindAt(x + 1, y),
                                     terrain.kindAt(x + 1, y + 1), terrain.kindAt(x, y + 1)};
            if (picture != nullptr &&
                !std::ranges::equal(corners, picture->corners, [](sim::TerrainKind kind, std::uint8_t made) {
                    return static_cast<std::uint8_t>(kind) == made;
                })) {
                picture = nullptr;
            }

            sim::TerrainDirtyMask mask = sim::TerrainDirtyMask::None;
            const std::uint8_t mineSite = picture != nullptr
                                              ? picture->mineSite
                                              : content::mineSiteFromCorners(corners, rules.sim.terrainKinds,
                                                                             rules.import.tileDefinitions);
            if (terrain.mineSiteAt(x, y) != mineSite) {
                terrain.setMineSite(x, y, mineSite);
                mask |= sim::TerrainDirtyMask::Lock;
            }
            if (terrain.depositAt(x, y) != deposit) {
                terrain.setDeposit(x, y, deposit);
                mask |= sim::TerrainDirtyMask::Deposit;
            }
            const std::size_t i = terrain.tileIndex(x, y);
            std::vector<std::uint8_t>& styles = document.map.look.styles;
            if ((styles.empty() ? 0 : styles[i]) != style) {
                styles.resize(static_cast<std::size_t>(terrain.width()) *
                              static_cast<std::size_t>(terrain.height()));
                styles[i] = style;
                // A deposit change is what makes the renderer work the tile's look out again.
                mask |= sim::TerrainDirtyMask::Deposit;
            }

            // The crop and its picture follow the field's stage.
            if (isSown(document, {x, y})) {
                return mask;
            }
            if (object != sim::Terrain::kNoObject && inHousePlan()) {
                object = sim::Terrain::kNoObject;
            }
            if (terrain.objectAt(x, y) != object) {
                terrain.setTileObject(x, y, object);
                mask |= sim::TerrainDirtyMask::Object;
            }
            const std::uint8_t tileBase = picture != nullptr ? picture->tileBase : sim::kTileBaseNone;
            if (terrain.tileBaseAt(x, y) != tileBase) {
                terrain.setTileBase(x, y, tileBase);
                mask |= sim::TerrainDirtyMask::Lock;
            }
            std::vector<data::TileLook>& looks = document.map.look.looks;
            if (!looks.empty()) {
                const data::TileLook look =
                    picture != nullptr ? picture->look : data::TileLook{.baseTile = data::kNoSavedLook};
                if (looks[i] != look) {
                    looks[i] = look;
                    mask |= sim::TerrainDirtyMask::Deposit;
                }
            }
            return mask;
        }

        void clearJournals(sim::Terrain& terrain) noexcept {
            terrain.clearTileWrites();
            terrain.clearVertexWrites();
        }

    }

    HeightSums composedHeights(const LayerStack& stack, std::int32_t x, std::int32_t y, std::size_t layers) {
        const std::size_t index = static_cast<std::size_t>(y) * static_cast<std::size_t>(stack.width + 1) +
                                  static_cast<std::size_t>(x);
        HeightSums sums{.ground = stack.base->heights[index], .surface = stack.base->heights[index]};
        for (std::size_t i = 0; i < layers; ++i) {
            if (!stack.layers[i]->hidden) {
                addHeights(sums, stack.layers[i]->content, x, y);
            }
        }
        return sums;
    }

    sim::TerrainDirtyMask composeVertex(const LayerStack& stack, content::MapDocument& document,
                                        std::int32_t x, std::int32_t y) {
        const sim::TerrainDirtyMask mask = writeComposedVertex(stack, document, x, y);
        clearJournals(document.map.terrain);
        return mask;
    }

    sim::TerrainDirtyMask composeTile(const LayerStack& stack, content::MapDocument& document,
                                      const EditRules& rules, std::int32_t x, std::int32_t y) {
        const auto inPlan = [&] {
            bool found = false;
            for (const content::MissionHouse& house : document.map.houses) {
                forEachPlanTile(house, rules,
                                [&](sim::TilePos tile) { found = found || tile == sim::TilePos{x, y}; });
            }
            return found;
        };
        const sim::TerrainDirtyMask mask = writeComposedTile(stack, document, rules, x, y, inPlan);
        clearJournals(document.map.terrain);
        return mask;
    }

    Change composeRect(const LayerStack& stack, content::MapDocument& document, const EditRules& rules,
                       sim::VertexRect rect) {
        sim::Terrain& terrain = document.map.terrain;
        assert(stack.width == terrain.width() && stack.height == terrain.height());
        Change change{};
        rect = {std::max(rect.x0, 0), std::max(rect.y0, 0), std::min(rect.x1, terrain.vertexWidth()),
                std::min(rect.y1, terrain.vertexHeight())};
        if (rect.empty()) {
            return change;
        }
        const auto note = [&change](std::int32_t x, std::int32_t y, sim::TerrainDirtyMask mask) {
            if (mask != sim::TerrainDirtyMask::None) {
                change.terrain.include(x, y, mask);
            }
        };
        for (std::int32_t y = rect.y0; y < rect.y1; ++y) {
            for (std::int32_t x = rect.x0; x < rect.x1; ++x) {
                note(x, y, writeComposedVertex(stack, document, x, y));
            }
        }

        const sim::VertexRect tiles{std::max(rect.x0 - 1, 0), std::max(rect.y0 - 1, 0),
                                    std::min(rect.x1, terrain.width()), std::min(rect.y1, terrain.height())};
        const std::int32_t across = tiles.x1 - tiles.x0;
        // Gathered once: looking through the houses for every tile would cost tiles times houses.
        std::vector<bool> inPlan(static_cast<std::size_t>(across) *
                                 static_cast<std::size_t>(tiles.y1 - tiles.y0));
        const auto place = [&](std::int32_t x, std::int32_t y) {
            return static_cast<std::size_t>(y - tiles.y0) * static_cast<std::size_t>(across) +
                   static_cast<std::size_t>(x - tiles.x0);
        };
        for (const content::MissionHouse& house : document.map.houses) {
            forEachPlanTile(house, rules, [&](sim::TilePos tile) {
                if (tile.x >= tiles.x0 && tile.x < tiles.x1 && tile.y >= tiles.y0 && tile.y < tiles.y1) {
                    inPlan[place(tile.x, tile.y)] = true;
                }
            });
        }
        for (std::int32_t y = tiles.y0; y < tiles.y1; ++y) {
            for (std::int32_t x = tiles.x0; x < tiles.x1; ++x) {
                note(x, y, writeComposedTile(stack, document, rules, x, y, [&] {
                         return static_cast<bool>(inPlan[place(x, y)]);
                     }));
            }
        }
        clearJournals(terrain);
        return change;
    }

    Change composeMap(const LayerStack& stack, content::MapDocument& document, const EditRules& rules) {
        return composeRect(stack, document, rules,
                           {0, 0, document.map.terrain.vertexWidth(), document.map.terrain.vertexHeight()});
    }

}
