#pragma once

#include <kr/sim/direction.hpp>

namespace kr::sim {

    class TerrainState;

    // One flatten of tile `tile`, computed in the height units of the original maps: the tile's corners move
    // halfway to the average of themselves and their factorable outer neighbours, except a corner touching a
    // House-locked tile; a walkable tile of the 3 x 3 around that gets too steep for walking is flattened in
    // turn. Changed vertices become pending in `state`, so passability follows when it settles.
    // `ignoreElevate` drops the House rule for this flatten and the ones it starts, which keeps a mined
    // mountain walkable beside a house. Deterministic. Precondition: the tile is on the map.
    void flattenTile(TerrainState& state, TilePos tile, bool ignoreElevate = false);

}
