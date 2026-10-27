#pragma once

#include <kr/data/house_types.hpp>
#include <kr/sim/direction.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace kr::sim {

    // The tiles of a house's plan, row by row, then column (ADR-0011 pkt 13): the cells a walk to the house
    // measures its distance to. Held by value, so a route goal owns them.
    struct HouseCells {
        std::array<TilePos, data::kHousePlanSize * data::kHousePlanSize> tiles{};
        std::uint8_t count = 0;

        friend bool operator==(const HouseCells&, const HouseCells&) = default;
    };

    // The cells of `plan` for a house at `position` (House::x, House::y).
    [[nodiscard]] constexpr HouseCells houseCells(const data::HousePlan& plan, TilePos position) noexcept {
        HouseCells cells;
        for (std::size_t row = 0; row < data::kHousePlanSize; ++row) {
            for (std::size_t column = 0; column < data::kHousePlanSize; ++column) {
                if (plan[row][column] != data::HousePlanTile::None) {
                    cells.tiles[cells.count++] = {
                        position.x + static_cast<std::int32_t>(column) -
                            static_cast<std::int32_t>(data::kHousePlanPositionColumn),
                        position.y + static_cast<std::int32_t>(row) -
                            static_cast<std::int32_t>(data::kHousePlanPositionRow)};
                }
            }
        }
        return cells;
    }

    // The squared Euclidean distance from `tile` to the nearest of `cells`; the maximum without cells.
    [[nodiscard]] constexpr std::int64_t nearestCellDistance2(TilePos tile,
                                                              const HouseCells& cells) noexcept {
        std::int64_t nearest = std::numeric_limits<std::int64_t>::max();
        for (std::size_t i = 0; i < cells.count; ++i) {
            const std::int64_t dx = tile.x - cells.tiles[i].x;
            const std::int64_t dy = tile.y - cells.tiles[i].y;
            nearest = dx * dx + dy * dy < nearest ? dx * dx + dy * dy : nearest;
        }
        return nearest;
    }

}
