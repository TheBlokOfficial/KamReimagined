#pragma once

#include <kr/data/house_footprint.hpp>
#include <kr/sim/direction.hpp>

namespace kr::sim {

    // The data module has no TilePos, so its footprint helpers (entranceTile, tileBelowEntrance) return ints.
    [[nodiscard]] inline TilePos toTilePos(data::FootprintTile tile) noexcept {
        return TilePos{.x = tile.x, .y = tile.y};
    }

}
