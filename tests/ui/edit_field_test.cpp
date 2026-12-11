// Edit field focus: a left press focuses an edit, a press elsewhere unfocuses, and typed text lands only in
// the focused edit, which leaves Enter and Esc to the page.

#include <kr/platform/input.hpp>
#include <kr/ui/widgets.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::platform::Input;
using kr::platform::Key;
using kr::platform::MouseButton;
using kr::ui::ControlId;
using kr::ui::UiTree;

namespace {

    void press(UiTree& tree, Input& input, float x, float y) {
        input.beginFrame();
        input.onPointerMoved({x, y});
        input.onMouseButton(MouseButton::Left, true);
        static_cast<void>(tree.update(input));
    }

    void release(UiTree& tree, Input& input) {
        input.beginFrame();
        input.onMouseButton(MouseButton::Left, false);
        static_cast<void>(tree.update(input));
    }

}

TEST_CASE("typed text lands only in the focused edit", "[ui][edit]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId first = tree.addEdit({10, 10, 100, 20});
    const ControlId second = tree.addEdit({10, 50, 100, 20});

    press(tree, input, 20, 20);
    release(tree, input);
    CHECK(tree.focusedEdit() == first);

    input.beginFrame();
    input.onChar(U'a');
    input.onKey(Key::Enter, true);
    static_cast<void>(tree.update(input));
    CHECK(tree.editText(first) == "a");
    CHECK(tree.editText(second).empty());

    press(tree, input, 20, 60);
    release(tree, input);
    CHECK(tree.focusedEdit() == second);

    press(tree, input, 300, 300);
    release(tree, input);
    CHECK(tree.focusedEdit() == kr::ui::kNoControl);
    input.beginFrame();
    input.onChar(U'b');
    static_cast<void>(tree.update(input));
    CHECK(tree.editText(first) == "a");
    CHECK(tree.editText(second).empty());
}

TEST_CASE("a hidden edit loses the focus", "[ui][edit]") {
    UiTree tree{kr::ui::UiAssets{}};
    Input input;
    const ControlId edit = tree.addEdit({10, 10, 100, 20});
    tree.focusEdit(edit);
    CHECK(tree.focusedEdit() == edit);
    tree.control(edit).visible = false;
    input.beginFrame();
    input.onChar(U'x');
    static_cast<void>(tree.update(input));
    CHECK(tree.focusedEdit() == kr::ui::kNoControl);
    CHECK(tree.editText(edit).empty());
}
