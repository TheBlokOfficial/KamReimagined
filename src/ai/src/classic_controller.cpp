#include <kr/ai/classic_controller.hpp>
#include <kr/core/binary_stream.hpp>
#include <kr/sim/group.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/unit.hpp>
#include <kr/sim/world_event.hpp>

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

namespace kr::ai {

    namespace {

        // Version 4: each position's holder, whether it responds (S2c), then whether each attack has fired
        // (S3b); version 3 had no fired flags and is still read, version 2 no responding flags, version 1 no
        // state.
        constexpr std::uint32_t kStateVersion = 4;
        constexpr std::uint32_t kStateVersionNoAttacks = 3;
        // KaM Remake CheckAttacks stops after 11 passes, as an attack without a target could fire forever.
        constexpr int kAttackPasses = 11;
        constexpr std::size_t kIdBytes = 8;

        // What the fill pass reads of an own group, taken once per cycle.
        struct OwnGroup {
            sim::EntityId<sim::Group> id;
            std::uint32_t members = 0;
            std::uint8_t unitsPerRow = 1;
            bool idle = false;
            bool attacking = false;
        };

        bool isAttackOrder(sim::GroupOrder order) {
            return order == sim::GroupOrder::AttackUnit || order == sim::GroupOrder::AttackHouse;
        }

        OwnGroup* findGroup(std::vector<OwnGroup>& groups, sim::EntityId<sim::Group> id) {
            const auto found = std::ranges::find(groups, id, &OwnGroup::id);
            return found == groups.end() ? nullptr : &*found;
        }

        sim::TilePos positionTile(const data::AiDefencePosition& position) {
            return {position.x, position.y};
        }

        void walkToPosition(CommandSink& sink, sim::EntityId<sim::Group> group,
                            const data::AiDefencePosition& position) {
            static_cast<void>(sink.issue(
                sim::OrderGroupWalk{.group = group,
                                    .tile = positionTile(position),
                                    .direction = static_cast<sim::Direction>(position.direction)}));
        }

        // KaM Remake raises a group's units per row to TROUP_PARAM's when it takes or restocks a position and
        // never lowers it. The world clamps the row to the members, so a change it would clamp away is not
        // sent: the command also marks the formation manual and repeats the group's walk.
        void raiseFormation(CommandSink& sink, OwnGroup& group, std::uint32_t members,
                            std::uint16_t unitsPerRow) {
            const std::uint32_t target = std::min<std::uint32_t>({unitsPerRow, members, 255});
            if (target <= group.unitsPerRow) {
                return;
            }
            static_cast<void>(sink.issue(sim::OrderGroupFormation{
                .group = group.id, .rowDelta = static_cast<std::int16_t>(target - group.unitsPerRow)}));
            group.unitsPerRow = static_cast<std::uint8_t>(target);
        }

        // KaM Remake IsIdleToAI: no order, or a walk that is a halt, ends within 2 tiles or, for a holder
        // (`position` set), is the AI's walk to its position; not in a fight and no offenders left.
        bool idleToAi(const sim::PlayerView& view, sim::EntityId<sim::Group> id, const sim::Group& group,
                      sim::TilePos leader, std::optional<sim::TilePos> position) {
            bool idle = group.order == sim::GroupOrder::None;
            if (group.order == sim::GroupOrder::WalkTo) {
                idle =
                    group.orderKind == sim::GroupOrderKind::Halt ||
                    sim::diagLength100(leader, group.orderTile) < 200 ||
                    (position && group.orderKind == sim::GroupOrderKind::Ai && group.orderTile == *position);
            }
            return idle && !view.groupInFight(id) && group.offenders.empty();
        }

        std::int64_t distance2(sim::TilePos from, sim::TilePos to) {
            const std::int64_t dx = std::int64_t{from.x} - to.x;
            const std::int64_t dy = std::int64_t{from.y} - to.y;
            return dx * dx + dy * dy;
        }

