#include "town_page.hpp"

#include <kr/data/own_texts.hpp>

#include <algorithm>

namespace kr::game {

    namespace {

        // The sub-tabs, in Sub's order: their pictures (GUI.rxx, those of the original editor's town tabs)
        // and names.
        constexpr std::array<std::int32_t, TownPage::kSubCount> kSubSprites{391, 141};
        constexpr std::array<std::uint32_t, TownPage::kSubCount> kSubHints{data::kTextEditorTownHouses,
                                                                           data::kTextEditorTownUnits};

    }

    TownPage::TownPage(ui::UiTree& tree, const data::LocalizedTexts& texts) : EditorPage(tree) {
        m_title = addTitle(tree, texts.text(data::kTextEditorTitleUnits));
        for (std::size_t i = 0; i < m_subButtons.size(); ++i) {
            m_subButtons[i] =
                tree.addButton(subTabBox(static_cast<int>(i)), tree.gui(kSubSprites[i]), root());
            tree.control(m_subButtons[i]).hint = texts.text(kSubHints[i]);
        }
    }

    void TownPage::handle(const ui::UiUpdate& update, const platform::Input&, EditorSession&) {
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            const auto picked = std::ranges::find(m_subButtons, click.control);
            if (picked != m_subButtons.end()) {
                m_chosen = static_cast<Sub>(picked - m_subButtons.begin());
            }
        }
    }

    void TownPage::refresh(ui::UiTree& tree, const EditorSession&) {
        // Houses are headed by the chosen house's name, not by a title naming the page.
        tree.control(m_title).visible = m_chosen == Sub::Units;
        for (std::size_t i = 0; i < m_subButtons.size(); ++i) {
            tree.control(m_subButtons[i]).down = i == static_cast<std::size_t>(m_chosen);
        }
    }

}
