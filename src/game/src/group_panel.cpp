#include <kr/game/group_panel.hpp>
#include <kr/sim/combat_policy.hpp>
#include <kr/sim/group_order_gate.hpp>

#include <algorithm>
#include <cstddef>
#include <variant>

namespace kr::game {

    sim::EntityId<sim::Unit> shownMember(const sim::World& world, const GroupSelection& selection) {
        const sim::Group* group = world.groups().get(selection.group);
        if (group == nullptr || !world.groups().isAlive(selection.group) || group->members.empty()) {
            return {};
        }
        const sim::Unit* clicked = world.units().get(selection.member);
        if (clicked != nullptr && world.units().isAlive(selection.member) &&
            clicked->group == selection.group) {
            return selection.member;
        }
        return group->members.front();
    }

    std::uint32_t warriorActivityText(const sim::Unit& member, bool ranged, bool groupAttacksUnit) {
        if (std::holds_alternative<sim::FightAction>(member.action)) {
            return ranged ? kActivityFiringText : kActivityFightingText;
        }
        if (std::holds_alternative<sim::StormAction>(member.action)) {
            return kActivityStormText;
        }
        const auto* order = std::get_if<sim::MemberOrderTask>(&member.task);
        if (order != nullptr && order->current == sim::MemberOrder::AttackHouse) {
            return kActivityAttackingHouseText;
        }
        if (std::holds_alternative<sim::WalkAction>(member.action)) {
            return groupAttacksUnit ? kActivityAttackingText : kActivityMovingText;
        }
        return kActivityIdleText;
    }

    std::optional<ui::GroupPanelModel> groupPanelModel(const sim::World& world,
                                                       const GroupSelection& selection,
                                                       std::uint8_t localHand,
                                                       std::optional<data::Rgb8> teamColor) {
        const sim::EntityId<sim::Unit> memberId = shownMember(world, selection);
        const sim::Group* group = world.groups().get(selection.group);
        const sim::Unit* member = world.units().get(memberId);
        const auto& types = world.unitDefinitions().types;
        if (memberId.empty() || group == nullptr || member == nullptr ||
            static_cast<std::size_t>(member->type) >= types.types.size()) {
            return std::nullopt;
        }
        const std::uint8_t record = types.types[static_cast<std::size_t>(member->type)].datRecord;
        ui::GroupPanelModel model;
        model.teamColor = teamColor;
        model.unitNameText = kUnitNameFirstText + record;
        model.scrollSprite = kUnitScrollFirstSprite + record;
        model.activityText = warriorActivityText(*member, sim::isRangedUnit(world, *member),
                                                 group->order == sim::GroupOrder::AttackUnit);
        const std::int32_t maxCondition = types.rules.maxCondition;
        model.condition =
            maxCondition > 0
                ? std::clamp(static_cast<float>(member->condition) / static_cast<float>(maxCondition), 0.0F,
                             1.0F)
                : 0.0F;
        model.memberCount = static_cast<std::int32_t>(group->members.size());
        model.unitsPerRow = group->unitsPerRow;
        model.acceptsOrders =
            group->owner == localHand &&
            sim::acceptsGroupOrder(world.groupOrderContext(selection.group), sim::OrderSource::Player);
        model.acceptsStorm =
            model.acceptsOrders && sim::acceptsStorm(world.groupOrderContext(selection.group));
        return model;
    }

    std::optional<sim::Command> armyCommand(sim::EntityId<sim::Group> group, const ui::ArmyAction& action) {
        using ui::ArmyButton;
        switch (action.kind) {
        case ArmyButton::Stop:
            return sim::OrderGroupHalt{group};
        case ArmyButton::RotateLeft:
        case ArmyButton::RotateRight: {
            const int steps = ui::armyRotationSteps(action.button, action.modifiers);
            return sim::OrderGroupFormation{
                group, static_cast<std::int8_t>(action.kind == ArmyButton::RotateLeft ? -steps : steps), 0};
        }
        case ArmyButton::FewerRows:
        case ArmyButton::MoreRows: {
            const int rows = ui::armyMultiplier(action.button, action.modifiers);
            if (rows == 0) {
                return std::nullopt;
            }
            return sim::OrderGroupFormation{
                group, 0, static_cast<std::int16_t>(action.kind == ArmyButton::FewerRows ? -rows : rows)};
        }
        case ArmyButton::Storm:
            return sim::OrderGroupStorm{group};
        case ArmyButton::Split:
        case ArmyButton::Join:
        case ArmyButton::Feed:
        case ArmyButton::Count:
            break;
        }
        return std::nullopt;
    }

}