        // KaM Remake GetClosestUnit: per hand the nearest by squared distance, the first in list order on a
        // tie; then the nearest of those, the lowest hand on a tie. Units inside a house are not visible.
        sim::EntityId<sim::Unit> closestEnemyUnit(const sim::PlayerView& view, sim::TilePos from) {
            std::array<std::optional<std::pair<sim::EntityId<sim::Unit>, std::int64_t>>, sim::kMaxPlayers>
                best;
            view.forEachKnownEnemyUnit([&](sim::EntityId<sim::Unit> id, const sim::Unit& unit) {
                if (unit.insideHouse || unit.owner >= sim::kMaxPlayers) {
                    return;
                }
                auto& hand = best[unit.owner];
                if (const std::int64_t distance = distance2(from, unit.tile);
                    !hand || distance < hand->second) {
                    hand.emplace(id, distance);
                }
            });
            std::optional<std::pair<sim::EntityId<sim::Unit>, std::int64_t>> closest;
            for (const auto& hand : best) {
                if (hand && (!closest || hand->second < closest->second)) {
                    closest = hand;
                }
            }
            return closest ? closest->first : sim::EntityId<sim::Unit>{};
        }

        // KaM Remake GetClosestHouse, any house type, sites included: per hand the nearest by squared
        // distance from its position, then of those the nearest by footprint cell, the lowest hand on a tie.
        sim::EntityId<sim::House> closestEnemyHouse(const sim::PlayerView& view, sim::TilePos from) {
            std::array<std::optional<std::pair<sim::EntityId<sim::House>, std::int64_t>>, sim::kMaxPlayers>
                best;
            view.forEachKnownEnemyHouse([&](sim::EntityId<sim::House> id, const sim::House& house) {
                auto& hand = best[house.owner];
                if (const std::int64_t distance = distance2(from, {house.x, house.y});
                    !hand || distance < hand->second) {
                    hand.emplace(id, distance);
                }
            });
            std::optional<std::pair<sim::EntityId<sim::House>, std::int64_t>> closest;
            for (const auto& hand : best) {
                const std::optional<std::int64_t> distance =
                    hand ? view.houseCellDistance2(hand->first, from) : std::nullopt;
                if (distance && (!closest || *distance < closest->second)) {
                    closest.emplace(hand->first, *distance);
                }
            }
            return closest ? closest->first : sim::EntityId<sim::House>{};
        }

    }

    ClassicController::ClassicController(data::AiSetup setup, data::AiTactics tactics)
        : m_setup(std::move(setup)), m_tactics(tactics), m_positionGroups(m_setup.defence.size()),
          m_responding(m_setup.defence.size(), false), m_fired(m_setup.attacks.size(), false) {
    }

    void ClassicController::update(const sim::PlayerView& view, CommandSink& sink) {
        // A new match updates first at tick 0; a later first update is a match loaded without this state.
        if (!m_started && view.tickCount() > 0) {
            for (std::size_t index = 0; index < m_fired.size(); ++index) {
                const data::AiAttack& attack = m_setup.attacks[index];
                if (attack.type == data::AiAttackType::Once && attack.counter <= view.tickCount()) {
                    m_fired[index] = true;
                }
            }
        }
        m_started = true;
        std::vector<sim::EntityId<sim::Group>> ordered;
        const bool responded = respondToAttacks(view, sink, ordered);
        const bool cycle = isClassicCycleTick(view.tickCount(), sink.hand());
        if (responded || cycle) {
            leashResponders(view, sink, ordered);
        }
        if (cycle) {
            fillDefencePositions(view, sink, ordered);
            launchAttacks(view, sink, ordered);
        }
    }

