#pragma once

#include <kr/sim/direction.hpp>
#include <kr/sim/terrain.hpp>

namespace kr::sim {

    class TerrainState;

    // The plain ground a tile with these corner kinds shows: G when each corner is Stone or G and at least
    // one is G, with G one of Grass, CoastSand, Dirt, Snow or SnowOnDirt; Grass otherwise (mixed grounds,
    // any other kind, all Stone).
    [[nodiscard]] TerrainKind stoneGroundOfCorners(TerrainKind bottomLeft, TerrainKind bottomRight,
                                                   TerrainKind topLeft, TerrainKind topRight) noexcept;

    // One stone dig on tile `stone`. False, with nothing changed, when the tile holds no stone deposit.
    // Otherwise the deposit drops one stage; stage 1 leaves no deposit and sets each of the tile's 4 corners
    // to Stone when another tile sharing it still holds a stone deposit (the tile blends into the remaining
    // stone), else to its ground, and keeps the mine-site bits of the 8 tiles around. Every dig moves each of
    // the 4 corners towards its target height by 1/r of the way left, rounded half away from zero, where r is
    // the stone units on the tiles around the corner before the dig; a corner whose last unit goes is at its
    // target. A move that would leave a walkable tile of the 3 x 3 around `stone` too steep to walk is not
    // made, except at a corner whose last unit goes. Once all stone around a corner is spent its kind and
    // height are the same whatever the order of the digs. Locks do not hold a corner back. The deposit,
    // corner kind, height and mine-site changes become pending or reported in `state`. Deterministic.
    // Precondition: the tile is on the map.
    bool digStone(TerrainState& state, TilePos stone);

}
