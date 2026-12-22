#include <kr/content/match_request.hpp>
#include <kr/content/original_map.hpp>
#include <kr/mapdoc/display_world.hpp>

#include <algorithm>
#include <utility>

namespace kr::mapdoc {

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
        sim::World world = content::buildWorld(copy, *m_sim, content::kDefaultGeneratedSeed, *m_log);
        for (std::size_t hand = 0; hand < content::kMaxPlayers; ++hand) {
            world.releaseAllHouses(static_cast<std::uint8_t>(hand));
        }
        world.commitTerrainEdits();
        m_world.emplace(std::move(world));
    }

    void DisplayWorld::mirror(const content::MapDocument& document, const Change& change) {
        if (change.removedEntities) {
            build(document);
            return;
        }
        if (change.terrain.empty()) {
            return;
        }
        const sim::Terrain& source = document.map.terrain;
        sim::TerrainState& target = m_world->terrainState();
        const sim::VertexRect& rect = change.terrain.rect;
        // Before the tiles, because a kind write clears their base override and mine sites.
        for (std::int32_t y = rect.y0; y < rect.y1; ++y) {
            for (std::int32_t x = rect.x0; x < rect.x1; ++x) {
                target.setHeight(x, y, source.heightAt(x, y));
                target.setKind(x, y, source.kindAt(x, y));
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

    void DisplayWorld::settle() {
        m_world->commitTerrainEdits();
    }

}
