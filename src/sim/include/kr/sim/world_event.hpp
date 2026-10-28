#pragma once

#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/unit.hpp>

#include <cstdint>
#include <variant>

namespace kr::sim {

    struct Group;

    // Events of one tick for the presentation (ADR-0011 pkt 15): output, not state, so never saved or hashed.
    // Alternatives are only appended, so consumers keep their indices.

    // A unit started dying, animals included; `tile` is the one its corpse holds.
    struct UnitDied {
        EntityId<Unit> unit;
        UnitType type{};
        std::uint8_t owner = 0;
        std::uint8_t killerHand = 0;
        TilePos tile;

        friend bool operator==(const UnitDied&, const UnitDied&) = default;
    };
    // A unit released its slot and tile: a corpse closed or an animal vanished.
    struct UnitRemoved {
        EntityId<Unit> unit;
        UnitType type{};
        std::uint8_t owner = 0;
        TilePos tile;

        friend bool operator==(const UnitRemoved&, const UnitRemoved&) = default;
    };
    // The last member of a group died; the id still resolves until the end of the tick.
    struct GroupDied {
        EntityId<Group> group;
        std::uint8_t owner = 0;

        friend bool operator==(const GroupDied&, const GroupDied&) = default;
    };
    // A melee strike, hit or miss (ADR-0011 pkt 5); `tile` is the attacker's.
    struct MeleeStrike {
        EntityId<Unit> attacker;
        bool hit = false;
        TilePos tile;

        friend bool operator==(const MeleeStrike&, const MeleeStrike&) = default;
    };
    // A ranged unit reached the aim sound step of its cycle (ADR-0011 pkt 6).
    struct RangedAim {
        EntityId<Unit> unit;
        UnitType type{};

        friend bool operator==(const RangedAim&, const RangedAim&) = default;
    };
    // A ranged group's attack order found no route to its station and ended (deviation #17).
    struct RangedAttackNoRoute {
        EntityId<Group> group;
        std::uint8_t owner = 0;

        friend bool operator==(const RangedAttackNoRoute&, const RangedAttackNoRoute&) = default;
    };
    using WorldEvent =
        std::variant<UnitDied, UnitRemoved, GroupDied, MeleeStrike, RangedAim, RangedAttackNoRoute>;

}
