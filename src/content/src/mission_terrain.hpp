#pragma once

#include <kr/content/original_map.hpp>
#include <kr/data/tile_look.hpp>
#include <kr/sim/terrain.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace kr::content::detail {

    struct MissionTerrainResult {
        MissionTerrainStats stats;
        std::vector<MissionHouse> houses;                   // in command order
        std::array<data::Rgb8, kMaxPlayers> playerColors{}; // defaults, then the mission's colour commands
        std::vector<MissionUnit> units;                     // in command order
        std::vector<MissionGroup> groups;                   // in command order
        std::vector<MissionGroupOrder> groupOrders;         // in command order
        std::vector<MissionAlliance> alliances;             // in command order
        std::vector<MissionHouseLock> houseLocks;           // in command order
        std::vector<MissionUnitLock> unitLocks;             // in command order
        std::vector<MissionTradeLock> tradeLocks;           // in command order
        std::vector<MissionGoal> goals;                     // in command order
        std::vector<MissionClearUp> clearUps;               // in command order
        std::array<std::optional<sim::TilePos>, kMaxPlayers> centerScreens{}; // CENTER_SCREEN; the last wins
        // Row-major by tile, one per tile (the last command on it): the fields still there after the
        // houses and roads.
        std::vector<MissionField> fields;
        // Row-major by tile: sim::kMineSite* bits of the tiles as the mission leaves them (fields included).
        std::vector<std::uint8_t> mineSites;
    };

    // Applies what a mission script lays on the terrain at mission start, in KaM Remake order
    // (tile-overlays.md, house-placement.md §3, unit-placement.md §1): field, house and unit commands
    // immediately, in script order; then per player in player order, the roads of SET_STREET / SET_STOCK,
    // which remove field and KillByRoad objects, followed by flattening the terrain under those roads.
    //
    // `looks` are the saved tile looks (W * H): fields replace a tile's base tile. `remakeHeights` are the
    // raw .map vertex heights ((W + 1) * (H + 1)); flattening runs on them so it rounds exactly like KaM
    // Remake, and the caller scales the result. Terrain heights and tile locks are not touched here: house
    // locks live in this pass only, World::insertBuiltHouse sets them from the result.
    [[nodiscard]] MissionTerrainResult applyMissionTerrain(const data::MissionScript& script,
                                                           const MissionTerrainRules& rules,
                                                           sim::Terrain& terrain,
                                                           std::span<data::TileLook> looks,
                                                           std::span<std::uint8_t> remakeHeights);

}
