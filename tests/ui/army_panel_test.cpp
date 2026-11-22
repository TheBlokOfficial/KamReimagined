// The group page's rules (ADR-0010 point 8, docs/research/kam-remake/gui-unit-panel.md Q1-Q2): the click
// multipliers, which buttons work, the shortcuts and a disabled button ignoring the mouse.

#include <kr/data/libx_file.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/platform/input.hpp>
#include <kr/ui/army_panel.hpp>

#include <catch2/catch_test_macros.hpp>

#include <vector>

using kr::platform::Input;
using kr::platform::Key;
using kr::platform::Modifiers;
using kr::platform::MouseButton;
using kr::ui::ArmyButton;
using kr::ui::GroupPanelModel;

namespace {

    constexpr Modifiers kNone{};
    constexpr Modifiers kShift{true, false, false};
    constexpr Modifiers kCtrl{false, true, false};
    constexpr Modifiers kAlt{false, false, true};

    GroupPanelModel model(bool accepts, int members, bool storm = false) {
        GroupPanelModel result;
        result.acceptsOrders = accepts;
        result.acceptsStorm = storm;
        result.memberCount = members;
        return result;
    }

    // The press and release of `key` in one frame with the modifiers held.
    void tap(Input& input, Key key, const Modifiers& held) {
        input.beginFrame();
        if (held.shift) {
            input.onKey(Key::Shift, true);
        }
        if (held.alt) {
            input.onKey(Key::Alt, true);
        }
        input.onKey(key, true);
        input.onKey(key, false);
        if (held.shift) {
            input.onKey(Key::Shift, false);
        }
        if (held.alt) {
            input.onKey(Key::Alt, false);
        }
    }

}

TEST_CASE("armyMultiplier: 1 / 5 / 25 / 125, Alt + left is right, Ctrl is ignored, middle 0", "[ui][army]") {
    using kr::ui::armyMultiplier;
    CHECK(armyMultiplier(MouseButton::Left, kNone) == 1);
    CHECK(armyMultiplier(MouseButton::Right, kNone) == 5);
    CHECK(armyMultiplier(MouseButton::Left, kShift) == 25);
    CHECK(armyMultiplier(MouseButton::Right, kShift) == 125);
    CHECK(armyMultiplier(MouseButton::Left, kAlt) == 5);
    CHECK(armyMultiplier(MouseButton::Left, kCtrl) == 1);
    CHECK(armyMultiplier(MouseButton::Right, kCtrl) == 5);
    // KM_UtilsExt.pas GetMultiplicator: with the right button Alt is dropped.
    CHECK(armyMultiplier(MouseButton::Right, kAlt) == 5);
    CHECK(armyMultiplier(MouseButton::Middle, kNone) == 0);
}

TEST_CASE("armyRotationSteps: 4 with Shift before the right button, else 2 with right or Alt, else 1",
          "[ui][army]") {
    using kr::ui::armyRotationSteps;
    CHECK(armyRotationSteps(MouseButton::Left, kNone) == 1);
    CHECK(armyRotationSteps(MouseButton::Right, kNone) == 2);
    CHECK(armyRotationSteps(MouseButton::Left, kAlt) == 2);
    CHECK(armyRotationSteps(MouseButton::Left, kShift) == 4);
    CHECK(armyRotationSteps(MouseButton::Right, kShift) == 4);
}