    bool ClassicController::respondToAttacks(const sim::PlayerView& view, CommandSink& sink,
                                             std::vector<sim::EntityId<sim::Group>>& ordered) {
        std::vector<sim::UnitAttacked> attacks;
        view.forEachAttackOnOwn([&](const sim::UnitAttacked& attack) {
            // A fog-hidden attacker cannot be ordered on.
            if (attack.attacker.empty()) {
                return;
            }
            // KaM Remake ignores only tower recruits; no non-warrior attacks in the sim, so this is
            // untestable until towers exist.
            if (!attack.attackerWarrior) {
                return;
            }
            attacks.push_back(attack);
        });
        if (attacks.empty()) {
            return false;
        }

        std::vector<std::pair<sim::EntityId<sim::Unit>, sim::EntityId<sim::Group>>> ownGroupOf;
        view.forEachOwnUnit([&](sim::EntityId<sim::Unit> id, const sim::Unit& unit) {
            if (!unit.group.empty()) {
                ownGroupOf.emplace_back(id, unit.group);
            }
        });
        std::vector<std::pair<sim::EntityId<sim::Unit>, sim::TilePos>> enemyTiles;
        view.forEachKnownEnemyUnit([&](sim::EntityId<sim::Unit> id, const sim::Unit& unit) {
            enemyTiles.emplace_back(id, unit.tile);
        });
        struct GroupState {
            sim::EntityId<sim::Group> id;
            const sim::Group* group = nullptr;
        };
        std::vector<GroupState> groups;
        view.forEachOwnGroup([&](sim::EntityId<sim::Group> id, const sim::Group& group) {
            groups.push_back({.id = id, .group = &group});
        });

        const auto order = [&](sim::EntityId<sim::Group> id, const sim::Group& group,
                               sim::EntityId<sim::Unit> attacker) {
            ordered.push_back(id);
            if (const auto held = std::ranges::find(m_positionGroups, id); held != m_positionGroups.end()) {
                m_responding[static_cast<std::size_t>(held - m_positionGroups.begin())] = true;
            }
            if (group.order == sim::GroupOrder::AttackUnit && group.targetUnit == attacker) {
                return;
            }
            static_cast<void>(sink.issue(sim::OrderGroupAttackUnit{.group = id, .target = attacker}));
        };
        const auto findOwnGroup = [&](sim::EntityId<sim::Group> id) -> const sim::Group* {
            if (std::ranges::find(ordered, id) != ordered.end()) {
                return nullptr;
            }
            const auto found = std::ranges::find(groups, id, &GroupState::id);
            return found == groups.end() ? nullptr : found->group;
        };

        for (const sim::UnitAttacked& attack : attacks) {
            const auto enemy = std::ranges::find(enemyTiles, attack.attacker,
                                                 &std::pair<sim::EntityId<sim::Unit>, sim::TilePos>::first);
            if (enemy == enemyTiles.end()) {
                continue;
            }
            const sim::TilePos attackerTile = enemy->second;

            if (attack.victimWarrior) {
                const auto victim =
                    std::ranges::find(ownGroupOf, attack.victim,
                                      &std::pair<sim::EntityId<sim::Unit>, sim::EntityId<sim::Group>>::first);
                if (victim != ownGroupOf.end()) {
                    const sim::EntityId<sim::Group> id = victim->second;
                    const sim::Group* group = findOwnGroup(id);
                    if (group != nullptr && !view.groupInFight(id) && view.canGroupWalkTo(id, attackerTile)) {
                        order(id, *group, attack.attacker);
                    }
                }
            }

            // KaM Remake measures the attacker from where the holder stands, not from its position, so a
            // holder still walking to its position answers there.
            for (std::size_t index = 0; index < m_positionGroups.size(); ++index) {
                const sim::EntityId<sim::Group> id = m_positionGroups[index];
                const sim::Group* group = id.empty() ? nullptr : findOwnGroup(id);
                const std::optional<sim::TilePos> leader = view.leaderTile(id);
                if (group == nullptr || !leader || view.groupInFight(id) || !group->offenders.empty()) {
                    continue;
                }
                const bool idle = group->order == sim::GroupOrder::None ||
                                  (group->order == sim::GroupOrder::WalkTo &&
                                   (group->orderKind == sim::GroupOrderKind::Ai ||
                                    group->orderKind == sim::GroupOrderKind::Halt ||
                                    sim::diagLength100(*leader, group->orderTile) < 200));
                if (idle && sim::diagLength100(*leader, attackerTile) <=
                                std::int32_t{m_setup.defence[index].radius} * 100) {
                    order(id, *group, attack.attacker);
                }
            }
        }
        return true;
    }

