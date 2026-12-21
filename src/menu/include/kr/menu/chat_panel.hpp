#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/menu/lobby_chat.hpp>
#include <kr/menu/lobby_players.hpp>
#include <kr/platform/input.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kr::menu {

    // The words of a post prefix in the language of `texts`.
    [[nodiscard]] ChatLabels chatLabels(const data::LocalizedTexts& texts);

    // The line a relayed post shows: sent by the human in row `senderRow` of `players` (a row that is no
    // human shows an empty name) in `mode`; a whisper names the human in row `target` as its recipient, on
    // the sender's own copy as on the recipient's.
    [[nodiscard]] std::string formatReceivedLine(const LobbyPlayers& players, int senderRow, ChatMode mode,
                                                 int target, std::string_view text, const ChatLabels& labels);

    // The chat of the lobby page: the message memo, the recipient button with its pop-up menu, and the edit
    // with its outline, below the players panel. The ChatLog behind it is the caller's and outlives the
    // panel, so the text, the mode and the unsent edit survive the lobby being left and entered again, and
    // the match can share the history. A post is shown as the sender's own line at once (the loopback room),
    // or, in external mode, handed back to the caller and shown only when the room relays it (addReceived).
    class ChatPanel {
    public:
        // A post the player entered in external mode; `target` is the whispered row, -1 for other modes.
        struct Post {
            ChatMode mode = ChatMode::All;
            int target = -1;
            std::string text;
        };

        // Where the widgets sit in their page, in the page's pixels. The default is the lobby page's layout:
        // the memo fills the space below the players panel down to the post row. A `memoHeight` above zero
        // places the memo at `memoTop` with that height instead.
        struct Placement {
            int left = 30;
            int width = 690;
            int postY = 696;
            int postHeight = 22;
            int menuWidth = 140;
            int memoTop = 0;
            int memoHeight = 0;
        };

        // Builds the widgets in `page`; they are laid out by update() from the first frame on. `log` must
        // outlive the panel.
        ChatPanel(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts, ChatLog& log);

        // As above for a panel whose log is not known yet: bind() must be called before any other member.
        ChatPanel(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                  const Placement& placement);

        // Sets the log the panel shows and posts to; it must outlive the panel or the next bind().
        void bind(ChatLog& log) noexcept;

        // Changes the fixed-height memo and post row in panel pixels. Keeps the latest line in view if
        // the memo is at the bottom, or keeps the first visible line where the new height allows it.
        void resize(ui::UiTree& tree, int memoHeight, int postY);

        // Whether the edit has the keyboard focus, and the focus into it.
        [[nodiscard]] bool editFocused(const ui::UiTree& tree) const noexcept {
            return tree.focusedEdit() == m_edit;
        }
        void focusEdit(ui::UiTree& tree) { tree.focusEdit(m_edit); }
        // Whether the memo has keyboard focus for selection and copying.
        [[nodiscard]] bool memoFocused(const ui::UiTree& tree) const { return tree.focusedMemo() == m_memo; }
        // Enables memo selection and sent-text recall together. Lobby recall starts enabled on its own.
        void setTextActions(ui::UiTree& tree, bool enabled);

        // Shows the log's lines and unsent text and scrolls the memo to the newest line, as on entering the
        // lobby.
        void showLatest(ui::UiTree& tree);

        // Shows the log's lines again, after lines were added to the log elsewhere, and scrolls to the
        // newest.
        void refreshMemo(ui::UiTree& tree);

        // Appends a line as given, without a sender prefix.
        void addSystemLine(ui::UiTree& tree, std::string line);

        // External mode: update() returns an accepted post instead of showing it as the sender's own line.
        void setExternal(bool external) noexcept { m_external = external; }

        // Appends a line the room relayed, as formatReceivedLine shows it.
        void addReceived(ui::UiTree& tree, const LobbyPlayers& players, int senderRow, ChatMode mode,
                         int target, std::string_view text);

        // Lays the panel out for `players` as the viewer sees them: the memo below the players panel (whose
        // height follows the spectators), and the recipient reset to All when it no longer exists (Team
        // without a team, Spectators for a non-spectator, a whisper to a player who left). Then handles this
        // frame's input: Enter in the edit posts it when ChatLog allows (`nowMs`, milliseconds, a monotonic
        // clock), Up and Down browse sent texts when recall is enabled, a click opens the recipient menu and
        // a menu choice switches the mode. In external mode the accepted post is returned (the edit is
        // cleared). Enter with a whisper to a player who left posts nothing: the panel shows that the player
        // is no longer connected, switches to All, clears the edit and keeps the text out of the history.
        [[nodiscard]] std::optional<Post> update(ui::UiTree& tree, const platform::Input& input,
                                                 const ui::UiUpdate& update, const LobbyPlayers& players,
                                                 std::int64_t nowMs);

    private:
        ChatPanel(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts, ChatLog* log,
                  const Placement& placement);

        // The tags of the recipient menu's rows.
        static constexpr int kMenuAll = -1;
        static constexpr int kMenuTeam = -2;
        static constexpr int kMenuSpectators = -3;

        void layout(ui::UiTree& tree, const LobbyPlayers& players);
        void openMenu(ui::UiTree& tree, const LobbyPlayers& players);
        [[nodiscard]] std::optional<Post> post(ui::UiTree& tree, const LobbyPlayers& players,
                                               std::int64_t nowMs);
        void appendLine(ui::UiTree& tree, std::string line);

        bool m_external = false;
        bool m_recallHistory = true;
        Placement m_place;
        ChatLog* m_log;
        ChatLabels m_labels;
        std::string m_notConnectedText; // with "%s" for the departed recipient's name
        std::vector<int> m_menuTags;
        std::string m_caption;
        ui::ControlId m_memo = ui::kNoControl;
        ui::ControlId m_button = ui::kNoControl;
        ui::ControlId m_edit = ui::kNoControl;
        ui::ControlId m_frame = ui::kNoControl;
        ui::ControlId m_menu = ui::kNoControl;
    };

}
