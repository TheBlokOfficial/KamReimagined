#include <kr/menu/loading_screen.hpp>
#include <kr/menu/main_page.hpp>
#include <kr/ui/panel_kit.hpp>

#include <algorithm>
#include <utility>

namespace kr::menu {

    LoadingScreen::LoadingScreen(ui::UiAssets assets, std::string title)
        : m_tree(std::move(assets)), m_background(m_tree.addImage({}, m_tree.guiMain(17))),
          m_page(ui::addPage(m_tree, {0, 0, kPageWidth, kPageHeight})) {
        ui::Control& background = m_tree.control(m_background);
        background.tileX = true;
        background.tileY = true;
        // The menu's framed page and loading title (menu.cpp), then Remake's grey status line 30 px below
        // the title (KM_GUIMenuLoading: h/2 - 20 and h/2 + 10).
        const ui::ControlId frame = ui::addIcon(m_tree, {-18, -18, 1071, 822}, m_page);
        m_tree.control(frame).sprite = m_tree.guiMain(18);
        (void)m_tree.addLabel({512 - 300, kPageHeight / 2 - 20 - 10, 600, 20}, std::move(title),
                              ui::FontId::Outline, m_page, ui::TextAlign::Center);
        m_status = m_tree.addLabel({512 - 300, kPageHeight / 2 + 10 - 10, 600, 20}, {}, ui::FontId::Grey,
                                   m_page, ui::TextAlign::Center);
        m_bar = m_tree.addPercentBar({512 - 150, kPageHeight / 2 + 30, 300, 20}, m_page);
        (void)ui::showPage(m_tree, m_page, true);
    }

    void LoadingScreen::setStatus(std::string status, float progress) {
        m_tree.control(m_status).text = std::move(status);
        m_tree.control(m_bar).percent = progress;
    }

    void LoadingScreen::layout(platform::FramebufferSize framebuffer) {
        // Tiled and centred as Menu::update does it, so the start and the menu line up.
        ui::placeCentredTiling(m_tree, m_background, framebuffer.width, framebuffer.height);
        const int height = std::min(framebuffer.height, kPageHeight);
        m_tree.control(m_page).box.height = height;
        ui::placePage(m_tree, m_page, (framebuffer.width - kPageWidth) / 2,
                      (framebuffer.height - height) / 2);
    }

}
