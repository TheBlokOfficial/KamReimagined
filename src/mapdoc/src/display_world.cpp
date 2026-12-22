#include <kr/content/match_request.hpp>
#include <kr/content/original_map.hpp>
#include <kr/data/house_footprint.hpp>
#include <kr/mapdoc/display_world.hpp>

#include <algorithm>
#include <utility>
#include <variant>

namespace kr::mapdoc {

    namespace {

        bool holdsGroup(const std::vector<Entity>& entities) {
            return std::ranges::any_of(entities, [](const Entity& entity) {
                return std::holds_alternative<content::MissionGroup>(entity);
            });
        }

        // Whether anything in `entities` sees: a house through its worker, a unit itself.
        bool holdsViewer(const std::vector<Entity>& entities) {
            return std::ranges::any_of(entities, [](const Entity& entity) {
                return !std::holds_alternative<content::MissionField>(entity);
            });
        }

        // Every plan tile of `house` on the map, unlocked and without a field. A build places houses before
        // fields, so a house over a field would cost the field there.
        bool fits(const sim::World& world, const content::MissionHouse& house) {
            const auto& types = world.houseTypes().types;
            if (house.type >= types.size()) {
                return false;
            }
            bool free = true;
            data::forEachFootprintTile(
                types[house.type], house.x, house.y, [&](data::FootprintTile tile, data::HousePlanTile) {
                    free = free && world.terrain().containsTile(tile.x, tile.y) &&
                           world.terrain().lockAt(tile.x, tile.y) == sim::TileLock::None &&
                           !world.fieldAt({tile.x, tile.y});
                });
            return free;
        }

        bool insertHouse(sim::World& world, const content::MissionHouse& house) {
            if (!fits(world, house)) {
                return false;
            }
            const sim::EntityId<sim::House> id =
                world.insertBuiltHouse(house.type, house.owner, house.x, house.y);
            if (id.empty()) {
                return false;
            }
            if (house.repair) {
                world.setRepair(house.owner, id, true);
            }
            // Wares the house type cannot hold are dropped, as a build drops them.
            for (std::size_t ware = 0; ware < house.stock.size(); ++ware) {
                if (house.stock[ware] != 0) {
                    world.addStoreWares(id, ware, house.stock[ware]);
                }
                if (house.input[ware] != 0) {
                    world.addInputWares(id, ware, house.input[ware]);
                }
                if (house.output[ware] != 0) {
                    world.addOutputWares(id, ware, house.output[ware]);
                }
            }
            for (std::uint8_t i = 0; i < house.recruits; ++i) {
                if (!world.placeRecruit(id)) {
                    return false;
                }
            }
            return true;
        }

    }

    DisplayWorld::DisplayWorld(const content::MapDocument& document, const content::SimData& sim,
                               core::Logger& log)
        : m_sim(&sim), m_log(&log) {
        build(document);
    }

    void DisplayWorld::build(const content::MapDocument& document) {
        const content::OriginalMap& map = document.map;
        // buildWorld takes its map apart, and it never reads the look, which is left out of the copy.
        content::OriginalMap copy{.terrain = map.terrain,
                                  .look = {},
                                  .houses = map.houses,
                                  .playerColors = map.playerColors,
                                  .units = map.units,
                                  .groups = map.groups,
                                  .groupOrders = map.groupOrders,
                                  .alliances = map.alliances,
                                  .houseLocks = map.houseLocks,
                                  .fields = map.fields,
                                  .unlockRules = map.unlockRules,
                                  .goals = map.goals,
                                  .clearUps = map.clearUps,
                                  .centerScreens = map.centerScreens,
                                  .defaultGoals = map.defaultGoals,
                                  .fightMode = map.fightMode,
                                  .events = map.events,
                                  .aiSetups = map.aiSetups};
        content::PopulatedIds placed;
        sim::World world = content::buildWorld(copy, *m_sim, content::kDefaultGeneratedSeed, *m_log, &placed);
        for (std::size_t hand = 0; hand < content::kMaxPlayers; ++hand) {
            world.releaseAllHouses(static_cast<std::uint8_t>(hand));
        }
        world.commitTerrainEdits();

        const auto allIn = [](const auto& ids) {
            return std::ranges::none_of(ids, [](const auto& id) { return id.empty(); });
        };
        std::size_t recruits = 0;
        for (const content::MissionHouse& house : map.houses) {
            recruits += house.recruits;
        }
        std::size_t inside = 0;
        world.units().forEachAlive(
            [&](sim::EntityId<sim::Unit>, const sim::Unit& unit) { inside += unit.insideHouse ? 1U : 0U; });
        m_exact = allIn(placed.houses) && allIn(placed.units) && allIn(placed.groups) &&
                  world.fields().size() == map.fields.size() && inside == recruits;

        m_world.emplace(std::move(world));
        ++m_builds;
    }

    void DisplayWorld::mirror(const content::MapDocument& document, const Change& change) {
        const bool entities = !change.removed.empty() || !change.added.empty();
        // In a world that left something out, an erase could let it in or take the wrong one.
        if (change.rebuild || (entities && !m_exact) || holdsGroup(change.removed) ||
            holdsGroup(change.added)) {
            build(document);
            return;
        }
        // Before the terrain: an erased field's tile then takes the document's object like any other.
        for (const Entity& entity : change.removed) {
            if (!erase(document, entity)) {
                build(document);
                return;
            }
        }
        mirrorTerrain(document, change.terrain);
        if (!insert(change.added)) {
            build(document);
            return;
        }
        if (holdsViewer(change.removed) || holdsViewer(change.added)) {
            restartFog(document);
        }
    }

