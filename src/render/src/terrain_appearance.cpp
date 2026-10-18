#include <kr/render/terrain_appearance.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <utility>

namespace kr::render {

    namespace {

        const data::TerrainBaseTile kFallbackTile{};

    }

    TerrainStyle::TerrainStyle(std::vector<data::TerrainBaseTile> kinds) : m_kinds(std::move(kinds)) {
        assert(!m_kinds.empty());
        // The appearance texture packs tile ids into 14 bits; a larger id would silently alias another tile.
        for (data::TerrainBaseTile& kind : m_kinds) {
            assert(kind.tileId <= kAppearanceTileIdMask);
            if (kind.tileId > kAppearanceTileIdMask) {
                kind.tileId = 0;
            }
        }
    }

    const data::TerrainBaseTile& TerrainStyle::entry(std::uint8_t kind) const noexcept {
        if (kind < m_kinds.size()) {
            return m_kinds[kind];
        }
        return m_kinds.empty() ? kFallbackTile : m_kinds.front();
    }

    std::uint32_t tileVariantHash(std::int32_t x, std::int32_t y, std::uint64_t mapSeed) noexcept {
        // splitmix64 finaliser over the seed mixed with both coordinates; unsigned arithmetic, so it wraps
        // the same way on every compiler.
        std::uint64_t h = mapSeed;
        h += static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) * 0x9E3779B97F4A7C15ULL;
        h += static_cast<std::uint64_t>(static_cast<std::uint32_t>(y)) * 0xC2B2AE3D27D4EB4FULL;
        h ^= h >> 30U;
        h *= 0xBF58476D1CE4E5B9ULL;
        h ^= h >> 27U;
        h *= 0x94D049BB133111EBULL;
        h ^= h >> 31U;
        return static_cast<std::uint32_t>(h >> 32U);
    }

    std::uint8_t dominantTileKind(const sim::TerrainView& view, const TerrainStyle& style, std::int32_t x,
                                  std::int32_t y) noexcept {
        const std::array<std::uint8_t, 4> corners{
            view.kinds[view.vertexIndex(x, y)],
            view.kinds[view.vertexIndex(x + 1, y)],
            view.kinds[view.vertexIndex(x, y + 1)],
            view.kinds[view.vertexIndex(x + 1, y + 1)],
        };
        std::uint8_t best = corners[0];
        int bestCount = 0;
        for (const std::uint8_t kind : corners) {
            const auto count = static_cast<int>(std::count(corners.begin(), corners.end(), kind));
            const bool better =
                count > bestCount ||
                (count == bestCount && (style.order(kind) < style.order(best) ||
                                        (style.order(kind) == style.order(best) && kind < best)));
            if (better) {
                best = kind;
                bestCount = count;
            }
        }
        return best;
    }

    std::uint16_t tileAppearance(const sim::TerrainView& view, const TerrainStyle& style, std::int32_t x,
                                 std::int32_t y, std::uint64_t mapSeed) noexcept {
        const std::uint8_t kind = dominantTileKind(view, style, x, y);
        const auto rotation = static_cast<std::uint8_t>(tileVariantHash(x, y, mapSeed) & 3U);
        return packAppearance(style.baseTile(kind), rotation);
    }

    void computeAppearances(const sim::TerrainView& view, const TerrainStyle& style, std::uint64_t mapSeed,
                            TileRect rect, std::span<std::uint16_t> out) noexcept {
        assert(out.size() == static_cast<std::size_t>(view.width) * static_cast<std::size_t>(view.height));
        const std::int32_t x0 = std::max(rect.x0, 0);
        const std::int32_t y0 = std::max(rect.y0, 0);
        const std::int32_t x1 = std::min(rect.x1, view.width);
        const std::int32_t y1 = std::min(rect.y1, view.height);
        for (std::int32_t y = y0; y < y1; ++y) {
            for (std::int32_t x = x0; x < x1; ++x) {
                const std::size_t index = static_cast<std::size_t>(y) * static_cast<std::size_t>(view.width) +
                                          static_cast<std::size_t>(x);
                out[index] = tileAppearance(view, style, x, y, mapSeed);
            }
        }
    }

}
