#include <kr/sim/unit_kind.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <variant>
#include <vector>

namespace kr::sim {

    void World::hit(EntityId<Unit> id, std::uint16_t amount, std::uint8_t hand) {
        Unit* unit = m_units.get(id);
        if (unit == nullptr || !m_units.isAlive(id)) {
            return;
        }
        if (unit->hitPoints >= m_unitDefinitions.stats[static_cast<std::size_t>(unit->type)].hitPoints) {
            unit->hpRegenFrom = m_tick;
        }
        unit->hitPoints =
            static_cast<std::int16_t>(std::max<std::int32_t>(std::int32_t{unit->hitPoints} - amount, 0));
        if (unit->hitPoints == 0 && !isDeadOrDying(*unit)) {
            kill(id, hand);
        }
    }

    void World::kill(EntityId<Unit> id, std::uint8_t hand) {
        Unit* unit = m_units.get(id);
        if (unit == nullptr || !m_units.isAlive(id) || isDeadOrDying(*unit)) {
            return;
        }
        // Before the group's GroupDied, and on the tile the corpse will hold.
        m_events.emplace_back(UnitDied{
            .unit = id, .type = unit->type, .owner = unit->owner, .killerHand = hand, .tile = unit->next});
        // The count drops at the death tick, not when the corpse goes (ST3); vanish() skips the dead.
        if (unit->owner < kMaxPlayers) {
            HandStats& owner = m_handStats[unit->owner];
            --owner.units[static_cast<std::size_t>(unit->type)].quantity;
            ++(isWarrior(*this, *unit) ? owner.warriorsLost : owner.citizensLost);
            // G5 U1, U3: any hand's kill counts, its own and an ally's too; an animal is no hand's unit.
            if (hand < kMaxPlayers) {
                ++m_handStats[hand].unitsKilled;
            }
        }
        if (!unit->group.empty()) {
            leaveGroup(id, *unit);
        }
        // In the Dying tick, not at vanish, so the house sees no dying worker (W6).
        releaseWorker(id);
        // Before any branch below overwrites the task (L22).
        dropDelivery(*unit);
        // S4: death on the way reopens the plan.
        dropBuild(id);
        dropFoodDemand(id);
        // I9: the inn slot is free again.
        releaseInnSlot(id, *unit);
        if (isAnimal(*unit)) {
            unit->action = StayAction{.ticksLeft = 0, .locked = true};
            unit->task = VanishTask{};
        } else if (unit->exchanging) {
            // The exchange step is the partner's too, so it ends first (ADR-0011 pkt 10).
            unit->task = DieTask{.phase = DiePhase::PendingExchange, .startTick = 0};
        } else {
            startDying(id, *unit);
        }
    }

    void World::regenerateHitPoints() noexcept {
        const std::uint32_t pace = m_unitDefinitions.combat.hitPoints.restorePace;
        if (pace == 0) {
            return;
        }
        m_units.forEachAlive([&](EntityId<Unit> /*id*/, Unit& unit) {
            if (isDeadOrDying(unit) || m_tick <= unit.hpRegenFrom ||
                (m_tick - unit.hpRegenFrom) % pace != 0) {
                return;
            }
            if (unit.hitPoints < m_unitDefinitions.stats[static_cast<std::size_t>(unit.type)].hitPoints) {
                ++unit.hitPoints;
            }
        });
    }

    std::uint32_t World::dieTicks(const Unit& unit) const noexcept {
        const auto index = static_cast<std::size_t>(unit.type);
        const std::vector<data::UnitCombatTraits>& traits = m_unitDefinitions.combatTraits;
        return index < traits.size() ? traits[index].dieCount[static_cast<std::size_t>(unit.direction)] : 0U;
    }