    bool DisplayWorld::erase(const content::MapDocument& document, const Entity& entity) {
        sim::World& world = *m_world;
        if (const auto* house = std::get_if<content::MissionHouse>(&entity)) {
            sim::EntityId<sim::House> found;
            world.houses().forEachAlive([&](sim::EntityId<sim::House> id, const sim::House& other) {
                if (other.type == house->type && other.owner == house->owner && other.x == house->x &&
                    other.y == house->y) {
                    found = id;
                }
            });
            return world.eraseHouse(found);
        }
        if (const auto* unit = std::get_if<content::MissionUnit>(&entity)) {
            const sim::EntityId<sim::Unit> id = world.unitAt(unit->tile);
            const sim::Unit* found = world.units().get(id);
            return found != nullptr && found->type == unit->type && found->owner == unit->owner &&
                   world.eraseUnit(id);
        }
        const auto* field = std::get_if<content::MissionField>(&entity);
        if (field == nullptr) {
            return false;
        }
        const std::optional<sim::FieldEntry> found = world.fieldAt(field->tile);
        return found && found->kind == field->kind &&
               world.eraseField(field->tile, document.map.terrain.objectAt(field->tile.x, field->tile.y));
    }

    // Houses, then fields, then units, the order a build takes them in.
    bool DisplayWorld::insert(const std::vector<Entity>& added) {
        sim::World& world = *m_world;
        for (const Entity& entity : added) {
            const auto* house = std::get_if<content::MissionHouse>(&entity);
            if (house != nullptr && !insertHouse(world, *house)) {
                return false;
            }
        }
        for (const Entity& entity : added) {
            const auto* field = std::get_if<content::MissionField>(&entity);
            // A second field on a tile would replace the first, which a build reports as left out.
            if (field != nullptr && (world.fieldAt(field->tile) ||
                                     !world.insertMissionField(field->tile, field->kind, field->stage))) {
                return false;
            }
        }
        for (const Entity& entity : added) {
            const auto* unit = std::get_if<content::MissionUnit>(&entity);
            if (unit != nullptr && world
                                       .insertUnit(unit->type, unit->owner, unit->tile, unit->direction,
                                                   unit->condition, unit->fishCount)
                                       .empty()) {
                return false;
            }
        }
        return true;
    }

    void DisplayWorld::mirrorTerrain(const content::MapDocument& document, const sim::TerrainDirty& dirty) {
        if (dirty.empty()) {
            return;
        }
        const sim::Terrain& source = document.map.terrain;
        sim::TerrainState& target = m_world->terrainState();
        const sim::VertexRect& rect = dirty.rect;
        // Before the tiles, because a kind write clears their base override and mine sites.
        for (std::int32_t y = rect.y0; y < rect.y1; ++y) {
            for (std::int32_t x = rect.x0; x < rect.x1; ++x) {
                target.setHeight(x, y, source.heightAt(x, y));
                target.setKind(x, y, source.kindAt(x, y));
                target.setGround(x, y, source.groundAt(x, y));
                target.setTarget(x, y, source.targetAt(x, y));
            }
        }
        // A vertex is a corner of the four tiles around it.
        const std::int32_t x0 = std::max(rect.x0 - 1, 0);
        const std::int32_t y0 = std::max(rect.y0 - 1, 0);
        const std::int32_t x1 = std::min(rect.x1, source.width());
        const std::int32_t y1 = std::min(rect.y1, source.height());
        bool baseChanged = false;
        for (std::int32_t y = y0; y < y1; ++y) {
            for (std::int32_t x = x0; x < x1; ++x) {
                // Locks are not copied: the world holds those of its houses and the document has none.
                baseChanged = target.setTileBase(x, y, source.tileBaseAt(x, y)) || baseChanged;
                target.setMineSite(x, y, source.mineSiteAt(x, y));
                target.setDeposit(x, y, source.depositAt(x, y));
                target.setOverlay(x, y, source.overlayAt(x, y));
                // A field's growth stage writes its own object.
                if (!m_world->fieldAt({x, y})) {
                    target.setTreeObject(x, y, source.objectAt(x, y));
                }
            }
        }
        // settle() does not cover base writes.
        if (baseChanged) {
            target.settleNow({x0, y0, x1, y1});
        }
    }

    // The fog steps of content::buildWorld, in its order.
    void DisplayWorld::restartFog(const content::MapDocument& document) {
        sim::World& world = *m_world;
        world.startFog(sim::FogMode::Classic);
        for (std::size_t hand = 0; hand < content::kMaxPlayers; ++hand) {
            if (document.map.aiSetups[hand]) {
                world.setFogKnowsAll(static_cast<std::uint8_t>(hand), true);
            }
        }
        for (const content::MissionClearUp& clearUp : document.map.clearUps) {
            if (clearUp.all) {
                world.exploreFogAll(clearUp.hand);
            } else {
                world.exploreFog(clearUp.hand, {clearUp.at.x + 1, clearUp.at.y + 1}, clearUp.radius);
            }
        }
    }

    void DisplayWorld::settle() {
        m_world->commitTerrainEdits();
    }

}
