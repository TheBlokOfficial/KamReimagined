#include <kr/data/tile_look_conversion.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/sim/stone_dig.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <string_view>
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

        std::array<std::uint8_t, 4> snapshotKinds(const sim::TerrainView& view,
                                                  const data::SavedTerrainLook& saved, std::int32_t x,
                                                  std::int32_t y) {
            return {saved.kindSnapshot[view.vertexIndex(x, y)],
                    saved.kindSnapshot[view.vertexIndex(x + 1, y)],
                    saved.kindSnapshot[view.vertexIndex(x + 1, y + 1)],
                    saved.kindSnapshot[view.vertexIndex(x, y + 1)]};
        }

        std::size_t tileIndex(const sim::TerrainView& view, std::int32_t x, std::int32_t y) {
            return static_cast<std::size_t>(y) * static_cast<std::size_t>(view.width) +
                   static_cast<std::size_t>(x);
        }

        constexpr std::uint8_t kCustom = 0;

        // The Remake's TKMTileMaskType without tmtNone, in its order. Names, not numbers, tie it to
        // terrain_transitions.json's maskTypes.
        enum class MaskLayout : std::uint8_t {
            Straight2,
            Diagonal2,
            Corner2,
            Opposite2,
            Straight3,
            Opposite3,
            Square4,
        };
        constexpr std::array<std::string_view, 7> kMaskLayoutNames = {
            "tmt2Straight", "tmt2Diagonal", "tmt2Corner", "tmt2Opposite",
            "tmt3Straight", "tmt3Opposite", "tmt4Square"};

        // Corner sets below are bit masks in data::TileLayerLook order: bit 0 NW, 1 NE, 2 SE, 3 SW, which is
        // clockwise, so a quarter turn moves every corner to the next bit.

        bool isOppositePair(unsigned bits) {
            return bits == 0b0101U || bits == 0b1010U;
        }

        // First corner, clockwise, of two adjacent corners: {0,1} -> 0, {1,2} -> 1, {2,3} -> 2, {3,0} -> 3.
        unsigned adjacentPairStart(unsigned bits) {
            return bits == 0b1001U ? 3U : static_cast<unsigned>(std::countr_zero(bits));
        }

        unsigned missingCorner(unsigned bits) {
            return static_cast<unsigned>(std::countr_zero(~bits & 0xFU));
        }

        // Rotation of a Combo tile for the corners its upper kind covers, before the tile's own rotation
        // (research section 2, RebuildTile after the swap): one corner at c -> c - 1 (rot 0 = NE), half
        // starting at r -> r (rot 0 = upper on top), three corners missing m -> m + 1 (rot 0 = SW missing).
        unsigned comboRotation(unsigned upperBits) {
            switch (std::popcount(upperBits)) {
            case 1:
                return (static_cast<unsigned>(std::countr_zero(upperBits)) + 3U) & 3U;
            case 2:
                return adjacentPairStart(upperBits);
            default:
                return (missingCorner(upperBits) + 1U) & 3U;
            }
        }

        // Rotation of a mask layer owning `bits` (research section 3.3): one corner c -> c, three corners
        // missing m -> m + 2, adjacent pair -> its first corner clockwise, opposite pair -> its lower corner.
        std::uint8_t maskRotation(unsigned bits) {
            unsigned rotation = 0;
            switch (std::popcount(bits)) {
            case 1:
                rotation = static_cast<unsigned>(std::countr_zero(bits));
                break;
            case 2:
                rotation = isOppositePair(bits) ? static_cast<unsigned>(std::countr_zero(bits))
                                                : adjacentPairStart(bits);
                break;
            default:
                rotation = (missingCorner(bits) + 2U) & 3U;
                break;
            }
            return static_cast<std::uint8_t>(rotation);
        }

        // Mask type of a 2-kind tile from the corners of its upper (overlay) kind.
        MaskLayout twoKindLayout(unsigned overlayBits) {
            switch (std::popcount(overlayBits)) {
            case 1:
                return MaskLayout::Corner2;
            case 2:
                return isOppositePair(overlayBits) ? MaskLayout::Opposite2 : MaskLayout::Straight2;
            default:
                return MaskLayout::Diagonal2;
            }
        }

    }

    PackedTileLook packTileLook(const data::TileLook& look) noexcept {
        PackedTileLook packed{};
        // Clamped, not masked: an id past the 10-bit field shows the last tile instead of aliasing another.
        packed[0] = static_cast<std::uint16_t>(std::min(look.baseTile, kLookTileIdMask) |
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

    TerrainStyle::TerrainStyle(std::vector<data::TerrainBaseTile> kinds, data::TerrainTransitions transitions,
                               data::DepositTable deposits)
        : m_kinds(std::move(kinds)), m_transitions(std::move(transitions)), m_deposits(std::move(deposits)) {
        assert(!m_kinds.empty());
        // The appearance texture packs base tile ids into 10 bits; a larger id would silently alias another
        // tile.
        for (data::TerrainBaseTile& kind : m_kinds) {
            assert(kind.tileId <= kLookTileIdMask);
            if (kind.tileId > kLookTileIdMask) {
                kind.tileId = 0;
            }
        }
        indexTransitions();
        m_hasMasks = resolveMaskImages();
        // A file with masks that cannot be resolved would silently lose every layer.
        assert(m_transitions.masks.empty() || m_hasMasks);
        m_blendingLvl = std::min(m_transitions.computedLayers.blendingLvl, data::kTileLookMaxBlending);
    }

    void TerrainStyle::indexTransitions() {
        const std::size_t kindCount = m_kinds.size();
        m_comboIndex.assign(kindCount * kindCount, -1);
        for (std::size_t i = 0; i < m_transitions.combos.size(); ++i) {
            data::ComboTransition& combo = m_transitions.combos[i];
            for (std::optional<data::ComboTile>& tile : combo.byUpperCorners) {
                assert(!tile || tile->tileId <= kLookTileIdMask);
                if (tile && tile->tileId > kLookTileIdMask) {
                    tile.reset();
                }
            }
            if (combo.upper < kindCount && combo.lower < kindCount) {
                m_comboIndex[static_cast<std::size_t>(combo.upper) * kindCount + combo.lower] =
                    static_cast<std::int16_t>(i);
            }
        }
        m_reversed.clear();
        for (const data::ComboTransition& combo : m_transitions.combos) {
            for (const std::optional<data::ComboTile>& tile : combo.byUpperCorners) {
                if (tile && tile->reversedTileId) {
                    m_reversed.push_back({tile->tileId, *tile->reversedTileId});
                }
            }
        }
        m_randomTilingIndex.assign(kindCount, -1);
        m_randomTilingWeight.assign(m_transitions.randomTiling.size(), 0);
        for (std::size_t i = 0; i < m_transitions.randomTiling.size(); ++i) {
            data::RandomTiling& tiling = m_transitions.randomTiling[i];
            std::erase_if(tiling.variants, [](const data::RandomTileVariant& variant) {
                assert(variant.tileId <= kLookTileIdMask && variant.weight > 0);
                return variant.tileId > kLookTileIdMask || variant.weight == 0;
            });
            for (const data::RandomTileVariant& variant : tiling.variants) {
                m_randomTilingWeight[i] += variant.weight;
            }
            if (tiling.kind < kindCount && tiling.oneIn > 0 && m_randomTilingWeight[i] > 0) {
                m_randomTilingIndex[tiling.kind] = static_cast<std::int16_t>(i);
            }
        }
    }

    bool TerrainStyle::resolveMaskImages() {
        static_assert(kMaskLayoutNames.size() == kMaskLayoutCount);
        const data::MaskImageTilesResult images = data::maskImageTiles(m_transitions);
        if (!images.ok() || m_transitions.masks.empty()) {
            return false;
        }
        const std::uint8_t maskKind = m_transitions.computedLayers.maskKind;
        if (maskKind == 0) {
            return false;
        }
        // Only the mask kind's own images count, as data::imageOfTile searches them: a tile shared with
        // another kind would otherwise resolve to that kind's image.
        const std::size_t first = static_cast<std::size_t>(maskKind - 1) * data::kMaskImagesPerKind;
        const auto imageOf = [&images, first](std::uint16_t tileId) {
            for (std::size_t i = first; i < first + data::kMaskImagesPerKind && i < images.tileIds.size();
                 ++i) {
                if (images.tileIds[i] == tileId) {
                    return static_cast<std::uint8_t>(i);
                }
            }
            return kNoMaskImage;
        };
        for (std::size_t layout = 0; layout < kMaskLayoutCount; ++layout) {
            const auto type = std::find_if(
                m_transitions.maskTypes.begin(), m_transitions.maskTypes.end(),
                [&](const data::MaskTypeInfo& info) { return info.name == kMaskLayoutNames[layout]; });
            if (type == m_transitions.maskTypes.end()) {
                return false;
            }
            const data::MaskImages* mask = m_transitions.findMask(
                maskKind, static_cast<std::uint8_t>(type - m_transitions.maskTypes.begin()));
            if (mask == nullptr) {
                return false;
            }
            m_maskImages[layout] = {imageOf(mask->mainTileId),
                                    mask->extraTileId ? imageOf(*mask->extraTileId) : kNoMaskImage};
            const bool needsExtra = layout == static_cast<std::size_t>(MaskLayout::Straight3) ||
                                    layout == static_cast<std::size_t>(MaskLayout::Opposite3);
            if (m_maskImages[layout][0] == kNoMaskImage ||
                (needsExtra && m_maskImages[layout][1] == kNoMaskImage)) {
                return false;
            }
        }
        return true;
    }

    const data::TerrainBaseTile& TerrainStyle::entry(std::uint8_t kind) const noexcept {
        if (kind < m_kinds.size()) {
            return m_kinds[kind];
        }
        return m_kinds.empty() ? kFallbackTile : m_kinds.front();
    }

    bool terrainLookFits(const data::SavedTerrainLook& saved, const sim::TerrainView& view) noexcept {
        const auto tiles = static_cast<std::size_t>(view.width) * static_cast<std::size_t>(view.height);
        const auto vertices =
            static_cast<std::size_t>(view.vertexWidth()) * static_cast<std::size_t>(view.vertexHeight());
        return saved.looks.size() == tiles && saved.kindSnapshot.size() == vertices;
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

    data::TileLook TerrainStyle::lookFromCorners(std::array<std::uint8_t, 4> corners,
                                                 std::uint32_t variantHash) const noexcept {
        for (std::uint8_t& kind : corners) {
            if (kind >= m_kinds.size()) {
                kind = kCustom;
            }
        }
        if (std::find(corners.begin(), corners.end(), kCustom) != corners.end()) {
            return {};
        }
        if (std::all_of(corners.begin(), corners.end(),
                        [&](std::uint8_t kind) { return kind == corners[0]; })) {
            return solidLook(corners[0], variantHash);
        }
        if (const std::optional<data::TileLook> combo = comboLook(corners)) {
            return *combo;
        }
        return layeredLook(corners);
    }

    bool TerrainStyle::isPlainLookOf(const data::TileLook& look, std::uint8_t kind) const noexcept {
        if (kind == kCustom || kind >= m_kinds.size() || look.layers[0].kind != 0) {
            return false;
        }
        if (look.baseTile == baseTile(kind)) {
            return true;
        }
        const std::int16_t tilingIndex = m_randomTilingIndex[kind];
        if (tilingIndex < 0) {
            return false;
        }
        const data::RandomTiling& tiling = m_transitions.randomTiling[static_cast<std::size_t>(tilingIndex)];
        return std::any_of(tiling.variants.begin(), tiling.variants.end(),
                           [&](const data::RandomTileVariant& v) { return v.tileId == look.baseTile; });
    }

    data::TileLook TerrainStyle::alignedWithFlow(data::TileLook look, std::uint8_t turn) const noexcept {
        for (const auto& [tile, reversed] : m_reversed) {
            if (look.baseTile != tile && look.baseTile != reversed) {
                continue;
            }
            // Water flows the way its tile is turned. The first of the pair fits a flow one quarter turn
            // past the shore's own rotation, the second one a quarter turn short of it.
            const unsigned relative = (static_cast<unsigned>(turn) - look.rotation) & 3U;
            if (relative == 1U) {
                look.baseTile = tile;
            } else if (relative == 3U) {
                look.baseTile = reversed;
            }
            break;
        }
        return look;
    }

    data::TileLook TerrainStyle::solidLook(std::uint8_t kind, std::uint32_t variantHash) const noexcept {
        data::TileLook look;
        look.baseTile = baseTile(kind);
        look.rotation = static_cast<std::uint8_t>(variantHash & 3U);
        const std::int16_t tilingIndex = m_randomTilingIndex[kind];
        if (tilingIndex < 0) {
            return look;
        }
        const auto index = static_cast<std::size_t>(tilingIndex);
        const data::RandomTiling& tiling = m_transitions.randomTiling[index];
        // Bits 0-1 are the rotation; the chance and the pick use disjoint higher bits so they stay
        // independent of it and of each other.
        const std::uint32_t chance = (variantHash >> 2U) & 0x3FFFU;
        if (chance % tiling.oneIn != 0) {
            return look;
        }
        std::uint32_t pick = (variantHash >> 16U) % m_randomTilingWeight[index];
        for (const data::RandomTileVariant& variant : tiling.variants) {
            if (pick < variant.weight) {
                look.baseTile = variant.tileId;
                break;
            }
            pick -= variant.weight;
        }
        return look;
    }

    std::optional<data::TileLook>
    TerrainStyle::comboLook(const std::array<std::uint8_t, 4>& corners) const noexcept {
        const std::uint8_t upper = *std::max_element(corners.begin(), corners.end());
        const std::uint8_t lower = *std::min_element(corners.begin(), corners.end());
        unsigned upperBits = 0;
        for (std::size_t corner = 0; corner < corners.size(); ++corner) {
            if (corners[corner] == upper) {
                upperBits |= 1U << corner;
            } else if (corners[corner] != lower) {
                return std::nullopt; // 3 or 4 kinds
            }
        }
        // The Remake flattens diagonals into its three-corner tile, losing a corner; we draw them with
        // masks instead (deviations.md #5).
        if (isOppositePair(upperBits)) {
            return std::nullopt;
        }
        const std::int16_t comboIndex =
            m_comboIndex[static_cast<std::size_t>(upper) * m_kinds.size() + lower];
        if (comboIndex < 0) {
            return std::nullopt;
        }
        const auto upperCorners = static_cast<std::size_t>(std::popcount(upperBits));
        const std::optional<data::ComboTile>& tile =
            m_transitions.combos[static_cast<std::size_t>(comboIndex)].byUpperCorners[upperCorners - 1];
        if (!tile) {
            return std::nullopt;
        }
        data::TileLook look;
        look.baseTile = tile->tileId;
        look.rotation = static_cast<std::uint8_t>((comboRotation(upperBits) + tile->rotation) & 3U);
        return look;
    }

    data::TileLook TerrainStyle::layeredLook(const std::array<std::uint8_t, 4>& corners) const noexcept {
        struct KindCorners {
            std::uint8_t kind = 0;
            unsigned bits = 0;
        };
        std::array<KindCorners, 4> groups{};
        std::size_t groupCount = 0;
        for (std::size_t corner = 0; corner < corners.size(); ++corner) {
            std::size_t group = 0;
            while (group < groupCount && groups[group].kind != corners[corner]) {
                ++group;
            }
            if (group == groupCount) {
                groups[groupCount++].kind = corners[corner];
            }
            groups[group].bits |= 1U << corner;
        }
        // TER_KIND_ORDER puts the base first (water and ice always at the bottom); the kind number only
        // makes a table with duplicate orders deterministic.
        // An index insertion sort (at most 4 entries) rather than std::sort: GCC -O2 cannot bound the
        // iterator range std::sort inlines here and reports a false -Warray-bounds.
        const auto before = [this](const KindCorners& a, const KindCorners& b) {
            return order(a.kind) != order(b.kind) ? order(a.kind) < order(b.kind) : a.kind < b.kind;
        };
        for (std::size_t i = 1; i < groupCount; ++i) {
            for (std::size_t j = i; j > 0 && before(groups[j], groups[j - 1]); --j) {
                std::swap(groups[j], groups[j - 1]);
            }
        }

        data::TileLook look;
        look.baseTile = baseTile(groups[0].kind);
        if (!m_hasMasks) {
            return look;
        }
        look.blendingLvl = m_blendingLvl;
        MaskLayout layout = MaskLayout::Square4;
        if (groupCount == 2) {
            layout = twoKindLayout(groups[1].bits);
        } else if (groupCount == 3) {
            // Exactly one kind holds two corners; whether they are adjacent picks the second mask's shape.
            const auto pair = std::find_if(groups.begin(), groups.begin() + 3, [](const KindCorners& group) {
                return std::popcount(group.bits) == 2;
            });
            layout = isOppositePair(pair->bits) ? MaskLayout::Opposite3 : MaskLayout::Straight3;
        }
        for (std::size_t i = 1; i < groupCount; ++i) {
            const unsigned bits = groups[i].bits;
            // Only the paired kind of a 3-kind tile uses the second mask; 2-kind layers use the main one.
            const std::size_t subType = groupCount > 2 && std::popcount(bits) == 2 ? 1 : 0;
            look.layers[i - 1] = {.kind = groups[i].kind,
                                  .maskImage = m_maskImages[static_cast<std::size_t>(layout)][subType],
                                  .rotation = maskRotation(bits),
                                  .corners = static_cast<std::uint8_t>(bits)};
        }
        return look;
    }

    std::optional<data::TileLook> TerrainStyle::depositLook(const data::Deposit& deposit,
                                                            std::optional<std::uint8_t> ground,
                                                            std::uint32_t hash) const noexcept {
        const std::span<const std::uint16_t> tiles = m_deposits.tiles(deposit, ground);
        if (tiles.empty()) {
            return std::nullopt;
        }
        data::TileLook look;
        look.baseTile = tiles[hash % tiles.size()];
        look.rotation = static_cast<std::uint8_t>((hash >> 16U) & 3U);
        return look;
    }

    data::TileLook computedTileLook(const sim::TerrainView& view, const TerrainStyle& style, std::int32_t x,
                                    std::int32_t y, std::uint64_t mapSeed) noexcept {
        return style.lookFromCorners(cornerKinds(view, x, y), tileVariantHash(x, y, mapSeed));
    }

    namespace {

        // Look of a tile with a deposit; nullopt when it has none or the table cannot draw it.
        std::optional<data::TileLook> depositTileLook(const sim::TerrainView& view, const TerrainStyle& style,
                                                      const data::SavedTerrainLook& saved, bool hasSaved,
                                                      std::int32_t x, std::int32_t y, std::uint64_t mapSeed,
                                                      bool plain) noexcept {
            const std::size_t index = tileIndex(view, x, y);
            if (index >= view.deposits.size()) {
                return std::nullopt;
            }
            const std::optional<data::Deposit> deposit = sim::decodeDeposit(view.deposits[index]);
            if (!deposit) {
                return std::nullopt;
            }
            // The last stone piece lies on the ground its tile is left with, so the piece and the spent tile
            // agree.
            std::optional<std::uint8_t> ground;
            if (deposit->resource == data::DepositResource::Stone && deposit->stage == 1) {
                const auto under = [&view](std::int32_t vx, std::int32_t vy) noexcept {
                    return static_cast<sim::TerrainKind>(view.ground[view.vertexIndex(vx, vy)]);
                };
                ground = static_cast<std::uint8_t>(sim::stoneGroundOfCorners(
                    under(x, y + 1), under(x + 1, y + 1), under(x, y), under(x + 1, y)));
            }
            // The first tile of the same deposit state, so a plain picture shows the same amount.
            const auto withStyle = [&](data::TileLook look) {
                const std::span<const std::uint16_t> tiles = style.deposits().tiles(*deposit, ground);
                if (plain && !tiles.empty()) {
                    look.baseTile = tiles.front();
                }
                return look;
            };
            // A freshly loaded map keeps its saved look; only a changed deposit state gets a new one.
            if (hasSaved && style.deposits().fromTile(saved.looks[index].baseTile) == deposit) {
                return withStyle(saved.looks[index]);
            }
            // Own salt per deposit state, so the pick is independent of the corner-based hash of the tile.
            const std::uint64_t salt = (static_cast<std::uint64_t>(deposit->resource) * 8U +
                                        (deposit->exhausted ? 7U : deposit->stage) + 1U) *
                                       0xD6E8FEB86659FD93ULL;
            const std::optional<data::TileLook> look =
                style.depositLook(*deposit, ground, tileVariantHash(x, y, mapSeed ^ salt));
            return look ? std::optional(withStyle(*look)) : std::nullopt;
        }

        // The look of a tile without a deposit, before its style.
        data::TileLook groundLook(const sim::TerrainView& view, const TerrainStyle& style,
                                  const data::SavedTerrainLook& saved, bool hasSaved, std::int32_t x,
                                  std::int32_t y, std::uint64_t mapSeed) noexcept {
            const std::array<std::uint8_t, 4> corners = cornerKinds(view, x, y);
            if (std::find(corners.begin(), corners.end(), kCustom) != corners.end()) {
                return hasSaved ? saved.looks[tileIndex(view, x, y)] : data::TileLook{};
            }
            // Comparing with the snapshot instead of invalidating on change events cannot miss a change,
            // and a corner painted back to its original kind gets the original look back.
            if (hasSaved && corners == snapshotKinds(view, saved, x, y)) {
                return saved.looks[tileIndex(view, x, y)];
            }
            // A tile the map draws as one plain ground stays as the map has it while all its corners are
            // still that ground, even when only the snapshot differs (a neighbour of a spent stone tile): a
            // change next door must not swap the variant the map's author chose.
            if (hasSaved && style.isPlainLookOf(saved.looks[tileIndex(view, x, y)], corners[0]) &&
                std::all_of(corners.begin(), corners.end(),
                            [&](std::uint8_t kind) { return kind == corners[0]; })) {
                return saved.looks[tileIndex(view, x, y)];
            }
            return computedTileLook(view, style, x, y, mapSeed);
        }

    }

    data::TileLook tileLook(const sim::TerrainView& view, const TerrainStyle& style,
                            const data::SavedTerrainLook& saved, std::int32_t x, std::int32_t y,
                            std::uint64_t mapSeed) noexcept {
        const std::size_t index = tileIndex(view, x, y);
        const bool hasSaved =
            terrainLookFits(saved, view) && saved.looks[index].baseTile != data::kNoSavedLook;
        const std::uint8_t chosen = index < saved.styles.size() ? saved.styles[index] : 0;
        const std::optional<std::uint8_t> turn = data::tileStyleTurn(chosen);
        const bool plain = (chosen & data::kTileStylePlain) != 0;
        if (std::optional<data::TileLook> deposit =
                depositTileLook(view, style, saved, hasSaved, x, y, mapSeed, plain)) {
            deposit->rotation = turn.value_or(deposit->rotation);
            return *deposit;
        }
        data::TileLook look = groundLook(view, style, saved, hasSaved, x, y, mapSeed);
        const std::array<std::uint8_t, 4> corners = cornerKinds(view, x, y);
        if (chosen == 0 || std::find(corners.begin(), corners.end(), kCustom) != corners.end()) {
            return look;
        }
        const bool oneKind = std::all_of(corners.begin(), corners.end(),
                                         [&](std::uint8_t kind) { return kind == corners[0]; });
        if (plain && oneKind && style.isPlainLookOf(look, corners[0])) {
            look.baseTile = style.baseTile(corners[0]);
        }
        if (turn) {
            // A ready transition tile is turned as its corners demand; only its animation can be chosen.
            if (oneKind || look.layers[0].kind != 0) {
                look.rotation = *turn;
            } else {
                look = style.alignedWithFlow(look, *turn);
            }
        }
        return look;
    }

    void computeTileLooks(const sim::TerrainView& view, const TerrainStyle& style,
                          const data::SavedTerrainLook& saved, std::uint64_t mapSeed, TileRect rect,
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

    std::vector<FieldGround> fieldGrounds(std::span<const sim::FieldEntry> fields,
                                          const data::FieldStages& stages) {
        std::vector<FieldGround> grounds;
        grounds.reserve(fields.size());
        for (const sim::FieldEntry& field : fields) {
            const std::vector<data::FieldStage>& table =
                field.kind == sim::FieldKind::Corn ? stages.corn : stages.wine;
            if (const auto stage = data::fieldStageIndex(table, field.age, field.stubble)) {
                grounds.push_back({.tile = field.tile, .baseTile = table[*stage].tile});
            }
        }
        return grounds;
    }

    void applyFieldGrounds(const sim::TerrainView& view, std::span<const FieldGround> fields, TileRect rect,
                           std::span<data::TileLook> out) noexcept {
        assert(out.size() == static_cast<std::size_t>(view.width) * static_cast<std::size_t>(view.height));
        const std::int32_t x0 = std::max(rect.x0, 0);
        const std::int32_t y0 = std::max(rect.y0, 0);
        const std::int32_t x1 = std::min(rect.x1, view.width);
        const std::int32_t y1 = std::min(rect.y1, view.height);
        if (x0 >= x1 || y0 >= y1) {
            return;
        }
        const auto first = static_cast<std::uint32_t>(tileIndex(view, x0, y0));
        const auto last = static_cast<std::uint32_t>(tileIndex(view, x1 - 1, y1 - 1));
        for (auto it = std::ranges::lower_bound(fields, first, {}, &FieldGround::tile);
             it != fields.end() && it->tile <= last; ++it) {
            const auto x = static_cast<std::int32_t>(it->tile % static_cast<std::uint32_t>(view.width));
            if (x >= x0 && x < x1) {
                data::TileLook& look = out[it->tile];
                look.baseTile = it->baseTile;
                look.rotation = 0;
                look.layers = {};
            }
        }
    }

    std::optional<std::uint16_t> wineSoilTile(const data::FieldStages& stages) noexcept {
        if (const auto stage = data::fieldStageIndex(stages.wine, 1, false)) {
            return stages.wine[*stage].tile;
        }
        return std::nullopt;
    }

    void applyWineSoil(const sim::TerrainView& view, std::uint16_t tile, TileRect rect,
                       std::span<data::TileLook> out) noexcept {
        assert(out.size() == static_cast<std::size_t>(view.width) * static_cast<std::size_t>(view.height));
        if (view.overlays.size() != out.size()) {
            return;
        }
        const std::int32_t x0 = std::max(rect.x0, 0);
        const std::int32_t y0 = std::max(rect.y0, 0);
        const std::int32_t x1 = std::min(rect.x1, view.width);
        const std::int32_t y1 = std::min(rect.y1, view.height);
        for (std::int32_t y = y0; y < y1; ++y) {
            for (std::int32_t x = x0; x < x1; ++x) {
                const std::size_t index = tileIndex(view, x, y);
                if (view.overlays[index] == static_cast<std::uint8_t>(sim::TileOverlay::WineSoil)) {
                    data::TileLook& look = out[index];
                    look.baseTile = tile;
                    look.rotation = 0;
                    look.layers = {};
                }
            }
        }
    }

}
