#include "menu_page.hpp"

#include "../quit_page.hpp"

#include <kr/data/own_texts.hpp>
#include <kr/game/panel_layout.hpp>

#include <algorithm>
#include <string>

namespace kr::game {

    namespace {

        constexpr std::uint32_t kCloseText = 172; // "Close": short enough for the button in every language
        constexpr std::uint32_t kSaveText = 343;  // "Save"
        constexpr int kSaveY = 0;
        constexpr int kTryY = kSaveY + ui::kSidePageButtonStep;
        constexpr int kQuitY = kTryY + ui::kSidePageButtonStep + ui::kSidePageButtonHeight; // apart
        constexpr int kStatusY = kQuitY + ui::kSidePageButtonStep + ui::kSidePageGap;
        constexpr int kStatusHeight = 5 * ui::kSidePageLabelHeight;

    }

    EditorMenuPage::EditorMenuPage(ui::UiTree& tree, const EditorContext& context)
        : EditorPage(tree), m_tree(tree), m_entry(tree, root(), context.ui.texts()) {
        const data::LocalizedTexts& texts = context.ui.texts();
        const auto addLine = [&](int y, int height, std::string text, ui::FontId font) {
            const ui::ControlId line = tree.addLabel({0, y, ui::kSidePageWidth, height}, std::move(text),
                                                     font, root(), ui::TextAlign::Center);
            tree.control(line).wrap = true;
            return line;
        };
        const auto addButton = [&](int y, std::uint32_t text) {
            return tree.addGameButton({0, y, ui::kSidePageWidth, ui::kSidePageButtonHeight}, texts.text(text),
                                      root());
        };
        m_titleText = texts.text(data::kTextEditorMenu);
        m_entryTitle = texts.text(data::kTextEditorSaveTitle);
        m_title = addTitle(tree, m_titleText);
        m_save = addButton(kSaveY, kSaveText);
        m_try = addButton(kTryY, data::kTextEditorTry);
        m_quit = addButton(kQuitY, kCloseText);
        m_statusLabel = addLine(kStatusY, kStatusHeight, {}, ui::FontId::Grey);
        m_main = {m_save, m_try, m_quit};
        m_quitRoot = tree.addPanel({0, 0, kMenuPageWidth, ui::kSidePageHeight}, root());
        m_confirm = addQuitPage(tree, m_quitRoot, texts.text(data::kTextEditorUnsaved),
                                texts.text(data::kTextEditorDiscard), texts.text(kMenuGoBackText));
    }

    void EditorMenuPage::handle(const ui::UiUpdate& update, const platform::Input&, EditorSession& session) {
        if (m_entry.isOpen()) {
            if (const std::optional<NameEntry::Result> result = m_entry.handle(m_tree, update)) {
                apply(*result);
            }
            return;
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (m_confirmingQuit) {
                if (click.control == m_confirm.yes) {
                    m_request = EditorRequest{.kind = EditorRequest::Kind::Quit};
                } else if (click.control == m_confirm.back) {
                    m_confirmingQuit = false;
                }
            } else if (click.control == m_save) {
                requestSave();
            } else if (click.control == m_try) {
                requestTry();
            } else if (click.control == m_quit) {
                if (session.document.unsaved()) {
                    m_confirmingQuit = true;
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
    }

    void EditorMenuPage::apply(const NameEntry::Result& result) {
        if (result.name) {
            m_request = EditorRequest{.kind = EditorRequest::Kind::Save, .name = *result.name};
        } else {
            m_entry.close(m_tree);
        }
    }

    bool EditorMenuPage::escape() {
        if (m_entry.isOpen()) {
            m_entry.close(m_tree);
            return true;
        }
        return std::exchange(m_confirmingQuit, false);
    }

    void EditorMenuPage::refresh(ui::UiTree& tree, const EditorSession&) {
        const bool main = !m_entry.isOpen() && !m_confirmingQuit;
        for (const ui::ControlId id : m_main) {
            tree.control(id).visible = main;
        }
        // At the window position of the match's page, but never over the tabs.
        const int rootY = tree.control(root()).box.y;
        const int top = std::max(panelControlsTop(m_windowHeight) + kGroupPageOffsetY, rootY);
        tree.control(m_quitRoot).box.y = top - rootY;
        tree.control(m_quitRoot).visible = m_confirmingQuit;
        tree.control(m_title).visible = !m_confirmingQuit;
        tree.control(m_statusLabel).visible = main;
        tree.control(m_statusLabel).text = m_status;
        tree.control(m_title).text = m_entry.isOpen() ? m_entryTitle : m_titleText;
        m_entry.refresh(tree);
    }

}
