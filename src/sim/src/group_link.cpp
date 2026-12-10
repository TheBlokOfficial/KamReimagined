#include <kr/sim/world.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

// The link command (ui-gaps.md section 1, KaM Remake OrderLink and AddMember).

namespace kr::sim {

    void World::apply(std::uint8_t hand, const OrderGroupLink& command) {
        if (command.group == command.target || !mayOrderGroup(hand, command.group) ||
            !m_groups.isAlive(command.target)) {
            return;
        }
        Group& source = *m_groups.get(command.group);
        Group& target = *m_groups.get(command.target);
        const auto& types = m_unitDefinitions.types.types;
        const auto groupTypeOf = [&](const Group& group) {
            return types[static_cast<std::size_t>(m_units.get(group.members.front())->type)].groupType;
        };
        const std::optional<data::UnitGroupType> groupType = groupTypeOf(source);
        if (target.owner != hand || !groupType || groupTypeOf(target) != groupType ||
            source.members.size() + target.members.size() > Group::kMaxMembers) {
            return;
        }
        clearPlayerOffenders(hand, command.group);
        const std::vector<EntityId<Unit>> moved = std::move(source.members);
        source.members.clear();
        target.members.reserve(target.members.size() + moved.size());
        for (const EntityId<Unit> id : moved) {
            moveMemberTo(target, command.target, id);
            // KaM Remake faces each newcomer as the target's order; the repeat below reissues it anyway,
            // but a repeat that gives no orders (a storm, a target gone) leaves the old one.
            if (auto* order = std::get_if<MemberOrderTask>(&m_units.get(id)->task)) {
                order->faceDir = target.direction;
                order->faceAny = !target.orderFacing;
            }
        }
        clampUnitsPerRow(target);
        // The emptied group goes as the death of its last member removes it.
        m_events.emplace_back(GroupDied{.group = command.group, .owner = source.owner});
        static_cast<void>(m_groups.kill(command.group));
        orderRepeat(target, false);
    }

}