    void ClassicController::leashResponders(const sim::PlayerView& view, CommandSink& sink,
                                            const std::vector<sim::EntityId<sim::Group>>& ordered) {
        if (std::ranges::find(m_responding, true) == m_responding.end()) {
            return;
        }
        std::vector<std::pair<sim::EntityId<sim::Unit>, sim::TilePos>> enemyTiles;
        view.forEachKnownEnemyUnit([&](sim::EntityId<sim::Unit> id, const sim::Unit& unit) {
            enemyTiles.emplace_back(id, unit.tile);
        });
        std::vector<std::pair<sim::EntityId<sim::Group>, const sim::Group*>> groups;
        view.forEachOwnGroup(
            [&](sim::EntityId<sim::Group> id, const sim::Group& group) { groups.emplace_back(id, &group); });

        for (std::size_t index = 0; index < m_positionGroups.size(); ++index) {
            const sim::EntityId<sim::Group> id = m_positionGroups[index];
            if (!m_responding[index] || std::ranges::find(ordered, id) != ordered.end()) {
                continue;
            }
            const auto found = std::ranges::find(
                groups, id, &std::pair<sim::EntityId<sim::Group>, const sim::Group*>::first);
            const std::optional<sim::TilePos> leader = view.leaderTile(id);
            if (found == groups.end() || !leader) {
                continue; // the fill pass frees the position of a dead holder
            }
            const sim::Group& group = *found->second;
            const data::AiDefencePosition& position = m_setup.defence[index];
            const sim::TilePos tile = positionTile(position);
            const std::int32_t zone =
                (std::int32_t{position.radius} + std::int32_t{m_tactics.leashBeyondRadius}) * 100;
            const bool attacking = isAttackOrder(group.order) || view.groupInFight(id);
            bool targetInside = true;
            if (group.order == sim::GroupOrder::AttackUnit) {
                const auto enemy = std::ranges::find(
                    enemyTiles, group.targetUnit, &std::pair<sim::EntityId<sim::Unit>, sim::TilePos>::first);
                targetInside = enemy != enemyTiles.end() && sim::diagLength100(enemy->second, tile) <= zone;
            }
            if (attacking && targetInside && sim::diagLength100(*leader, tile) <= zone) {
                continue;
            }
            if (!attacking && isWithinDefenceRadius(position, *leader)) {
                m_responding[index] = false;
            }
            // Resent every pass until accepted: the AI gate refuses a melee group in a fight.
            const bool walkingBack = group.order == sim::GroupOrder::WalkTo && group.orderTile == tile;
            if (!walkingBack && *leader != tile && view.canGroupWalkTo(id, tile)) {
                walkToPosition(sink, id, position);
            }
        }
    }

