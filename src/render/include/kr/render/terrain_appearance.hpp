#pragma once

#include <kr/data/deposit_table.hpp>
#include <kr/data/map_object_rules.hpp>
#include <kr/data/saved_terrain_look.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/terrain_transitions.hpp>
#include <kr/data/tile_look.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/world.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace kr::render {

    // Packed data::TileLook as one RGBA16UI texel of the appearance texture (ADR-0006, point 5):
    //   [0] base tile id (10 bits) | rotation << 10 | blendingLvl << 12
    //   [1..3] layer: kind (5 bits) | mask image << 5 | rotation << 10 | corners << 12; kind 0 = no layer
    // The shaders decode exactly this layout; the unit test pins it.
    using PackedTileLook = std::array<std::uint16_t, 4>;

    inline constexpr std::uint16_t kLookTileIdMask = 0x3FF;
    inline constexpr std::uint8_t kLookKindMask = 0x1F;
    inline constexpr std::uint8_t kLookMaskImageMask = 0x1F;

    [[nodiscard]] PackedTileLook packTileLook(const data::TileLook& look) noexcept;
    [[nodiscard]] data::TileLook unpackTileLook(const PackedTileLook& packed) noexcept;

    // Per-kind look loaded from data (assets_src/terrain/terrain_kinds.json). Kinds the table does not know
    // fall back to kind 0 (Custom), so a newer map never makes rendering index out of range.
    class TerrainStyle {
    public:
        // Precondition: !kinds.empty() (asserts; release falls back to tile 0 for everything). `transitions`
        // (terrain_transitions.json) drives the look computed from corners; empty = no Combo tiles, no
        // variants and no mask layers.
        explicit TerrainStyle(std::vector<data::TerrainBaseTile> kinds,
                              data::TerrainTransitions transitions = {}, data::DepositTable deposits = {});

        [[nodiscard]] const data::DepositTable& deposits() const noexcept { return m_deposits; }

        // Plain look of a deposit tile: a variant of the deposit (for stone stage 1 the entry of `ground`)
        // and a rotation, both picked from `hash`. nullopt when the table has no tile for the deposit.
        [[nodiscard]] std::optional<data::TileLook> depositLook(const data::Deposit& deposit,
                                                                std::optional<std::uint8_t> ground,
                                                                std::uint32_t hash) const noexcept;

        [[nodiscard]] std::uint16_t baseTile(std::uint8_t kind) const noexcept { return entry(kind).tileId; }
        [[nodiscard]] std::int16_t order(std::uint8_t kind) const noexcept { return entry(kind).order; }
        [[nodiscard]] const data::TerrainTransitions& transitions() const noexcept { return m_transitions; }

        // Look computed from a tile's corner kinds, in data::TileLayerLook corner order (NW, NE, SE, SW), as
        // KaM Remake's editor paints it (ADR-0006, point 3;
        // docs/research/kam-remake/terrain-mask-selection.md sections 2, 3.3, 3.4, 5):
        //  - one kind: its base tile or a RandomTiling variant, rotated by `variantHash` (ADR-0004, point 8);
        //  - two kinds as one corner, a half or three corners, with a Combo tile for that layout: the tile;
        //  - anything else (diagonals, pairs without a Combo tile, 3 or 4 kinds): the lowest TER_KIND_ORDER
        //    kind's base tile plus a mask layer per other kind, laid out like the Remake's GetMaskType, with
        //    computedLayers' mask kind and blending level. Without a valid mask table only the base is left.
        // A Custom or unknown corner gives tile 0 (ADR-0006, point 2).
        [[nodiscard]] data::TileLook lookFromCorners(std::array<std::uint8_t, 4> corners,
                                                     std::uint32_t variantHash) const noexcept;

        // True when `look` draws only terrain kind `kind`: no transition layer, and the base tile is the
        // kind's tile or one of its random-tiling variants. False for Custom or an unknown kind.
        [[nodiscard]] bool isPlainLookOf(const data::TileLook& look, std::uint8_t kind) const noexcept;

        // For a two-kind ready tile with an opposite animation (data::ComboTile::reversedTileId): the one of
        // the pair whose water runs with the water beside it turned by `turn` quarter turns. Every other
        // look is returned as it is.
        [[nodiscard]] data::TileLook alignedWithFlow(data::TileLook look, std::uint8_t turn) const noexcept;

    private:
        // The Remake's mask types other than tmtNone, in its enum order; index into m_maskImages.
        static constexpr std::size_t kMaskLayoutCount = 7;
        static constexpr std::uint8_t kNoMaskImage = 0xFF;

        [[nodiscard]] const data::TerrainBaseTile& entry(std::uint8_t kind) const noexcept;
        void indexTransitions();
        [[nodiscard]] bool resolveMaskImages();
        [[nodiscard]] data::TileLook solidLook(std::uint8_t kind, std::uint32_t variantHash) const noexcept;
        [[nodiscard]] std::optional<data::TileLook>
        comboLook(const std::array<std::uint8_t, 4>& corners) const noexcept;
        [[nodiscard]] data::TileLook layeredLook(const std::array<std::uint8_t, 4>& corners) const noexcept;

        std::vector<data::TerrainBaseTile> m_kinds;
        data::TerrainTransitions m_transitions;
        data::DepositTable m_deposits;
        // Precomputed so that a full map recompute does no searching per tile.
        std::vector<std::int16_t> m_comboIndex; // [upper * kind count + lower] -> combos index, -1 none
        std::vector<std::int16_t> m_randomTilingIndex;   // [kind] -> randomTiling index, -1 none
        std::vector<std::uint32_t> m_randomTilingWeight; // [randomTiling index] -> sum of variant weights
        // [mask layout][0 Main, 1 Extra] -> data::TileLook mask image of computedLayers' mask kind.
        std::array<std::array<std::uint8_t, 2>, kMaskLayoutCount> m_maskImages{};
        bool m_hasMasks = false;
        std::uint8_t m_blendingLvl = 0;
        // The combo tiles with an opposite animation: {tile, reversed}.
        std::vector<std::array<std::uint16_t, 2>> m_reversed;
    };

    // True when both arrays of `saved` have the sizes of `view`; a saved look of another size is ignored.
    [[nodiscard]] bool terrainLookFits(const data::SavedTerrainLook& saved,
                                       const sim::TerrainView& view) noexcept;

    // Fixed integer hash of a tile position and the map seed (ADR-0004, point 8). Part of the visible output:
    // changing it reshuffles every map's tile rotations, which the pinned test catches.
    [[nodiscard]] std::uint32_t tileVariantHash(std::int32_t x, std::int32_t y,
                                                std::uint64_t mapSeed) noexcept;

    // Look computed from the corners alone: style.lookFromCorners with the tile's corner kinds and
    // tileVariantHash(x, y, mapSeed). Precondition: 0 <= x < width, ditto y.
    [[nodiscard]] data::TileLook computedTileLook(const sim::TerrainView& view, const TerrainStyle& style,
                                                  std::int32_t x, std::int32_t y,
                                                  std::uint64_t mapSeed) noexcept;

    // Effective look of tile (x, y) (ADR-0006, point 2): the saved look while the 4 corner kinds equal the
    // snapshot, otherwise the computed one. A tile with a Custom corner (waterfalls, bridges) is never
    // computed: it keeps its saved look whatever the corners, and without one shows tile 0. A saved look that
    // does not fit the view counts as none. A tile with a deposit takes its look from the deposit, never from
    // its corners: the saved look while it shows the same deposit state, else a variant picked by a hash of
    // (x, y, mapSeed, deposit). The tile's style (saved.styles) is applied on top: a fixed turn rotates a
    // tile of one kind, a deposit and the base under transition layers, and picks the matching one of a
    // pair of opposite shore animations; "plain" shows the kind's base tile, or the first tile of the same
    // deposit state, instead of a variant. A tile with a Custom corner takes no style. Same precondition as
    // computedTileLook.
    [[nodiscard]] data::TileLook tileLook(const sim::TerrainView& view, const TerrainStyle& style,
                                          const data::SavedTerrainLook& saved, std::int32_t x, std::int32_t y,
                                          std::uint64_t mapSeed) noexcept;

    // Half-open rectangle in tile coordinates: [x0, x1) x [y0, y1).
    struct TileRect {
        std::int32_t x0 = 0;
        std::int32_t y0 = 0;
        std::int32_t x1 = 0;
        std::int32_t y1 = 0;

        [[nodiscard]] constexpr bool empty() const noexcept { return x0 >= x1 || y0 >= y1; }

        friend constexpr bool operator==(const TileRect&, const TileRect&) = default;
    };

    // Fills out[y * width + x] with tileLook() for every tile in `rect` (clipped to the map). Precondition:
    // out.size() equals width * height of the view.
    void computeTileLooks(const sim::TerrainView& view, const TerrainStyle& style,
                          const data::SavedTerrainLook& saved, std::uint64_t mapSeed, TileRect rect,
                          std::span<data::TileLook> out) noexcept;

    // A field's ground (KaM Remake SetField): its stage's tile replaces the tile's look. Plain data, so the
    // renderer needs neither the registry nor the stage tables.
    struct FieldGround {
        std::uint32_t tile = 0; // row-major tile index
        std::uint16_t baseTile = 0;

        friend constexpr bool operator==(const FieldGround&, const FieldGround&) = default;
    };

    // The ground of every field whose stage its kind's table has, in `fields`' order (ascending tile).
    [[nodiscard]] std::vector<FieldGround> fieldGrounds(std::span<const sim::FieldEntry> fields,
                                                        const data::FieldStages& stages);

    // Overwrites out[] for every field tile in `rect` (clipped to the map) with its stage's tile, rotation 0
    // and no transition layers, as KaM Remake's SetField lays it. Precondition: `fields` ascends by tile,
    // out.size() equals width * height of the view.
    void applyFieldGrounds(const sim::TerrainView& view, std::span<const FieldGround> fields, TileRect rect,
                           std::span<data::TileLook> out) noexcept;

    // The plowed soil a vineyard's builder lays before the field exists (sim::TileOverlay::WineSoil): the
    // ground of the age-1 wine stage, which the field keeps; none when the table has no such stage.
    [[nodiscard]] std::optional<std::uint16_t> wineSoilTile(const data::FieldStages& stages) noexcept;

    // Overwrites out[] for every WineSoil tile in `rect` (clipped to the map) with `tile`, rotation 0 and no
    // transition layers, as a field's ground is laid; field grounds applied afterwards win. Precondition:
    // out.size() equals width * height of the view.
    void applyWineSoil(const sim::TerrainView& view, std::uint16_t tile, TileRect rect,
                       std::span<data::TileLook> out) noexcept;

}
