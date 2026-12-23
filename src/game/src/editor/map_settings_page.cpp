#include "map_settings_page.hpp"

#include "edit_step.hpp"
#include "editor_page.hpp"

#include <kr/data/own_texts.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/game/panel_ui.hpp>

namespace kr::game {

    namespace {

        constexpr int kCheckHeight = 20;
        // The fog's section: its caption, then its checkboxes.
        constexpr int kDynamicY = 22;
        constexpr int kLockedY = 44;
        constexpr int kLockedHeight = 2 * kCheckHeight; // its caption takes two lines in some languages
        constexpr int kBackY = 92;

        content::MapFog shownFog(const EditorSession& session) {
            return session.document.data().meta.fog.value_or(content::MapFog{});
        }

    }

    MapSettingsPage::MapSettingsPage(ui::UiTree& tree, ui::ControlId page,
                                     const data::LocalizedTexts& texts) {
        m_title = tree.addLabel(
            {0, kPlainTitleStep - kPlainContentStep, ui::kSidePageWidth, ui::kSidePageTitleHeight},
            texts.text(data::kTextEditorMapSettings), ui::FontId::Outline, page, ui::TextAlign::Center);
        m_body = tree.addPanel({0, 0, kMenuPageWidth, kBackY + kMenuButtonHeight}, page);
        const auto addCheck = [&](int y, int height, std::uint32_t text) {
            const ui::ControlId id =
                tree.addCheckbox({0, y, kMenuPageWidth, height}, texts.text(text), m_body);
            tree.control(id).wrap = true;
            return id;
        };
        tree.addLabel({0, 0, kMenuPageWidth, ui::kSidePageLabelHeight}, texts.text(data::kTextEditorFog),
                      ui::FontId::Metal, m_body);
        m_dynamic = addCheck(kDynamicY, kCheckHeight, data::kTextEditorFogDynamic);
        tree.control(m_dynamic).hint = texts.text(data::kTextEditorFogDynamicHint);
        m_locked = addCheck(kLockedY, kLockedHeight, data::kTextEditorFogLocked);
        tree.control(m_locked).hint = texts.text(data::kTextEditorFogLockedHint);
        m_back = tree.addGameButton({0, kBackY, kMenuPageWidth, kMenuButtonHeight},
                                    texts.text(kMenuGoBackText), m_body);
        showView(tree);
    }

    void MapSettingsPage::handle(const ui::UiUpdate& update, EditorSession& session) {
        for (const ui::UiCheckChange& change : update.checkChanges) {
            if (change.control != m_dynamic && change.control != m_locked) {
                continue;
            }
            content::MapFog fog = shownFog(session);
            (change.control == m_dynamic ? fog.dynamic : fog.locked) = change.checked;
            editStep(session, [&](mapdoc::Stroke& stroke) { stroke.setMapFog(fog); });
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button == platform::MouseButton::Left && click.control == m_back) {
                close();
            }
        }
    }

    void MapSettingsPage::showView(ui::UiTree& tree) const {
        tree.control(m_title).visible = m_open;
        tree.control(m_body).visible = m_open;
    }

    void MapSettingsPage::refresh(ui::UiTree& tree, const EditorSession& session) const {
        const content::MapFog fog = shownFog(session);
        tree.control(m_dynamic).value = fog.dynamic ? 1 : 0;
        tree.control(m_locked).value = fog.locked ? 1 : 0;
    }

}
