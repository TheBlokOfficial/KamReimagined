#pragma once

#include <kr/data/map_object_rules.hpp>
#include <kr/data/mission_script.hpp>
#include <kr/data/tile_look.hpp>
#include <kr/game/original_map.hpp>
#include <kr/sim/terrain.hpp>

#include <cstdint>
#include <span>

namespace kr::game::detail {

    // Applies what a mission script lays on the terrain at mission start, in KaM Remake order
    // (tile-overlays.md): field commands immediately, in script order; then per player in player order, the
    // roads of SET_STREET / SET_STOCK, which remove field and KillByRoad objects, followed by flattening the
    // terrain under those roads.
    //
    // `looks` are the saved tile looks (W * H): fields replace a tile's base tile. `remakeHeights` are the
    // raw .map vertex heights ((W + 1) * (H + 1)); flattening runs on them so it rounds exactly like KaM
    // Remake, and the caller scales the result. Terrain heights are not touched here.
    [[nodiscard]] MissionTerrainStats applyMissionTerrain(const data::MissionScript& script,
                                                          const data::MapObjectRuleTable& objectRules,
                                                          sim::Terrain& terrain,
                                                          std::span<data::TileLook> looks,
                                                          std::span<std::uint8_t> remakeHeights);

}
