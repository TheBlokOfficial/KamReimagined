#pragma once

#include <kr/sim/direction.hpp>
#include <kr/sim/terrain.hpp>

namespace kr::sim {

    class TerrainState;

    // The ground a spent stone tile turns into (economy-g3-production.md D3), read from the stand tile (the
    // tile below `stone`): G when each of its corners is Stone or G and at least one is G, with G one of
    // Grass, CoastSand, Dirt, Snow or SnowOnDirt; Grass otherwise (mixed grounds, any other kind, all Stone)
    // or when the stand tile is off the map. Precondition: terrain.containsTile(stone.x, stone.y).
    [[nodiscard]] TerrainKind stoneGroundKind(const Terrain& terrain, TilePos stone) noexcept;

    // The same rule over the four corner kinds of the stand tile, for a reader that has no Terrain (render's
    // look of the last stone piece).
    [[nodiscard]] TerrainKind stoneGroundOfCorners(TerrainKind bottomLeft, TerrainKind bottomRight,
                                                   TerrainKind topLeft, TerrainKind topRight) noexcept;

    // One stone dig on tile `stone`. False, with nothing changed, when the tile holds no stone deposit.
    // Otherwise the deposit drops one stage; stage 1 leaves no deposit and sets each of the tile's 4 corners
    // to Stone when another tile sharing it still holds a stone deposit (the tile blends into the remaining
    // stone), else to stoneGroundKind. Then the tile is flattened with the House rule ignored. The deposit,
    // corner kind and height changes become pending in `state`. Deterministic.
    // Precondition: the tile is on the map.
    // This is the rule for maps that store no ground under stone; a map format that does needs its own.
    bool digStone(TerrainState& state, TilePos stone);

}
