#pragma once

#include <kr/sim/direction.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/terrain.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace kr::sim {

    // WalkConnect area id of a tile; kNoArea for an impassable tile or a single-tile island, which KaM
    // Remake's flood fill leaves unnumbered (unit-placement.md O2), so it matches no other tile.
    using AreaId = std::uint32_t;
    inline constexpr AreaId kNoArea = 0;

    // KaM Remake CanWalkDiagonally, the one rule WalkConnect, A*, Steer and the interactions share
    // (ADR-0009 pkt 2): a diagonal step crosses the object on the shared corner, the top-left vertex of the
    // lower-right tile, so that tile's DiagonalBlocked decides. Straight steps always pass. `diagonalBlocked`
    // is per tile, row-major, `width` tiles wide. Precondition: `from` and `to` are neighbours inside it.
    [[nodiscard]] inline bool canStepDiagonal(std::span<const std::uint8_t> diagonalBlocked,
                                              std::int32_t width, TilePos from, TilePos to) noexcept {
        const auto corner =
            static_cast<std::size_t>(std::max(from.y, to.y)) * static_cast<std::size_t>(width) +
            static_cast<std::size_t>(std::max(from.x, to.x));
        return from.x == to.x || from.y == to.y || diagonalBlocked[corner] == 0;
    }

    // KaM Remake UpdateWalkConnect (flood fill variant): tiles reachable from each other through 8-neighbours
    // passable for `passability` share an id. A diagonal step needs the object on the tile whose top-left
    // vertex is the shared corner to lack DiagonalBlocked. WalkRoad uses 4-neighbours, as the Remake's wcRoad
    // (unit-placement.md O2), so roads touching only at a corner are separate networks even though A* steps
    // diagonally between them. Ids are 1..count in row-major order of each area's first tile. Per-tile spans
    // are row-major width * height; `areas` is overwritten. Returns the area count.
    AreaId labelWalkConnect(std::int32_t width, std::int32_t height, std::span<const PassabilityMask> flags,
                            Passability passability, std::span<const std::uint8_t> diagonalBlocked,
                            std::span<AreaId> areas);

    // Half-open rectangle in tile coordinates: [x0, x1) x [y0, y1).
    struct TileRect {
        std::int32_t x0 = 0;
        std::int32_t y0 = 0;
        std::int32_t x1 = 0;
        std::int32_t y1 = 0;

        friend bool operator==(const TileRect&, const TileRect&) = default;
    };

    // Passabilities of every tile and the WalkConnect ids of each passability (ADR-0008 point 2). Derived
    // from a Terrain, the rules and the crop-field tiles, so never saved or hashed: owners rebuild it after
    // a load.
    class PassabilityCache {
    public:
        PassabilityCache() = default;

        // Recomputes everything; the heights of `terrain` are in `scale`. `cropTiles` are the row-major
        // indices of the crop-field tiles (TileSurroundings::cropField), each inside the map; the set
        // replaces the previous one.
        void rebuild(const Terrain& terrain, const PassabilityRules& rules,
                     HeightScale scale = HeightScale::Terrain, std::span<const std::uint32_t> cropTiles = {});

        // Marks or clears the crop field on row-major tile `tile` (inside the map). It takes effect at the
        // next update() covering the tile. Precondition: rebuild() ran.
        void setCropField(std::uint32_t tile, bool crop) noexcept { m_cropField[tile] = crop ? 1 : 0; }

        // Recomputes the tiles of `rect` (clipped to the map), which must cover every tile whose lock,
        // object, overlay, crop field or corner vertex changed (e.g. a house footprint). Precondition: rebuild() ran on a
        // terrain of the same size. Ids are relabelled over the whole map when anything changed, so they
        // equal a rebuild. Returns whether any passability or diagonal block changed.
        bool update(const Terrain& terrain, const PassabilityRules& rules, TileRect rect,
                    HeightScale scale = HeightScale::Terrain);

        [[nodiscard]] std::int32_t width() const noexcept { return m_width; }
        [[nodiscard]] std::int32_t height() const noexcept { return m_height; }

        // Tile accessors: precondition 0 <= x < width(), 0 <= y < height().
        [[nodiscard]] PassabilityMask flagsAt(std::int32_t x, std::int32_t y) const noexcept {
            return m_flags[index(x, y)];
        }
        [[nodiscard]] bool passable(std::int32_t x, std::int32_t y, Passability passability) const noexcept {
            return (flagsAt(x, y) & passabilityBit(passability)) != 0;
        }
        [[nodiscard]] AreaId walkConnectAt(std::int32_t x, std::int32_t y,
                                           Passability passability) const noexcept {
            return m_areas[static_cast<std::size_t>(passability)][index(x, y)];
        }
        [[nodiscard]] AreaId areaCount(Passability passability) const noexcept {
            return m_areaCounts[static_cast<std::size_t>(passability)];
        }
        // The free canStepDiagonal on this map. Precondition: `from` and `to` are neighbours inside the map.
        [[nodiscard]] bool canStepDiagonal(TilePos from, TilePos to) const noexcept {
            return sim::canStepDiagonal(m_diagonalBlocked, m_width, from, to);
        }

    private:
        [[nodiscard]] std::size_t index(std::int32_t x, std::int32_t y) const noexcept {
            return static_cast<std::size_t>(y) * static_cast<std::size_t>(m_width) +
                   static_cast<std::size_t>(x);
        }
        // Whether the tile's cached values changed.
        bool recomputeTile(const Terrain& terrain, const PassabilityRules& rules, std::int32_t x,
                           std::int32_t y, HeightScale scale);
        void relabel();

        std::int32_t m_width = 0;
        std::int32_t m_height = 0;
        std::vector<PassabilityMask> m_flags;
        std::vector<std::uint8_t> m_diagonalBlocked; // 1 when the tile's object blocks diagonal steps
        std::vector<std::uint8_t> m_cropField;       // 1 on a corn or wine field tile
        std::array<std::vector<AreaId>, kPassabilityCount> m_areas;
        std::array<AreaId, kPassabilityCount> m_areaCounts{};
    };

}
