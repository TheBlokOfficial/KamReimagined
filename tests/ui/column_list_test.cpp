// Column list (main-menu slice M6a, main-menu recon m6-map.md 2, in git history): selection by the row under
// the pointer on the press, and a selection that is a stable key, not a position.

#include <kr/platform/input.hpp>
#include <kr/ui/widgets.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::platform::Input;
using kr::platform::MouseButton;
using kr::ui::ControlId;
using kr::ui::UiTree;

namespace {

    // Releases the button of the previous press, then presses again at (x, y).
    void press(UiTree& tree, Input& input, float x, float y) {
        input.beginFrame();
        input.onMouseButton(MouseButton::Left, false);
        static_cast<void>(tree.update(input));
        input.beginFrame();
        input.onPointerMoved({x, y});
        input.onMouseButton(MouseButton::Left, true);
    }

}

TEST_CASE("the wheel over a list scrolls a row per notch and never past the first or last row",
          "[ui][column_list]") {
    UiTree tree{kr::ui::UiAssets{}};
    const ControlId id = tree.addColumnList({100, 50, 300, 200});
    auto& list = tree.columnList(id);
    list.columns = {{0, "Title", kr::render::kNoUiSprite, kr::ui::TextAlign::Left}};
    for (int i = 0; i < 10; ++i) {
        list.addRow(i, {"row"});
    }
    const auto wheel = [&](float y) {
        Input input;
        input.beginFrame();
        input.onPointerMoved({120, 135});
        input.onScroll({0.0F, y});
        static_cast<void>(tree.update(input));
    };

    // 200 px, a 40 px header and 40 px rows show 4 of 10 rows, so the top row ranges over 0..6.
    wheel(-2.0F);
    CHECK(list.topRow == 2);
    wheel(-100.0F);
    CHECK(list.topRow == 6);
    wheel(100.0F);
    CHECK(list.topRow == 0);
}

TEST_CASE("a press selects the row under the pointer by its key and a refill in another order keeps it",
          "[ui][column_list]") {
    UiTree tree{kr::ui::UiAssets{}};
    const ControlId id = tree.addColumnList({100, 50, 300, 200});
    auto& list = tree.columnList(id);
    list.columns = {{0, "Title", kr::render::kNoUiSprite, kr::ui::TextAlign::Left}};
    list.addRow(7, {"a"});
    list.addRow(3, {"b"});
    list.addRow(9, {"c"});

    // Header 40 px, rows 40 px: y 50 + 40 + 40 + 5 is the second row, key 3.
    Input input;
    press(tree, input, 120, 135);
    kr::ui::UiUpdate update = tree.update(input);
    REQUIRE(update.selections.size() == 1);
    CHECK(update.selections[0].key == 3);
    CHECK(list.selectedKey() == 3);
    CHECK(list.selectedRow() == 1);
    CHECK(update.headerClicks.empty());

    list.clear();
    list.addRow(9, {"c"});
    list.addRow(3, {"b"});
    list.addRow(7, {"a"});
    CHECK(list.selectedKey() == 3);
    CHECK(list.selectedRow() == 1);

    // A header press selects nothing and reports the column; a press below the last row keeps the selection.
    press(tree, input, 120, 60);
    update = tree.update(input);
    CHECK(update.selections.empty());
    REQUIRE(update.headerClicks.size() == 1);
    CHECK(update.headerClicks[0].column == 0);
    press(tree, input, 120, 240);
    CHECK(tree.update(input).selections.empty());
    CHECK(list.selectedKey() == 3);
}

