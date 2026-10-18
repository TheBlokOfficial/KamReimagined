#pragma once

#include <kr/data/terrain_base_tiles.hpp>
#include <kr/sim/terrain.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace kr::render {

    // What a tile looks like (ADR-0004, point 5): owned by render, derived from the sim's vertex kinds.
    // Packed into 16 bits for the R16UI appearance texture: tile id in the low 14 bits, quarter turns
    // clockwise (0..3) in the top 2 bits.
    inline constexpr std::uint16_t kAppearanceTileIdMask = 0x3FFF;
    inline constexpr unsigned kAppearanceRotationShift = 14;

    [[nodiscard]] constexpr std::uint16_t packAppearance(std::uint16_t tileId,
                                                         std::uint8_t rotation) noexcept {
        return static_cast<std::uint16_t>((tileId & kAppearanceTileIdMask) |
                                          ((rotation & 3U) << kAppearanceRotationShift));
    }
    [[nodiscard]] constexpr std::uint16_t appearanceTileId(std::uint16_t appearance) noexcept {
        return static_cast<std::uint16_t>(appearance & kAppearanceTileIdMask);
    }
    [[nodiscard]] constexpr std::uint8_t appearanceRotation(std::uint16_t appearance) noexcept {
        return static_cast<std::uint8_t>(appearance >> kAppearanceRotationShift);
    }

    // Per-kind look loaded from data (assets_src/terrain/base_tiles.txt). Kinds the table does not know fall
    // back to kind 0 (Custom), so a newer map never makes rendering index out of range.
    class TerrainStyle {
    public:
        // Precondition: !kinds.empty() (asserts; release falls back to tile 0 for everything).
        explicit TerrainStyle(std::vector<data::TerrainBaseTile> kinds);

        [[nodiscard]] std::uint16_t baseTile(std::uint8_t kind) const noexcept { return entry(kind).tileId; }
        [[nodiscard]] std::int16_t order(std::uint8_t kind) const noexcept { return entry(kind).order; }

    private:
        [[nodiscard]] const data::TerrainBaseTile& entry(std::uint8_t kind) const noexcept;

        std::vector<data::TerrainBaseTile> m_kinds;
    };

    // Fixed integer hash of a tile position and the map seed (ADR-0004, point 8). Part of the visible output:
    // changing it reshuffles every map's tile rotations, which the pinned test catches.
    [[nodiscard]] std::uint32_t tileVariantHash(std::int32_t x, std::int32_t y,
                                                std::uint64_t mapSeed) noexcept;

    // Kind that decides the look of tile (x, y): the most common of its 4 corner kinds; ties go to the lower
    // order (the kind nearer the base layer), then to the lower kind number. Precondition: 0 <= x < width,
    // ditto y.
    [[nodiscard]] std::uint8_t dominantTileKind(const sim::TerrainView& view, const TerrainStyle& style,
                                                std::int32_t x, std::int32_t y) noexcept;

    // Appearance of tile (x, y): the dominant kind's base tile, rotated by tileVariantHash. Transitions
    // between kinds are not drawn yet. Same precondition as dominantTileKind.
    [[nodiscard]] std::uint16_t tileAppearance(const sim::TerrainView& view, const TerrainStyle& style,
                                               std::int32_t x, std::int32_t y,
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

    // Fills out[y * width + x] for every tile in `rect` (clipped to the map). Precondition: out.size() equals
    // width * height of the view.
    void computeAppearances(const sim::TerrainView& view, const TerrainStyle& style, std::uint64_t mapSeed,
                            TileRect rect, std::span<std::uint16_t> out) noexcept;

}
