#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/menu/lobby_chat.hpp>
#include <kr/menu/lobby_players.hpp>
#include <kr/platform/input.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace kr::menu {

    // The chat of the lobby page: the message memo, the recipient button with its pop-up menu, and the edit
    // with its outline, below the players panel. The ChatLog behind it lives as long as the panel, so the
    // text and the mode survive the lobby being left and entered again. A post is shown as the sender's own
    // line at once (the loopback room: no network yet).
    class ChatPanel {
    public:
        // Builds the widgets in `page`; they are laid out by update() from the first frame on.
        ChatPanel(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts);

        // Scrolls the memo to the newest line, as on entering the lobby.
        void showLatest(ui::UiTree& tree) const;

        // Appends a line as given, without a sender prefix.
        void addSystemLine(ui::UiTree& tree, std::string line);

        // Lays the panel out for `players` as the viewer sees them: the memo below the players panel (whose
        // height follows the spectators), and the recipient reset to All when it no longer exists (Team
        // without a team, Spectators for a non-spectator, a whisper to a player who left). Then handles this
        // frame's input: Enter in the edit posts it when ChatLog allows (`nowMs`, milliseconds, a monotonic
        // clock), Up and Down browse the sent texts, a click on the button opens the recipient menu and a
        // menu choice switches the mode.
        void update(ui::UiTree& tree, const platform::Input& input, const ui::UiUpdate& update,
                    const LobbyPlayers& players, std::int64_t nowMs);

    private:
        // The tags of the recipient menu's rows.
        static constexpr int kMenuAll = -1;
        static constexpr int kMenuTeam = -2;
        static constexpr int kMenuSpectators = -3;

        void layout(ui::UiTree& tree, const LobbyPlayers& players);
        void openMenu(ui::UiTree& tree, const LobbyPlayers& players);
        void post(ui::UiTree& tree, const LobbyPlayers& players, std::int64_t nowMs);
        void appendLine(ui::UiTree& tree, std::string line);

        ChatLog m_log;
        ChatLabels m_labels;
        std::vector<int> m_menuTags;
        std::string m_caption;
        ui::ControlId m_memo = ui::kNoControl;
        ui::ControlId m_button = ui::kNoControl;
        ui::ControlId m_edit = ui::kNoControl;
        ui::ControlId m_frame = ui::kNoControl;
        ui::ControlId m_menu = ui::kNoControl;
    };

}