    void ClassicController::fillDefencePositions(const sim::PlayerView& view, CommandSink& sink,
                                                 std::vector<sim::EntityId<sim::Group>>& ordered) {
        std::vector<OwnGroup> groups;
        view.forEachOwnGroup([&](sim::EntityId<sim::Group> id, const sim::Group& group) {
            groups.push_back({.id = id,
                              .members = static_cast<std::uint32_t>(group.members.size()),
                              .unitsPerRow = group.unitsPerRow,
                              .idle = group.order == sim::GroupOrder::None,
                              .attacking = isAttackOrder(group.order)});
        });
        const std::size_t count = m_setup.defence.size();

        // KaM Remake repeats the walk of an idle holder each cycle rather than check its members; one whose
        // leader already stands on the position is left alone, so a held position sends no order per cycle.
        for (std::size_t index = 0; index < count; ++index) {
            sim::EntityId<sim::Group>& holder = m_positionGroups[index];
            const OwnGroup* group = holder.empty() ? nullptr : findGroup(groups, holder);
            if (group == nullptr) {
                holder = {};
                m_responding[index] = false;
                continue;
            }
            if (m_responding[index]) {
                continue; // the leash owns its walk
            }
            const data::AiDefencePosition& position = m_setup.defence[index];
            const sim::TilePos tile = positionTile(position);
            // Release of far fights: a holder fighting on its own, or sent after a target beyond the radius,
            // no longer holds the position.
            const std::optional<sim::TilePos> leader = view.leaderTile(holder);
            if (view.groupInFight(holder) ||
                (group->attacking && leader && !isWithinDefenceRadius(position, *leader))) {
                holder = {};
                continue;
            }
            if (group->idle && view.leaderTile(holder) != tile && view.canGroupWalkTo(holder, tile)) {
                walkToPosition(sink, holder, position);
            }
        }

        // List order is priority: an empty position takes the group of the next later position of its type,
        // which may be empty too, so a gap moves down the list one position per cycle. The group walks on
        // the next cycle, once idle.
        for (std::size_t index = 0; index < count; ++index) {
            if (!m_positionGroups[index].empty()) {
                continue;
            }
            for (std::size_t later = index + 1; later < count; ++later) {
                if (m_setup.defence[later].groupType == m_setup.defence[index].groupType &&
                    !m_responding[later]) {
                    m_positionGroups[index] = std::exchange(m_positionGroups[later], {});
                    break;
                }
            }
        }

        // The men at each position, counting the 1-man groups linked to it in this pass.
        std::vector<std::uint32_t> men(count, 0);
        for (std::size_t index = 0; index < count; ++index) {
            if (const OwnGroup* holder = findGroup(groups, m_positionGroups[index]); holder != nullptr) {
                men[index] = holder->members;
            }
        }
        for (OwnGroup& group : groups) {
            const std::optional<data::UnitGroupType> type = view.groupType(group.id);
            const std::optional<sim::TilePos> from = view.leaderTile(group.id);
            if (!group.idle || !type || !from ||
                std::ranges::find(m_positionGroups, group.id) != m_positionGroups.end()) {
                continue;
            }
            const data::AiTroopParams& troops = m_setup.troops[static_cast<std::size_t>(*type)];
            std::optional<std::size_t> best;
            std::int32_t bestDistance = 0;
            for (std::size_t index = 0; index < count; ++index) {
                const data::AiDefencePosition& position = m_setup.defence[index];
                // KaM Remake CanAccept: a held position takes only a 1-man group, and only below its size.
                const bool accepts =
                    !m_responding[index] && (m_positionGroups[index].empty() ||
                                             (group.members == 1 && men[index] < troops.groupSize));
                if (!accepts || position.groupType != *type) {
                    continue;
                }
                // Strictly closer only, so a tie keeps the earlier position in the list.
                const std::int32_t distance = sim::diagLength100(*from, positionTile(position));
                if ((!best || distance < bestDistance) &&
                    view.canGroupWalkTo(group.id, positionTile(position))) {
                    best = index;
                    bestDistance = distance;
                }
            }
            if (!best) {
                continue;
            }
            const sim::EntityId<sim::Group> holderId = m_positionGroups[*best];
            if (holderId.empty()) {
                m_positionGroups[*best] = group.id;
                men[*best] = group.members;
                // The formation repeats the walk just sent, so it applies at the position.
                walkToPosition(sink, group.id, m_setup.defence[*best]);
                raiseFormation(sink, group, group.members, troops.unitsPerRow);
                continue;
            }
            // Restock: the 1-man group joins the holder, whose formation then counts it.
            static_cast<void>(sink.issue(sim::OrderGroupLink{.group = group.id, .target = holderId}));
            ordered.push_back(group.id); // KaM Remake links at once, so no attack takes it
            men[*best] += 1;
            if (OwnGroup* holder = findGroup(groups, holderId); holder != nullptr) {
                raiseFormation(sink, *holder, men[*best], troops.unitsPerRow);
            }
        }
    }

