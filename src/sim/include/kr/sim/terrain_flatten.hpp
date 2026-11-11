#pragma once

#include <kr/sim/direction.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_dirty.hpp>

namespace kr::sim {

    // One flatten of tile `tile` (economy-g2-construction.md S8), in KaM Remake height units: the tile's
    // corners move halfway to the average of themselves and their factorable outer neighbours, except a
    // corner touching a House-locked tile; a walkable tile of the 3 x 3 around that gets too steep for
    // walking is flattened in turn. Changed vertices go into `dirty`, which refreshes passability.
    // `ignoreElevate` drops the House rule for this flatten and the ones it starts (KaM Remake
    // aIgnoreCanElevate, used by the stone dig to keep a mountain walkable).
    // Precondition: terrain.containsTile(tile.x, tile.y).
    void flattenTile(Terrain& terrain, const PassabilityRules& rules, TilePos tile, TerrainDirty& dirty,
                     bool ignoreElevate = false);

}
