#include <kr/menu/menu.hpp>
#include <kr/ui/panel_kit.hpp>

#include <algorithm>
#include <utility>

namespace kr::menu {

    namespace {

        // The frame is drawn on every page, a little larger than the page itself (menu-shell.md). It is the
        // page's first child, so the page's own controls draw over it.
        ui::ControlId addFramedPage(ui::UiTree& tree) {
            const ui::ControlId page = ui::addPage(tree, {0, 0, kPageWidth, kPageHeight});
            const ui::ControlId frame = ui::addIcon(tree, {-18, -18, 1071, 822}, page);
            tree.control(frame).sprite = tree.guiMain(18);
            return page;
        }

    }

    Menu::Menu(ui::UiAssets assets, const data::LocalizedTexts& texts)
        : m_tree(std::move(assets)), m_background(m_tree.addImage({}, m_tree.guiMain(17))),
          m_page(addFramedPage(m_tree)), m_main(m_tree, m_page, texts) {
        ui::Control& background = m_tree.control(m_background);
        background.tileX = true;
        background.tileY = true;
        (void)ui::showPage(m_tree, m_page, true);
    }

    MenuRequest Menu::update(const platform::Input& input, platform::FramebufferSize framebuffer) {
        m_tree.control(m_background).box = {0, 0, framebuffer.width, framebuffer.height};
        // Never scaled: the page keeps its size and is centred, clipped to the window's height.
        const int height = std::min(framebuffer.height, kPageHeight);
        m_tree.control(m_page).box.height = height;
        ui::placePage(m_tree, m_page, (framebuffer.width - kPageWidth) / 2,
                      (framebuffer.height - height) / 2);
        return m_main.update(m_tree.update(input));
    }

}