TEST_CASE("armyButtonEnabled: orders need a group that takes them, rows also more than one member, "
          "the rest stays off",
          "[ui][army]") {
    using kr::ui::armyButtonEnabled;
    CHECK(armyButtonEnabled(ArmyButton::Stop, model(true, 1)));
    CHECK(armyButtonEnabled(ArmyButton::RotateLeft, model(true, 1)));
    CHECK(armyButtonEnabled(ArmyButton::RotateRight, model(true, 1)));
    CHECK_FALSE(armyButtonEnabled(ArmyButton::MoreRows, model(true, 1)));
    CHECK_FALSE(armyButtonEnabled(ArmyButton::FewerRows, model(true, 1)));
    CHECK(armyButtonEnabled(ArmyButton::MoreRows, model(true, 2)));
    CHECK(armyButtonEnabled(ArmyButton::FewerRows, model(true, 2)));
    for (std::size_t i = 0; i < kr::ui::kArmyButtonCount; ++i) {
        CHECK_FALSE(armyButtonEnabled(static_cast<ArmyButton>(i), model(false, 9)));
    }
    CHECK_FALSE(armyButtonEnabled(ArmyButton::Storm, model(true, 9)));
    CHECK(armyButtonEnabled(ArmyButton::Storm, model(true, 9, true)));
    CHECK(armyButtonEnabled(ArmyButton::Feed, model(true, 1)));
    CHECK(armyButtonEnabled(ArmyButton::Split, model(true, 2)));
    CHECK_FALSE(armyButtonEnabled(ArmyButton::Split, model(true, 1)));
    CHECK(armyButtonEnabled(ArmyButton::Join, model(true, 1)));
}

TEST_CASE("armyKeyAction: a key is the left button with the modifiers of its press", "[ui][army]") {
    using kr::ui::armyKeyAction;
    Input input;
    tap(input, Key::H, kNone);
    auto action = armyKeyAction(input, model(true, 5));
    REQUIRE(action);
    CHECK(action->kind == ArmyButton::Stop);
    CHECK(action->button == MouseButton::Left);

    tap(input, Key::Equal, kShift);
    action = armyKeyAction(input, model(true, 5));
    REQUIRE(action);
    CHECK(action->kind == ArmyButton::MoreRows);
    CHECK(action->modifiers.shift);

    tap(input, Key::Comma, kAlt);
    action = armyKeyAction(input, model(true, 5));
    REQUIRE(action);
    CHECK(action->kind == ArmyButton::RotateLeft);
    CHECK(action->modifiers.alt);

    tap(input, Key::Period, kNone);
    CHECK(armyKeyAction(input, model(true, 5))->kind == ArmyButton::RotateRight);
    tap(input, Key::Minus, kNone);
    CHECK(armyKeyAction(input, model(true, 5))->kind == ArmyButton::FewerRows);
}

TEST_CASE("armyKeyAction: a disabled button's key and the keypad's plus and minus do nothing", "[ui][army]") {
    using kr::ui::armyKeyAction;
    Input input;
    tap(input, Key::H, kNone);
    CHECK_FALSE(armyKeyAction(input, model(false, 5)));
    tap(input, Key::Equal, kNone);
    CHECK_FALSE(armyKeyAction(input, model(true, 1)));
    tap(input, Key::KeypadPlus, kNone);
    CHECK_FALSE(armyKeyAction(input, model(true, 5)));
    tap(input, Key::KeypadMinus, kNone);
    CHECK_FALSE(armyKeyAction(input, model(true, 5)));
    tap(input, Key::X, kNone); // storm refused by the group
    CHECK_FALSE(armyKeyAction(input, model(true, 5)));
}

TEST_CASE("armyKeyAction: X is the storm button when the group may storm", "[ui][army]") {
    Input input;
    tap(input, Key::X, kNone);
    const auto action = kr::ui::armyKeyAction(input, model(true, 5, true));
    REQUIRE(action);
    CHECK(action->kind == ArmyButton::Storm);
}

TEST_CASE("the page's hints: the key in place of the text's %s, else as a (' ') suffix", "[ui][army]") {
    // The texts of r16397's text.eng.libx (gui-unit-panel.md Q2).
    const kr::data::LocalizedTexts texts(std::vector<kr::data::TextLibrary>{kr::data::parseLibx(
        "622:Halt troop\n624:Separate troop (%s). Separate one unit from troop (Ctrl + %s)\n")});
    kr::ui::UiTree tree{kr::ui::UiAssets{}};
    const kr::ui::ArmyPanel page(tree, texts);
    CHECK(tree.control(page.button(ArmyButton::Stop)).hint == "Halt troop ('H')");
    CHECK(tree.control(page.button(ArmyButton::Split)).hint ==
          "Separate troop (S). Separate one unit from troop (Ctrl + S)");
}

