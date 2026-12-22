// The editor's menu page asks before a new map, another map or leaving loses unsaved changes: nothing
// shows otherwise until the work is gone.

#include "editor/menu_page.hpp"

#include <catch2/catch_test_macros.hpp>

#include <vector>

namespace {

    using kr::game::EditorRequest;

    struct Menu {
        kr::ui::UiTree tree{kr::ui::UiAssets{}};
        kr::data::LocalizedTexts texts;
        kr::game::EditorMenuPage page{tree, texts, [](bool) {
                                          kr::content::MapEntry map;
                                          map.name = "Other";
                                          map.mapPath = "Other/Other.krmap";
                                          return std::vector<kr::content::MapEntry>{map};
                                      }};
        kr::ui::ControlId end = tree.addPanel({});

        // The controls of `kind` the player sees, in the order they were made.
        [[nodiscard]] std::vector<kr::ui::ControlId> shown(kr::ui::ControlKind kind) {
            page.showView(tree);
            std::vector<kr::ui::ControlId> found;
            for (kr::ui::ControlId id = page.root(); id < end; ++id) {
                bool visible = tree.control(id).kind == kind;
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
            click.control = shown(kr::ui::ControlKind::Button).at(button);
            update.clicks.push_back(click);
            page.click(update, unsaved);
        }
    };

    // The menu's buttons, top to bottom.
    constexpr std::size_t kNew = 0;
    constexpr std::size_t kLoad = 1;
    constexpr std::size_t kClose = 5;

    // Goes from the menu to the choice that opens a new map, the listed one, or closes the editor.
    void choose(Menu& menu, std::size_t button, bool unsaved) {
        menu.press(button, unsaved);
        if (button == kNew) {
            menu.press(0, unsaved); // Create
        } else if (button == kLoad) {
            kr::ui::UiUpdate update;
            update.activations.push_back(
                {.control = menu.shown(kr::ui::ControlKind::ColumnList).at(0), .key = 0});
            update.selections.push_back({.control = update.activations[0].control, .key = 0});
            menu.page.click(update, unsaved);
        }
    }

}

TEST_CASE("The editor's menu asks before unsaved changes are lost", "[game][editor]") {
    for (const std::size_t button : {kNew, kLoad, kClose}) {
        INFO("menu button " << button);
        const EditorRequest::Kind kind =
            button == kClose ? EditorRequest::Kind::Quit : EditorRequest::Kind::Open;

        Menu clean;
        choose(clean, button, false);
        const auto direct = clean.page.takeRequest();
        REQUIRE(direct);
        CHECK(direct->kind == kind);

        Menu dirty;
        choose(dirty, button, true);
        CHECK_FALSE(dirty.page.takeRequest());
        dirty.press(1, true); // Go back
        CHECK_FALSE(dirty.page.takeRequest());
        dirty.page.home();
        choose(dirty, button, true);
        dirty.press(0, true); // agrees
        const auto agreed = dirty.page.takeRequest();
        REQUIRE(agreed);
        CHECK(agreed->kind == kind);
    }
}
