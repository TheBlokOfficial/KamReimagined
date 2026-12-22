#include <kr/data/house_footprint.hpp>
#include <kr/mapdoc/place.hpp>
#include <kr/sim/build_query.hpp>
#include <kr/sim/terrain_flatten.hpp>
#include <kr/sim/terrain_state.hpp>

#include <algorithm>
#include <array>
#include <optional>
#include <utility>
#include <vector>

namespace kr::mapdoc {

    namespace {

        const data::HouseTypeDefinition* houseType(const sim::World& display, std::uint8_t type) {
            const auto& types = display.houseTypes().types;
            return type < types.size() ? &types[type] : nullptr;
        }

        template <typename Visitor>
        void forEachPlanTile(const data::HouseTypeDefinition& type, std::int32_t x, std::int32_t y,
                             Visitor&& visit) {
            data::forEachFootprintTile(type, x, y, [&](data::FootprintTile tile, data::HousePlanTile) {
                visit(sim::TilePos{tile.x, tile.y});
            });
        }

        std::optional<std::size_t> houseOn(const content::MapDocument& document, const sim::World& display,
                                           sim::TilePos tile) {
            const std::vector<content::MissionHouse>& houses = document.map.houses;
            for (std::size_t i = 0; i < houses.size(); ++i) {
                const data::HouseTypeDefinition* type = houseType(display, houses[i].type);
                bool covers = false;
                if (type != nullptr) {
                    forEachPlanTile(*type, houses[i].x, houses[i].y,
                                    [&](sim::TilePos plan) { covers = covers || plan == tile; });
                }
                if (covers) {
                    return i;
                }
            }
            return std::nullopt;
        }

        std::optional<std::size_t> fieldOn(const content::MapDocument& document, sim::TilePos tile) {
            const std::vector<content::MissionField>& fields = document.map.fields;
            const auto found = std::ranges::find(fields, tile, &content::MissionField::tile);
            return found == fields.end() ? std::nullopt
                                         : std::optional(static_cast<std::size_t>(found - fields.begin()));
        }

        bool unitOn(const content::MapDocument& document, sim::TilePos tile) {
            return std::ranges::any_of(document.map.units,
                                       [tile](const auto& unit) { return unit.tile == tile; }) ||
                   std::ranges::any_of(document.map.groups, [tile](const content::MissionGroup& group) {
                       return std::ranges::any_of(group.members,
                                                  [tile](const auto& member) { return member.tile == tile; });
                   });
        }

        bool hasRoad(const sim::Terrain& terrain, std::int32_t x, std::int32_t y) {
            return terrain.containsTile(x, y) && terrain.overlayAt(x, y) == sim::TileOverlay::Road;
        }

        // The saved picture of a field would go on showing after the field is gone.
        void forgetLook(TileState& state) {
            state.look = data::TileLook{.baseTile = data::kNoSavedLook};
            state.tileBase = sim::kTileBaseNone;
        }

        // Flattens `tiles` of the document as building on them does. The flatten must leave the ground of
        // the other houses alone, and it knows them by their locks, which the document does not store.
        void flatten(Stroke& stroke, const sim::World& display, std::span<const sim::TilePos> tiles) {
            sim::Terrain terrain = stroke.data().map.terrain;
            for (const content::MissionHouse& house : stroke.data().map.houses) {
                if (const data::HouseTypeDefinition* type = houseType(display, house.type)) {
                    forEachPlanTile(*type, house.x, house.y, [&terrain](sim::TilePos tile) {
                        if (terrain.containsTile(tile.x, tile.y)) {
                            terrain.setTileLock(tile.x, tile.y, sim::TileLock::House);
                        }
                    });
                }
            }
            sim::TerrainState scratch(std::move(terrain), display.passabilityRules());
            for (const sim::TilePos tile : tiles) {
                sim::flattenTile(scratch, tile);
            }
            // A flatten reaches beyond its tile.
            const sim::VertexRect& rect = scratch.pending().rect;
            for (std::int32_t y = rect.y0; y < rect.y1; ++y) {
                for (std::int32_t x = rect.x0; x < rect.x1; ++x) {
                    stroke.setHeight(x, y, scratch.terrain().heightAt(x, y));
                }
            }
        }

