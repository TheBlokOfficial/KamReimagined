// Radio group (main-menu slice M7d): the selection moves on the mouse release over an item, the selected
// item and a disabled group report nothing.

#include <kr/platform/input.hpp>
#include <kr/ui/widgets.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::platform::Input;
using kr::platform::MouseButton;
using kr::ui::ControlId;
using kr::ui::UiTree;
using kr::ui::UiUpdate;

namespace {

    // A full click at (x, y); returns the update of the release frame.
    UiUpdate clickAt(UiTree& tree, Input& input, float x, float y) {
        input.beginFrame();
        input.onPointerMoved({x, y});
        input.onMouseButton(MouseButton::Left, true);
        static_cast<void>(tree.update(input));
        input.beginFrame();
        input.onMouseButton(MouseButton::Left, false);
        return tree.update(input);
    }

    ControlId makeGroup(UiTree& tree) {
        const ControlId id = tree.addRadioGroup({100, 50, 120, 60});
        tree.setRadioItems(id, {"a", "b", "c", "d"});
        return id;
    }

}

TEST_CASE("a release over an item selects it and reports one change", "[ui][radio]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId id = makeGroup(tree);
    CHECK(tree.radioSelected(id) == 0);

    const UiUpdate update = clickAt(tree, input, 110, 50 + 2 * 15 + 3);
    CHECK(tree.radioSelected(id) == 2);
    REQUIRE(update.radioChanges.size() == 1);
    CHECK(update.radioChanges[0].control == id);
    CHECK(update.radioChanges[0].index == 2);
}

TEST_CASE("a click on the selected item and the setter report nothing", "[ui][radio]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId id = makeGroup(tree);

    CHECK(clickAt(tree, input, 110, 55).radioChanges.empty());
    tree.setRadioSelected(id, 3);
    CHECK(tree.radioSelected(id) == 3);
    CHECK(clickAt(tree, input, 110, 50 + 3 * 15 + 1).radioChanges.empty());
    CHECK(tree.radioSelected(id) == 3);
}

TEST_CASE("a disabled radio group ignores clicks", "[ui][radio]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId id = makeGroup(tree);
    tree.control(id).enabled = false;

    CHECK(clickAt(tree, input, 110, 50 + 15 + 1).radioChanges.empty());
    CHECK(tree.radioSelected(id) == 0);
}
