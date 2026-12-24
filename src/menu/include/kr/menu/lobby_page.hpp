#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/settings.hpp>
#include <kr/menu/chat_panel.hpp>
#include <kr/menu/lobby_players.hpp>
#include <kr/menu/lobby_request.hpp>
#include <kr/menu/lobby_setup_panel.hpp>
#include <kr/menu/players_panel.hpp>
#include <kr/menu/room_settings.hpp>
#include <kr/platform/input.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::menu {

    enum class LobbyRole : std::uint8_t { Host, Guest };

    // What the lobby page shows of the room and what the host edits. A UI model: the network owns the
    // real room state.
    struct LobbyRoom {
        std::string serverName;
        int roomIndex = 0; // 0-based, shown +1
        std::string address;
        int port = 0;
        std::string description;
        std::string password;
    };

    // The title bar text "<serverName> #<roomIndex + 1>  <address> : <port>" (two spaces before the address).
    [[nodiscard]] std::string lobbyTitle(const LobbyRoom& room);

    enum class LobbyAction : std::uint8_t { None, Back };

    // The multiplayer lobby page: the title bar, the Players panel (a view of a LobbyPlayers model), the
    // empty Setup panel, and the Back, Room settings and Start buttons. The Setup panel is filled by a later
    // slice through setupPanel(). The page has no Esc or Enter action; only Back leaves it. The controls of
    // the Players panel act on the page's own LobbyPlayers model as the loopback room (applyPlayersEvent);
    // setPlayers() replaces that model with the real state.
    class LobbyPage {
    public:
        // `memory` supplies the last remembered password; `mpMaps` are the maps the host can pick; `chatLog`
        // holds the chat lines, history and mutes, and must outlive the page.
        LobbyPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                  const data::MenuMemory& memory, const content::MapCatalog& mpMaps,
                  const content::ImportData& importData, const content::MapPreviewRules& previewRules,
                  ChatLog& chatLog, bool developerMode = false);

        // The password last remembered in the room settings, for the settings file.
        [[nodiscard]] const std::string& lastPassword() const noexcept { return m_lastPassword; }

        // Enters the lobby as `role` in `room`: sets the title, and for a host the disabled "Start!" button
        // and the visible Room settings button, for a guest the enabled "Ready" button and no Room settings.
        // The Players panel shows `players`, with the password lock when `room` has a password.
        // With `external` the room lives outside the page: the picks of the Players panel, the Setup panel,
        // the chat edit and the Start or Ready button are not applied to the model but queued as
        // LobbyRequests (takeRequests), and the model changes only through setPlayers(). Without it the page
        // is its own loopback room. With `external` the role follows the model instead of `role`: Host while
        // the owner row is the viewer's own row, re-derived on every setPlayers().
        void open(ui::UiTree& tree, LobbyRole role, LobbyRoom room, LobbyPlayers players,
                  bool external = false);

        // The model the Players panel shows; setPlayers() replaces it when the real state changes.
        [[nodiscard]] const LobbyPlayers& players() const noexcept { return m_playersModel; }
        void setPlayers(ui::UiTree& tree, LobbyPlayers players);

        [[nodiscard]] bool external() const noexcept { return m_external; }
        // True when the page was opened as the host, its room on this machine; false for a room joined on
        // another machine, whatever role its owner field gives the viewer since.
        [[nodiscard]] bool hostedHere() const noexcept { return m_hostedHere; }
        // Keeps what hostedHere() said before a reopen whose role came from the room's owner field.
        void setHostedHere(bool hostedHere) noexcept { m_hostedHere = hostedHere; }

        // External mode: a chat line the room relayed, sent by the human in `senderRow` of the current
        // model (call setPlayers first when the state changed with it).
        void addChatLine(ui::UiTree& tree, int senderRow, ChatMode mode, int target, std::string_view text);
        // A line of the lobby itself (no sender), e.g. why a start was abandoned; nothing while closed.
        void addSystemLine(ui::UiTree& tree, std::string line);

        // Adds a map to the setup panel's list, replacing the one of the same name.
        void addMap(ui::UiTree& tree, const content::MapEntry& map) { m_setupPanel->addMap(tree, map); }

        // The requests queued by update() since the last call, in the order asked; always empty offline.
        [[nodiscard]] std::vector<LobbyRequest> takeRequests() noexcept {
            return std::exchange(m_requests, {});
        }

        // Applies the picks of the Players panel to the model and shows it again, feeds the chat, and handles
        // the Back click and the Room settings popup: while the popup is open it gets the input
        // alone; its OK stores the description and password in the room (and the password as the last
        // password when "remember" is checked). Refusing to switch spectators off while one is present
        // posts a system line in the chat.
        [[nodiscard]] LobbyAction update(ui::UiTree& tree, const platform::Input& input,
                                         const ui::UiUpdate& update);

        [[nodiscard]] bool settingsOpen() const noexcept { return m_settingsPopup->isOpen(); }

        [[nodiscard]] LobbyRole role() const noexcept { return m_role; }
        [[nodiscard]] const LobbyRoom& room() const noexcept { return m_room; }

        // The map type and the map the host has chosen in the Setup panel.
        [[nodiscard]] const LobbySetup& setup() const noexcept { return m_setupPanel->setup(); }

        // The Setup panel's map preview drawn since the last call, once; the shell uploads it.
        [[nodiscard]] std::optional<content::MapPreviewImage> takePreview() noexcept {
            return m_setupPanel->takePreview();
        }

        // The status text of the server list page after leaving ("You have disconnected").
        [[nodiscard]] const std::string& disconnectText() const noexcept { return m_disconnectText; }

        [[nodiscard]] ui::ControlId root() const noexcept { return m_page; }
        [[nodiscard]] ui::ControlId playersPanel() const noexcept { return m_players; }
        [[nodiscard]] ui::ControlId setupPanel() const noexcept { return m_setup; }
        [[nodiscard]] ui::ControlId settingsButton() const noexcept { return m_settings; }

    private:
        // Enables the host's Start button by canStartMatch.
        void refreshStart(ui::UiTree& tree);
        // The role an external page takes from its model: the host when the room's owner row is the viewer's.
        [[nodiscard]] static LobbyRole roleOf(const LobbyPlayers& players) noexcept;
        // Sets m_role and the controls that depend on it (Start or Ready, Room settings, Setup panel,
        // Players).
        void applyRole(ui::UiTree& tree, LobbyRole role);
        // External mode: the Setup panel shows the map and speed of the current model, the room's state.
        void showRoomSetup(ui::UiTree& tree);
        // The location event a click on a numbered marker of the preview stands for, none when it would not
        // be allowed the row's location drop-down or changes nothing.
        [[nodiscard]] PlayersEvent markerEvent(ui::UiTree& tree, const ui::UiUpdate& update);
        // Shows the Setup panel's transfer panel while the viewer's own slot lacks the map, or while the
        // developer-mode simulation (F9) runs.
        void refreshDownload(ui::UiTree& tree);
        // Sets LobbySlot::muted of the model from the chat log's mutes.
        void applyMutes();
        // Handles a player-menu event here when it is not for the room: Mute toggles the mute, Promote in a
        // room hosted here is refused with a system line (a joined room's Promote goes on). Kick and Ban
        // post their system line (external mode) and go on.
        // Returns true when the event is consumed.
        [[nodiscard]] bool handlePlayerMenu(ui::UiTree& tree, const PlayersEvent& event);

        ui::ControlId m_page;
        ChatLog& m_chatLog;
        ui::ControlId m_title = ui::kNoControl;
        ui::ControlId m_players = ui::kNoControl;
        ui::ControlId m_playersBevel = ui::kNoControl;
        ui::ControlId m_setup = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
        ui::ControlId m_settings = ui::kNoControl;
        ui::ControlId m_start = ui::kNoControl;
        LobbyRole m_role = LobbyRole::Host;
        bool m_external = false;
        bool m_hostedHere = true;
        std::vector<LobbyRequest> m_requests;
        LobbyRoom m_room;
        LobbyPlayers m_playersModel;
        std::optional<PlayersPanel> m_playersView;
        std::optional<LobbySetupPanel> m_setupPanel;
        std::optional<ChatPanel> m_chat;
        std::string m_startText;
        std::string m_readyText;
        std::string m_disconnectText;
        std::string m_spectatorsRefusedText;
        std::string m_kickedText;
        std::string m_bannedText;
        std::string m_promoteRefusedText;
        std::string m_hostRightsText;
        std::string m_lastPassword;
        // Developer mode: F9 pretends the viewer lacks the map (kSimMapBytes) so the transfer panel can be
        // checked; the Download click then runs the progress locally. Page-local, never sent to the room.
        bool m_developerMode;
        bool m_simActive = false;
        bool m_simRequested = false;
        std::uint32_t m_simDone = 0;
        std::optional<RoomSettings> m_settingsPopup; // built last so that it draws over the page
    };

}
