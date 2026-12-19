#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/data/settings.hpp>
#include <kr/menu/server_windows.hpp>
#include <kr/platform/input.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace kr::menu {

    enum class ServerType : std::uint8_t { Client, Dedicated, Local };
    enum class GameState : std::uint8_t { None, Lobby, Loading, Game };

    enum class PlayerKind : std::uint8_t { Human, ClassicAi, AdvancedAi, Closed };
    enum class PlayerResult : std::uint8_t { None, Won, Lost };
    // The mission difficulty of a room; None adds nothing to the map name.
    enum class Difficulty : std::uint8_t { None, VeryEasy, Easier, Easy, Normal, Hard, Harder, VeryHard };

    // One slot of a room as the details panel lists it. `colorAbgr` is the player's flag colour,
    // `flagSprite` the guiMain sprite of the language flag of a human (0 for none), `team` 0 for no team.
    struct RoomPlayer {
        std::string name;
        PlayerKind kind = PlayerKind::Human;
        std::uint32_t colorAbgr = 0xFFFFFFFFU;
        int team = 0;
        bool spectator = false;
        bool connected = true;
        int flagSprite = 0;
        bool host = false;
        PlayerResult result = PlayerResult::None;
    };

    // What a room's game reports to the details panel. A UI model: the speeds are shown to one decimal, the
    // time is in whole seconds, and a negative `gameTimeSeconds` means the game has not started.
    struct GameInfo {
        std::string description;
        int peacetimeMinutes = 0;
        float speedPeace = 1.0F;
        float speedAfter = 1.0F;
        int gameTimeSeconds = -1;
        std::string mapName;
        Difficulty difficulty = Difficulty::None;
        std::vector<RoomPlayer> players; // at most 14 are shown
    };

    // One game room of a multiplayer server as the list shows it. A UI model, not simulation state: the
    // network layer or a test fills it. `roomId` counts from 0 within the server (`roomCount` rooms);
    // `ping` holds the measured latency in milliseconds and is empty until measured. A discovered
    // room is identified by address and beaconInstanceId.
    // Other rooms are identified by address, port and roomId. The details panel shows `info` when it lists
    // players or when `detailsKnown` says the source answered, even with a known map and no players.
    struct ServerRoom {
        std::string address;
        int port = 0;
        int roomId = 0;
        int roomCount = 1;
        std::string name;
        ServerType type = ServerType::Client;
        bool locked = false; // needs a password
        GameState state = GameState::None;
        int playerCount = 0;
        std::optional<int> ping;
        int revision = 0; // the game revision the server runs; the source filters foreign ones
        GameInfo info;
        bool detailsKnown = false;
        std::optional<std::uint32_t> beaconInstanceId;
    };

    // The text colour (ABGR) of a player's name from the flag colour: saturation capped at 0.93 and
    // brightness raised by 0.1 to at least 0.2, the alpha kept.
    [[nodiscard]] std::uint32_t flagTextColor(std::uint32_t colorAbgr);

    // "<minutes>pt x<speed> x<speed after>", the speeds to one decimal without a trailing zero and
    // without a leading zero below one: ".5".
    [[nodiscard]] std::string peaceText(int minutes, float speedPeace, float speedAfter);

    // "hh:mm:ss", hours at least two digits; empty for a negative time.
    [[nodiscard]] std::string gameTimeText(int seconds);

    // The map name, followed by the difficulty in its colour as "( text )" unless it is None.
    [[nodiscard]] std::string mapNameText(const std::string& name, Difficulty difficulty,
                                          const std::string& difficultyText);

    // The order the players are listed in, as indices into `players`: no-team players first, then team 1
    // to 6 ascending, spectators last, each group in source order.
    [[nodiscard]] std::vector<std::size_t> playerListOrder(const std::vector<RoomPlayer>& players);

    // The room's name in the list: ` #<roomId + 1>` is appended when its server has more than one room.
    [[nodiscard]] std::string roomNameText(const ServerRoom& room);

    // The ping cell's colour (ABGR): green below 300 ms, yellow below 600, orange below 1000, red above.
    [[nodiscard]] std::uint32_t pingColor(int ping) noexcept;

    // The order the rooms are shown in, as indices into `rooms`. `column` is the list column clicked (0 type,
    // 1 password, 2 name, 3 state, 4 players, 5 ping); `down` is the first-click direction (type
    // client first, locked first, A-Z, Lobby/Loading/Game/None, most players, lowest ping) and false
    // reverses it. LAN rooms stay on top whatever the sort. Within each group, ping sorting places
    // unmeasured rooms last in both directions. Equal keys keep their source order.
    [[nodiscard]] std::vector<std::size_t> sortedRoomOrder(const std::vector<ServerRoom>& rooms, int column,
                                                           bool down);

    // What the player asked for in the Create Server window: a server called `name` listening on `port`,
    // reachable from the internet when `internet`, else on the local network only.
    struct HostRequest {
        std::string name;
        std::uint16_t port = 0;
        bool internet = false;
    };

    // The room a join aims at: a listed room, or the address typed in the Find window (whose room number
    // is -1 for "any room").
    struct JoinTarget {
        std::string address;
        int port = 0;
        int roomId = 0;
    };

    // Host: a Create button of the Create Server window was pressed; read hostRequest().
    // Join: a join passed the name check and the page is busy "Connecting"; read joinTarget().
    // PasswordJoin: the Password window's Join (or Enter); read joinPassword(), empty is valid.
    // PasswordCancel: the Password window was cancelled (or Esc); the pending join must be dropped.
    // Refresh: the displayed rows were cleared, and their source should refresh as well.
    enum class ServerListAction : std::uint8_t {
        None,
        Back,
        Host,
        Join,
        PasswordJoin,
        PasswordCancel,
        Refresh
    };

    // The multiplayer server list page: announcements, the player's name and status, the list of rooms,
    // its buttons and the Create Server, Find Server and Password windows. The page only reports a join;
    // the owner of the connection answers with showJoinFailure, showPassword or by leaving the page.
    // Rooms come from setRooms.
    class ServerListPage {
    public:
        // The player name and the Create and Find fields start from memory.
        ServerListPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                       const data::MenuMemory& memory);

        // True while one of the windows is open; Esc then belongs to the page, not to the menu.
        [[nodiscard]] bool popupOpen() const noexcept { return m_windows.isOpen(); }

        // The request of the last Host action.
        [[nodiscard]] const HostRequest& hostRequest() const noexcept { return m_hostRequest; }

        // The player name as the name edit shows it now.
        [[nodiscard]] const std::string& playerName(const ui::UiTree& tree) const {
            return tree.editText(m_playerName);
        }

        // Opens the Password window, as when a joined room asks for one; the page stays busy "Connecting".
        // The window's Join reports PasswordJoin, its Cancel reports PasswordCancel and shows "Ready".
        void showPassword(ui::UiTree& tree) { m_windows.open(tree, ServerWindow::Password); }

        // The target of the last Join action.
        [[nodiscard]] const JoinTarget& joinTarget() const noexcept { return m_joinTarget; }

        // The text typed in the Password window at its last Join; it is not remembered anywhere.
        [[nodiscard]] const std::string& joinPassword() const noexcept { return m_joinPassword; }

        // A join ended without a room: closes the Password window and shows "Connection failed: <reason>"
        // in yellow, not busy. An empty `reason` shows the text with no reason.
        void showJoinFailure(ui::UiTree& tree, const std::string& reason);

        // Writes the six remembered fields as the edits show them now into memory; the other fields stay.
        void storeFields(const ui::UiTree& tree, data::MenuMemory& memory) const;

        // Keeps what the edits show as the values the next entry to the page starts from. The page does it
        // itself on a host, a join and its Back button; the menu does it when Esc leaves the page.
        void remember(const ui::UiTree& tree);

        [[nodiscard]] ui::ControlId list() const noexcept { return m_list; }

        // Entering the page: status "Ready" and a fresh refresh.
        void open(ui::UiTree& tree);

        // Clears the list and resets selection and scrolling until the source supplies new rooms.
        void refresh(ui::UiTree& tree);

        // Replaces the rooms. The selection stays on the same room (by identity) when it is still there,
        // and the list scrolls only as far as needed to show it.
        void setRooms(ui::UiTree& tree, std::vector<ServerRoom> rooms);

        // Shows `text` on the status line in yellow, as after returning from a lobby or a failed host.
        void showMessage(ui::UiTree& tree, const std::string& text);

        // The selected room; null without a selection.
        [[nodiscard]] const ServerRoom* selectedRoom() const noexcept;

        [[nodiscard]] ServerListAction update(ui::UiTree& tree, const ui::UiUpdate& update,
                                              const platform::Input& input);

    private:
        // The status line text and colour; `busy` disables Create, Find and Join.
        void setStatus(ui::UiTree& tree, const std::string& text, std::uint32_t color, bool busy);
        void updateButtons(ui::UiTree& tree);
        // Reads the open window's events: Create, Connect and the Password buttons.
        ServerListAction updateWindows(ui::UiTree& tree, const ui::UiUpdate& update);
        // Checks the player's name; on a failure shows its message in the status line and returns false.
        [[nodiscard]] bool nameAccepted(ui::UiTree& tree);
        // Checks the name, then shows "Connecting" and takes `target`; false when the name was refused.
        [[nodiscard]] bool attemptJoin(ui::UiTree& tree, JoinTarget target);
        // Joins the selected room; None when nothing is selected or the name was refused.
        [[nodiscard]] ServerListAction joinSelected(ui::UiTree& tree);
        void fillList(ui::UiTree& tree);
        // Fills the details panel from the selected room, or clears it without a selection or players.
        void showDetails(ui::UiTree& tree);
        void buildDetails(ui::UiTree& tree, const data::LocalizedTexts& texts, ui::ControlId page);

        static constexpr std::size_t kSlotCount = 14; // 12 players and 2 spectators

        // One player's line of the details panel.
        struct DetailSlot {
            ui::ControlId name = ui::kNoControl;
            ui::ControlId team = ui::kNoControl;
            ui::ControlId icon = ui::kNoControl;
            ui::ControlId spectator = ui::kNoControl;
            ui::ControlId result = ui::kNoControl;
        };
        struct Details {
            ui::ControlId header = ui::kNoControl;
            ui::ControlId gameInfo = ui::kNoControl;
            ui::ControlId description = ui::kNoControl;
            ui::ControlId peace = ui::kNoControl;
            ui::ControlId gameTime = ui::kNoControl;
            ui::ControlId mapHeader = ui::kNoControl;
            ui::ControlId mapName = ui::kNoControl;
            ui::ControlId playerHeader = ui::kNoControl;
            ui::ControlId teamHeader = ui::kNoControl;
            ui::ControlId host = ui::kNoControl;
            std::array<DetailSlot, kSlotCount> slots;
        };

        Details m_details;
        std::vector<std::string> m_difficultyTexts; // by Difficulty, the first (None) empty
        std::string m_classicAiText;
        std::string m_advancedAiText;
        std::string m_closedText;
        std::vector<ServerRoom> m_rooms; // in source order
        std::vector<int> m_roomKeys;     // parallel to m_rooms; keys survive redraws
        int m_nextRoomKey = 0;
        std::vector<std::string> m_stateTexts; // by GameState
        std::string m_readyText;
        std::string m_refreshingText;
        std::string m_noServersText;
        std::string m_connectionFailedText;
        std::string m_connectingText;
        std::string m_joinPassword;
        JoinTarget m_joinTarget;
        std::vector<std::string> m_reservedNames; // closed, open and AI slots: no player may take them
        std::string m_nameBlankText;
        std::string m_nameReservedText; // with a %s
        std::string m_nameTooLongText;  // with a %d
        std::string m_nameIllegalText;
        data::MenuMemory m_remembered;
        ServerWindows m_windows;
        HostRequest m_hostRequest;
        int m_selected = ui::kNoListKey;
        int m_sortColumn = -1; // the column last clicked, -1 before the first click
        bool m_sortDown = true;
        bool m_busy = false;
        ui::ControlId m_list = ui::kNoControl;
        ui::ControlId m_listStatus = ui::kNoControl;
        ui::ControlId m_status = ui::kNoControl;
        ui::ControlId m_playerName = ui::kNoControl;
        ui::ControlId m_create = ui::kNoControl;
        ui::ControlId m_find = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
        ui::ControlId m_refresh = ui::kNoControl;
        ui::ControlId m_join = ui::kNoControl;
    };

}
