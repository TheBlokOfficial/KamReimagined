// The editor's menu page asks before leaving loses unsaved changes: nothing shows otherwise until the work
// is gone.

#include "editor/menu_page.hpp"

#include <catch2/catch_test_macros.hpp>

#include <vector>

namespace {

    using kr::game::EditorRequest;

    struct Menu {
        kr::ui::UiTree tree{kr::ui::UiAssets{}};
        kr::data::LocalizedTexts texts;
        kr::game::EditorMenuPage page{tree, texts};
        kr::ui::ControlId end = tree.addPanel({});

        // The buttons the player sees, in the order they were made.
        [[nodiscard]] std::vector<kr::ui::ControlId> buttons() {
            page.showView(tree);
            std::vector<kr::ui::ControlId> found;
            for (kr::ui::ControlId id = page.root(); id < end; ++id) {
                bool visible = tree.control(id).kind == kr::ui::ControlKind::Button;
                for (auto at = id; visible && at != page.root(); at = tree.control(at).parent) {
                    visible = tree.control(at).visible;
                }
                if (visible) {
                    found.push_back(id);
                }
            }
            return found;
        }

        void press(std::size_t button, bool unsaved) {
            kr::ui::UiUpdate update;
            kr::ui::UiClick click;
            click.control = buttons().at(button);
            update.clicks.push_back(click);
            page.click(update, unsaved);
        }
    };

    // The menu's button that closes the editor.
    constexpr std::size_t kClose = 5;

}

TEST_CASE("The editor's menu asks before unsaved changes are lost", "[game][editor]") {
    Menu clean;
    clean.press(kClose, false);
    const auto direct = clean.page.takeRequest();
    REQUIRE(direct);
    CHECK(direct->kind == EditorRequest::Kind::Quit);

    Menu dirty;
    dirty.press(kClose, true);
    CHECK_FALSE(dirty.page.takeRequest());
    dirty.press(1, true); // Go back
    CHECK_FALSE(dirty.page.takeRequest());
    dirty.press(kClose, true);
    dirty.press(0, true); // agrees
    const auto agreed = dirty.page.takeRequest();
    REQUIRE(agreed);
    CHECK(agreed->kind == EditorRequest::Kind::Quit);
}

TEST_CASE("Closing the window puts the unsaved-changes question up from any view", "[game][editor]") {
    Menu menu;
    menu.page.askName("map", {}); // closing while a name is being asked for
    menu.page.askClose();
    CHECK(menu.page.asking());
    CHECK_FALSE(menu.page.atHome());
    CHECK_FALSE(menu.page.takeRequest());
    menu.press(1, true); // Go back
    CHECK_FALSE(menu.page.asking());
}
