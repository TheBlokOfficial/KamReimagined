#pragma once

#include <kr/data/deposit_table.hpp>
#include <kr/data/work_plans.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/terrain.hpp>

#include <vector>

namespace kr::sim {

    class TerrainState;

    // The tiles a miner may pick this cycle: deposits of `area.ore`, not
    // exhausted, in the rect `area.left`..`area.bottom` tiles out from `centre` (inclusive, clipped to the
    // map). Only the richest stage present counts; stage 1 only inside the rect shrunk by 2 on every side
    // and stage 2 only inside the rect shrunk by 1. Row-major order, so a draw over it is deterministic;
    // empty when the area holds no such tile.
    [[nodiscard]] std::vector<TilePos> oreCandidates(const Terrain& terrain, TilePos centre,
                                                     const data::OreArea& area);

    // One ore dig on `tile` at the end of a mine's work. False, with nothing changed, when the tile is off
    // the map or holds no unexhausted deposit of `ore`. Otherwise the stage drops by one; stage 1 of iron or
    // gold leaves the exhausted deposit, stage 1 of coal leaves no deposit and uncovers the ground: each of
    // the tile's 4 corners becomes Stone while stone still touches it, else its ground, and the mine-site
    // bits of the 8 tiles around are kept. Heights never change. The changes become pending or reported in
    // `state`. Deterministic.
    bool digOre(TerrainState& state, TilePos tile, data::DepositResource ore);

}
