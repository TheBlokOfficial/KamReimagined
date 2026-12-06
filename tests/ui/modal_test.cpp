// Modal popup: it blocks the controls outside it and takes Enter and Esc
// (main-menu recon m14-map.md 2, in git history).

#include <kr/platform/input.hpp>
#include <kr/ui/popup.hpp>
#include <kr/ui/widgets.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::platform::Input;
using kr::platform::Key;
using kr::platform::MouseButton;
using kr::ui::ControlId;
using kr::ui::ModalKey;
using kr::ui::UiTree;

namespace {

    void press(Input& input, float x, float y, bool down) {
        input.beginFrame();
        input.onPointerMoved({x, y});
        input.onMouseButton(MouseButton::Left, down);
    }

}

TEST_CASE("a modal popup blocks a click outside it, takes the pointer and answers Enter and Esc",
          "[ui][modal]") {
    UiTree tree{kr::ui::UiAssets{}};
    const ControlId page = tree.addPanel({0, 0, 1024, 768});
    const ControlId outside = tree.addButton({10, 10, 56, 40}, kr::render::kNoUiSprite, page);
    const kr::ui::Popup popup = kr::ui::addPopup(tree, page, 1024, 768, {"T", "Q", "Yes", "No"});
    Input input;

    kr::ui::showPopup(tree, popup);
    press(input, 20, 20, true);
    static_cast<void>(tree.update(input, 0));
    press(input, 20, 20, false);
    const kr::ui::UiUpdate blocked = tree.update(input, 10);
    CHECK(blocked.clicks.empty());
    CHECK(blocked.captured);

    // The Yes button sits inside the form: x = 512 - 245 + 20 + 20 = 307, y = 384 - 90 + 40 + 155 = 489.
    press(input, 330, 500, true);
    static_cast<void>(tree.update(input, 20));
    press(input, 330, 500, false);
    const kr::ui::UiUpdate yes = tree.update(input, 30);
    REQUIRE(yes.clicks.size() == 1);
    CHECK(yes.clicks[0].control == popup.yes);

    input.beginFrame();
    input.onKey(Key::Enter, true);
    CHECK(tree.update(input, 40).modalKey == ModalKey::Confirm);
    input.beginFrame();
    input.onKey(Key::Enter, false);
    input.onKey(Key::Escape, true);
    CHECK(tree.update(input, 50).modalKey == ModalKey::Cancel);

    kr::ui::hidePopup(tree, popup);
    press(input, 20, 20, true);
    static_cast<void>(tree.update(input, 60));
    press(input, 20, 20, false);
    const kr::ui::UiUpdate freed = tree.update(input, 70);
    REQUIRE(freed.clicks.size() == 1);
    CHECK(freed.clicks[0].control == outside);
    CHECK(freed.modalKey == ModalKey::None);
}
