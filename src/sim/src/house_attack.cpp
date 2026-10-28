#include <kr/sim/combat_detect.hpp>
#include <kr/sim/combat_fight.hpp>
#include <kr/sim/house_cells.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <variant>

// A member's melee attack on a house, phase by phase (KaM Remake TKMTaskAttackHouse, ADR-0011 pkt 13,
// combat.md E14). Phase 0 marches to the house; 1 checks the reach; 2 swings; 4 strikes and recovers, then
// 2 again. Melee has no phase 3.

namespace kr::sim {

    namespace {

        // ADR-0011 pkt 13: every stay of the attack lasts max(N, 1) ticks, since 0 means no limit; locked,
        // so passers wait instead of pushing.
        [[nodiscard]] StayAction attackStay(std::uint16_t ticks) noexcept {
            return StayAction{.ticksLeft = std::max<std::uint16_t>(ticks, 1),
                              .locked = true,
                              .anim = data::UnitAction::Work,
                              .animate = true};
        }

        [[nodiscard]] bool within(std::int64_t distance2, std::int32_t range100) noexcept {
            return 10000 * distance2 <= static_cast<std::int64_t>(range100) * range100;
        }

    }

    void World::updateHouseAttack(EntityId<Unit> id, Unit& unit) {
        auto* order = std::get_if<MemberOrderTask>(&unit.task);
        if (order == nullptr || order->current != MemberOrder::AttackHouse) {
            return;
        }
        const House* house = m_houses.get(order->targetHouse);
        if (house == nullptr || !m_houses.isAlive(order->targetHouse)) {
            order->endHouseAttack();
            return;
        }
        const data::HouseAttackRules& rules = m_unitDefinitions.combat.houseAttack;
        const std::uint32_t retry = m_unitDefinitions.walk.attackHouseRetry;
        // KaM Remake re-plans a march to a house now and then, as its goal cell may be taken by a mate.
        if (auto* walk = std::get_if<WalkAction>(&unit.action)) {
            if (order->houseAttackPhase == 0 && walk->house == order->targetHouse && !unit.isStepping() &&
                walk->status == InteractionStatus::None && walk->flags == 0 &&
                m_tick - order->houseAttackTick >= retry &&
                walkUnitTo(id, order->targetHouse, rules.meleeReach100)) {
                order->houseAttackTick = m_tick;
            }
            return;
        }
        // A phase runs once the previous one's stay is over.
        const auto* stay = std::get_if<StayAction>(&unit.action);
        if (stay == nullptr || stay->ticksLeft != 0 || stay->locked || unit.isStepping()) {
            return;
        }
        const HouseCells cells = houseCells(m_houseTypes.types[house->type].plan, {house->x, house->y});
        const std::int64_t distance2 = nearestCellDistance2(unit.tile, cells);
        switch (order->houseAttackPhase) {
        case 0:
            if (!within(distance2, rules.meleeReach100)) {
                // The march starts in the tick of the order and again after each retry; a march over that
                // fell short ends the attack in the reach check below.
                if ((m_tick == order->houseAttackTick || m_tick - order->houseAttackTick >= retry) &&
                    walkUnitTo(id, order->targetHouse, rules.meleeReach100)) {
                    order->houseAttackTick = m_tick;
                    return;
                }
                if (!within(distance2, rules.meleeCheck100)) {
                    order->endHouseAttack();
                    return;
                }
            }
            // H §2.1: a one-tick pause facing the nearest cell, unless the unit stands on one.
            if (distance2 > 0) {
                TilePos nearest = unit.tile;
                std::int64_t best = std::numeric_limits<std::int64_t>::max();
                for (std::size_t i = 0; i < cells.count; ++i) {
                    const std::int64_t dx = cells.tiles[i].x - unit.tile.x;
                    const std::int64_t dy = cells.tiles[i].y - unit.tile.y;
                    if (dx * dx + dy * dy < best) {
                        best = dx * dx + dy * dy;
                        nearest = cells.tiles[i];
                    }
                }
                unit.direction = directionTowards(
                    {.x = core::Fixed::fromInt(unit.tile.x), .y = core::Fixed::fromInt(unit.tile.y)},
                    {.x = core::Fixed::fromInt(nearest.x), .y = core::Fixed::fromInt(nearest.y)},
                    unit.direction);
            }
            unit.action = attackStay(0);
            unit.animStep = 0;
            order->houseAttackPhase = 1;
            break;
        case 1:
        case 4:
            unit.action = attackStay(rules.swingTicks);
            unit.animStep = 0;
            order->houseAttackPhase = 2;
            break;
        default: {
            // The stay first: a strike that destroys the house still ends in its recovery (H §2.1).
            unit.action = attackStay(rules.recoverTicks);
            unit.animStep = rules.recoverStartStep;
            order->houseAttackPhase = 4;
            order->houseAttackTick = m_tick;
            const EntityId<House> target = order->targetHouse;
            m_events.emplace_back(HouseStruck{.attacker = id, .house = target, .tile = unit.tile});
            damageHouse(target, rules.meleeDamage, unit.owner);
            return;
        }
        }
        order->houseAttackTick = m_tick;
    }

}
