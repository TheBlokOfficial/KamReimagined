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

    // One row of the source table: an entity, the group it sees for and what it stamped.
    struct FogSource {
        std::uint32_t slot = 0;
        std::uint32_t generation = 0;
        std::int32_t x = 0; // a unit's rounded tile, a house's position
        std::int32_t y = 0;
        std::uint8_t group = 0;
        std::uint8_t houseType = 0; // 0 for a unit
        std::uint8_t radius = 0;

        friend bool operator==(const FogSource&, const FogSource&) = default;
    };

    // Fog of war per fog group (ADR-0029): `explored` is sticky, one bit per tile; in dynamic mode
    // `viewers` counts the sources covering a tile and is derived from the source table, never saved.
    class FogState {
    public:
        FogState() = default;
        FogState(std::int32_t width, std::int32_t height);

        // Groups from `shares`, per hand the bits of the hands it shares fog with (symmetric): a connected
        // set that is a clique is one group, any other set falls apart into one group per hand. Clears the
        // planes and the source table.
        void start(FogMode mode, const std::array<std::uint32_t, kMaxPlayers>& shares);
        // Step 10a: diffs the units and houses, in slot order, against the source table.
        void update(const Pool<Unit>& units, const Pool<House>& houses, const UnitDefinitions& definitions,
                    const data::HouseTypeTable& houseTypes);
        // `viewers` from the source table, after a load.
        void rebuildViewers(const data::HouseTypeTable& houseTypes);

        [[nodiscard]] FogMode mode() const noexcept { return m_mode; }
        // The group of `hand`; groupCount() for a hand >= kMaxPlayers.
        [[nodiscard]] std::uint8_t groupOf(std::uint8_t hand) const noexcept;
        [[nodiscard]] std::size_t groupCount() const noexcept { return m_explored.size(); }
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
        void apply(const FogSource& source, bool house, const data::HouseTypeTable& houseTypes, bool add);
        const std::vector<Offset>& unitStamp(std::uint8_t radius);
        const std::vector<Offset>& houseStamp(const data::HouseTypeTable& houseTypes, std::uint8_t type,
                                              std::uint8_t radius);
        [[nodiscard]] std::size_t tileIndex(TilePos tile) const noexcept;

        std::int32_t m_width = 0;
        std::int32_t m_height = 0;
        FogMode m_mode = FogMode::Classic;
        std::array<std::uint8_t, kMaxPlayers> m_handGroup{};
        std::vector<std::vector<std::uint8_t>> m_explored; // per group, a bit per tile; empty = none
        std::vector<FogSource> m_unitSources;              // by ascending slot
        std::vector<FogSource> m_houseSources;             // by ascending slot
        // Derived, never saved or hashed.
        std::vector<std::vector<std::uint16_t>> m_viewers; // per group, dynamic only; empty = none
        std::vector<FogSource> m_scratch;
        std::vector<std::uint8_t> m_occupied; // by house slot: an own unit is inside; scratch of update()
        std::vector<std::vector<Offset>> m_unitStamps; // by radius
        std::vector<HouseStamp> m_houseStamps;
    };

}