TEST_CASE("the page: the flag's hint is the Owner text with the owner's name, and it is clickable",
          "[ui][army]") {
    const kr::data::LocalizedTexts texts(
        std::vector<kr::data::TextLibrary>{kr::data::parseLibx("1113:Owner: %s\n")});
    kr::ui::UiTree tree{kr::ui::UiAssets{}};
    const kr::ui::ArmyPanel page(tree, texts);
    GroupPanelModel shown = model(true, 5);
    shown.ownerName = "Classic AI 2";
    page.apply(tree, texts, &shown, 0);
    CHECK(tree.control(page.flag()).hint == "Owner: Classic AI 2");
    CHECK(tree.control(page.flag()).interactive);
}

TEST_CASE("the page: the join mode swaps the army controls for the Select label and Cancel", "[ui][army]") {
    const kr::data::LocalizedTexts texts(
        std::vector<kr::data::TextLibrary>{kr::data::parseLibx("166:Select|group\n167:Cancel\n")});
    kr::ui::UiTree tree{kr::ui::UiAssets{}};
    const kr::ui::ArmyPanel page(tree, texts);
    page.place(tree, 0, 0);
    GroupPanelModel shown = model(true, 5);
    page.apply(tree, texts, &shown, 0);
    CHECK(tree.control(page.button(ArmyButton::Stop)).visible);
    CHECK(tree.control(page.button(ArmyButton::Join)).visible);

    shown.joining = true;
    page.apply(tree, texts, &shown, 0);
    for (std::size_t i = 0; i < kr::ui::kArmyButtonCount; ++i) {
        CHECK_FALSE(tree.control(page.button(static_cast<ArmyButton>(i))).visible);
    }

    // The Cancel button sits at (0, 95) of the join page, which starts at y 160.
    Input input;
    input.beginFrame();
    input.onPointerMoved({10.0F, static_cast<float>(kr::ui::kArmyPanelY + 100)});
    input.onMouseButton(MouseButton::Left, true);
    static_cast<void>(tree.update(input));
    input.beginFrame();
    input.onMouseButton(MouseButton::Left, false);
    const kr::ui::UiUpdate update = tree.update(input);
    REQUIRE(update.clicks.size() == 1);
    CHECK(page.isJoinCancel(update.clicks.front()));

    shown.joining = false;
    page.apply(tree, texts, &shown, 0);
    CHECK(tree.control(page.button(ArmyButton::Stop)).visible);
}

TEST_CASE("the page: an enabled button clicks, a disabled one ignores the mouse", "[ui][army]") {
    kr::ui::UiTree tree{kr::ui::UiAssets{}};
    const kr::data::LocalizedTexts texts;
    const kr::ui::ArmyPanel page(tree, texts);
    page.place(tree, 0, 0);
    const kr::ui::ArmyButtonSpec& stop = kr::ui::armyButtonSpec(ArmyButton::Stop);
    const auto px = static_cast<float>(stop.box.x + 5);
    const auto py = static_cast<float>(stop.box.y + 5);

    for (const bool accepts : {true, false}) {
        const GroupPanelModel shown = model(accepts, 5);
        page.apply(tree, texts, &shown, 0);
        Input input;
        input.beginFrame();
        input.onPointerMoved({px, py});
        input.onMouseButton(MouseButton::Left, true);
        static_cast<void>(tree.update(input));
        input.beginFrame();
        input.onMouseButton(MouseButton::Left, false);
        const kr::ui::UiUpdate update = tree.update(input);
        if (accepts) {
            REQUIRE(update.clicks.size() == 1);
            CHECK(page.actionOf(update.clicks.front())->kind == ArmyButton::Stop);
        } else {
            CHECK(update.clicks.empty());
        }
    }
}
