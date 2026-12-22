#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

namespace kr::game {

    // The Players tab: the title naming the active player, over an empty body.
    class PlayersPage final : public EditorPage {
    public:
        PlayersPage(ui::UiTree& tree, const EditorContext& context);

        void refresh(ui::UiTree& tree, const EditorSession& session) override;

    private:
        ui::ControlId m_title = ui::kNoControl;
        std::string m_playerTitle; // with %d for the player's number
        std::string m_noPlayers;   // the title of a map without players
    };

}
