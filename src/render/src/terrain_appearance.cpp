#include <kr/render/terrain_appearance.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <utility>

namespace kr::render {

    namespace {

        const data::TerrainBaseTile kFallbackTile{};

        constexpr unsigned kBaseRotationShift = 10;
        constexpr unsigned kBlendingShift = 12;
        constexpr unsigned kLayerMaskShift = 5;
        constexpr unsigned kLayerRotationShift = 10;
        constexpr unsigned kLayerCornersShift = 12;

        // Corner kinds in the data::TileLayerLook corner bit order: NW, NE, SE, SW.
        std::array<std::uint8_t, 4> cornerKinds(const sim::TerrainView& view, std::int32_t x,
                                                std::int32_t y) {
            return {view.kinds[view.vertexIndex(x, y)], view.kinds[view.vertexIndex(x + 1, y)],
                    view.kinds[view.vertexIndex(x + 1, y + 1)], view.kinds[view.vertexIndex(x, y + 1)]};
        }

        std::array<std::uint8_t, 4> snapshotKinds(const sim::TerrainView& view, const SavedTerrainLook& saved,
                                                  std::int32_t x, std::int32_t y) {
            return {saved.kindSnapshot[view.vertexIndex(x, y)],
                    saved.kindSnapshot[view.vertexIndex(x + 1, y)],
                    saved.kindSnapshot[view.vertexIndex(x + 1, y + 1)],
                    saved.kindSnapshot[view.vertexIndex(x, y + 1)]};
        }

        std::size_t tileIndex(const sim::TerrainView& view, std::int32_t x, std::int32_t y) {
            return static_cast<std::size_t>(y) * static_cast<std::size_t>(view.width) +
                   static_cast<std::size_t>(x);
        }

    }

    PackedTileLook packTileLook(const data::TileLook& look) noexcept {
        PackedTileLook packed{};
        packed[0] = static_cast<std::uint16_t>((look.baseTile & kLookTileIdMask) |
                                               ((look.rotation & 3U) << kBaseRotationShift) |
                                               ((look.blendingLvl & 15U) << kBlendingShift));
        for (std::size_t i = 0; i < look.layers.size(); ++i) {
            const data::TileLayerLook& layer = look.layers[i];
            packed[i + 1] = static_cast<std::uint16_t>(
                (layer.kind & kLookKindMask) | ((layer.maskImage & kLookMaskImageMask) << kLayerMaskShift) |
                ((layer.rotation & 3U) << kLayerRotationShift) |
                ((layer.corners & 15U) << kLayerCornersShift));
        }
        return packed;
    }

    data::TileLook unpackTileLook(const PackedTileLook& packed) noexcept {
        data::TileLook look;
        look.baseTile = static_cast<std::uint16_t>(packed[0] & kLookTileIdMask);
        look.rotation = static_cast<std::uint8_t>((packed[0] >> kBaseRotationShift) & 3U);
        look.blendingLvl = static_cast<std::uint8_t>(packed[0] >> kBlendingShift);
        for (std::size_t i = 0; i < look.layers.size(); ++i) {
            const std::uint16_t value = packed[i + 1];
            look.layers[i] = {static_cast<std::uint8_t>(value & kLookKindMask),
                              static_cast<std::uint8_t>((value >> kLayerMaskShift) & kLookMaskImageMask),
                              static_cast<std::uint8_t>((value >> kLayerRotationShift) & 3U),
                              static_cast<std::uint8_t>(value >> kLayerCornersShift)};
        }
        return look;
    }

    TerrainStyle::TerrainStyle(std::vector<data::TerrainBaseTile> kinds, data::TerrainTransitions transitions)
        : m_kinds(std::move(kinds)), m_transitions(std::move(transitions)) {
        assert(!m_kinds.empty());
        // The appearance texture packs base tile ids into 10 bits; a larger id would silently alias another
        // tile.
        for (data::TerrainBaseTile& kind : m_kinds) {
            assert(kind.tileId <= kLookTileIdMask);
            if (kind.tileId > kLookTileIdMask) {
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

    bool SavedTerrainLook::fits(const sim::TerrainView& view) const noexcept {
        const auto tiles = static_cast<std::size_t>(view.width) * static_cast<std::size_t>(view.height);
        const auto vertices =
            static_cast<std::size_t>(view.vertexWidth()) * static_cast<std::size_t>(view.vertexHeight());
        return looks.size() == tiles && kindSnapshot.size() == vertices;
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
        const std::array<std::uint8_t, 4> corners = cornerKinds(view, x, y);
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

    data::TileLook computedTileLook(const sim::TerrainView& view, const TerrainStyle& style, std::int32_t x,
                                    std::int32_t y, std::uint64_t mapSeed) noexcept {
        data::TileLook look;
        look.baseTile = style.baseTile(dominantTileKind(view, style, x, y));
        look.rotation = static_cast<std::uint8_t>(tileVariantHash(x, y, mapSeed) & 3U);
        return look;
    }

    data::TileLook tileLook(const sim::TerrainView& view, const TerrainStyle& style,
                            const SavedTerrainLook& saved, std::int32_t x, std::int32_t y,
                            std::uint64_t mapSeed) noexcept {
        const bool hasSaved = saved.fits(view);
        const std::array<std::uint8_t, 4> corners = cornerKinds(view, x, y);
        constexpr std::uint8_t kCustom = 0;
        if (std::find(corners.begin(), corners.end(), kCustom) != corners.end()) {
            return hasSaved ? saved.looks[tileIndex(view, x, y)] : data::TileLook{};
        }
        // Comparing with the snapshot instead of invalidating on change events cannot miss a change, and a
        // corner painted back to its original kind gets the original look back (ADR-0004, point 8).
        if (hasSaved && corners == snapshotKinds(view, saved, x, y)) {
            return saved.looks[tileIndex(view, x, y)];
        }
        return computedTileLook(view, style, x, y, mapSeed);
    }

    void computeTileLooks(const sim::TerrainView& view, const TerrainStyle& style,
                          const SavedTerrainLook& saved, std::uint64_t mapSeed, TileRect rect,
                          std::span<data::TileLook> out) noexcept {
        assert(out.size() == static_cast<std::size_t>(view.width) * static_cast<std::size_t>(view.height));
        const std::int32_t x0 = std::max(rect.x0, 0);
        const std::int32_t y0 = std::max(rect.y0, 0);
        const std::int32_t x1 = std::min(rect.x1, view.width);
        const std::int32_t y1 = std::min(rect.y1, view.height);
        for (std::int32_t y = y0; y < y1; ++y) {
            for (std::int32_t x = x0; x < x1; ++x) {
                out[tileIndex(view, x, y)] = tileLook(view, style, saved, x, y, mapSeed);
            }
        }
    }

}
