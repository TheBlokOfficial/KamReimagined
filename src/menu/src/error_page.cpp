#include <kr/menu/error_page.hpp>
#include <kr/menu/main_page.hpp>

#include <utility>

namespace kr::menu {

    ErrorPage::ErrorPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts) {
        // The title sits at the window centre of a window the page fits in (Remake: W/2, H/2 - 20).
        tree.addLabel({kPageWidth / 2 - 300, kPageHeight / 2 - 20, 600, 20}, texts.text(315),
                      ui::FontId::Antiqua, page, ui::TextAlign::Center);
        m_message = tree.addLabel({8, kPageHeight / 2 + 10, kPageWidth - 16, 200}, {}, ui::FontId::Grey, page,
                                  ui::TextAlign::Center);
        tree.control(m_message).wrap = true;
        m_back = tree.addMenuButton({100, 630, 224, 30}, texts.text(232), page);
    }

    void ErrorPage::setMessage(ui::UiTree& tree, std::string text) const {
        tree.control(m_message).text = std::move(text);
    }

    ErrorAction ErrorPage::update(const ui::UiUpdate& update) const {
        for (const ui::UiClick& click : update.clicks) {
            if (click.button == platform::MouseButton::Left && click.control == m_back) {
                return ErrorAction::Back;
            }
        }
        return ErrorAction::None;
    }

}
