#pragma once

#include <kr/platform/window.hpp>
#include <kr/render/ui_draw_list.hpp>
#include <kr/ui/widgets.hpp>

#include <string>

namespace kr::menu {

    // The page shown while the game starts (deviation #70): the menu's loading page (tiled background,
    // frame, the title) with a status line under it like Remake's KM_GUIMenuLoading, and a percent bar for
    // the steps done, as Remake's start-up splash has. It needs no game data, only the UI's sprites and
    // fonts.
    class LoadingScreen {
    public:
        // `assets` as ui::UiTree takes them (the fonts must outlive the screen); `title` is TX 314.
        LoadingScreen(ui::UiAssets assets, std::string title);

        // What is loading now and the share of the steps done, 0..1.
        void setStatus(std::string status, float progress);

        // Places the page for `framebuffer`, the logical size as for Menu::update.
        void layout(platform::FramebufferSize framebuffer);

        void draw(render::UiDrawList& list, int windowHeight) const { m_tree.draw(list, windowHeight); }

    private:
        ui::UiTree m_tree;
        ui::ControlId m_background;
        ui::ControlId m_page;
        ui::ControlId m_status = ui::kNoControl;
        ui::ControlId m_bar = ui::kNoControl;
    };

}
