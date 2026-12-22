#include "menu_page.hpp"

#include <string>

namespace kr::game {

    namespace {

        constexpr std::uint32_t kTitleText = 285; // "Map Editor"
        constexpr std::uint32_t kTryText = 1076;
        constexpr std::uint32_t kQuitText = 117;
        constexpr std::uint32_t kMapText = 1102;
        constexpr int kTryY = ui::kSidePageTop + ui::kSidePageTitleHeight + ui::kSidePageGap;
        constexpr int kQuitY = kTryY + ui::kSidePageButtonStep + 30; // apart, as in a match
        constexpr int kMapLabelY = kQuitY + ui::kSidePageButtonHeight + ui::kSidePageGap;
        constexpr int kMapValueY = kMapLabelY + ui::kSidePageLabelStep;

    }

    EditorMenuPage::EditorMenuPage(ui::UiTree& tree, const EditorContext& context) : EditorPage(tree) {
        const data::LocalizedTexts& texts = context.ui.texts();
        const auto addLine = [&](int y, std::string text, ui::FontId font) {
            return tree.addLabel({0, y, ui::kSidePageWidth, ui::kSidePageLabelHeight}, std::move(text), font,
                                 root(), ui::TextAlign::Center);
        };
        addLine(ui::kSidePageTop, texts.text(kTitleText), ui::FontId::Outline);
        m_try = tree.addGameButton({0, kTryY, ui::kSidePageWidth, ui::kSidePageButtonHeight},
                                   texts.text(kTryText), root());
        m_quit = tree.addGameButton({0, kQuitY, ui::kSidePageWidth, ui::kSidePageButtonHeight},
                                    texts.text(kQuitText), root());
        addLine(kMapLabelY, texts.text(kMapText), ui::FontId::Outline);
        m_mapName = addLine(kMapValueY, {}, ui::FontId::Grey);
    }

    void EditorMenuPage::handle(const ui::UiUpdate& update, const platform::Input&, EditorSession&) {
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_try) {
                m_request = EditorRequest{.kind = EditorRequest::Kind::Try, .source = {}};
            } else if (click.control == m_quit) {
                m_request = EditorRequest{.kind = EditorRequest::Kind::Quit, .source = {}};
            }
        }
    }

    void EditorMenuPage::refresh(ui::UiTree& tree, const EditorSession& session) {
        tree.control(m_try).enabled = !session.mapPath.empty();
        const sim::TerrainView terrain = session.display.world().terrainView();
        tree.control(m_mapName).text =
            session.mapPath.empty() ? std::to_string(terrain.width) + " x " + std::to_string(terrain.height)
                                    : session.mapPath.stem().string();
    }

}
