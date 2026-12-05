#pragma once

#include <algorithm>
#include <cstdint>

namespace kr::sim {

    // Facing of a unit or group. Values match the mission script (SET_GROUP direction 0..7), so a script
    // value converts by a range check alone. KaM Remake's dirN..dirNW have the same order but are 1..8
    // (dirNA = 0).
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

    [[nodiscard]] constexpr bool isDiagonal(Direction direction) noexcept {
        return (static_cast<std::int32_t>(direction) & 1) != 0;
    }

    // The tile one step from `tile` towards `direction`.
    [[nodiscard]] constexpr TilePos neighbour(TilePos tile, Direction direction) noexcept {
        constexpr std::int32_t kDx[kDirectionCount] = {0, 1, 1, 1, 0, -1, -1, -1};
        constexpr std::int32_t kDy[kDirectionCount] = {-1, -1, 0, 1, 1, 1, 0, -1};
        const auto index = static_cast<std::int32_t>(direction);
        return {tile.x + kDx[index], tile.y + kDy[index]};
    }

    // True when `a` and `b` are distinct tiles of one 3x3 block: one step apart, straight or diagonal.
    [[nodiscard]] constexpr bool areNeighbours(TilePos a, TilePos b) noexcept {
        const std::int32_t dx = a.x - b.x;
        const std::int32_t dy = a.y - b.y;
        return a != b && dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1;
    }

    // GetLengthDiag(a, b) x 100, exact in integers: the tile distance of routes and of the AI's choices
    // (max + 0.41 min of the axis distances). Here, beside TilePos, so `ai` reaches it without the
    // pathfinder.
    [[nodiscard]] constexpr std::int32_t diagLength100(TilePos a, TilePos b) noexcept {
        const std::int32_t dx = a.x > b.x ? a.x - b.x : b.x - a.x;
        const std::int32_t dy = a.y > b.y ? a.y - b.y : b.y - a.y;
        return 100 * std::max(dx, dy) + 41 * std::min(dx, dy);
    }

}
