#include <kr/core/random.hpp>
#include <kr/sim/combat_detect.hpp>
#include <kr/sim/combat_policy.hpp>
#include <kr/sim/group_combat.hpp>
#include <kr/sim/movement_mode.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <variant>
#include <vector>

// The group in a fight (ADR-0011 pkt 11, combat.md E12, research combat-group.md §4): the offenders, their
// prune, the members' help and the fight predicates.

namespace kr::sim {

    namespace {

        // KaM Remake's TKMUnitWarrior: only warriors are offenders and only they make a member fight.
        bool isWarrior(const World& world, const Unit& unit) noexcept {
            const auto& types = world.unitDefinitions().types.types;
            const auto index = static_cast<std::size_t>(unit.type);
            return index < types.size() && types[index].kind == data::UnitKind::Warrior;
        }

        bool resolvesMemberInFight(const World& world, EntityId<Unit> id) noexcept {
            const Unit* unit = world.units().get(id);
            return unit != nullptr && memberInFight(world, *unit);
        }

        // KaM Remake OffendersPrune (G §4.4) with deviation #22: the dying and the allies always go; a melee
        // group with a melee offender also forgets every offender no member fights now (a ranged one) or no
        // member fights a unit of (a melee one's group). With no member in a fight that last rule waits for
        // the second such check in a row. True when the prune removed the last offender.
        bool pruneOffenders(const World& world, Group& group) {
            const Pool<Unit>& units = world.units();
            const auto rangedOffender = [&](EntityId<Unit> id) {
                const Unit* unit = units.get(id);
                return unit != nullptr && isRangedUnit(world, *unit);
            };
            const auto meleeOffender = [&](EntityId<Unit> id) {
                const Unit* unit = units.get(id);
                return unit != nullptr && !isRangedUnit(world, *unit);
            };
            // Decided on the whole list, the dying included, as in KaM Remake.
            bool forgetMinors =
                !isRangedGroup(world, group) && std::ranges::any_of(group.offenders, meleeOffender);
            // In member order, so the result never depends on where the units lie in memory.
            std::vector<EntityId<Unit>> keptRanged;
            std::vector<EntityId<Group>> keptGroups;
            if (forgetMinors) {
                for (const EntityId<Unit> member : group.members) {
                    const Unit* unit = units.get(member);
                    if (unit == nullptr || !memberInFight(world, *unit)) {
                        continue;
                    }
                    const EntityId<Unit> opponent = std::get<FightAction>(unit->action).opponent;
                    if (rangedOffender(opponent)) {
                        keptRanged.push_back(opponent);
                    }
                    keptGroups.push_back(units.get(opponent)->group);
                }
            }
            const bool hadOffenders = !group.offenders.empty();
            // Stable, as the order of the offenders decides the ranged help.
            std::erase_if(group.offenders, [&](EntityId<Unit> id) {
                const Unit* offender = units.get(id);
                return offender == nullptr || !units.isAlive(id) || isDeadOrDying(*offender) ||
                       !isEnemy(world, group.owner, offender->owner);
            });
            if (forgetMinors && keptGroups.empty() && !group.offenders.empty()) {
                // #22: the first check without a fighting member keeps the minors; the second forgets them.
                group.pruneGrace = !group.pruneGrace;
                forgetMinors = !group.pruneGrace;
            } else {
                group.pruneGrace = false;
            }
            if (forgetMinors) {
                std::erase_if(group.offenders, [&](EntityId<Unit> id) {
                    const Unit& offender = *units.get(id);
                    if (isRangedUnit(world, offender)) {
                        return std::ranges::find(keptRanged, id) == keptRanged.end();
                    }
                    return std::ranges::find(keptGroups, offender.group) == keptGroups.end();
                });
            }
            return hadOffenders && group.offenders.empty();
        }

    }

