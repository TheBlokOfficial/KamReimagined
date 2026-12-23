#include "menu_page.hpp"

#include <kr/data/own_texts.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/game/panel_ui.hpp>

namespace kr::game {

    namespace {

        // As far under the tabs as the match's page is under its own.
        constexpr int kSubPageY = kGroupPageOffsetY - kTabOffsetY - kPlainContentStep;

        // The match's menu column, as far under the tabs. The gap parts what concerns the map from what
        // concerns the program.
        constexpr int kSaveY = ui::kSidePageTop;
        constexpr int kTryY = kSaveY + ui::kSidePageButtonStep;
        constexpr int kResizeY = kTryY + ui::kSidePageButtonStep;
        constexpr int kMapSettingsY = kResizeY + ui::kSidePageButtonStep;
        constexpr int kSettingsY = kMapSettingsY + kMenuButtonHeight + kMenuQuitGap;
        constexpr int kLeaveY = kSettingsY + ui::kSidePageButtonStep;

        constexpr int kStatusY = kLeaveY + kMenuButtonHeight + ui::kSidePageGap;
        constexpr int kStatusHeight = 5 * ui::kSidePageLabelHeight;

    }

    EditorMenuPage::EditorMenuPage(ui::UiTree& tree, const data::LocalizedTexts& texts)
        : EditorPage(tree), m_tree(tree), m_entry(tree, root(), texts), m_mapSettings(tree, root(), texts),
          m_resize(tree, root(), texts) {
        const auto addPage = [&] {
            return tree.addPanel({0, kSubPageY, kMenuPageWidth, ui::kSidePageHeight}, root());
        };
        m_resizeTitle = addTitle(tree, texts.text(data::kTextEditorResize));
        m_title = addTitle(tree, texts.text(data::kTextEditorSaveTitle)); // the name entry's

        m_menuRoot = addPage();
        const auto addButton = [&](int y, std::uint32_t text) {
            return tree.addGameButton({0, y, kMenuPageWidth, kMenuButtonHeight}, texts.text(text),
                                      m_menuRoot);
        };
        m_save = addButton(kSaveY, data::kTextEditorSaveMap);
        m_try = addButton(kTryY, data::kTextEditorTry);
        m_resizeButton = addButton(kResizeY, data::kTextEditorResize);
        m_openMapSettings = addButton(kMapSettingsY, data::kTextEditorMapSettings);
        m_settings = addButton(kSettingsY, kMenuSettingsText);
        m_leave = addButton(kLeaveY, data::kTextEditorDiscard);
        m_statusLabel = tree.addLabel({0, kStatusY, kMenuPageWidth, kStatusHeight}, {}, ui::FontId::Grey,
                                      m_menuRoot, ui::TextAlign::Center);
        tree.control(m_statusLabel).wrap = true;

        m_quitRoot = addPage();
        m_confirm = addQuitPage(tree, m_quitRoot, texts.text(data::kTextEditorUnsaved),
                                texts.text(data::kTextEditorDiscard), texts.text(kMenuGoBackText));
        for (const ui::ControlId id : {m_statusLabel, m_quitRoot}) {
            tree.control(id).visible = false;
        }
    }

    void EditorMenuPage::handle(const ui::UiUpdate& update, const platform::Input&, EditorSession& session) {
        if (m_entry.isOpen()) {
            if (const std::optional<NameEntry::Result> result = m_entry.handle(m_tree, update)) {
                apply(*result);
            }
            return;
        }
        if (m_mapSettings.isOpen()) {
            m_mapSettings.handle(update, session);
            return;
        }
        if (m_resize.isOpen()) {
            if (m_resize.handle(m_tree, update, session)) {
                m_resize.close(m_tree);
            }
            return;
        }
        click(update, session.document.unsaved());
    }

    void EditorMenuPage::openResize(const mapdoc::MapResize& by) {
        home();
        m_resize.open(m_tree, by);
    }

    void EditorMenuPage::click(const ui::UiUpdate& update, bool unsaved) {
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (m_asked) {
                if (click.control == m_confirm.yes) {
                    m_asked = false;
                    m_request = EditorRequest{.kind = EditorRequest::Kind::Quit};
                } else if (click.control == m_confirm.back) {
                    m_asked = false;
                }
            } else if (click.control == m_save) {
                m_request = EditorRequest{.kind = EditorRequest::Kind::AskName};
            } else if (click.control == m_try) {
                requestTry();
            } else if (click.control == m_resizeButton) {
                m_resize.open(m_tree);
            } else if (click.control == m_openMapSettings) {
                m_mapSettings.open();
            } else if (click.control == m_settings) {
                m_request = EditorRequest{.kind = EditorRequest::Kind::Settings};
            } else if (click.control == m_leave) {
                if (unsaved) {
                    m_asked = true;
                } else {
                    m_request = EditorRequest{.kind = EditorRequest::Kind::Quit};
                }
            }
        }
    }

    void EditorMenuPage::textKeys(ui::UiTree& tree, const platform::Input& keys) {
        if (const std::optional<NameEntry::Result> result = m_entry.handleKeys(tree, keys)) {
            apply(*result);
        }
        if (m_resize.hasFocus(tree)) {
            if (keys.wasPressed(platform::Key::Escape)) {
                m_resize.close(tree);
            } else if (keys.wasPressed(platform::Key::Enter)) {
                tree.clearFocus(); // applying takes the button, so a cut is never made by a stray Enter
            }
        }
    }

    void EditorMenuPage::apply(const NameEntry::Result& result) {
        if (result.name) {
            m_request = EditorRequest{.kind = EditorRequest::Kind::Save, .name = *result.name};
        } else {
            m_entry.close(m_tree);
        }
    }

    void EditorMenuPage::home() {
        m_entry.close(m_tree);
        m_resize.close(m_tree);
        m_mapSettings.close();
        m_asked = false;
    }

    bool EditorMenuPage::escape() {
        if (m_mapSettings.isOpen()) {
            m_mapSettings.close();
            return true;
        }
        if (m_entry.isOpen()) {
            m_entry.close(m_tree);
            return true;
        }
        if (m_resize.isOpen()) {
            m_resize.close(m_tree);
            return true;
        }
        return std::exchange(m_asked, false);
    }

    void EditorMenuPage::refresh(ui::UiTree& tree, const EditorSession& session) {
        m_mapSettings.refresh(tree, session);
        showView(tree);
        m_resize.refresh(tree, session);
    }

    void EditorMenuPage::showView(ui::UiTree& tree) {
        tree.control(m_menuRoot).visible = atHome();
        m_mapSettings.showView(tree);
        tree.control(m_quitRoot).visible = m_asked;
        tree.control(m_statusLabel).visible = !m_status.empty();
        tree.control(m_statusLabel).text = m_status;
        tree.control(m_title).visible = m_entry.isOpen();
        tree.control(m_resizeTitle).visible = m_resize.isOpen();
        m_entry.refresh(tree);
    }

}
