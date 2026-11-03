#include <kr/sim/combat_policy.hpp>
#include <kr/sim/group_combat.hpp>
#include <kr/sim/group_order_gate.hpp>
#include <kr/sim/unit.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace kr::sim {

    bool isEnemy(const World& world, std::uint8_t owner, std::uint8_t other) noexcept {
        // KaM Remake checks animals before the matrix: they have no row in it.
        if (owner == kNatureOwner || other == kNatureOwner) {
            return false;
        }
        return world.alliance(owner, other) == Alliance::Enemy;
    }

    bool fullyRevealed(const World& /*world*/, std::uint8_t /*hand*/, TilePos /*tile*/) noexcept {
        return true;
    }

    bool isVisible(const Unit& unit) noexcept {
        return !unit.insideHouse;
    }

    bool projectileHitTestSkips(const Unit& unit) noexcept {
        return unit.owner == kNatureOwner || isDeadOrDying(unit);
    }

    bool mayAutoEngage(const Unit& /*unit*/) noexcept {
        return true;
    }

    bool repeatAfterMemberDied(const GroupOrderContext& context) noexcept {
        return !context.inFight;
    }

    bool houseAttackRetry(const World& world, const Unit& unit) noexcept {
        return !memberInFight(world, unit);
    }

    bool isRangedUnit(const World& world, const Unit& unit) noexcept {
        const auto& types = world.unitDefinitions().types.types;
        const auto index = static_cast<std::size_t>(unit.type);
        return index < types.size() && types[index].groupType == data::UnitGroupType::Ranged;
    }

    const data::RangedUnitRules* rangedRulesOf(const World& world, const Unit& unit) noexcept {
        const std::vector<data::RangedUnitRules>& types = world.unitDefinitions().combat.ranged.types;
        const auto rules =
            std::ranges::find(types, static_cast<std::uint8_t>(unit.type), &data::RangedUnitRules::unitType);
        return rules == types.end() ? nullptr : &*rules;
    }

    std::uint32_t fightCycle(const World& world, const Unit& unit) noexcept {
        const auto index = static_cast<std::size_t>(unit.type);
        const std::vector<data::UnitCombatTraits>& traits = world.unitDefinitions().combatTraits;
        const std::uint32_t workCount =
            index < traits.size() ? traits[index].workCount[static_cast<std::size_t>(unit.direction)] : 0U;
        return std::max(workCount, 1U);
    }

    std::uint32_t rangedHouseCycle(const World& world, const Unit& unit,
                                   const data::RangedUnitRules& rules) noexcept {
        const std::uint32_t cycle = fightCycle(world, unit);
        return cycle > rules.firingStep ? cycle - rules.firingStep : 0U;
    }

    bool canInterruptAction(const World& world, const Unit& unit, bool forced) noexcept {
        // An abandoned walk is not locked, but holds its step until it ends (combat.md E14).
        if (std::holds_alternative<AbandonWalkAction>(unit.action)) {
            return !unit.isStepping();
        }
        // A house attack's stays are locked for passers only; an enemy or a new order still ends them
        // (ADR-0011 pkt 13).
        if (std::holds_alternative<StayAction>(unit.action)) {
            const auto* order = std::get_if<MemberOrderTask>(&unit.task);
            if (order != nullptr && order->current == MemberOrder::AttackHouse) {
                return true;
            }
        }
        return !unit.isBusy() || (forced && isRangedUnit(world, unit));
    }

    bool rangedMaySearch(const Unit& unit) noexcept {
        const auto* stay = std::get_if<StayAction>(&unit.action);
        if (stay == nullptr || stay->locked) {
            return false;
        }
        const auto* order = std::get_if<MemberOrderTask>(&unit.task);
        return order == nullptr || order->faceAny || order->faceDir == unit.direction;
    }

    bool canFightDiagonal(const World& world, TilePos from, const Unit& target) noexcept {
        const auto passes = [&world, from](TilePos to) {
            if (!areNeighbours(from, to) || from.x == to.x || from.y == to.y) {
                return true;
            }
            return world.passability().canStepDiagonal(from, to) &&
                   world.vertexOccupancy().canCross(from, to);
        };
        return passes(target.next) && passes(target.logicalTile());
    }

    std::uint16_t passingByRange100(const World& /*world*/, std::uint8_t /*hand*/) noexcept {
        return 0;
    }

}
