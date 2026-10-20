#pragma once

#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/sim/terrain.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace kr::sim {

    // How a unit type moves (KaM Remake tpWalk, tpWolf, tpFish, tpCrab; ADR-0008 point 2).
    enum class Passability : std::uint8_t {
        Walk = 0,
        Wolf = 1,
        Fish = 2,
        Crab = 3,
    };

    inline constexpr std::size_t kPassabilityCount = 4;

    // Set of Passability values, bit p for Passability p.
    using PassabilityMask = std::uint8_t;

    [[nodiscard]] constexpr PassabilityMask passabilityBit(Passability passability) noexcept {
        return static_cast<PassabilityMask>(1U << static_cast<unsigned>(passability));
    }

    // Scale of the vertex heights handed to the rules. The import works on KaM Remake heights straight from
    // the map file (ADR-0008 point 4), so its results are the Remake's to the unit. Terrain stores
    // round(h * 17 / 10) (ADR-0004 point 10). The Remake's thresholds stay in Remake units and are compared
    // exactly in integers: d < t in Remake units, d * 10 < t * 17 in Terrain units. After the rounding the
    // Terrain scale passes a superset of what the Remake scale passes: a Remake step of 24 is at most 41 in
    // Terrain units (passes, < 42.5), a step of 26 at least 44 (fails), and only a step of exactly 25 becomes
    // 42 or 43. So a tile with a step of 25 may be passable in game though not at import, never the reverse,
    // and World's debug check of imported units on Terrain heights cannot raise a false alarm.
    enum class HeightScale : std::uint8_t {
        Remake,
        Terrain,
    };

    // Passability properties of a terrain kind (data::TerrainKindInfo) or of a tile, as bits.
    using KindFlags = std::uint8_t;
    inline constexpr KindFlags kKindWalkable = 1U << 0U;
    inline constexpr KindFlags kKindWater = 1U << 1U;
    inline constexpr KindFlags kKindSand = 1U << 2U;
    inline constexpr KindFlags kKindSoil = 1U << 3U;
    static_assert((kKindWalkable | kKindWater | kKindSand | kKindSoil) <= kTileBaseFlagsMask,
                  "Terrain's tile base override keeps every kind flag");

    // Terrain kind and map object properties the rules read. Definitions, not state.
    class PassabilityRules {
    public:
        // No data: no kind or object has any flag, so nothing is passable.
        PassabilityRules() = default;
        PassabilityRules(const data::TerrainKindTable& kinds,
                         std::span<const data::MapElement, data::kMapElementCount> objects);

        // Kinds outside the table have no flags.
        [[nodiscard]] KindFlags kindFlags(std::uint8_t kind) const noexcept;
        [[nodiscard]] bool impassableCorner(std::uint8_t kind) const noexcept;
        [[nodiscard]] std::int16_t kindOrder(std::uint8_t kind) const noexcept;
        [[nodiscard]] bool allBlocked(std::uint8_t object) const noexcept;
        [[nodiscard]] bool diagonalBlocked(std::uint8_t object) const noexcept;

    private:
        struct Kind {
            KindFlags flags = 0;
            bool impassableCorner = false;
            std::int16_t order = 0;
        };

        std::vector<Kind> m_kinds;
        std::array<bool, data::kMapElementCount> m_allBlocked{};
        std::array<bool, data::kMapElementCount> m_diagonalBlocked{};
    };

    // The tile's own base tile (KaM Remake Land.BaseLayer). Original tiles carry it as Terrain's tile base
    // override, set by the import from the tile id. Without one (new or edited tiles) it is derived from the
    // vertex kinds: layered unless all four corners share a kind, base = the corner kind laid lowest
    // (smallest order), as transition tiles are composed (ADR-0004 point 6).
    struct TileBase {
        bool layered = false; // has transition layers (KaM Remake: not HasNoLayers)
        KindFlags flags = 0;  // flags of the base tile itself

        friend bool operator==(const TileBase&, const TileBase&) = default;
    };

    // Terrain's tile base byte (kTileBaseNone or an override) and TileBase. Only the KindFlags bits survive.
    [[nodiscard]] constexpr std::optional<TileBase> decodeTileBase(std::uint8_t raw) noexcept {
        if ((raw & kTileBaseSet) == 0) {
            return std::nullopt;
        }
        return TileBase{(raw & kTileBaseLayered) != 0, static_cast<KindFlags>(raw & kTileBaseFlagsMask)};
    }

    [[nodiscard]] constexpr std::uint8_t encodeTileBase(const TileBase& base) noexcept {
        return static_cast<std::uint8_t>(kTileBaseSet | (base.layered ? kTileBaseLayered : 0U) |
                                         (base.flags & kTileBaseFlagsMask));
    }

    // Everything one tile's passability depends on.
    struct TileSurroundings {
        // Clockwise from the top left: NW, NE, SE, SW, i.e. vertices (x, y), (x+1, y), (x+1, y+1), (x, y+1).
        std::array<std::uint8_t, 4> cornerKinds{};
        std::array<std::int32_t, 4> cornerHeights{}; // same order, in heightScale
        HeightScale heightScale = HeightScale::Terrain;
        std::uint8_t object = Terrain::kNoObject;
        TileOverlay overlay = TileOverlay::None;
        TileLock lock = TileLock::None;
        bool cropField = false;       // corn or wine field (KaM Remake TileIsCornField / TileIsWineField)
        std::optional<TileBase> base; // empty: derived from the corners (Terrain without an override)
    };

    // KaM Remake CheckHeightPass(hpWalking): every edge and diagonal of the tile is gentle enough to walk.
    [[nodiscard]] bool heightAllowsWalking(const std::array<std::int32_t, 4>& cornerHeights,
                                           HeightScale scale) noexcept;

    // Passabilities of one tile (unit-placement.md O1): a pure function of the tile and its corners.
    [[nodiscard]] PassabilityMask computePassability(const TileSurroundings& tile,
                                                     const PassabilityRules& rules) noexcept;

    // Tile (x, y) of `terrain`, whose heights are in `scale`. No crop fields yet: sim has none. Precondition:
    // terrain.containsTile(x, y).
    [[nodiscard]] TileSurroundings tileSurroundings(const Terrain& terrain, std::int32_t x, std::int32_t y,
                                                    HeightScale scale) noexcept;

}
