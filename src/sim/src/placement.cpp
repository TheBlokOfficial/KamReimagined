#include <kr/sim/placement.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>

namespace kr::sim {

    namespace {

        constexpr std::array<TilePos, kSpiralSize> makeSpiral() {
            std::array<TilePos, kSpiralSize> spiral{};
            std::size_t next = 0;
            const auto add = [&](std::int32_t x, std::int32_t y) {
                if (next < spiral.size()) {
                    spiral[next++] = TilePos{x, y};
                }
            };
            add(0, 0);
            for (std::int32_t r = 1; next < spiral.size(); ++r) {
                for (std::int32_t x = 0; x <= r; ++x) {
                    add(x, -r);
                }
                for (std::int32_t y = -r + 1; y <= r; ++y) {
                    add(r, y);
                }
                for (std::int32_t x = r - 1; x >= -r; --x) {
                    add(x, r);
                }
                for (std::int32_t y = r - 1; y >= -r; --y) {
                    add(-r, y);
                }
                for (std::int32_t x = -r + 1; x <= -1; ++x) {
                    add(x, -r);
                }
            }
            return spiral;
        }

        constexpr std::array<TilePos, kSpiralSize> kSpiral = makeSpiral();

        // Remake rotates diagonal formations by 45 degrees and stretches them by 1.41, so a unit step becomes
        // 1.41 * cos 45 = 0.99702056 tiles before Round. kDiagLoss = round((1 - 0.99702056) * 2^32); the loss
        // reaches half a tile at |m| = 168, where the Remake result drops by one. Remake's Round is banker's,
        // but m * 0.99702056 never lands on .5 for |m| <= 5000 (tested); larger m lies far outside any map.
        constexpr std::int64_t kDiagLoss = 12796591;
        constexpr std::int64_t kHalfQ32 = std::int64_t{1} << 31;

        constexpr std::int32_t diagonal(std::int32_t m) noexcept {
            const std::int64_t magnitude = m < 0 ? -std::int64_t{m} : std::int64_t{m};
            const auto loss = static_cast<std::int32_t>((magnitude * kDiagLoss + kHalfQ32) >> 32);
            return m < 0 ? m + loss : m - loss;
        }

        // Rotation of the north-facing layout (px, py) clockwise by the direction's angle, y to the south:
        // rx = px cos a - py sin a, ry = px sin a + py cos a.
        constexpr TilePos rotate(Direction dir, std::int32_t px, std::int32_t py) noexcept {
            switch (dir) {
            case Direction::N:
                return {px, py};
            case Direction::NE:
                return {diagonal(px - py), diagonal(px + py)};
            case Direction::E:
                return {-py, px};
            case Direction::SE:
                return {diagonal(-px - py), diagonal(px - py)};
            case Direction::S:
                return {-px, -py};
            case Direction::SW:
                return {diagonal(-px + py), diagonal(-px - py)};
            case Direction::W:
                return {py, -px};
            case Direction::NW:
                return {diagonal(px + py), diagonal(-px + py)};
            }
            return {px, py};
        }

    }

    TilePos positionFromIndex(TilePos origin, std::int32_t index) noexcept {
        assert(index >= 0 && index < kSpiralSize);
        const TilePos offset = kSpiral[static_cast<std::size_t>(std::clamp(index, 0, kSpiralSize - 1))];
        return {origin.x + offset.x, origin.y + offset.y};
    }

    TilePos groupOffset(Direction dir, std::int32_t index, std::int32_t unitsPerRow) noexcept {
        assert(index >= 0 && index <= kMaxGroupParameter);
        assert(unitsPerRow >= 1 && unitsPerRow <= kMaxGroupParameter);
        // Release builds clamp, so a broken caller gets a wrong tile rather than overflow or division by
        // zero.
        const std::int32_t member = std::clamp(index, 0, kMaxGroupParameter);
        const std::int32_t perRow = std::clamp(unitsPerRow, 1, kMaxGroupParameter);
        if (member == 0) {
            return {};
        }
        const std::int32_t half = perRow / 2;
        // The leader takes the middle of the front row, so the members before it shift one slot left.
        const std::int32_t slot = member <= half ? member - 1 : member;
        return rotate(dir, slot % perRow - half, slot / perRow);
    }

    GroupPosition positionInGroup(TilePos origin, Direction dir, std::int32_t index, std::int32_t unitsPerRow,
                                  std::int32_t mapWidth, std::int32_t mapHeight) noexcept {
        const TilePos offset = groupOffset(dir, index, unitsPerRow);
        const TilePos tile{origin.x + offset.x, origin.y + offset.y};
        const TilePos clamped{std::clamp(tile.x, 0, std::max(mapWidth - 2, 0)),
                              std::clamp(tile.y, 0, std::max(mapHeight - 2, 0))};
        return {clamped, isPlaceableTile(tile, mapWidth, mapHeight)};
    }

}
