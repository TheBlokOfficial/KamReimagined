#pragma once

#include <kr/data/house_types.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/pool.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/unit.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace kr::sim {

    // ADR-0029: Classic shows a tile once explored; Dynamic shows only what sources cover now.
    enum class FogMode : std::uint8_t { Classic, Dynamic };

    // The fog overlay's vertex rule, shared by the sim and the game so both agree: vertex (vx, vy) of a
    // `width` x `height` tile map is lit when every on-map tile around it passes `visible(tile)` (the
    // minimum the game's fog texture takes per vertex); a vertex off the map is never lit.
    template <class Visible>
    [[nodiscard]] bool allTilesAtVertex(TilePos vertex, std::int32_t width, std::int32_t height,
                                        const Visible& visible) {
        if (vertex.x < 0 || vertex.y < 0 || vertex.x > width || vertex.y > height) {
            return false;
        }
        for (std::int32_t ty = vertex.y - 1; ty <= vertex.y; ++ty) {
            for (std::int32_t tx = vertex.x - 1; tx <= vertex.x; ++tx) {
                if (tx >= 0 && tx < width && ty >= 0 && ty < height && !visible(TilePos{tx, ty})) {
                    return false;
                }
            }
        }
        return true;
    }

    // One row of the source table: an entity, the hand it sees for and what it stamped.
    struct FogSource {
        std::uint32_t slot = 0;
        std::uint32_t generation = 0;
        std::int32_t x = 0; // a unit's rounded tile, a house's position
        std::int32_t y = 0;
        std::uint8_t hand = 0;
        std::uint8_t houseType = 0; // 0 for a unit
        std::uint8_t radius = 0;

        friend bool operator==(const FogSource&, const FogSource&) = default;
    };

    // A hand's last-seen record of another hand's house (ADR-0029 "Memories"): what drawing it needs, the
    // fire and build steps derived from these at draw time. Ordered by (slot, generation), so a record of
    // a destroyed house stays apart from a newer house in its reused slot.
    struct SeenHouse {
        std::uint32_t slot = 0;
        std::uint32_t generation = 0;
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::uint8_t owner = 0;
        std::uint8_t type = 0;
        BuildState buildState = BuildState::Fenced;
        std::int32_t progress = 0;
        std::int32_t damage = 0;
        std::uint8_t woodSupply = 0; // a site's delivered timber and stone (House::wareIn[0], [1])
        std::uint8_t stoneSupply = 0;

        friend bool operator==(const SeenHouse&, const SeenHouse&) = default;
    };

    // The record of `house` as seen now; also what draws a live house, so both share one path.
    [[nodiscard]] SeenHouse seenHouseOf(EntityId<House> id, const House& house) noexcept;

    // What a hand sees of a tile (ADR-0029 "Memories", seenTiles): the map object, overlay, lock, deposit and
    // the field registry entry of tile index `tile` (row-major). Heights and corner kinds are SeenVertex.
    struct SeenTile {
        static constexpr std::uint8_t kNoField = 255; // fieldKind of a tile without a field entry

        std::uint32_t tile = 0;
        std::uint8_t object = Terrain::kNoObject;
        TileOverlay overlay = TileOverlay::None;
        TileLock lock = TileLock::None;
        std::uint8_t deposit = kDepositNone;
        std::uint8_t fieldKind = kNoField; // a FieldKind value or kNoField; the other field bytes 0 then
        std::uint8_t fieldAge = 0;
        bool fieldStubble = false;

        friend bool operator==(const SeenTile&, const SeenTile&) = default;
    };

    // What a hand sees of a vertex (fog-of-war.md "Memories": heights are remembered too): the height and
    // terrain kind of vertex index `vertex` (row-major over (W + 1) x (H + 1)). A vertex counts as explored
    // or visible when any of the (up to) 4 tiles sharing it is, so a seen tile always shows live corners.
    struct SeenVertex {
        std::uint32_t vertex = 0;
        std::uint8_t height = 0;
        TerrainKind kind = TerrainKind::Grass;

        friend bool operator==(const SeenVertex&, const SeenVertex&) = default;
    };

    // Per hand, the bits of the hands that receive its reveals: bit Y of [X] is set iff X sees Y as Ally
    // (directed, not transitive), never X itself.
    using FogReceivers = std::array<std::uint32_t, kMaxPlayers>;

    // The live look of tile index `tile` (World::liveTile), for the memory rules that keep part of an entry.
    using LiveTile = std::function<SeenTile(std::uint32_t)>;

    // Fog of war per hand (ADR-0029): `explored` is sticky, one bit per tile, written into the owner of a
    // source and its receivers at reveal time, so a later break keeps what was shared. In dynamic mode
    // `viewers` counts the hand's own sources covering a tile and is derived from the source table, never
    // saved; a hand sees a tile when it or a hand it receives from has a viewer there.
    class FogState {
    public:
        FogState() = default;
        FogState(std::int32_t width, std::int32_t height);

        // Clears the planes, the source table and the knowsAll flags.
        void start(FogMode mode);
        // Step 10a: diffs the units and houses, in slot order, against the source table. `receivers` comes
        // from the world's alliances (saved and hashed there) and applies to the reveals of this call and
        // to the reads until the next one. `live` settles the remembered tiles (seenTiles).
        void update(const Pool<Unit>& units, const Pool<House>& houses, const UnitDefinitions& definitions,
                    const data::HouseTypeTable& houseTypes, const FogReceivers& receivers,
                    const LiveTile& live);
        // `viewers` from the source table and the read masks from `receivers`, after a load.
        void rebuildViewers(const data::HouseTypeTable& houseTypes, const FogReceivers& receivers);
        // The read masks alone, when the alliances change: without it the reads until the next update would
        // use the old receivers while a load rebuilds the new ones, and a save in between would diverge.
        void setReceivers(const FogReceivers& receivers) noexcept;
        // Mission start reveals (`!CLEAR_UP`, fog-of-war.md "Mission data"): `explored` of `hand` and its
        // receivers, never `visible`, for the tiles a unit standing at the tile left-above `vertex` would
        // stamp with sight `radius` (none for a negative one), or for the whole map. A hand >= kMaxPlayers
        // has none.
        void explore(std::uint8_t hand, TilePos vertex, std::int32_t radius);
        void exploreAll(std::uint8_t hand);
        // ADR-0030 "Fog": the knowledge flag of an imported AI hand (Remake's AI never consults fog). It
        // makes knowsHouse and knowsUnit true for `hand` alone, never for its receivers, and leaves the
        // planes and isVisible alone, so the hand's units gain no sight. Ignored for a hand >= kMaxPlayers;
        // start clears it.
        void setKnowsAll(std::uint8_t hand, bool knowsAll) noexcept {
            if (hand < kMaxPlayers) {
                m_knowsAll = knowsAll ? m_knowsAll | (1U << hand) : m_knowsAll & ~(1U << hand);
            }
        }
        [[nodiscard]] bool knowsAll(std::uint8_t hand) const noexcept {
            return hand < kMaxPlayers && ((m_knowsAll >> hand) & 1U) != 0;
        }
        // A future mid-match alliance X -> Y would OR X's explored plane into Y's here once, as still
        // sources never re-stamp (Remake's SyncFogOfWar); alliances do not change mid-match yet.

        [[nodiscard]] FogMode mode() const noexcept { return m_mode; }
        // Both true for a hand >= kMaxPlayers; false off the map. Classic: visible means explored.
        [[nodiscard]] bool isExplored(std::uint8_t hand, TilePos tile) const noexcept;
        // The hand's explored plane for presentation scans: bit i (byte i >> 3, bit i & 7) is tile y * width
        // + x. Empty for a hand >= kMaxPlayers (everything explored) and for a hand that explored nothing.
        [[nodiscard]] std::span<const std::uint8_t> exploredBits(std::uint8_t hand) const noexcept {
            return hand < kMaxPlayers ? std::span<const std::uint8_t>(m_explored[hand])
                                      : std::span<const std::uint8_t>();
        }
        [[nodiscard]] bool isVisible(std::uint8_t hand, TilePos tile) const noexcept;
        // allTilesAtVertex over isVisible: whether the fog overlay lights `vertex` for `hand`.
        [[nodiscard]] bool isVertexLit(std::uint8_t hand, TilePos vertex) const noexcept {
            return allTilesAtVertex(vertex, m_width, m_height,
                                    [&](TilePos tile) { return isVisible(hand, tile); });
        }
        // Whether `hand` gets `other`'s reveals (itself included): `other`'s houses are drawn live for it and
        // never remembered. False for a hand >= kMaxPlayers.
        [[nodiscard]] bool receivesFrom(std::uint8_t hand, std::uint8_t other) const noexcept {
            return hand < kMaxPlayers && other < kMaxPlayers && ((m_feeders[hand] >> other) & 1U) != 0;
        }
        // `hand`'s last-seen records of houses of hands it does not receive from, by (slot, generation);
        // dynamic mode only, empty in classic.
        [[nodiscard]] std::span<const SeenHouse> seenHouses(std::uint8_t hand) const noexcept {
            return hand < kMaxPlayers ? std::span<const SeenHouse>(m_seenHouses[hand])
                                      : std::span<const SeenHouse>();
        }
        // ADR-0029 S7, the one knowledge gate of orders: `hand` knows the living `house` when it receives its
        // owner's reveals, has a lit vertex of its view extent (data::forEachViewVertex), or remembers it as
        // last seen. True for a hand >= kMaxPlayers and for a hand with knowsAll.
        [[nodiscard]] bool knowsHouse(std::uint8_t hand, EntityId<House> id, const House& house,
                                      const data::HouseTypeTable& houseTypes) const noexcept;
        // The unit counterpart, the visibility test of the attack-unit order (ADR-0030 "Fog"): `hand` knows
        // `unit` when it is not dead or dying and `hand` has knowsAll or sees the tile it is stepping onto
        // (Unit::next).
        [[nodiscard]] bool knowsUnit(std::uint8_t hand, const Unit& unit) const noexcept {
            return !isDeadOrDying(unit) && (knowsAll(hand) || isVisible(hand, unit.next));
        }
        // `hand`'s record of a house whose footprint covers `tile`, the first by (slot, generation); null
        // when none (always in classic).
        [[nodiscard]] const SeenHouse* seenHouseAt(std::uint8_t hand, TilePos tile,
                                                   const data::HouseTypeTable& houseTypes) const noexcept;
        // `hand`'s remembered tiles by ascending tile, each only where the hand last saw something else than
        // the live state; dynamic mode only, empty in classic. An entry exists only on an explored tile.
        // On a tile the hand does not see it holds the whole last-seen look. The map object is seen only
        // through its anchor, the tile's top-left vertex (isVertexLit): on a seen tile whose anchor is not
        // lit an entry holds the live look but the last-seen object, and exists only while that object
        // differs from the live one. Step 10a erases or settles the entries of tiles it shows again.
        [[nodiscard]] std::span<const SeenTile> seenTiles(std::uint8_t hand) const noexcept {
            return hand < kMaxPlayers ? std::span<const SeenTile>(m_seenTiles[hand])
                                      : std::span<const SeenTile>();
        }
        // `hand`'s entry for tile index `tile`; null when none.
        [[nodiscard]] const SeenTile* seenTileAt(std::uint8_t hand, std::uint32_t tile) const noexcept;
        // The tick's changed tiles, each with its state before the tick's first change, by strictly
        // ascending tile: a hand that has explored one but does not see it and has no entry for it keeps that
        // state; one that sees it but not its anchor keeps the object (seenTiles). Dynamic mode only.
        void rememberTiles(std::span<const SeenTile> before, const LiveTile& live);
        // The same for vertices (SeenVertex), with a vertex explored or visible as any tile sharing it.
        [[nodiscard]] std::span<const SeenVertex> seenVertices(std::uint8_t hand) const noexcept {
            return hand < kMaxPlayers ? std::span<const SeenVertex>(m_seenVertices[hand])
                                      : std::span<const SeenVertex>();
        }
        [[nodiscard]] const SeenVertex* seenVertexAt(std::uint8_t hand, std::uint32_t vertex) const noexcept;
        void rememberVertices(std::span<const SeenVertex> before);
        // The tile indices, ascending, whose look to `hand` (World::playerTile, playerSurroundings) the last
        // update changed: newly explored ones and those whose remembered tile or corner it dropped. A
        // per-tick scratch for the plan recheck at step 10a, never saved or hashed.
        [[nodiscard]] std::span<const std::uint32_t> viewChanged(std::uint8_t hand) const noexcept {
            return hand < kMaxPlayers ? std::span<const std::uint32_t>(m_viewChanged[hand])
                                      : std::span<const std::uint32_t>();
        }

        // Debug and load checks: a rebuilt `viewers` equals the live one and every viewed tile is explored;
        // every house row and house record names a known type.
        [[nodiscard]] bool viewersMatchSources(const data::HouseTypeTable& houseTypes) const;
        [[nodiscard]] bool houseTypesBelow(std::size_t count) const noexcept;

        // Archive description (core/archive.hpp), instantiated in fog.cpp. A load needs the state built for
        // the loaded terrain's size first.
        template <class Ar, class Self> static void visit(Ar& ar, Self& self);

    private:
        struct Offset {
            std::int32_t dx = 0;
            std::int32_t dy = 0;

            friend auto operator<=>(const Offset&, const Offset&) = default;
        };
        struct HouseStamp {
            std::uint8_t type = 0;
            std::uint8_t radius = 0;
            std::vector<Offset> offsets;
        };

        template <class T, class Describe>
        void diff(std::vector<FogSource>& rows, const Pool<T>& pool, bool house,
                  const data::HouseTypeTable& houseTypes, const Describe& describe);
        // `reveal` also ORs an added stamp into the explored planes of the owner and its receivers.
        void apply(const FogSource& source, bool house, const data::HouseTypeTable& houseTypes, bool add,
                   bool reveal);
        // End of step 10a, dynamic only: refreshes the records of houses with a vertex of their view extent
        // lit for the hand and erases, by the same rule, those of houses that are gone; an unseen record
        // stays as last seen.
        void updateSeenHouses(const Pool<House>& houses, const data::HouseTypeTable& houseTypes);
        // The hands for which some vertex of the view extent of a house of `type` at `position` is lit.
        [[nodiscard]] std::uint32_t viewSeers(const data::HouseTypeTable& houseTypes, std::uint8_t type,
                                              TilePos position) const noexcept;
        // Step 10a: erases `hand`'s tile entries the view now shows whole and settles those whose object
        // only stays remembered (seenTiles), adding their tiles to m_viewChanged.
        void settleSeenTiles(std::uint8_t hand, const LiveTile& live);
        // Fills `out` with the explored planes of `hand` and its receivers, allocating empty ones, and
        // `hands` with whose they are; the count.
        std::size_t exploredPlanes(std::uint8_t hand, std::array<std::uint8_t*, kMaxPlayers>& out,
                                   std::array<std::uint8_t, kMaxPlayers>& hands);
        const std::vector<Offset>& unitStamp(std::uint8_t radius);
        const std::vector<Offset>& houseStamp(const data::HouseTypeTable& houseTypes, std::uint8_t type,
                                              std::uint8_t radius);
        [[nodiscard]] std::size_t tileIndex(TilePos tile) const noexcept;

        std::int32_t m_width = 0;
        std::int32_t m_height = 0;
        FogMode m_mode = FogMode::Classic;
        std::uint32_t m_knowsAll = 0; // bit H: hand H has knowsAll
        std::array<std::vector<std::uint8_t>, kMaxPlayers>
            m_explored;                        // per hand, a bit per tile; empty = none
        std::vector<FogSource> m_unitSources;  // by ascending slot
        std::vector<FogSource> m_houseSources; // by ascending slot
        std::array<std::vector<SeenHouse>, kMaxPlayers> m_seenHouses;    // per hand, dynamic only
        std::array<std::vector<SeenTile>, kMaxPlayers> m_seenTiles;      // per hand, dynamic only
        std::array<std::vector<SeenVertex>, kMaxPlayers> m_seenVertices; // per hand, dynamic only
        // Derived, never saved or hashed.
        std::array<std::vector<std::uint16_t>, kMaxPlayers> m_viewers; // per hand, dynamic only; empty = none
        // Per tile, bit H set iff m_viewers[H] > 0 there: a footprint test reads one plane, not one per hand.
        std::vector<std::uint32_t> m_viewerHands;
        std::array<std::vector<std::uint32_t>, kMaxPlayers> m_viewChanged; // per hand, the last update's
        FogReceivers m_receivers{};
        // Per hand, itself and the hands it receives from, so a read walks a mask, not the alliance rows.
        std::array<std::uint32_t, kMaxPlayers> m_feeders{};
        std::vector<FogSource> m_scratch;
        std::vector<std::vector<Offset>> m_unitStamps; // by radius
        std::vector<HouseStamp> m_houseStamps;
    };

}
