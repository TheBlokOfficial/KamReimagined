#pragma once

#include <cstdint>

namespace kr::mapgen {

    // Sub-units per vertex spacing of a plan's points.
    inline constexpr std::int32_t kSub = 16;

    // A point of a plan in 1/kSub of a tile; vertex (x, y) is at (x * kSub, y * kSub).
    struct Point {
        std::int32_t x = 0;
        std::int32_t y = 0;

        friend bool operator==(const Point&, const Point&) = default;
    };

}
