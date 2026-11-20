#include "footprint_pos.hpp"

#include <kr/sim/combat_detect.hpp>
#include <kr/sim/combat_fight.hpp>
#include <kr/sim/combat_policy.hpp>
#include <kr/sim/house_cells.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <variant>

// A member's attack on a house, phase by phase (KaM Remake TKMTaskAttackHouse, ADR-0011 pkt 13, combat.md
// E14). Melee: phase 0 marches to the house; 1 checks the reach; 2 swings; 4 strikes and recovers, then 2
// again; melee has no phase 3. Shooters: updateRangedHouseAttack.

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

        [[nodiscard]] bool closer(std::int64_t distance2, std::int32_t range100) noexcept {
            return 10000 * distance2 < static_cast<std::int64_t>(range100) * range100;
        }

        [[nodiscard]] PositionF centreOf(TilePos tile) noexcept {
            return {.x = core::Fixed::fromInt(tile.x), .y = core::Fixed::fromInt(tile.y)};
        }

    }

    void World::updateHouseAttack(EntityId<Unit> id, Unit& unit, core::RandomStream& combat) {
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
        const bool ranged = isRangedUnit(*this, unit);
        const std::int32_t reach100 =
            ranged ? m_unitDefinitions.combat.ranged.maxRange100 : rules.meleeReach100;
        // KaM Remake re-plans a march to a house now and then, as its goal cell may be taken by a mate.
        if (auto* walk = std::get_if<WalkAction>(&unit.action)) {
            if (order->houseAttackPhase == 0 && walk->house == order->targetHouse && !unit.isStepping() &&
                walk->status == InteractionStatus::None && walk->flags == 0 &&
                m_tick - order->houseAttackTick >= retry && walkUnitTo(id, order->targetHouse, reach100)) {
                order->houseAttackTick = m_tick;
            }
            return;
        }
        // A phase runs once the previous one's stay is over.
        const auto* stay = std::get_if<StayAction>(&unit.action);
        if (stay == nullptr || stay->ticksLeft != 0 || stay->locked || unit.isStepping()) {
            return;
        }
        if (ranged) {
            updateRangedHouseAttack(id, unit, *order, *house, combat);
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

    // H §2.2: 0 marches into the band; 1 checks it and aims; 2 (and the slinger's 3) draws; 4 shoots and
    // reloads, then 1 again without a march.
    void World::updateRangedHouseAttack(EntityId<Unit> id, Unit& unit, MemberOrderTask& order,
                                        const House& house, core::RandomStream& combat) {
        const data::RangedRules& band = m_unitDefinitions.combat.ranged;
        const data::RangedUnitRules* rules = rangedRulesOf(*this, unit);
        if (rules == nullptr) {
            order.endHouseAttack();
            return;
        }
        const data::HouseTypeDefinition& type = m_houseTypes.types[house.type];
        const std::int64_t distance2 =
            nearestCellDistance2(unit.tile, houseCells(type.plan, {house.x, house.y}));
        const bool due = m_tick == order.houseAttackTick ||
                         m_tick - order.houseAttackTick >= m_unitDefinitions.walk.attackHouseRetry;
        switch (order.houseAttackPhase) {
        case 0:
            if (closer(distance2, band.minRange100)) {
                // #19: away to the band; without a route KaM Remake's stay, which ends the attack.
                if (due && walkUnitToHouseBand(id, order.targetHouse, band.minRange100, band.maxRange100)) {
                    order.houseAttackTick = m_tick;
                    return;
                }
                unit.action = attackStay(m_unitDefinitions.combat.houseAttack.rangedTooCloseStay);
                unit.animStep = 0;
                order.endHouseAttack();
                return;
            }
            // A march over that fell short ends the attack in phase 1's band check.
            if (!within(distance2, band.maxRange100) && due &&
                walkUnitTo(id, order.targetHouse, band.maxRange100)) {
                order.houseAttackTick = m_tick;
                return;
            }
            unit.action = attackStay(0);
            unit.animStep = 0;
            order.houseAttackPhase = 1;
            break;
        case 1: {
            if (closer(distance2, band.minRange100) || !within(distance2, band.maxRange100)) {
                order.endHouseAttack();
                return;
            }
            // ADR-0011 pkt 6: the reload counts from the last shot, fights included, so leaving one for the
            // house does not shoot faster.
            std::uint32_t delay =
                rules->aimMin +
                static_cast<std::uint32_t>(combat.below(std::max<std::int32_t>(rules->aimRandom, 1)));
            const std::uint32_t cycle = rangedHouseCycle(*this, unit, *rules);
            const std::uint32_t sinceShot = m_tick - unit.lastShotTick;
            if (unit.lastShotTick != 0 && sinceShot < cycle) {
                delay += cycle - sinceShot;
            }
            const TilePos entrance = toTilePos(data::entranceTile(type, house.x, house.y));
            unit.direction = directionTowards(centreOf(unit.tile), centreOf(entrance), unit.direction);
            // The aim holds frame 0, as in a fight.
            StayAction aim = attackStay(static_cast<std::uint16_t>(
                std::min<std::uint32_t>(delay, std::numeric_limits<std::uint16_t>::max())));
            aim.animate = false;
            unit.action = aim;
            unit.animStep = 0;
            if (rules->aimSoundStep == 0) {
                m_events.emplace_back(RangedAim{.unit = id, .type = unit.type});
            }
            order.houseAttackPhase = 2;
            break;
        }
        case 2: {
            // The slinger's sound splits its draw in two (#24's phase 3).
            const bool split = rules->aimSoundStep > 0 && rules->aimSoundStep < rules->firingStep;
            unit.action = attackStay(split ? rules->aimSoundStep : rules->firingStep);
            unit.animStep = 0;
            order.houseAttackPhase = static_cast<std::uint8_t>(split ? 3 : 4);
            break;
        }
        case 3:
            m_events.emplace_back(RangedAim{.unit = id, .type = unit.type});
            unit.action = attackStay(static_cast<std::uint16_t>(rules->firingStep - rules->aimSoundStep));
            order.houseAttackPhase = 4;
            break;
        default:
            // A shot that cannot fly still ends the cycle (ADR-0011 pkt 1).
            static_cast<void>(fireProjectile(id, order.targetHouse, rules->projectile));
            unit.lastShotTick = m_tick;
            unit.action = attackStay(static_cast<std::uint16_t>(std::min<std::uint32_t>(
                rangedHouseCycle(*this, unit, *rules), std::numeric_limits<std::uint16_t>::max())));
            unit.animStep = rules->firingStep;
            order.houseAttackPhase = 1;
            break;
        }
        order.houseAttackTick = m_tick;
    }

}