    bool memberInFight(const World& world, const Unit& unit) noexcept {
        const auto* fight = std::get_if<FightAction>(&unit.action);
        if (fight == nullptr) {
            return false;
        }
        const Unit* opponent = world.units().get(fight->opponent);
        return opponent != nullptr && world.units().isAlive(fight->opponent) && isWarrior(world, *opponent) &&
               !isDeadOrDying(*opponent);
    }

    bool groupInFight(const World& world, const Group& group) noexcept {
        return std::ranges::any_of(group.members,
                                   [&](EntityId<Unit> id) { return resolvesMemberInFight(world, id); });
    }

    bool allMembersInFight(const World& world, const Group& group) noexcept {
        return std::ranges::all_of(group.members,
                                   [&](EntityId<Unit> id) { return resolvesMemberInFight(world, id); });
    }

    bool isRangedGroup(const World& world, const Group& group) noexcept {
        const Unit* leader = group.members.empty() ? nullptr : world.units().get(group.members.front());
        return leader != nullptr && isRangedUnit(world, *leader);
    }

    void World::notePickedFight(const Unit& unit, EntityId<Unit> enemyId) {
        Group* group = m_groups.get(unit.group);
        const Unit* enemy = m_units.get(enemyId);
        if (group == nullptr || enemy == nullptr || !isWarrior(*this, *enemy) ||
            group->offenders.size() >= Group::kMaxOffenders ||
            std::ranges::find(group->offenders, enemyId) != group->offenders.end()) {
            return;
        }
        group->offenders.push_back(enemyId);
    }

    void World::checkForFight(Group& group, core::RandomStream& combat) {
        if (pruneOffenders(*this, group)) {
            orderRepeat(group, true);
        }
        // ADR-0013 pkt 8: a Flow member takes no member order, so the help has none to give.
        if (group.offenders.empty() || isFlowMode(m_movementMode)) {
            return;
        }
        // KaM Remake CheckForFight (G §4.5), member by member, each not in a fight. Ranged: a Fight with
        // every offender in range in turn, so the last one in the list wins; none ordered while no member
        // fights forgets the offenders. Melee: a walk next to the offender it already attacks, else to a
        // random one.
        const bool ranged = isRangedGroup(*this, group);
        bool ordered = false;
        for (const EntityId<Unit> member : group.members) {
            Unit* unit = m_units.get(member);
            if (unit == nullptr || memberInFight(*this, *unit)) {
                continue;
            }
            const auto* previous = std::get_if<MemberOrderTask>(&unit->task);
            EntityId<Unit> offender = previous != nullptr ? previous->attackingUnit : EntityId<Unit>{};
            if (ranged) {
                offender = {};
                for (const EntityId<Unit> candidate : group.offenders) {
                    if (withinRangedRange(*this, *unit, m_units.get(candidate)->logicalTile())) {
                        offender = candidate;
                    }
                }
                if (offender.empty()) {
                    continue;
                }
                ordered = true;
            } else if (std::ranges::find(group.offenders, offender) == group.offenders.end()) {
                const auto count = static_cast<std::int32_t>(group.offenders.size());
                offender = group.offenders[static_cast<std::size_t>(combat.below(count))];
            }
            if (previous == nullptr) {
                // A member that never had an order: it stands where it was placed, facing the group's way.
                MemberOrderTask placed;
                placed.orderTile = unit->next;
                placed.faceDir = group.direction;
                unit->task = std::move(placed);
            }
            auto& order = std::get<MemberOrderTask>(unit->task);
            order.pending = ranged ? PendingOrder::Fight : PendingOrder::Walk;
            order.attackingUnit = offender;
            order.departTick = 0;
            if (!ranged) {
                order.orderTile = m_units.get(offender)->next;
                order.exact = false;
                order.forced = true;
            }
        }
        if (ranged && !ordered && !groupInFight(*this, group)) {
            group.offenders.clear();
            orderRepeat(group, true);
        }
    }

}
