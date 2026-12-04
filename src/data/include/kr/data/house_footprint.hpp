#pragma once

#include <kr/data/house_types.hpp>

#include <cstddef>

namespace kr::data {

    // Where a house's plan lies on the map, for a house anchored at (x, y) (house-placement.md §2): plan tile
    // [row][column] is at (x + column - 2, y + row - 3), the entrance at (x + entranceOffsetX(), y). The data
    // module has no TilePos, so tiles are plain ints; allocation-free, usable in hot paths.

    struct FootprintTile {
        int x = 0;
        int y = 0;

        friend bool operator==(const FootprintTile&, const FootprintTile&) = default;
    };

    struct FootprintRect {
        int left = 0; // inclusive
        int top = 0;
        int right = 0; // inclusive
        int bottom = 0;
    };

    // Calls visit(FootprintTile, HousePlanTile) for each non-empty plan tile, row by row, then column.
    template <typename Visitor>
    constexpr void forEachFootprintTile(const HouseTypeDefinition& type, int x, int y, Visitor&& visit) {
        for (std::size_t row = 0; row < kHousePlanSize; ++row) {
            for (std::size_t column = 0; column < kHousePlanSize; ++column) {
                if (type.plan[row][column] != HousePlanTile::None) {
                    visit(FootprintTile{x + static_cast<int>(column) -
                                            static_cast<int>(kHousePlanPositionColumn),
                                        y + static_cast<int>(row) - static_cast<int>(kHousePlanPositionRow)},
                          type.plan[row][column]);
                }
            }
        }
    }

    [[nodiscard]] inline FootprintTile entranceTile(const HouseTypeDefinition& type, int x, int y) noexcept {
        return {x + type.entranceOffsetX(), y};
    }

    // The tile in front of the entrance (the one a visitor steps on first).
    [[nodiscard]] inline FootprintTile tileBelowEntrance(const HouseTypeDefinition& type, int x,
                                                         int y) noexcept {
        return {x + type.entranceOffsetX(), y + 1};
    }

    // Smallest rectangle holding the non-empty plan tiles.
    [[nodiscard]] inline FootprintRect footprintBounds(const HouseTypeDefinition& type, int x,
                                                       int y) noexcept {
        FootprintRect rect{x + static_cast<int>(kHousePlanSize), y + static_cast<int>(kHousePlanSize),
                           x - static_cast<int>(kHousePlanSize), y - static_cast<int>(kHousePlanSize)};
        forEachFootprintTile(type, x, y, [&](FootprintTile tile, HousePlanTile) {
            rect.left = tile.x < rect.left ? tile.x : rect.left;
            rect.top = tile.y < rect.top ? tile.y : rect.top;
            rect.right = tile.x > rect.right ? tile.x : rect.right;
            rect.bottom = tile.y > rect.bottom ? tile.y : rect.bottom;
        });
        return rect;
    }

    // Calls visit(FootprintTile vertex) for each vertex of the house's view extent, row by row: the vertex
    // rectangle of footprintBounds extended up by type.viewRowsAbove rows, as the sprite is drawn above its
    // footprint. Vertex (vx, vy) is the top-left corner of tile (vx, vy); vertices may lie off the map.
    template <typename Visitor>
    constexpr void forEachViewVertex(const HouseTypeDefinition& type, int x, int y, Visitor&& visit) {
        const FootprintRect rect = footprintBounds(type, x, y);
        for (int vy = rect.top - static_cast<int>(type.viewRowsAbove); vy <= rect.bottom + 1; ++vy) {
            for (int vx = rect.left; vx <= rect.right + 1; ++vx) {
                visit(FootprintTile{vx, vy});
            }
        }
    }

    // The anchor of a house whose entrance is at (entranceX, entranceY); entranceTile is the inverse.
    [[nodiscard]] inline FootprintTile anchorOfEntrance(const HouseTypeDefinition& type, int entranceX,
                                                        int entranceY) noexcept {
        return {entranceX - type.entranceOffsetX(), entranceY};
    }

}
