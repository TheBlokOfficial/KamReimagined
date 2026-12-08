#pragma once

#include <kr/data/deposit_table.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/sim/direction.hpp>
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
        WalkRoad = 4, // Walk with a road (KaM Remake tpWalkRoad): a civilian's road route (R1, R7)
    };

    inline constexpr std::size_t kPassabilityCount = 5;

    // Set of Passability values, bit p for Passability p.
    using PassabilityMask = std::uint8_t;

    [[nodiscard]] constexpr PassabilityMask passabilityBit(Passability passability) noexcept {
        return static_cast<PassabilityMask>(1U << static_cast<unsigned>(passability));
    }

    // Scale of the vertex heights handed to the rules: KaM Remake units straight from the map file (the
    // import, ADR-0008 point 4) or Terrain units, round(h * 17 / 10) (ADR-0004 point 10). Terrain heights go
    // back to Remake units through remakeHeightOf and both scales then meet the Remake's thresholds in the
    // same integer comparison, so a converted map passes exactly the tiles it passes in the Remake.
    enum class HeightScale : std::uint8_t {
        Remake,
        Terrain,
    };

    // Inverse of the map conversion h_T = round(h_R * 17 / 10): |h_T / 1.7 - h_R| <= 0.5 / 1.7 < 0.3, so the
    // floor of h_T / 1.7 + 0.47 is h_R for every converted height, without ties. A height edited in game gets
    // the nearest Remake height.
    [[nodiscard]] constexpr std::int32_t remakeHeightOf(std::int32_t terrainHeight) noexcept {
        return (terrainHeight * 10 + 8) / 17;
    }

    // KaM Remake height (editor range 0..150, raw byte unbounded) to Terrain units: round(h * 17 / 10),
    // half up, clamped to Terrain::kMaxHeight (ADR-0004, point 10). The map import and the flatten share it.
    [[nodiscard]] constexpr std::uint8_t scaleMapHeight(std::uint8_t remakeHeight) noexcept {
        const std::int32_t scaled = (std::int32_t{remakeHeight} * 17 + 5) / 10;
        return static_cast<std::uint8_t>(scaled < Terrain::kMaxHeight ? scaled : Terrain::kMaxHeight);
    }

    // Passability properties of a terrain kind (data::TerrainKindInfo) or of a tile, as bits.
    using KindFlags = std::uint8_t;
    inline constexpr KindFlags kKindWalkable = 1U << 0U;
    inline constexpr KindFlags kKindWater = 1U << 1U;
    inline constexpr KindFlags kKindSand = 1U << 2U;
    inline constexpr KindFlags kKindSoil = 1U << 3U;
    inline constexpr KindFlags kKindRoadable = 1U
                                               << 4U; // roads and houses may be built (KaM Remake Roadable)
    static_assert((kKindWalkable | kKindWater | kKindSand | kKindSoil | kKindRoadable) <= kTileBaseFlagsMask,
                  "Terrain's tile base override keeps every kind flag");

    // Terrain kind and map object properties the rules read. Definitions, not state.
    class PassabilityRules {
    public:
        // No data: no kind or object has any flag, so nothing is passable.
        PassabilityRules() = default;
        // A deposit missing from `deposits` leaves its tile to the base override or the corners.
        PassabilityRules(const data::TerrainKindTable& kinds,
                         std::span<const data::MapElement, data::kMapElementCount> objects,
                         const data::DepositTable& deposits = {});

        // Kinds outside the table have no flags.
        [[nodiscard]] KindFlags kindFlags(std::uint8_t kind) const noexcept;
        // Flags of a Terrain deposit byte; nullopt for kDepositNone and for deposits outside the table.
        [[nodiscard]] std::optional<KindFlags> depositFlags(std::uint8_t deposit) const noexcept;
        [[nodiscard]] bool impassableCorner(std::uint8_t kind) const noexcept;
        [[nodiscard]] bool noRoadCorner(std::uint8_t kind) const noexcept;
        [[nodiscard]] std::int16_t kindOrder(std::uint8_t kind) const noexcept;
        [[nodiscard]] bool allBlocked(std::uint8_t object) const noexcept;
        [[nodiscard]] bool diagonalBlocked(std::uint8_t object) const noexcept;
        // A house may be planned over the object: digging removes it (KaM Remake CanBeRemoved).
        [[nodiscard]] bool canBeRemoved(std::uint8_t object) const noexcept;
        // A vertex of this kind counts in a flatten's average (KaM Remake tpFactor); kinds outside the table
        // do not.
        [[nodiscard]] bool factorable(std::uint8_t kind) const noexcept;

    private:
        struct Kind {
            KindFlags flags = 0;
            bool impassableCorner = false;
            bool noRoadCorner = false;
            bool factorable = false;
            std::int16_t order = 0;
        };

        std::vector<Kind> m_kinds;
        std::array<bool, data::kMapElementCount> m_allBlocked{};
        std::array<bool, data::kMapElementCount> m_diagonalBlocked{};
        std::array<bool, data::kMapElementCount> m_canBeRemoved{};
        std::array<std::optional<KindFlags>, kDepositByteLimit> m_depositFlags{}; // by deposit byte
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
        std::uint8_t deposit = kDepositNone; // a known one replaces `base` as a plain tile
    };

    // KaM Remake CheckHeightPass(hpWalking): every edge and diagonal of the tile is gentle enough to walk.
    [[nodiscard]] bool heightAllowsWalking(const std::array<std::int32_t, 4>& cornerHeights,
                                           HeightScale scale) noexcept;

    // KaM Remake CheckHeightPass with limit `limit` in Remake units (economy-g2-construction.md P6): the
    // left, top and bottom sides and the NW-SE diagonal differ by less than `limit`, the right side and the
    // NE-SW diagonal by less than 2 * limit. Walking uses 25, houses 18.
    [[nodiscard]] bool slopeBelow(const std::array<std::int32_t, 4>& cornerHeights, HeightScale scale,
                                  std::int32_t limit) noexcept;

    // Passabilities of one tile (unit-placement.md O1): a pure function of the tile and its corners.
    [[nodiscard]] PassabilityMask computePassability(const TileSurroundings& tile,
                                                     const PassabilityRules& rules) noexcept;

    // KaM Remake's strict Roadable of the terrain alone (economy-g2-construction.md P6, P9): a plain tile
    // asks its base tile; a layered one needs it on 3 of its 4 corners and no lava, abyss or noRoadCorner
    // corner. Ignores objects, slopes, overlays and locks.
    [[nodiscard]] bool tileRoadable(const TileSurroundings& tile, const PassabilityRules& rules) noexcept;

    // KaM Remake TileIsSoil of the terrain alone (P10, and the wolf's soil): Roadable's corner rule without
    // the noRoadCorner veto. Ignores objects, slopes, overlays, locks and fields.
    [[nodiscard]] bool tileIsSoil(const TileSurroundings& tile, const PassabilityRules& rules) noexcept;

    // Tile (x, y) of `terrain`, whose heights are in `scale`. cropField stays false: the Terrain does not
    // know the fields, so the caller sets it (PassabilityCache from the field registry). Precondition:
    // terrain.containsTile(x, y).
    [[nodiscard]] TileSurroundings tileSurroundings(const Terrain& terrain, std::int32_t x, std::int32_t y,
                                                    HeightScale scale) noexcept;

    class World;

    // Tile `tile` of `world` as `hand` believes it (ADR-0029 player view), in HeightScale::Terrain: object,
    // overlay, lock and deposit from World::playerTile; corner heights and kinds remembered on a grey tile
    // (World::seenVertex) and live on a visible or unexplored one. The base override and the mine-site bits
    // stay live: the fog keeps no memory of them. Precondition: `tile` is on the map.
    [[nodiscard]] TileSurroundings playerSurroundings(const World& world, std::uint8_t hand,
                                                      TilePos tile) noexcept;

}
