#include "town_page.hpp"

#include <kr/data/own_texts.hpp>

namespace kr::game {

    TownPage::TownPage(ui::UiTree& tree, const EditorContext& context) : EditorPage(tree) {
        const data::LocalizedTexts& texts = context.ui.texts();
        m_title = addTitle(tree, texts.text(data::kTextEditorTitleUnits));
        constexpr int kWidth = 88;
        const auto addSubTab = [&](int x, std::uint32_t caption) {
            const ui::ControlId button = addChoiceButton(
                tree, {x, kSubTabStep - kContentStep, kWidth, kSubTabHeight}, render::kNoUiSprite, root());
            tree.control(button).text = texts.text(caption);
            tree.control(button).font = ui::FontId::Grey;
            return button;
        };
        m_housesButton = addSubTab(0, data::kTextEditorTownHouses);
        m_unitsButton = addSubTab(ui::kSidePageWidth - kWidth, data::kTextEditorTownUnits);
    }

    void TownPage::handle(const ui::UiUpdate& update, const platform::Input&, EditorSession&) {
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_housesButton) {
                m_units = false;
            } else if (click.control == m_unitsButton) {
                m_units = true;
            }
        }
    }

    void TownPage::refresh(ui::UiTree& tree, const EditorSession&) {
        // Houses are headed by the chosen house's name, not by a title naming the page.
        tree.control(m_title).visible = m_units;
        tree.control(m_housesButton).down = !m_units;
        tree.control(m_unitsButton).down = m_units;
    }

}
