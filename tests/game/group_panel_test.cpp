// The group page's actions as world commands (ADR-0010 point 8, docs/research/kam-remake/gui-unit-panel.md
// Q2).

#include <kr/game/group_panel.hpp>

#include <catch2/catch_test_macros.hpp>

#include <variant>

using kr::game::armyCommand;
using kr::platform::Modifiers;
using kr::platform::MouseButton;
using kr::sim::OrderGroupFormation;
using kr::sim::OrderGroupHalt;
using kr::ui::ArmyAction;
using kr::ui::ArmyButton;

namespace {

    constexpr Modifiers kShift{true, false, false};

    OrderGroupFormation formationOf(ArmyButton kind, MouseButton button, const Modifiers& modifiers) {
        const auto command = armyCommand({}, ArmyAction{kind, button, modifiers});
        REQUIRE(command);
        const auto* formation = std::get_if<OrderGroupFormation>(&*command);
        REQUIRE(formation != nullptr);
        return *formation;
    }

}

TEST_CASE("armyCommand: Stop halts the group", "[game][army]") {
    const auto command = armyCommand({}, ArmyAction{ArmyButton::Stop, MouseButton::Left, {}});
    REQUIRE(command);
    CHECK(std::holds_alternative<OrderGroupHalt>(*command));
}

TEST_CASE("armyCommand: rotation is minus for left and plus for right by 1, 2 or 4 steps", "[game][army]") {
    CHECK(formationOf(ArmyButton::RotateLeft, MouseButton::Left, {}).turnSteps == -1);
    CHECK(formationOf(ArmyButton::RotateRight, MouseButton::Left, {}).turnSteps == 1);
    CHECK(formationOf(ArmyButton::RotateRight, MouseButton::Right, {}).turnSteps == 2);
    CHECK(formationOf(ArmyButton::RotateLeft, MouseButton::Left, kShift).turnSteps == -4);
    CHECK(formationOf(ArmyButton::RotateLeft, MouseButton::Left, {}).rowDelta == 0);
}

TEST_CASE("armyCommand: more rows add and fewer remove the multiplier, no command for 0", "[game][army]") {
    CHECK(formationOf(ArmyButton::MoreRows, MouseButton::Left, {}).rowDelta == 1);
    CHECK(formationOf(ArmyButton::MoreRows, MouseButton::Right, kShift).rowDelta == 125);
    CHECK(formationOf(ArmyButton::FewerRows, MouseButton::Right, {}).rowDelta == -5);
    CHECK(formationOf(ArmyButton::FewerRows, MouseButton::Left, {}).turnSteps == 0);
    CHECK_FALSE(armyCommand({}, ArmyAction{ArmyButton::MoreRows, MouseButton::Middle, {}}));
}

TEST_CASE("armyCommand: Storm orders the group to storm", "[game][army]") {
    const auto command = armyCommand({}, ArmyAction{ArmyButton::Storm, MouseButton::Left, {}});
    REQUIRE(command);
    CHECK(std::holds_alternative<kr::sim::OrderGroupStorm>(*command));
}

TEST_CASE("armyCommand: split is single with Ctrl, join has no order yet, feed orders the group",
          "[game][army]") {
    CHECK_FALSE(armyCommand({}, ArmyAction{ArmyButton::Join, MouseButton::Left, {}}));
    const auto split = armyCommand({}, ArmyAction{ArmyButton::Split, MouseButton::Left, {}});
    REQUIRE(split);
    CHECK_FALSE(std::get<kr::sim::OrderGroupSplit>(*split).single);
    kr::platform::Modifiers ctrl;
    ctrl.ctrl = true;
    const auto single = armyCommand({}, ArmyAction{ArmyButton::Split, MouseButton::Left, ctrl});
    REQUIRE(single);
    CHECK(std::get<kr::sim::OrderGroupSplit>(*single).single);
    const auto feed = armyCommand({}, ArmyAction{ArmyButton::Feed, MouseButton::Left, {}});
    REQUIRE(feed);
    CHECK(std::holds_alternative<kr::sim::OrderGroupFeed>(*feed));
}
