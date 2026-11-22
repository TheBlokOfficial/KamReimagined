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

    std::uint32_t warriorActivityText(const sim::World& world, const sim::Unit& member,
                                      const sim::Group& group) {
        if (std::holds_alternative<sim::FightAction>(member.action)) {
            return sim::isRangedUnit(world, member) ? kActivityFiringText : kActivityFightingText;
        }
        if (std::holds_alternative<sim::StormAction>(member.action)) {
            return kActivityStormText;
        }
        const auto* order = std::get_if<sim::MemberOrderTask>(&member.task);
        if (order != nullptr && order->current == sim::MemberOrder::AttackHouse) {
            return kActivityAttackingHouseText;
        }
        if (std::holds_alternative<sim::WalkAction>(member.action)) {
            return group.order == sim::GroupOrder::AttackUnit ? kActivityAttackingText : kActivityMovingText;
        }
        return kActivityIdleText;
    }

    std::uint32_t stormRunTicks(const sim::World& world, const sim::Group& group) {
        const data::StormRules& storm = world.unitDefinitions().combat.storm;
        if (group.members.empty() || group.unitsPerRow == 0) {
            return 0;
        }
        // The stamina is staminaMin + below(staminaRandom): at most staminaMin + staminaRandom - 1 tiles, the
        // last one walked, not stormed. A diagonal step is the slower of the two.
        const std::uint32_t tiles = static_cast<std::uint32_t>(storm.staminaMin) + storm.staminaRandom - 1;
        std::uint32_t slowestRun = 0;
        for (const sim::EntityId<sim::Unit> id : group.members) {
            const sim::Unit* member = world.units().get(id);
            if (member == nullptr) {
                continue;
            }
            const data::StepTicks ticks = world.unitDefinitions().stepTicksOf(member->type);
            const std::uint32_t run = (tiles - 1) * std::max(ticks.stormStraight, ticks.stormDiagonal) +
                                      std::max(ticks.straight, ticks.diagonal);
            slowestRun = std::max(slowestRun, run);
        }
        const std::uint32_t lastRow =
            static_cast<std::uint32_t>((group.members.size() - 1) / group.unitsPerRow);
        return lastRow * storm.rowDelay + slowestRun;
    }

    void StormCooldowns::start(sim::EntityId<sim::Group> group, std::uint32_t now, std::uint32_t runTicks) {
        std::erase_if(m_ready,
                      [&](const Entry& entry) { return entry.group == group || entry.readyTick <= now; });
        m_ready.push_back({group, now + runTicks});
    }

    bool StormCooldowns::active(sim::EntityId<sim::Group> group, std::uint32_t now) const {
        return std::ranges::any_of(
            m_ready, [&](const Entry& entry) { return entry.group == group && now < entry.readyTick; });
    }

    std::optional<ui::GroupPanelModel>
    groupPanelModel(const sim::World& world, const GroupSelection& selection, std::uint8_t localHand,
                    std::optional<data::Rgb8> teamColor, bool stormCooling) {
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
        model.activityText = warriorActivityText(world, *member, *group);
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
        // Deviation #27: greyed for the longest run a storm order can take.
        model.acceptsStorm = model.acceptsOrders && !stormCooling &&
                             sim::acceptsStorm(world.groupOrderContext(selection.group));
        return model;
    }

    std::optional<ui::GroupPanelModel> unitPanelModel(const sim::World& world,
                                                      sim::EntityId<sim::Unit> unitId,
                                                      std::optional<data::Rgb8> teamColor) {
        const sim::Unit* unit = world.units().get(unitId);
        const auto& types = world.unitDefinitions().types;
        if (unit == nullptr || static_cast<std::size_t>(unit->type) >= types.types.size()) {
            return std::nullopt;
        }
        const std::uint8_t record = types.types[static_cast<std::size_t>(unit->type)].datRecord;
        ui::GroupPanelModel model;
        model.teamColor = teamColor;
        model.unitNameText = kUnitNameFirstText + record;
        model.scrollSprite = kUnitScrollFirstSprite + record;
        const std::int32_t maxCondition = types.rules.maxCondition;
        model.condition =
            maxCondition > 0
                ? std::clamp(static_cast<float>(unit->condition) / static_cast<float>(maxCondition), 0.0F,
                             1.0F)
                : 0.0F;
        model.showArmy = false;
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
        case ArmyButton::Feed:
            return sim::OrderGroupFeed{group};
        case ArmyButton::Split:
            return sim::OrderGroupSplit{group, action.modifiers.ctrl};
        case ArmyButton::Join:
        case ArmyButton::Count:
            break;
        }
        return std::nullopt;
    }

}
