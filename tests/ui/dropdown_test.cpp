// Dropdown: a press opens the list, a press or drag over rows only highlights, the release over a row chooses
// once, reports and closes it, a press elsewhere closes without a change, a disabled box does not open.

#include <kr/platform/input.hpp>
#include <kr/ui/widgets.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::platform::Input;
using kr::platform::MouseButton;
using kr::ui::ControlId;
using kr::ui::DropItem;
using kr::ui::UiTree;
using kr::ui::UiUpdate;

namespace {

    UiUpdate press(UiTree& tree, Input& input, float x, float y) {
        input.beginFrame();
        input.onPointerMoved({x, y});
        input.onMouseButton(MouseButton::Left, true);
        return tree.update(input);
    }

    UiUpdate release(UiTree& tree, Input& input) {
        input.beginFrame();
        input.onMouseButton(MouseButton::Left, false);
        return tree.update(input);
    }

    // The box is 100..220 x 50..70; the list rows of 20 px start at y = 70.
    ControlId makeDropdown(UiTree& tree) {
        const ControlId id = tree.addDropdown({100, 50, 120, 20});
        tree.setDropdownItems(id, {{"a", {}}, {"b", {}}, {"c", {}}});
        return id;
    }

}

TEST_CASE("a press on the box opens the list and the release over a row chooses, reports and closes",
          "[ui][dropdown]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId id = makeDropdown(tree);
    CHECK(tree.dropdownSelected(id) == 0);

    CHECK(press(tree, input, 110, 60).dropChanges.empty());
    static_cast<void>(release(tree, input));
    CHECK(tree.dropdownOpen(id));

    const UiUpdate pressed = press(tree, input, 110, 70 + 2 * 20 + 5);
    CHECK(pressed.dropChanges.empty());
    CHECK(pressed.captured);
    CHECK(tree.dropdownSelected(id) == 0);
    CHECK(tree.dropdownOpen(id));

    const UiUpdate picked = release(tree, input);
    REQUIRE(picked.dropChanges.size() == 1);
    CHECK(picked.dropChanges[0].control == id);
    CHECK(picked.dropChanges[0].index == 2);
    CHECK(tree.dropdownSelected(id) == 2);
    CHECK_FALSE(tree.dropdownOpen(id));
}

// The UI-scale drop-down: a choice grows the layout, so the rows move under a held pointer.
TEST_CASE("one press-drag-release makes exactly one choice even when the rows move", "[ui][dropdown]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId id = makeDropdown(tree);
    static_cast<void>(press(tree, input, 110, 60));
    static_cast<void>(release(tree, input));
    REQUIRE(tree.dropdownOpen(id));

    std::size_t changes = press(tree, input, 110, 70 + 5).dropChanges.size();
    for (int frame = 0; frame < 3; ++frame) {
        input.beginFrame();
        input.onPointerMoved({110, 70.0F + 5 + 20 * static_cast<float>(frame % 3)});
        changes += tree.update(input).dropChanges.size();
        tree.control(id).box.y += 20; // the layout grows under the held pointer
    }
    CHECK(changes == 0);
    CHECK(tree.dropdownSelected(id) == 0);

    input.beginFrame();
    input.onPointerMoved({110, 70.0F + 3 * 20 + 2 * 20 + 5}); // row 2 of the moved list
    changes += tree.update(input).dropChanges.size();
    const UiUpdate released = release(tree, input);
    changes += released.dropChanges.size();
    CHECK(changes == 1);
    CHECK_FALSE(tree.dropdownOpen(id));
    const int chosen = tree.dropdownSelected(id);

    // Closed, nothing more can select: a held button over the old rows or a later press changes nothing.
    tree.control(id).box.y += 20;
    for (int frame = 0; frame < 3; ++frame) {
        input.beginFrame();
        input.onPointerMoved({110, 70.0F + 5 + 20 * static_cast<float>(frame)});
        CHECK(tree.update(input).dropChanges.empty());
    }
    CHECK(release(tree, input).dropChanges.empty());
    CHECK(tree.dropdownSelected(id) == chosen);
}

TEST_CASE("a release outside the rows chooses nothing", "[ui][dropdown]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId id = makeDropdown(tree);
    static_cast<void>(press(tree, input, 110, 60));
    static_cast<void>(release(tree, input));
    static_cast<void>(press(tree, input, 110, 70 + 2 * 20 + 5));
    input.beginFrame();
    input.onPointerMoved({400, 300});
    input.onMouseButton(MouseButton::Left, false);
    CHECK(tree.update(input).dropChanges.empty());
    CHECK(tree.dropdownSelected(id) == 0);
}

TEST_CASE("a press outside closes the list without a change and the setter reports nothing",
          "[ui][dropdown]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId id = makeDropdown(tree);
    tree.setDropdownSelected(id, 1);

    static_cast<void>(press(tree, input, 110, 60));
    static_cast<void>(release(tree, input));
    REQUIRE(tree.dropdownOpen(id));

    const UiUpdate outside = press(tree, input, 400, 300);
    CHECK(outside.dropChanges.empty());
    CHECK(outside.captured);
    CHECK_FALSE(tree.dropdownOpen(id));
    CHECK(tree.dropdownSelected(id) == 1);
}

// The colour dropdown's black separator (Remake KM_GUIMenuSingleMap.pas:640-648): going down it passes to the
// row below, going up to the row above, and it is never the selection.
TEST_CASE("an unselectable row bounces down to the next row and up to the previous one", "[ui][dropdown]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId id = tree.addDropdown({100, 50, 120, 20});
    tree.setDropdownItems(id, {{"a", {}, true}, {"sep", {}, false}, {"c", {}, true}, {"d", {}, true}});
    const float separatorY = 70 + 1 * 20 + 5;

    static_cast<void>(press(tree, input, 110, 60));
    static_cast<void>(release(tree, input));
    REQUIRE(tree.dropdownOpen(id));

    const auto chooseAt = [&](float fromY, float y) {
        static_cast<void>(press(tree, input, 110, fromY));
        input.beginFrame();
        input.onPointerMoved({110, y});
        static_cast<void>(tree.update(input));
        return release(tree, input);
    };

    // Entering the separator from above (row 0) passes to the row below.
    const UiUpdate down = chooseAt(70 + 5, separatorY);
    REQUIRE(down.dropChanges.size() == 1);
    CHECK(down.dropChanges[0].index == 2);
    CHECK_FALSE(tree.dropdownOpen(id));

    // From below (row 3) it passes to the row above.
    static_cast<void>(press(tree, input, 110, 60));
    static_cast<void>(release(tree, input));
    REQUIRE(tree.dropdownOpen(id));
    const UiUpdate up = chooseAt(70 + 3 * 20 + 5, separatorY);
    REQUIRE(up.dropChanges.size() == 1);
    CHECK(up.dropChanges[0].index == 0);
    CHECK(tree.dropdownSelected(id) == 0);
}
TEST_CASE("a disabled dropdown does not open", "[ui][dropdown]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId id = makeDropdown(tree);
    tree.control(id).enabled = false;

    static_cast<void>(press(tree, input, 110, 60));
    CHECK_FALSE(tree.dropdownOpen(id));
}
