#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/platform/input.hpp>
#include <kr/ui/widgets.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace kr::menu {

    enum class ServerType : std::uint8_t { Client, Dedicated, Local };
    enum class GameState : std::uint8_t { None, Lobby, Loading, Game };

    // One game room of a multiplayer server as the list shows it. A UI model, not simulation state: the
    // network layer or a test fills it. `roomId` counts from 0 within the server (`roomCount` rooms);
    // `ping` is in milliseconds. A room is identified by address, port and roomId.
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
        int ping = 0;
        int revision = 0; // the game revision the server runs; the source filters foreign ones
    };

    // The room's name in the list: ` #<roomId + 1>` is appended when its server has more than one room.
    [[nodiscard]] std::string roomNameText(const ServerRoom& room);

    // The ping cell's colour (ABGR): green below 300 ms, yellow below 600, orange below 1000, red above.
    [[nodiscard]] std::uint32_t pingColor(int ping) noexcept;

    // The order the rooms are shown in, as indices into `rooms`. `column` is the list column clicked (0 type,
    // 1 password, 2 name, 3 state, 4 players, 5 ping); `down` is the first-click direction (type
    // client first, locked first, A-Z, Lobby/Loading/Game/None, most players, lowest ping) and false
    // reverses it. LAN rooms stay on top whatever the sort, and equal keys keep their source order.
    [[nodiscard]] std::vector<std::size_t> sortedRoomOrder(const std::vector<ServerRoom>& rooms, int column,
                                                           bool down);

    enum class ServerListAction : std::uint8_t { None, Back, Create, Find, Join };

    // The multiplayer server list page: announcements, the player's name and status, the list of rooms
    // and its buttons. There is no network yet, so the rooms come from setRooms and a refresh finds none.
    // Create and Find are inert until their popups exist.
    class ServerListPage {
    public:
        ServerListPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts);

        [[nodiscard]] ui::ControlId list() const noexcept { return m_list; }

        // Entering the page: status "Ready" and a fresh refresh.
        void open(ui::UiTree& tree);

        // Clears the list and shows the status "Refreshing...", then finishes with the rooms found, none
        // without a network.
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
        void fillList(ui::UiTree& tree);

        std::vector<ServerRoom> m_rooms;       // in source order; a row's key is its index here
        std::vector<std::string> m_stateTexts; // by GameState
        std::string m_readyText;
        std::string m_refreshingText;
        std::string m_noServersText;
        int m_selected = ui::kNoListKey;
        int m_sortColumn = -1; // the column last clicked, -1 before the first click
        bool m_sortDown = true;
        bool m_busy = false;
        ui::ControlId m_list = ui::kNoControl;
        ui::ControlId m_listStatus = ui::kNoControl;
        ui::ControlId m_status = ui::kNoControl;
        ui::ControlId m_create = ui::kNoControl;
        ui::ControlId m_find = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
        ui::ControlId m_refresh = ui::kNoControl;
        ui::ControlId m_join = ui::kNoControl;
    };

}
