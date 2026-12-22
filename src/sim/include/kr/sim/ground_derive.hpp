#pragma once

#include <kr/sim/passability.hpp>
#include <kr/sim/terrain.hpp>

namespace kr::sim {

    // Sets ground and target of the whole of `terrain` from its visible state, for a map that does not say
    // what lies under its mountains; nothing else of `terrain` changes. At every vertex of a tile with a
    // stone deposit they are the kind and height left by quarrying all stone of a copy of the terrain, tile
    // rows from south to north, tiles of a row from west to east, each until spent: every unit flattens the
    // tile, and a spent tile takes the plain ground of the tile south of it (stoneGroundOfCorners, Grass off
    // the map) on the corners no other stone touches. A match's own digStone does not follow this rule: it
    // uncovers the result. A vertex of a coal tile and no stone tile has Dirt ground. Elsewhere ground is the
    // kind and target the height. Deterministic. `rules` are those the terrain is played with; they are read
    // only when the terrain has a stone deposit.
    void deriveGround(Terrain& terrain, const PassabilityRules& rules);

}
