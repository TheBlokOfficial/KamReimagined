#pragma once

#include <kr/sim/direction.hpp>
#include <kr/sim/walk_connect.hpp>

#include <cstdint>
#include <vector>

namespace kr::sim {

    // Cost of one walking step in the search area of a house worker (ADR-0019 point 7).
    inline constexpr std::uint32_t kWalkAreaStraightCost = 5;
    inline constexpr std::uint32_t kWalkAreaDiagonalCost = 7;

    // Every tile whose shortest Walk path from `start` costs at most `maxCost` (straight step 5, diagonal 7,
    // a diagonal only where canStepDiagonal allows it), start included at cost 0. Row-major order (y, then
    // x), never fill order, because work candidates are built from it. Empty when `start` lies outside the
    // map or is not Walk-passable. Computed per call over a window of maxCost / 5 tiles around `start`.
    [[nodiscard]] std::vector<TilePos> walkAreaWithin(const PassabilityCache& passability, TilePos start,
                                                      std::uint32_t maxCost);

}
