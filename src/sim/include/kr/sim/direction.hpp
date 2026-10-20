#pragma once

#include <cstdint>

namespace kr::sim {

    // Facing of a unit or group. Order and values match the mission script (SET_GROUP direction 0..7) and KaM
    // Remake's dirN..dirNW, so a script value converts by a range check alone.
    enum class Direction : std::uint8_t {
        N,
        NE,
        E,
        SE,
        S,
        SW,
        W,
        NW,
    };

    inline constexpr std::int32_t kDirectionCount = 8;

    // A tile in 0-based map coordinates; y grows to the south.
    struct TilePos {
        std::int32_t x = 0;
        std::int32_t y = 0;

        friend constexpr bool operator==(const TilePos&, const TilePos&) = default;
    };

}
