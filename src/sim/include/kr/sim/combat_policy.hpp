#pragma once

#include <kr/sim/direction.hpp>

#include <cstdint>

namespace kr::data {
    struct RangedUnitRules;
}

namespace kr::sim {

    class World;
    struct Unit;

    // How one hand sees another (ADR-0011 pkt 3). KaM Remake has no neutral relation.
    enum class Alliance : std::uint8_t { Ally, Enemy };

    // The soft combat rules (ADR-0011 pkt 16): one function per rule, which World's combat hooks only call.

    // Whether a unit of `owner` treats units of `other` as enemies: `owner`'s view, which `other`'s need not
    // match (World::alliance). Animals (kNatureOwner) are never anyone's enemy and have none, whatever the
    // matrix says (combat-alliances.md §4).
    [[nodiscard]] bool isEnemy(const World& world, std::uint8_t owner, std::uint8_t other) noexcept;

    // Whether `hand` sees `tile` without fog. Always true until the fog ADR (Q8). Called only from this
    // policy.
    [[nodiscard]] bool fullyRevealed(const World& world, std::uint8_t hand, TilePos tile) noexcept;

    // Whether `unit` can be targeted at all: not inside a house (economy-g1-production.md W6). Called only
    // from this policy.
    [[nodiscard]] bool isVisible(const Unit& unit) noexcept;

    // Whether a landing shot cannot hit `unit`: an animal or the dead or dying. As in KaM Remake, the
    // hit-test still picks such a unit as the nearest and rolls for it, so it takes the shot from a unit
    // nearby and the shot falls through to the house under it.
    [[nodiscard]] bool projectileCannotHit(const Unit& unit) noexcept;

    // Whether `unit` may start a fight on its own (S1, S2, a victim's call for help, S13). Always true, as in
    // KaM Remake r16397; the forced-fight deviation candidate changes only this and acceptsGroupOrder().
    [[nodiscard]] bool mayAutoEngage(const Unit& unit) noexcept;

    struct GroupOrderContext;
    // S21: whether a group that lost a member repeats its order to close the gap (KaM Remake
    // OrderRepeat(False)); only outside a fight, which keeps the formation where the fight put it.
    [[nodiscard]] bool repeatAfterMemberDied(const GroupOrderContext& context) noexcept;

    // Whether a member of a group attacking a live enemy house, without an attack of its own and with no
    // order pending, takes the attack again in the group's check. Never, as in KaM Remake: the member stands
    // idle under the live order.
    [[nodiscard]] bool houseAttackRetry(const World& world, const Unit& unit) noexcept;

    // Whether `unit`'s type shoots (UnitGroupType::Ranged), for the rules that treat archers apart.
    [[nodiscard]] bool isRangedUnit(const World& world, const Unit& unit) noexcept;

    // The ranged data of `unit`'s type, shared by the fight and the house attack; null for a type without
    // it, which has nothing to shoot.
    [[nodiscard]] const data::RangedUnitRules* rangedRulesOf(const World& world, const Unit& unit) noexcept;

    // The Work loop of `unit` by its current facing, at least 1: a ranged unit turning to a new target may
    // change it.
    [[nodiscard]] std::uint32_t fightCycle(const World& world, const Unit& unit) noexcept;

    // The reload of a house attack's shot, fightCycle() - firingStep kept in a byte as in KaM Remake, so it
    // wraps when the Work loop is shorter than the firing step.
    [[nodiscard]] std::uint32_t rangedHouseCycle(const World& world, const Unit& unit,
                                                 const data::RangedUnitRules& rules) noexcept;

    // S4, S5, S18: whether `unit` may leave its action for a fight or an order. A locked action (today
    // Unit::isBusy) holds a melee unit until the fight ends by itself; a ranged one also leaves it for a
    // forced order. The storm's run stays locked throughout (S18), so it needs no case of its own.
    [[nodiscard]] bool canInterruptAction(const World& world, const Unit& unit, bool forced) noexcept;

    // S9: a ranged unit searches only while idle (an unlocked stay) and facing its order's direction. A unit
    // without a member order, or with one that names no facing (faceAny, after an attack or a storm), has
    // KaM Remake's dirNA there and may face anywhere.
    [[nodiscard]] bool rangedMaySearch(const Unit& unit) noexcept;

    // S14: no fight across a diagonal a unit could not step: from `from` to `target`'s next tile and, when
    // that differs, to its logicalTile(), each checked only when it is a diagonal neighbour of `from`
    // (canStepDiagonal and a vertex free of the other diagonal).
    [[nodiscard]] bool canFightDiagonal(const World& world, TilePos from, const Unit& target) noexcept;

    // S8: the target is drawn at random among the candidates, never the nearest one. A constant, not a
    // combat.json parameter: findEnemy has no nearest-target branch.
    inline constexpr bool kRandomTargets = true;

    // S11: radius x100 within which an AI's idle melee units attack enemies passing by. 0 (off) until the
    // AI ADR, which gives AI hands DetectRules::passingByRange100.
    [[nodiscard]] std::uint16_t passingByRange100(const World& world, std::uint8_t hand) noexcept;

}
