#pragma once

#include <cstdint>

namespace kr::sim {

    // Facing of a unit or group. Values match the mission script (SET_GROUP direction 0..7), so a script value
    // converts by a range check alone. KaM Remake's dirN..dirNW have the same order but are 1..8 (dirNA = 0).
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