        void removeObject(Stroke& stroke, std::int32_t x, std::int32_t y) {
            TileState state = stroke.tile(x, y);
            state.object = sim::Terrain::kNoObject;
            stroke.setTile(x, y, state);
        }

        // The objects a road built on `tile` removes, here and on the tiles whose road picture it completes.
        void killByRoad(Stroke& stroke, const sim::TreeRules& rules, sim::TilePos tile) {
            const sim::Terrain& terrain = stroke.data().map.terrain;
            const auto kill = [&](std::int32_t x, std::int32_t y, data::KillByRoad rule) {
                if (terrain.containsTile(x, y) && rules.killByRoad(terrain.objectAt(x, y)) == rule) {
                    removeObject(stroke, x, y);
                }
            };
            for (std::int32_t dy = 0; dy <= 1; ++dy) {
                for (std::int32_t dx = 0; dx <= 1; ++dx) {
                    const std::int32_t x = tile.x + dx;
                    const std::int32_t y = tile.y + dy;
                    if (hasRoad(terrain, x - 1, y) && hasRoad(terrain, x - 1, y - 1) &&
                        hasRoad(terrain, x, y - 1) && hasRoad(terrain, x, y)) {
                        kill(x, y, data::KillByRoad::NwCorner);
                    }
                }
            }
            if (hasRoad(terrain, tile.x - 1, tile.y)) {
                kill(tile.x, tile.y, data::KillByRoad::West);
            }
            if (hasRoad(terrain, tile.x + 1, tile.y)) {
                kill(tile.x + 1, tile.y, data::KillByRoad::West);
            }
        }

        void eraseField(Stroke& stroke, std::size_t index) {
            const sim::TilePos tile = stroke.data().map.fields[index].tile;
            stroke.remove(EntityKind::Field, index);
            TileState state = stroke.tile(tile.x, tile.y);
            state.object = sim::Terrain::kNoObject;
            forgetLook(state);
            stroke.setTile(tile.x, tile.y, state);
        }

        // The tile's bytes under a field of `stage`: the stage's object, or the one there already where the
        // stage keeps it, unless that is the object of another stage.
        TileState sown(TileState state, const std::vector<data::FieldStage>& stages, std::size_t stage) {
            const data::FieldStage& rule = stages[stage];
            if (!rule.keepObject) {
                state.object = rule.object;
            } else if (std::ranges::any_of(stages, [&state](const data::FieldStage& other) {
                           return !other.keepObject && other.object == state.object;
                       })) {
                state.object = sim::Terrain::kNoObject;
            }
            state.overlay = static_cast<std::uint8_t>(sim::TileOverlay::None);
            forgetLook(state);
            return state;
        }

    }

    bool canPlaceHouse(const content::MapDocument& document, const sim::World& display, std::uint8_t player,
                       std::uint8_t type, sim::TilePos entrance) {
        const data::HouseTypeDefinition* definition = houseType(display, type);
        if (definition == nullptr || player >= document.meta.locations.size()) {
            return false;
        }
        const data::FootprintTile anchor = data::anchorOfEntrance(*definition, entrance.x, entrance.y);
        if (!sim::checkHousePlan(display, sim::BuildQueryInputs{}, player, type, anchor.x, anchor.y).valid) {
            return false;
        }
        bool free = true;
        forEachPlanTile(*definition, anchor.x, anchor.y, [&](sim::TilePos tile) {
            // The house check of a mine does not look for fields.
            free = free && !unitOn(document, tile) && !fieldOn(document, tile);
        });
        return free;
    }

    bool placeHouse(Stroke& stroke, const sim::World& display, std::uint8_t player, std::uint8_t type,
                    sim::TilePos entrance) {
        if (!canPlaceHouse(stroke.data(), display, player, type, entrance)) {
            return false;
        }
        const data::HouseTypeDefinition& definition = *houseType(display, type);
        const data::FootprintTile anchor = data::anchorOfEntrance(definition, entrance.x, entrance.y);
        std::vector<sim::TilePos> plan;
        forEachPlanTile(definition, anchor.x, anchor.y, [&](sim::TilePos tile) { plan.push_back(tile); });
        for (const sim::TilePos tile : plan) {
            TileState state = stroke.tile(tile.x, tile.y);
            state.object = sim::Terrain::kNoObject;
            if (tile == entrance) {
                state.overlay = static_cast<std::uint8_t>(sim::TileOverlay::Road);
                state.roadOwner = player;
            }
            stroke.setTile(tile.x, tile.y, state);
        }
        // Before the house is listed, so that its own ground is not held.
        flatten(stroke, display, plan);
        stroke.add(content::MissionHouse{.type = type, .owner = player, .x = anchor.x, .y = anchor.y});
        return true;
    }

