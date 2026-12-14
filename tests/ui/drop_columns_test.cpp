// DropColumns: a press on the box opens the column list, a press on an enabled cell selects the row, reports
// when the column triggers a change and closes an autoClose list; a disabled cell selects nothing; without
// autoClose the list stays open until the box is pressed.

#include <kr/platform/input.hpp>
#include <kr/ui/widgets.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::platform::Input;
using kr::platform::MouseButton;
using kr::ui::ControlId;
using kr::ui::UiTree;
using kr::ui::UiUpdate;

namespace {

    UiUpdate click(UiTree& tree, Input& input, float x, float y) {
        input.beginFrame();
        input.onPointerMoved({x, y});
        input.onMouseButton(MouseButton::Left, true);
        UiUpdate pressed = tree.update(input);
        input.beginFrame();
        input.onMouseButton(MouseButton::Left, false);
        static_cast<void>(tree.update(input));
        return pressed;
    }

    // The box is 100..300 x 50..70; the list opens under it, rows of 20 px from y = 70, columns at 0 and 100.
    // Row key 12 has a disabled first cell; the second column does not trigger a change.
    ControlId makeDrop(UiTree& tree, bool autoClose) {
        const ControlId id = tree.addDropColumns({100, 50, 200, 20});
        kr::ui::DropColumnsState& state = tree.dropColumns(id);
        state.autoClose = autoClose;
        state.list.showHeader = false;
        state.list.columns = {{0, "", kr::render::kNoUiSprite, kr::ui::TextAlign::Left, true},
                              {100, "", kr::render::kNoUiSprite, kr::ui::TextAlign::Left, false}};
        state.list.addRow(11, {"a", "x"});
        state.list.addRow(12, {"b", "y"}, {}, {}, {}, {false, true});
        state.list.addRow(13, {"c", "z"});
        return id;
    }

}

TEST_CASE("a press on an enabled cell selects the row, reports and closes the list", "[ui][drop_columns]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId id = makeDrop(tree, true);

    static_cast<void>(click(tree, input, 110, 60));
    REQUIRE(tree.dropColumnsOpen(id));

    const UiUpdate picked = click(tree, input, 110, 70 + 2 * 20 + 5);
    REQUIRE(picked.dropChanges.size() == 1);
    CHECK(picked.dropChanges[0].control == id);
    CHECK(picked.dropChanges[0].index == 2);
    CHECK(tree.dropColumns(id).list.selectedKey() == 13);
    CHECK_FALSE(tree.dropColumnsOpen(id));
}

TEST_CASE("a disabled cell selects nothing and a column that does not trigger selects without a report",
          "[ui][drop_columns]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId id = makeDrop(tree, true);

    static_cast<void>(click(tree, input, 110, 60));
    CHECK(click(tree, input, 110, 70 + 20 + 5).dropChanges.empty());
    CHECK(tree.dropColumns(id).list.selectedKey() == kr::ui::kNoListKey);

    static_cast<void>(click(tree, input, 110, 60));
    REQUIRE(tree.dropColumnsOpen(id));
    CHECK(click(tree, input, 210, 70 + 5).dropChanges.empty());
    CHECK(tree.dropColumns(id).list.selectedKey() == 11);
}

TEST_CASE("a press on a non-triggering column reports a cell click every time", "[ui][drop_columns]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId id = makeDrop(tree, false);

    static_cast<void>(click(tree, input, 110, 60));
    for (int i = 0; i < 2; ++i) {
        const UiUpdate update = click(tree, input, 210, 70 + 20 + 5);
        REQUIRE(update.dropCellClicks.size() == 1);
        CHECK(update.dropCellClicks[0].control == id);
        CHECK(update.dropCellClicks[0].row == 1);
        CHECK(update.dropCellClicks[0].column == 1);
        CHECK(update.dropChanges.empty());
    }
    CHECK(click(tree, input, 110, 70 + 5).dropCellClicks.empty());
}

TEST_CASE("without autoClose the list stays open until the box is pressed", "[ui][drop_columns]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId id = makeDrop(tree, false);

    static_cast<void>(click(tree, input, 110, 60));
    REQUIRE(tree.dropColumnsOpen(id));
    CHECK(click(tree, input, 110, 70 + 5).dropChanges.size() == 1);
    CHECK(tree.dropColumnsOpen(id));
    static_cast<void>(click(tree, input, 500, 400));
    CHECK(tree.dropColumnsOpen(id));
    static_cast<void>(click(tree, input, 110, 60));
    CHECK_FALSE(tree.dropColumnsOpen(id));
}

TEST_CASE("a list without autoClose gives way to another drop-down pressed while it is open",
          "[ui][drop_columns]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId slot = makeDrop(tree, false);
    const ControlId other = tree.addDropColumns({100, 300, 200, 20});
    kr::ui::DropColumnsState& state = tree.dropColumns(other);
    state.list.showHeader = false;
    state.list.columns = {{0, "", kr::render::kNoUiSprite, kr::ui::TextAlign::Left, true}};
    state.list.addRow(21, {"m"});

    static_cast<void>(click(tree, input, 110, 60));
    REQUIRE(tree.dropColumnsOpen(slot));
    static_cast<void>(click(tree, input, 110, 310));
    CHECK(tree.dropColumnsOpen(other));
    CHECK_FALSE(tree.dropColumnsOpen(slot));
}

TEST_CASE("a press outside an autoClose list closes it without a change", "[ui][drop_columns]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId id = makeDrop(tree, true);

    static_cast<void>(click(tree, input, 110, 60));
    REQUIRE(tree.dropColumnsOpen(id));
    CHECK(click(tree, input, 500, 400).dropChanges.empty());
    CHECK_FALSE(tree.dropColumnsOpen(id));
    CHECK(tree.dropColumns(id).list.selectedKey() == kr::ui::kNoListKey);
}
