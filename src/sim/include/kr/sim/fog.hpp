#pragma once

#include <kr/data/house_types.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/pool.hpp>
#include <kr/sim/unit.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace kr::sim {

    // ADR-0029: Classic shows a tile once explored; Dynamic shows only what sources cover now.
    enum class FogMode : std::uint8_t { Classic, Dynamic };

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

    // Per hand, the bits of the hands that receive its reveals: bit Y of [X] is set iff X sees Y as Ally
    // (directed, not transitive), never X itself.
    using FogReceivers = std::array<std::uint32_t, kMaxPlayers>;

    // Fog of war per hand (ADR-0029): `explored` is sticky, one bit per tile, written into the owner of a
    // source and its receivers at reveal time, so a later break keeps what was shared. In dynamic mode
    // `viewers` counts the hand's own sources covering a tile and is derived from the source table, never
    // saved; a hand sees a tile when it or a hand it receives from has a viewer there.
    class FogState {
    public:
        FogState() = default;
        FogState(std::int32_t width, std::int32_t height);

        // Clears the planes and the source table.
        void start(FogMode mode);
        // Step 10a: diffs the units and houses, in slot order, against the source table. `receivers` comes
        // from the world's alliances (saved and hashed there) and applies to the reveals of this call and
        // to the reads until the next one.
        void update(const Pool<Unit>& units, const Pool<House>& houses, const UnitDefinitions& definitions,
                    const data::HouseTypeTable& houseTypes, const FogReceivers& receivers);
        // `viewers` from the source table and the read masks from `receivers`, after a load.
        void rebuildViewers(const data::HouseTypeTable& houseTypes, const FogReceivers& receivers);
        // Mission start reveals (`!CLEAR_UP`, fog-of-war.md "Mission data"): `explored` of `hand` and its
        // receivers, never `visible`, for the tiles a unit standing at the tile left-above `vertex` would
        // stamp with sight `radius` (none for a negative one), or for the whole map. A hand >= kMaxPlayers
        // has none.
        void explore(std::uint8_t hand, TilePos vertex, std::int32_t radius);
        void exploreAll(std::uint8_t hand);
        // A future mid-match alliance X -> Y would OR X's explored plane into Y's here once, as still
        // sources never re-stamp (Remake's SyncFogOfWar); alliances do not change mid-match yet.

        [[nodiscard]] FogMode mode() const noexcept { return m_mode; }
        // Both true for a hand >= kMaxPlayers; false off the map. Classic: visible means explored.
        [[nodiscard]] bool isExplored(std::uint8_t hand, TilePos tile) const noexcept;
        [[nodiscard]] bool isVisible(std::uint8_t hand, TilePos tile) const noexcept;

        // Debug and load checks: a rebuilt `viewers` equals the live one and every viewed tile is explored;
        // every house row names a known type.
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
        void setReceivers(const FogReceivers& receivers) noexcept;
        // Fills `out` with the explored planes of `hand` and its receivers, allocating empty ones; the count.
        std::size_t exploredPlanes(std::uint8_t hand, std::array<std::uint8_t*, kMaxPlayers>& out);
        const std::vector<Offset>& unitStamp(std::uint8_t radius);
        const std::vector<Offset>& houseStamp(const data::HouseTypeTable& houseTypes, std::uint8_t type,
                                              std::uint8_t radius);
        [[nodiscard]] std::size_t tileIndex(TilePos tile) const noexcept;

        std::int32_t m_width = 0;
        std::int32_t m_height = 0;
        FogMode m_mode = FogMode::Classic;
        std::array<std::vector<std::uint8_t>, kMaxPlayers>
            m_explored;                        // per hand, a bit per tile; empty = none
        std::vector<FogSource> m_unitSources;  // by ascending slot
        std::vector<FogSource> m_houseSources; // by ascending slot
        // Derived, never saved or hashed.
        std::array<std::vector<std::uint16_t>, kMaxPlayers> m_viewers; // per hand, dynamic only; empty = none
        FogReceivers m_receivers{};
        // Per hand, itself and the hands it receives from, so a read walks a mask, not the alliance rows.
        std::array<std::uint32_t, kMaxPlayers> m_feeders{};
        std::vector<FogSource> m_scratch;
        std::vector<std::vector<Offset>> m_unitStamps; // by radius
        std::vector<HouseStamp> m_houseStamps;
    };

}
