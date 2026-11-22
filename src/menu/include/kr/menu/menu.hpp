#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/menu/main_page.hpp>
#include <kr/platform/input.hpp>
#include <kr/platform/window.hpp>
#include <kr/render/ui_draw_list.hpp>
#include <kr/ui/widgets.hpp>

namespace kr::menu {

    // The main menu (ADR-0024): one widget tree, a page panel centred in the window and one class per page.
    // It reports what the player asked for and reads no simulation state.
    class Menu {
    public:
        // `assets` as ui::UiTree takes them (the fonts must outlive the menu); `texts` give the captions.
        Menu(ui::UiAssets assets, const data::LocalizedTexts& texts);

        // One frame: places the page for `framebuffer`, then reads the mouse from `input`.
        [[nodiscard]] MenuRequest update(const platform::Input& input, platform::FramebufferSize framebuffer);

        void draw(render::UiDrawList& list, int windowHeight) const { m_tree.draw(list, windowHeight); }

    private:
        ui::UiTree m_tree;
        ui::ControlId m_background = ui::kNoControl;
        ui::ControlId m_page = ui::kNoControl;
        MainPage m_main;
    };

}