TEST_CASE("the keys move the selection by a row or a page, stop at the ends and keep it in view",
          "[ui][column_list]") {
    UiTree tree{kr::ui::UiAssets{}};
    const ControlId id = tree.addColumnList({100, 50, 300, 200});
    auto& list = tree.columnList(id);
    list.columns = {{0, "Title", kr::render::kNoUiSprite, kr::ui::TextAlign::Left}};
    for (int i = 0; i < 10; ++i) {
        list.addRow(i, {"row"});
    }
    tree.setKeyList(id);
    const auto tap = [&](kr::platform::Key key) {
        Input input;
        input.beginFrame();
        input.onKey(key, true);
        return tree.update(input, 0);
    };
    using kr::platform::Key;

    // 4 rows are visible. From no selection Down selects the first row.
    CHECK(tap(Key::Down).selections.at(0).key == 0);
    static_cast<void>(tap(Key::Up));
    CHECK(list.selectedRow() == 0);
    static_cast<void>(tap(Key::PageDown));
    CHECK(list.selectedRow() == 4);
    CHECK(list.topRow == 1);
    static_cast<void>(tap(Key::End));
    CHECK(list.selectedRow() == 9);
    CHECK(list.topRow == 6);
    static_cast<void>(tap(Key::Down));
    CHECK(list.selectedRow() == 9);
    static_cast<void>(tap(Key::Home));
    CHECK(list.selectedRow() == 0);
    CHECK(list.topRow == 0);
    CHECK(tap(Key::Enter).activations.at(0).key == 0);
}

TEST_CASE("two presses on the same row within the double-click time activate it, a later one does not",
          "[ui][column_list]") {
    UiTree tree{kr::ui::UiAssets{}};
    const ControlId id = tree.addColumnList({100, 50, 300, 200});
    auto& list = tree.columnList(id);
    list.columns = {{0, "Title", kr::render::kNoUiSprite, kr::ui::TextAlign::Left}};
    list.addRow(7, {"a"});
    list.addRow(3, {"b"});
    const auto click = [&](float y, std::int64_t ms) {
        Input input;
        input.beginFrame();
        input.onPointerMoved({120, y});
        input.onMouseButton(MouseButton::Left, true);
        const auto update = tree.update(input, ms);
        input.beginFrame();
        input.onMouseButton(MouseButton::Left, false);
        static_cast<void>(tree.update(input, ms));
        return update;
    };

    CHECK(click(135, 1000).activations.empty());
    CHECK(click(135, 1400).activations.size() == 1); // same row (key 3) after 400 ms
    CHECK(click(135, 1500).activations.empty());     // a third press starts a new pair
    CHECK(click(135, 2100).activations.empty());     // 600 ms later
    CHECK(click(95, 2200).activations.empty());      // another row
}

TEST_CASE("a press on a disabled cell neither selects the row nor starts a double click",
          "[ui][column_list]") {
    UiTree tree{kr::ui::UiAssets{}};
    const ControlId id = tree.addColumnList({100, 50, 300, 200});
    auto& list = tree.columnList(id);
    list.showHeader = false;
    list.rowHeight = 20;
    list.columns = {{0, "A", kr::render::kNoUiSprite, kr::ui::TextAlign::Left},
                    {100, "B", kr::render::kNoUiSprite, kr::ui::TextAlign::Left}};
    list.addRow(5, {"x", "y"}, {}, {}, {}, {true, false});

    Input input;
    press(tree, input, 250, 60); // column B of row 0: disabled
    CHECK(tree.update(input).selections.empty());
    CHECK(list.selectedKey() == kr::ui::kNoListKey);

    press(tree, input, 120, 60); // column A: enabled
    CHECK(tree.update(input).selections.size() == 1);
    CHECK(list.selectedKey() == 5);
}

TEST_CASE("a clipped cell's hint box starts at its column, one pixel above the row, and only when the text "
          "overflows",
          "[ui]") {
    kr::ui::ColumnListState state;
    state.rowHeight = 20;
    state.headerHeight = 24;
    state.columns.push_back({0, "", kr::render::kNoUiSprite, kr::ui::TextAlign::Left});
    state.columns.push_back({100, "", kr::render::kNoUiSprite, kr::ui::TextAlign::Left}); // 104 wide in 204
    for (int i = 0; i < 3; ++i) {
        state.addRow(i, {"a", "b"});
    }
    const kr::ui::Box list{45, 240, 204, 465};
    CHECK_FALSE(kr::ui::clippedCellHint(state, list, 1, 1, 100).has_value()); // the column less 4
    CHECK_FALSE(kr::ui::clippedCellHint(state, list, 1, 1, 0).has_value());
    const auto hint = kr::ui::clippedCellHint(state, list, 1, 1, 101);
    REQUIRE(hint.has_value());
    CHECK(hint->x == 145);
    CHECK(hint->y == 240 + 24 + 20 - 1);
    CHECK(hint->width == 109);
    CHECK(hint->height == 21);
}
