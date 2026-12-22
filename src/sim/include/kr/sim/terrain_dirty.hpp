#pragma once

#include <algorithm>
#include <cstdint>

namespace kr::sim {

    enum class TerrainDirtyMask : std::uint8_t {
        None = 0,
        Height = 1U << 0U,
        Kind = 1U << 1U,
        Object = 1U << 2U,  // a tile object changed in a way that changes the tile's passability
        Overlay = 1U << 3U, // a tile overlay (road, dug earth) changed
        Field = 1U << 4U,   // a field registry entry was set or removed (its ground is the stage's tile)
        Deposit = 1U << 5U, // a tile's deposit changed
        Lock = 1U << 6U,    // a tile's lock, base override or mine site changed
    };

    [[nodiscard]] constexpr TerrainDirtyMask operator|(TerrainDirtyMask a, TerrainDirtyMask b) noexcept {
        return static_cast<TerrainDirtyMask>(static_cast<std::uint8_t>(a) | static_cast<std::uint8_t>(b));
    }

    [[nodiscard]] constexpr TerrainDirtyMask operator&(TerrainDirtyMask a, TerrainDirtyMask b) noexcept {
        return static_cast<TerrainDirtyMask>(static_cast<std::uint8_t>(a) & static_cast<std::uint8_t>(b));
    }

    constexpr TerrainDirtyMask& operator|=(TerrainDirtyMask& a, TerrainDirtyMask b) noexcept {
        return a = a | b;
    }

    [[nodiscard]] constexpr bool hasAny(TerrainDirtyMask mask, TerrainDirtyMask bits) noexcept {
        return (mask & bits) != TerrainDirtyMask::None;
    }

    // Half-open rectangle in vertex coordinates: [x0, x1) x [y0, y1).
    struct VertexRect {
        std::int32_t x0 = 0;
        std::int32_t y0 = 0;
        std::int32_t x1 = 0;
        std::int32_t y1 = 0;

        [[nodiscard]] constexpr bool empty() const noexcept { return x0 >= x1 || y0 >= y1; }

        friend constexpr bool operator==(const VertexRect&, const VertexRect&) = default;
    };

    // Vertices whose state changed during one tick, merged into one bounding rectangle. Only the changed
    // vertices are covered; consumers widen it for anything derived from neighbours (e.g. lighting).
    struct TerrainDirty {
        VertexRect rect;
        TerrainDirtyMask mask = TerrainDirtyMask::None;

        [[nodiscard]] constexpr bool empty() const noexcept { return mask == TerrainDirtyMask::None; }

        constexpr void include(std::int32_t x, std::int32_t y, TerrainDirtyMask bits) noexcept {
            if (empty()) {
                rect = {x, y, x + 1, y + 1};
            } else {
                rect = {std::min(rect.x0, x), std::min(rect.y0, y), std::max(rect.x1, x + 1),
                        std::max(rect.y1, y + 1)};
            }
            mask |= bits;
        }

        // Grows this to cover `other` too and merges its mask; an empty `other` changes nothing.
        constexpr void include(const TerrainDirty& other) noexcept {
            if (other.empty()) {
                return;
            }
            include(other.rect.x0, other.rect.y0, other.mask);
            include(other.rect.x1 - 1, other.rect.y1 - 1, other.mask);
        }

        friend constexpr bool operator==(const TerrainDirty&, const TerrainDirty&) = default;
    };

}
