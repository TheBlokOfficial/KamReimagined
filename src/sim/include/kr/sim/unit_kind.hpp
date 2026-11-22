#pragma once

namespace kr::sim {

    class World;
    struct Unit;

    // The unit's kind (data::UnitKind) read from its type, so the rules ask one place. An animal is told by
    // its owner instead (isAnimal in unit.hpp), which needs no type table. A type outside the table is
    // neither kind.

    // Whether `unit`'s type is a warrior (KaM Remake's TKMUnitWarrior): the only offenders and group members.
    [[nodiscard]] bool isWarrior(const World& world, const Unit& unit) noexcept;

    // Whether `unit`'s type is a citizen: a serf, a builder, a worker or a recruit.
    [[nodiscard]] bool isCitizen(const World& world, const Unit& unit) noexcept;

}