    void World::startDying(EntityId<Unit> id, Unit& unit) {
        // Closed by the task, not by the stay's count. The Die loop starts at its first frame and advances
        // from the next tick (ADR-0011 pkt 10).
        releaseFightVertex(unit);
        // The corpse no longer moves (updateUnit), so a step already at its end is ended here: the body lies
        // on the tile it reached, standing, rather than on a finished step nothing would close.
        if (unit.stepTotal > 0 && unit.step == unit.stepTotal) {
            completeStep(unit);
        }
        unit.action =
            StayAction{.ticksLeft = 0, .locked = true, .anim = data::UnitAction::Die, .animate = true};
        unit.task = DieTask{.phase = DiePhase::Animating, .startTick = m_tick};
        unit.animStep = 0;
        if (dieTicks(unit) == 0) {
            removeUnit(id, unit);
        }
    }

    bool World::updateDying(EntityId<Unit> id, Unit& unit) {
        const DieTask& die = std::get<DieTask>(unit.task);
        if (die.phase == DiePhase::PendingExchange) {
            if (unit.stepTotal > 0 && unit.step == unit.stepTotal) {
                completeStep(unit);
            }
            if (unit.exchanging) {
                return true; // the walk carries on with the exchange step
            }
            startDying(id, unit);
            return false;
        }
        // Nothing in the tick the death started, whatever the slot of the killer (ADR-0011 pkt 10).
        if (m_tick == die.startTick) {
            return false;
        }
        // The corpse frees its tile in its own update, like vanish().
        if (m_tick - die.startTick >= dieTicks(unit)) {
            removeUnit(id, unit);
            return false;
        }
        return true;
    }

    void World::dropDelivery(const Unit& unit) {
        // The record closes and its reservations go back; a piece the carrier holds is lost (L22).
        if (const auto* task = std::get_if<DeliverTask>(&unit.task); task != nullptr) {
            static_cast<void>(closeDelivery(task->delivery));
        }
    }

    void World::removeUnit(EntityId<Unit> id, const Unit& unit) {
        // A unit removed without dying (evicted from a destroyed house with no room around).
        releaseWorker(id);
        dropDelivery(unit);
        dropBuild(id);
        dropFoodDemand(id);
        releaseInnSlot(id, unit);
        m_events.emplace_back(
            UnitRemoved{.unit = id, .type = unit.type, .owner = unit.owner, .tile = unit.next});
        vanish(id, unit);
    }

    void World::leaveGroup(EntityId<Unit> id, Unit& unit) {
        const EntityId<Group> groupId = unit.group;
        unit.group = {};
        Group* group = m_groups.get(groupId);
        if (group == nullptr) {
            return;
        }
        std::vector<EntityId<Unit>>& members = group->members;
        const auto found = std::ranges::find(members, id);
        if (found == members.end()) {
            return;
        }
        const bool bearer = found == members.begin();
        members.erase(found);
        if (members.empty()) {
            m_events.emplace_back(GroupDied{.group = groupId, .owner = group->owner});
            static_cast<void>(m_groups.kill(groupId));
            return;
        }
        if (bearer) {
            // The member nearest to where the bearer fell, by squared tile distance, takes the flag; the
            // lowest index wins a tie (combat-tiebreaks.md Q1).
            const TilePos at = unit.logicalTile();
            std::optional<std::size_t> nearest;
            std::int64_t best = 0;
            for (std::size_t i = 0; i < members.size(); ++i) {
                const Unit* member = m_units.get(members[i]);
                if (member == nullptr || isDeadOrDying(*member)) {
                    continue;
                }
                const TilePos tile = member->logicalTile();
                const std::int64_t dx = std::int64_t{tile.x} - at.x;
                const std::int64_t dy = std::int64_t{tile.y} - at.y;
                if (!nearest || dx * dx + dy * dy < best) {
                    nearest = i;
                    best = dx * dx + dy * dy;
                }
            }
            if (nearest) {
                std::swap(members.front(), members[*nearest]);
            }
        }
        clampUnitsPerRow(*group);
        if (repeatAfterMemberDied(groupOrderContext(groupId))) {
            // KaM Remake OrderRepeat(False) (S21): both orders reassign the slots.
            orderRepeat(*group, false);
        } else {
            static_cast<void>(assignGroupSlots(*group, m_unitDefinitions.group));
        }
    }

}