    bool placeRoad(Stroke& stroke, const sim::World& display, std::uint8_t player, sim::TilePos tile) {
        const sim::Terrain& terrain = stroke.data().map.terrain;
        // The document is asked too, as the display world may not have this stroke's latest roads.
        if (!sim::canPlanField(display, sim::BuildQueryInputs{}, player, tile, sim::PlanKind::Road) ||
            hasRoad(terrain, tile.x, tile.y) || unitOn(stroke.data(), tile)) {
            return false;
        }
        if (const std::optional<std::size_t> field = fieldOn(stroke.data(), tile)) {
            eraseField(stroke, *field);
        }
        TileState state = stroke.tile(tile.x, tile.y);
        state.overlay = static_cast<std::uint8_t>(sim::TileOverlay::Road);
        state.roadOwner = player;
        if (display.treeRules().isWineOrCorn(state.object)) {
            state.object = sim::Terrain::kNoObject;
        }
        stroke.setTile(tile.x, tile.y, state);
        flatten(stroke, display, std::array{tile});
        killByRoad(stroke, display.treeRules(), tile);
        return true;
    }

    bool placeField(Stroke& stroke, const sim::World& display, std::uint8_t player, sim::TilePos tile,
                    sim::FieldKind kind, std::uint8_t stage) {
        const std::vector<data::FieldStage>& stages =
            kind == sim::FieldKind::Corn ? display.fieldStages().corn : display.fieldStages().wine;
        const sim::Terrain& terrain = stroke.data().map.terrain;
        if (stage >= stages.size() || !terrain.containsTile(tile.x, tile.y)) {
            return false;
        }
        const content::MissionField field{.tile = tile, .kind = kind, .stage = stage};
        const std::optional<std::size_t> present = fieldOn(stroke.data(), tile);
        if (present) {
            const content::MissionField& old = stroke.data().map.fields[*present];
            if (old.kind != kind || old.stage == stage) {
                return old.kind == kind;
            }
        } else {
            const sim::PlanKind plan =
                kind == sim::FieldKind::Corn ? sim::PlanKind::Corn : sim::PlanKind::Wine;
            if (!sim::canPlanField(display, sim::BuildQueryInputs{}, player, tile, plan) ||
                hasRoad(terrain, tile.x, tile.y) || unitOn(stroke.data(), tile)) {
                return false;
            }
        }
        // The tile first: a vineyard is one only with its crop object.
        stroke.setTile(tile.x, tile.y, sown(stroke.tile(tile.x, tile.y), stages, stage));
        if (present) {
            stroke.replace(EntityKind::Field, *present, field);
        } else {
            stroke.add(field);
        }
        return true;
    }

    EraseTarget eraseTargetAt(const content::MapDocument& document, const sim::World& display,
                              sim::TilePos tile) {
        if (const std::optional<std::size_t> house = houseOn(document, display, tile)) {
            return {.kind = EraseKind::House, .index = *house};
        }
        if (const std::optional<std::size_t> field = fieldOn(document, tile)) {
            return {.kind = EraseKind::Field, .index = *field};
        }
        return {.kind = hasRoad(document.map.terrain, tile.x, tile.y) ? EraseKind::Road : EraseKind::Nothing};
    }

    bool eraseAt(Stroke& stroke, const sim::World& display, sim::TilePos tile) {
        const EraseTarget target = eraseTargetAt(stroke.data(), display, tile);
        switch (target.kind) {
        case EraseKind::Nothing:
            return false;
        case EraseKind::House:
            stroke.remove(EntityKind::House, target.index);
            break;
        case EraseKind::Field:
            eraseField(stroke, target.index);
            break;
        case EraseKind::Road: {
            TileState state = stroke.tile(tile.x, tile.y);
            state.overlay = static_cast<std::uint8_t>(sim::TileOverlay::None);
            state.roadOwner = sim::kRoadOwnerNone;
            stroke.setTile(tile.x, tile.y, state);
            break;
        }
        }
        return true;
    }

}
