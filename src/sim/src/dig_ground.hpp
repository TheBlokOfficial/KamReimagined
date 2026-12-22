#pragma once

#include <kr/sim/direction.hpp>

#include <cstdint>

namespace kr::sim {

    class Terrain;
    class TerrainState;

    // Sum of the stone stages on the up to four tiles around vertex (x, y); 0: no stone touches it.
    [[nodiscard]] std::int32_t stoneUnitsAt(const Terrain& terrain, std::int32_t x, std::int32_t y) noexcept;

    // Sets each corner of the spent `tile` to Stone while stone still touches it, else to its ground. The
    // mine-site bits of the 8 tiles around are kept; those of `tile` itself go when a corner changes kind.
    // Call after the tile's deposit is removed. The changes become pending in `state`.
    void uncoverGround(TerrainState& state, TilePos tile);

}
