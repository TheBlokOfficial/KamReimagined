// Dropdown (main-menu slice M8-2): a press opens the list, a press or drag over a row selects it and reports,
// the release closes it, a press elsewhere closes without a change, a disabled box does not open.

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

TEST_CASE("a press on the box opens the list and a row press selects, reports and closes on release",
          "[ui][dropdown]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId id = makeDropdown(tree);
    CHECK(tree.dropdownSelected(id) == 0);

    CHECK(press(tree, input, 110, 60).dropChanges.empty());
    static_cast<void>(release(tree, input));
    CHECK(tree.dropdownOpen(id));

    const UiUpdate picked = press(tree, input, 110, 70 + 2 * 20 + 5);
    REQUIRE(picked.dropChanges.size() == 1);
    CHECK(picked.dropChanges[0].control == id);
    CHECK(picked.dropChanges[0].index == 2);
    CHECK(picked.captured);
    CHECK(tree.dropdownSelected(id) == 2);
    CHECK(tree.dropdownOpen(id));

    CHECK(release(tree, input).dropChanges.empty());
    CHECK_FALSE(tree.dropdownOpen(id));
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

TEST_CASE("a disabled dropdown does not open", "[ui][dropdown]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId id = makeDropdown(tree);
    tree.control(id).enabled = false;

    static_cast<void>(press(tree, input, 110, 60));
    CHECK_FALSE(tree.dropdownOpen(id));
}
