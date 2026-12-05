#include <kr/ai/classic_controller.hpp>
#include <kr/core/binary_stream.hpp>
#include <kr/sim/group.hpp>
#include <kr/sim/unit.hpp>
#include <kr/sim/world_event.hpp>

#include <algorithm>
#include <optional>
#include <utility>

namespace kr::ai {

    namespace {

        // Version 2: the group holding each defence position (S1a-3); version 1 had no state.
        constexpr std::uint32_t kStateVersion = 2;
        constexpr std::size_t kIdBytes = 8;

        // What the fill pass reads of an own group, taken once per cycle.
        struct OwnGroup {
            sim::EntityId<sim::Group> id;
            std::uint32_t members = 0;
            std::uint8_t unitsPerRow = 1;
            bool idle = false;
        };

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

    }

    ClassicController::ClassicController(data::AiSetup setup, data::AiTactics tactics)
        : m_setup(std::move(setup)), m_tactics(tactics), m_positionGroups(m_setup.defence.size()) {
    }

    void ClassicController::update(const sim::PlayerView& view, CommandSink& sink) {
        respondToAttacks(view, sink);
        if (!isClassicCycleTick(view.tickCount(), sink.hand())) {
            return;
        }
        fillDefencePositions(view, sink);
    }

    void ClassicController::respondToAttacks(const sim::PlayerView& view, CommandSink& sink) {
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
            return;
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

        std::vector<sim::EntityId<sim::Group>> ordered;
        const auto order = [&](sim::EntityId<sim::Group> id, const sim::Group& group,
                               sim::EntityId<sim::Unit> attacker) {
            ordered.push_back(id);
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
    }

    void ClassicController::fillDefencePositions(const sim::PlayerView& view, CommandSink& sink) {
        std::vector<OwnGroup> groups;
        view.forEachOwnGroup([&](sim::EntityId<sim::Group> id, const sim::Group& group) {
            groups.push_back({.id = id,
                              .members = static_cast<std::uint32_t>(group.members.size()),
                              .unitsPerRow = group.unitsPerRow,
                              .idle = group.order == sim::GroupOrder::None});
        });
        const std::size_t count = m_setup.defence.size();

        // KaM Remake repeats the walk of an idle holder each cycle rather than check its members; one whose
        // leader already stands on the position is left alone, so a held position sends no order per cycle.
        for (std::size_t index = 0; index < count; ++index) {
            sim::EntityId<sim::Group>& holder = m_positionGroups[index];
            const OwnGroup* group = holder.empty() ? nullptr : findGroup(groups, holder);
            if (group == nullptr) {
                holder = {};
                continue;
            }
            const data::AiDefencePosition& position = m_setup.defence[index];
            const sim::TilePos tile = positionTile(position);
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
                if (m_setup.defence[later].groupType == m_setup.defence[index].groupType) {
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
                    m_positionGroups[index].empty() || (group.members == 1 && men[index] < troops.groupSize);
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
            men[*best] += 1;
            if (OwnGroup* holder = findGroup(groups, holderId); holder != nullptr) {
                raiseFormation(sink, *holder, men[*best], troops.unitsPerRow);
            }
        }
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
        return writer.takeBuffer();
    }

    bool ClassicController::restoreState(std::uint32_t version, std::span<const std::byte> bytes) {
        if (version != kStateVersion) {
            return false;
        }
        core::BinaryReader reader(bytes);
        const std::uint32_t count = reader.readU32();
        if (!reader.ok() || count != m_setup.defence.size() || reader.remaining() != count * kIdBytes) {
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
        m_positionGroups = std::move(groups);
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
