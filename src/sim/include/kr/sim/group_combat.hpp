#pragma once

namespace kr::sim {

    class World;
    struct Group;
    struct Unit;

    // The fight predicates of ADR-0011 pkt 1 and 11 (combat.md E12), derived from the actions, never saved.

    // KaM Remake InFight without civilians: a FightAction against a warrior that is neither dying nor gone.
    [[nodiscard]] bool memberInFight(const World& world, const Unit& unit) noexcept;
    // Some member is in a fight: melee takes no order (acceptsGroupOrder) and skips its order check.
    [[nodiscard]] bool groupInFight(const World& world, const Group& group) noexcept;
    // Every member is in a fight: only then does a ranged group skip its order check.
    [[nodiscard]] bool allMembersInFight(const World& world, const Group& group) noexcept;
    // The group's flag bearer shoots (isRangedUnit).
    [[nodiscard]] bool isRangedGroup(const World& world, const Group& group) noexcept;

}