    void ClassicController::launchAttacks(const sim::PlayerView& view, CommandSink& sink,
                                          std::vector<sim::EntityId<sim::Group>>& ordered) {
        if (m_setup.attacks.empty()) {
            return;
        }
        std::vector<std::pair<sim::EntityId<sim::Group>, const sim::Group*>> own;
        view.forEachOwnGroup(
            [&](sim::EntityId<sim::Group> id, const sim::Group& group) { own.emplace_back(id, &group); });
        struct PoolGroup {
            sim::EntityId<sim::Group> id;
            sim::TilePos leader;
            std::uint32_t members = 0;
        };

        for (int pass = 0; pass < kAttackPasses; ++pass) {
            std::array<std::vector<PoolGroup>, data::kUnitGroupTypeCount> pool;
            const auto add = [&](sim::EntityId<sim::Group> id, const sim::Group& group,
                                 std::optional<sim::TilePos> position) {
                const std::optional<data::UnitGroupType> type = view.groupType(id);
                const std::optional<sim::TilePos> leader = view.leaderTile(id);
                if (type && leader && std::ranges::find(ordered, id) == ordered.end() &&
                    idleToAi(view, id, group, *leader, position)) {
                    pool[static_cast<std::size_t>(*type)].push_back(
                        {.id = id,
                         .leader = *leader,
                         .members = static_cast<std::uint32_t>(group.members.size())});
                }
            };
            for (const auto& [id, group] : own) {
                if (std::ranges::find(m_positionGroups, id) == m_positionGroups.end()) {
                    add(id, *group, std::nullopt);
                }
            }
            // A responding holder is the leash's until it holds again.
            for (std::size_t index = m_positionGroups.size(); index-- > 0;) {
                const sim::EntityId<sim::Group> id = m_positionGroups[index];
                const auto found = std::ranges::find(
                    own, id, &std::pair<sim::EntityId<sim::Group>, const sim::Group*>::first);
                if (m_setup.defence[index].backLine && !id.empty() && !m_responding[index] &&
                    found != own.end()) {
                    add(id, *found->second, positionTile(m_setup.defence[index]));
                }
            }

            std::array<std::uint32_t, data::kUnitGroupTypeCount> men{};
            std::size_t maxGroups = 0;
            for (std::size_t type = 0; type < pool.size(); ++type) {
                for (const PoolGroup& group : pool[type]) {
                    men[type] += group.members;
                }
                maxGroups = std::max(maxGroups, pool[type].size());
            }

            // KaM Remake CanOccur; RANGE is not read.
            std::optional<std::size_t> launched;
            for (std::size_t index = 0; index < m_setup.attacks.size() && !launched; ++index) {
                const data::AiAttack& attack = m_setup.attacks[index];
                std::uint32_t available = 0;
                bool enoughGroups = true;
                for (std::size_t type = 0; type < pool.size(); ++type) {
                    if (attack.takeAll || attack.groupAmounts[type] > 0) {
                        available += men[type];
                    }
                    enoughGroups =
                        enoughGroups && (attack.takeAll || pool[type].size() >= attack.groupAmounts[type]);
                }
                if ((attack.type == data::AiAttackType::Repeating || !m_fired[index]) &&
                    view.tickCount() >= attack.counter && available >= attack.total && available > 0 &&
                    enoughGroups) {
                    launched = index;
                }
            }
            if (!launched) {
                return;
            }

            // Whole groups, so the men sent may exceed TOTAL_AMOUNT.
            const data::AiAttack& attack = m_setup.attacks[*launched];
            std::uint32_t sent = 0;
            const auto send = [&](const PoolGroup& group) {
                if (orderAttack(view, sink, group.id, group.leader, attack)) {
                    ordered.push_back(group.id);
                }
                sent += group.members;
            };
            if (attack.takeAll) {
                // A mixed army: one group of each type per round.
                for (std::size_t round = 0; round < maxGroups; ++round) {
                    for (const std::vector<PoolGroup>& groups : pool) {
                        if (sent < attack.total && round < groups.size()) {
                            send(groups[round]);
                        }
                    }
                }
            } else {
                // The groups each type must send, then more of those types until TOTAL_AMOUNT is met.
                for (std::size_t type = 0; type < pool.size(); ++type) {
                    for (std::size_t index = 0; index < attack.groupAmounts[type]; ++index) {
                        send(pool[type][index]);
                    }
                }
                for (std::size_t round = 0; round < maxGroups && sent < attack.total; ++round) {
                    for (std::size_t type = 0; type < pool.size(); ++type) {
                        const std::size_t index = round + attack.groupAmounts[type];
                        if (attack.groupAmounts[type] > 0 && sent < attack.total &&
                            index < pool[type].size()) {
                            send(pool[type][index]);
                        }
                    }
                }
            }
            m_fired[*launched] = true;
        }
    }

    bool ClassicController::orderAttack(const sim::PlayerView& view, CommandSink& sink,
                                        sim::EntityId<sim::Group> group, sim::TilePos leader,
                                        const data::AiAttack& attack) const {
        sim::EntityId<sim::House> house;
        sim::EntityId<sim::Unit> unit;
        const sim::TilePos position{attack.x, attack.y};
        switch (attack.target) {
        case data::AiAttackTarget::ClosestUnit:
            unit = closestEnemyUnit(view, leader);
            break;
        case data::AiAttackTarget::ClosestHouseFromGroup:
            house = closestEnemyHouse(view, leader);
            break;
        case data::AiAttackTarget::ClosestHouseFromStart:
            house = closestEnemyHouse(view, {m_setup.startX, m_setup.startY});
            break;
        case data::AiAttackTarget::Position:
            // The house whose footprint covers the tile, else the unit standing on it.
            view.forEachKnownEnemyHouse([&](sim::EntityId<sim::House> id, const sim::House&) {
                if (house.empty() && view.houseCellDistance2(id, position) == 0) {
                    house = id;
                }
            });
            view.forEachKnownEnemyUnit([&](sim::EntityId<sim::Unit> id, const sim::Unit& found) {
                if (unit.empty() && !found.insideHouse && found.next == position) {
                    unit = id;
                }
            });
            break;
        }
        if (!house.empty()) {
            return sink.issue(sim::OrderGroupAttackHouse{.group = group, .house = house});
        }
        if (!unit.empty()) {
            return sink.issue(sim::OrderGroupAttackUnit{.group = group, .target = unit});
        }
        if (attack.target == data::AiAttackTarget::Position) {
            return sink.issue(
                sim::OrderGroupWalk{.group = group, .tile = position, .direction = std::nullopt});
        }
        return false;
    }

