// The group page's actions as world commands (ADR-0010 point 8, docs/research/kam-remake/gui-unit-panel.md
// Q2).

#include <kr/game/group_panel.hpp>

#include <catch2/catch_test_macros.hpp>

#include <variant>

using kr::game::armyCommand;
using kr::game::warriorActivityText;
using kr::platform::Modifiers;
using kr::platform::MouseButton;
using kr::sim::FightAction;
using kr::sim::MemberOrder;
using kr::sim::MemberOrderTask;
using kr::sim::OrderGroupFormation;
using kr::sim::OrderGroupHalt;
using kr::sim::StormAction;
using kr::sim::Unit;
using kr::sim::WalkAction;
using kr::ui::ArmyAction;
using kr::ui::ArmyButton;

namespace {

    constexpr Modifiers kShift{true, false, false};

    MemberOrderTask houseAttack() {
        MemberOrderTask order;
        order.current = MemberOrder::AttackHouse;
        return order;
    }

    OrderGroupFormation formationOf(ArmyButton kind, MouseButton button, const Modifiers& modifiers) {
        const auto command = armyCommand({}, ArmyAction{kind, button, modifiers});
        REQUIRE(command);
        const auto* formation = std::get_if<OrderGroupFormation>(&*command);
        REQUIRE(formation != nullptr);
        return *formation;
    }

}

TEST_CASE("warriorActivityText: a fight shows Firing for a ranged member, else Fighting", "[game][army]") {
    Unit fighting;
    fighting.action = FightAction{};
    fighting.task = houseAttack();
    CHECK(warriorActivityText(fighting, true, true) == kr::game::kActivityFiringText);
    // The fight wins over the house attack and the group's attack on a unit.
    CHECK(warriorActivityText(fighting, false, true) == kr::game::kActivityFightingText);
}

TEST_CASE("warriorActivityText: a storm run, then a house attack, before a walk", "[game][army]") {
    Unit storming;
    storming.action = StormAction{};
    CHECK(warriorActivityText(storming, false, false) == kr::game::kActivityStormText);

    Unit attackingHouse;
    attackingHouse.action = WalkAction{};
    attackingHouse.task = houseAttack();
    CHECK(warriorActivityText(attackingHouse, true, true) == kr::game::kActivityAttackingHouseText);
}

TEST_CASE("warriorActivityText: a walk is Attacking while the group attacks a unit, else Moving",
          "[game][army]") {
    Unit walking;
    walking.action = WalkAction{};
    CHECK(warriorActivityText(walking, false, true) == kr::game::kActivityAttackingText);
    CHECK(warriorActivityText(walking, false, false) == kr::game::kActivityMovingText);
    CHECK(warriorActivityText(Unit{}, false, true) == kr::game::kActivityIdleText);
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

TEST_CASE("armyCommand: split, join and feed have no order yet", "[game][army]") {
    for (const ArmyButton kind : {ArmyButton::Split, ArmyButton::Join, ArmyButton::Feed}) {
        CHECK_FALSE(armyCommand({}, ArmyAction{kind, MouseButton::Left, {}}));
    }
}
