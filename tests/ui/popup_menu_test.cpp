// Pop-up menu: opens at a point with no selection, the release over a row of a press that began inside
// chooses it, any release closes it, a press outside closes it without a choice, the drag mode reports every
// row the held pointer reaches.

#include <kr/platform/input.hpp>
#include <kr/ui/widgets.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::platform::Input;
using kr::platform::MouseButton;
using kr::ui::ControlId;
using kr::ui::PopUpMode;
using kr::ui::UiTree;
using kr::ui::UiUpdate;

namespace {

    UiUpdate press(UiTree& tree, Input& input, float x, float y) {
        input.beginFrame();
        input.onPointerMoved({x, y});
        input.onMouseButton(MouseButton::Left, true);
        return tree.update(input);
    }

    UiUpdate move(UiTree& tree, Input& input, float x, float y) {
        input.beginFrame();
        input.onPointerMoved({x, y});
        return tree.update(input);
    }

    UiUpdate release(UiTree& tree, Input& input) {
        input.beginFrame();
        input.onMouseButton(MouseButton::Left, false);
        return tree.update(input);
    }

    // Three rows of 20 px, 100 wide, at (200, 100): rows span y 100..160.
    ControlId makeMenu(UiTree& tree, PopUpMode mode) {
        const ControlId id = tree.addPopUpMenu(kr::ui::kNoControl, mode);
        tree.setPopUpMenuItems(id, {"a", "b", "c"}, 100);
        tree.openPopUpMenu(id, 200, 100);
        return id;
    }

}

TEST_CASE("the release over a row chooses it and closes the menu", "[ui][popup_menu]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId id = makeMenu(tree, PopUpMode::ActOnMouseUp);
    CHECK(tree.popUpMenuSelected(id) == -1);

    CHECK(press(tree, input, 210, 150).menuChoices.empty());
    CHECK(tree.popUpMenuSelected(id) == 2);
    const UiUpdate released = release(tree, input);
    REQUIRE(released.menuChoices.size() == 1);
    CHECK(released.menuChoices[0].control == id);
    CHECK(released.menuChoices[0].index == 2);
    CHECK_FALSE(tree.popUpMenuOpen(id));
}

TEST_CASE("a press outside closes the menu without a choice and is not a click below", "[ui][popup_menu]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId button = tree.addButton({0, 0, 50, 50}, kr::render::kNoUiSprite);
    const ControlId id = makeMenu(tree, PopUpMode::ActOnMouseUp);

    CHECK(press(tree, input, 10, 10).menuChoices.empty());
    CHECK_FALSE(tree.popUpMenuOpen(id));
    const UiUpdate released = release(tree, input);
    CHECK(released.menuChoices.empty());
    CHECK(released.clicks.empty());
    static_cast<void>(button);
}

TEST_CASE("the drag mode reports each row the held pointer reaches, even from a press made before it opened",
          "[ui][popup_menu]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId id = tree.addPopUpMenu(kr::ui::kNoControl, PopUpMode::ActOnMouseDownNMove);
    tree.setPopUpMenuItems(id, {"a", "b", "c"}, 100);
    static_cast<void>(press(tree, input, 10, 10)); // the button that opens it
    tree.openPopUpMenu(id, 200, 100);

    CHECK(move(tree, input, 210, 150).menuChoices.size() == 1);
    CHECK(move(tree, input, 215, 155).menuChoices.empty()); // the same row
    const UiUpdate moved = move(tree, input, 210, 110);
    REQUIRE(moved.menuChoices.size() == 1);
    CHECK(moved.menuChoices[0].index == 0);
    CHECK(release(tree, input).menuChoices.empty());
    CHECK_FALSE(tree.popUpMenuOpen(id));
}
