#include "menu_page.hpp"

#include <kr/data/own_texts.hpp>

#include <string>

namespace kr::game {

    namespace {

        constexpr std::uint32_t kTitleText = 285;  // "Map Editor"
        constexpr std::uint32_t kCloseText = 172;  // "Close": short enough for the button in every language
        constexpr std::uint32_t kSaveText = 343;   // "Save"
        constexpr std::uint32_t kCancelText = 551; // "Cancel"
        constexpr int kMapNameY = ui::kSidePageTop + ui::kSidePageLabelStep;
        constexpr int kSaveY = kMapNameY + ui::kSidePageLabelHeight + 2 * ui::kSidePageGap;
        constexpr int kTryY = kSaveY + ui::kSidePageButtonStep;
        constexpr int kQuitY = kTryY + ui::kSidePageButtonStep + ui::kSidePageButtonHeight; // apart
        constexpr int kStatusY = kQuitY + ui::kSidePageButtonStep + ui::kSidePageGap;
        constexpr int kStatusHeight = 5 * ui::kSidePageLabelHeight;
        // The question before leaving: what would be lost, then the answers.
        constexpr int kQuestionHeight = 3 * ui::kSidePageLabelHeight;
        constexpr int kDiscardY = kMapNameY + kQuestionHeight + ui::kSidePageGap;
        constexpr int kStayY = kDiscardY + ui::kSidePageButtonStep;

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
        const ui::ControlId title =
            addLine(ui::kSidePageTop, ui::kSidePageLabelHeight, texts.text(kTitleText), ui::FontId::Outline);
        m_mapName = addLine(kMapNameY, ui::kSidePageLabelHeight, {}, ui::FontId::Grey);
        m_save = addButton(kSaveY, kSaveText);
        m_try = addButton(kTryY, data::kTextEditorTry);
        m_quit = addButton(kQuitY, kCloseText);
        m_statusLabel = addLine(kStatusY, kStatusHeight, {}, ui::FontId::Grey);
        m_main = {title, m_mapName, m_save, m_try, m_quit};
        m_confirm = {
            addLine(kMapNameY, kQuestionHeight, texts.text(data::kTextEditorUnsaved), ui::FontId::Grey),
            addButton(kDiscardY, data::kTextEditorDiscard), addButton(kStayY, kCancelText)};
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
                if (click.control == m_confirm[1]) {
                    m_request = EditorRequest{.kind = EditorRequest::Kind::Quit};
                } else if (click.control == m_confirm[2]) {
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

    void EditorMenuPage::refresh(ui::UiTree& tree, const EditorSession& session) {
        const bool main = !m_entry.isOpen() && !m_confirmingQuit;
        for (const ui::ControlId id : m_main) {
            tree.control(id).visible = main || (m_confirmingQuit && id == m_main[0]);
        }
        for (const ui::ControlId id : m_confirm) {
            tree.control(id).visible = m_confirmingQuit;
        }
        tree.control(m_statusLabel).visible = main;
        tree.control(m_statusLabel).text = m_status;
        const sim::TerrainView terrain = session.display.world().terrainView();
        tree.control(m_mapName).text =
            session.mapPath.empty() ? std::to_string(terrain.width) + " x " + std::to_string(terrain.height)
                                    : session.mapPath.stem().string();
        m_entry.refresh(tree);
    }

}
