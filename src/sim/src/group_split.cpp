#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

// The split command and the group membership helpers it shares with link (ui-gaps.md section 1, KaM Remake
// OrderSplit and CopyOrderFrom).

namespace kr::sim {

    EntityId<Group> World::orderGroupSplit(EntityId<Group> id, bool single) {
        const Group* group = m_groups.get(id);
        if (group == nullptr || !m_groups.isAlive(id) || group->members.size() < 2 ||
            m_groups.capacityLeft() == 0) {
            return {};
        }
        const std::vector<EntityId<Unit>>& members = group->members;
        const std::size_t count = members.size();
        // KaM Remake: a storming leader may not split, which would make withdrawing too easy.
        if (std::holds_alternative<StormAction>(m_units.get(members.front())->action)) {
            return {};
        }
        const auto typeOf = [&](std::size_t index) { return m_units.get(members[index])->type; };
        std::size_t differing = 0;
        for (std::size_t i = 1; i < count && differing == 0; ++i) {
            differing = typeOf(i) != typeOf(0) ? i : 0;
        }
        std::vector<bool> moves(count, false);
        std::size_t leaderIndex = count - 1;
        if (single) {
            moves[leaderIndex] = true;
        } else if (differing == 0) {
            // The last half, led from the middle of its first row.
            const std::size_t newCount = count / 2;
            leaderIndex = std::min(count - newCount + std::min<std::size_t>(group->unitsPerRow, newCount) / 2,
                                   count - 1);
            std::fill(moves.begin() + static_cast<std::ptrdiff_t>(count - newCount), moves.end(), true);
        } else {
            // Every member of the first unlike type; KaM Remake's leader search keeps the last match.
            for (std::size_t i = differing; i < count; ++i) {
                if (typeOf(i) == typeOf(differing)) {
                    moves[i] = true;
                    leaderIndex = i;
                }
            }
        }
        std::vector<EntityId<Unit>> moved{members[leaderIndex]};
        std::vector<EntityId<Unit>> kept;
        for (std::size_t i = 0; i < count; ++i) {
            if (!moves[i]) {
                kept.push_back(members[i]);
            } else if (i != leaderIndex) {
                moved.push_back(members[i]);
            }
        }
        // A walk order goes on to where the new leader was walking, read before either group repeats.
        std::optional<TilePos> walkTarget;
        if (const auto* walk = std::get_if<WalkAction>(&m_units.get(moved.front())->action);
            walk != nullptr && group->order == GroupOrder::WalkTo) {
            walkTarget = walk->target;
        }
        const EntityId<Group> createdId = createGroupFrom(*group, moved);
        if (createdId.empty()) {
            return {};
        }
        Group& old = *m_groups.get(id);
        Group& created = *m_groups.get(createdId);
        old.members = std::move(kept);
        // ADR-0011 pkt 12: the order clears the offenders as every player order does.
        old.offenders.clear();
        clampUnitsPerRow(old);
        clampUnitsPerRow(created);
        if (walkTarget) {
            created.orderTile = *walkTarget;
        }
        orderRepeat(old, false);
        // KaM Remake copies the old group's order as its repeat left it.
        copyOrderFrom(created, old, walkTarget.has_value());
        m_events.emplace_back(
            GroupSplit{.source = id, .created = createdId, .owner = old.owner, .single = single});
        return createdId;
    }

    void World::apply(std::uint8_t hand, const OrderGroupSplit& command) {
        if (mayOrderGroup(hand, command.group)) {
            static_cast<void>(orderGroupSplit(command.group, command.single));
        }
    }

    void World::moveMemberTo(Group& to, EntityId<Group> toId, EntityId<Unit> id) {
        to.members.push_back(id);
        m_units.get(id)->group = toId;
    }

    EntityId<Group> World::createGroupFrom(const Group& like, std::span<const EntityId<Unit>> members) {
        if (members.empty() || m_groups.capacityLeft() == 0) {
            return {};
        }
        // `like` may live in the pool, so nothing reads it after create().
        const EntityId<Group> id = m_groups.create(Group{.owner = like.owner,
                                                         .direction = like.direction,
                                                         .unitsPerRow = like.unitsPerRow,
                                                         .bornTick = m_tick,
                                                         .members = {},
                                                         .order = GroupOrder::None,
                                                         .orderTile = m_units.get(members.front())->tile,
                                                         .orderKind = GroupOrderKind::None,
                                                         .pushbackCount = 0,
                                                         .manualFormation = false,
                                                         .offenders = {},
                                                         .targetUnit = {},
                                                         .targetGroup = {},
                                                         .followTicker = 0,
                                                         .orderFacing = true,
                                                         .orderTileSet = true,
                                                         .targetHouse = {},
                                                         .hungerTimer = like.hungerTimer});
        Group& group = *m_groups.get(id);
        group.members.reserve(members.size());
        for (const EntityId<Unit> member : members) {
            moveMemberTo(group, id, member);
        }
        return id;
    }

    void World::copyOrderFrom(Group& to, const Group& from, bool keepTile) {
        to.order = from.order;
        to.orderKind = from.orderKind;
        to.orderFacing = from.orderFacing;
        to.orderTileSet = from.orderTileSet;
        to.targetUnit = from.targetUnit;
        to.targetGroup = from.targetGroup;
        to.targetHouse = from.targetHouse;
        to.direction = from.direction;
        if (!keepTile) {
            const bool none = from.order == GroupOrder::None;
            to.orderTile = none ? m_units.get(to.members.front())->logicalTile() : from.orderTile;
            to.orderTileSet = none || from.orderTileSet;
        }
        // A standing group halts on its order tile, the leader's here.
        orderRepeat(to, false);
    }

    void World::clampUnitsPerRow(Group& group) noexcept {
        const std::size_t rows =
            std::clamp<std::size_t>(group.members.size(), 1, std::numeric_limits<std::uint8_t>::max());
        group.unitsPerRow =
            static_cast<std::uint8_t>(std::clamp<std::size_t>(group.unitsPerRow, std::size_t{1}, rows));
    }

}