    std::uint32_t ClassicController::kind() const noexcept {
        return kClassicControllerKind;
    }

    std::uint32_t ClassicController::setupVersion() const noexcept {
        return data::kAiSetupVersion;
    }

    std::vector<std::byte> ClassicController::saveSetup() const {
        return data::saveAiSetup(m_setup);
    }

    std::uint32_t ClassicController::stateVersion() const noexcept {
        return kStateVersion;
    }

    std::vector<std::byte> ClassicController::saveState() const {
        core::BinaryWriter writer;
        writer.writeU32(static_cast<std::uint32_t>(m_positionGroups.size()));
        for (const sim::EntityId<sim::Group> group : m_positionGroups) {
            writer.writeU32(group.slot);
            writer.writeU32(group.generation);
        }
        for (const bool responding : m_responding) {
            writer.writeU8(responding ? 1 : 0);
        }
        for (const bool fired : m_fired) {
            writer.writeU8(fired ? 1 : 0);
        }
        return writer.takeBuffer();
    }

    bool ClassicController::restoreState(std::uint32_t version, std::span<const std::byte> bytes) {
        if (version != kStateVersion && version != kStateVersionNoAttacks) {
            return false;
        }
        const std::size_t attackBytes = version == kStateVersion ? m_setup.attacks.size() : 0;
        core::BinaryReader reader(bytes);
        const std::uint32_t count = reader.readU32();
        if (!reader.ok() || count != m_setup.defence.size() ||
            reader.remaining() != count * (kIdBytes + 1) + attackBytes) {
            return false;
        }
        std::vector<sim::EntityId<sim::Group>> groups(count);
        for (sim::EntityId<sim::Group>& group : groups) {
            group.slot = reader.readU32();
            group.generation = reader.readU32();
            // One encoding of the empty id, and a group holds at most one position.
            if ((group.generation == 0 && group.slot != 0) ||
                (!group.empty() && std::ranges::count(groups, group) > 1)) {
                return false;
            }
        }
        std::vector<bool> responding(count, false);
        for (std::size_t index = 0; index < count; ++index) {
            const std::uint8_t flag = reader.readU8();
            // Only a held position can respond.
            if (flag > 1 || (flag == 1 && groups[index].empty())) {
                return false;
            }
            responding[index] = flag == 1;
        }
        std::vector<bool> fired(m_setup.attacks.size(), false);
        for (std::size_t index = 0; index < attackBytes; ++index) {
            const std::uint8_t flag = reader.readU8();
            if (flag > 1) {
                return false;
            }
            fired[index] = flag == 1;
        }
        m_positionGroups = std::move(groups);
        m_responding = std::move(responding);
        m_fired = std::move(fired);
        // Version 3 knew no attacks: the first update derives them as a fresh start does.
        m_started = version == kStateVersion;
        return true;
    }

    std::unique_ptr<Controller> makeController(std::uint32_t kind, std::uint32_t setupVersion,
                                               std::span<const std::byte> setup,
                                               const data::AiTactics& tactics) {
        if (kind != kClassicControllerKind) {
            return nullptr;
        }
        std::optional<data::AiSetup> aiSetup = data::loadAiSetup(setupVersion, setup);
        if (!aiSetup) {
            return nullptr;
        }
        return std::make_unique<ClassicController>(std::move(*aiSetup), tactics);
    }

    ControllerFactory classicControllerFactory(data::AiTactics tactics) {
        return [tactics](std::uint32_t kind, std::uint32_t setupVersion, std::span<const std::byte> setup) {
            return makeController(kind, setupVersion, setup, tactics);
        };
    }

}
