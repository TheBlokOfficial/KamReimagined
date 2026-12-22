#pragma once

#include "game_ui.hpp"
#include "screen.hpp"

#include <kr/menu/main_page.hpp>
#include <kr/platform/window.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>

namespace kr::game {

    // The map editor's screen, so far a placeholder that names what it was opened on and offers Quick play
    // and Quit. Quick play asks to play the map file as it is on disk; a new map has no file yet, so the
    // button stays disabled. A launch shows its loading and error views here; Back or Esc leaves the error
    // view for editing, and Quit or Esc while editing asks to close the editor.
    class EditorScreen final : public Screen {
    public:
        // Borrows the window and `ui` for its lifetime; the language must not change meanwhile.
        EditorScreen(platform::Window& window, GameUi& ui, menu::EditorSource source);

        [[nodiscard]] Transition frame() override;
        void onEnter() override;
        [[nodiscard]] ui::ClickSound takeClickSound() override {
            return std::exchange(m_clickSound, ui::ClickSound::None);
        }
        void showLoading(const std::string& title) override;
        void showLaunchError(const std::string& text) override;

    private:
        enum class View : std::uint8_t { Editing, Loading, Error };

        void show(View view);
        void place(platform::FramebufferSize logical);

        platform::Window& m_window;
        GameUi& m_ui;
        ui::UiTree m_tree;
        View m_view = View::Editing;
        std::filesystem::path m_mapPath; // empty: a new map
        ui::ClickSound m_clickSound = ui::ClickSound::None;
        ui::ControlId m_background = ui::kNoControl;
        ui::ControlId m_page = ui::kNoControl;
        ui::ControlId m_title = ui::kNoControl;
        ui::ControlId m_sourceName = ui::kNoControl;
        ui::ControlId m_play = ui::kNoControl;
        ui::ControlId m_quit = ui::kNoControl;
        ui::ControlId m_loading = ui::kNoControl;
        ui::ControlId m_errorHeader = ui::kNoControl;
        ui::ControlId m_errorText = ui::kNoControl;
        ui::ControlId m_errorBack = ui::kNoControl;
    };

}
