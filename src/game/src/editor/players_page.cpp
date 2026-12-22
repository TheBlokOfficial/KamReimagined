#include "players_page.hpp"

#include <kr/data/own_texts.hpp>
#include <kr/mapdoc/editor_document.hpp>

namespace kr::game {

    namespace {

        constexpr std::uint32_t kPlayersText = 520; // "Players"

    }

    PlayersPage::PlayersPage(ui::UiTree& tree, const EditorContext& context)
        : EditorPage(tree), m_playerTitle(context.ui.texts().text(data::kTextEditorTitlePlayer)),
          m_noPlayers(context.ui.texts().text(kPlayersText)) {
        m_title = addTitle(tree, m_noPlayers);
    }

    void PlayersPage::refresh(ui::UiTree& tree, const EditorSession& session) {
        std::string title = m_noPlayers;
        if (session.document.playerCount() != 0) {
            title = m_playerTitle;
            if (const std::size_t at = title.find("%d"); at != std::string::npos) {
                title.replace(at, 2, std::to_string(session.player + 1));
            }
        }
        tree.control(m_title).text = std::move(title);
    }

}
