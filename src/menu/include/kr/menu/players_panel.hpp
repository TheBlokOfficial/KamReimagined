#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/menu/lobby_players.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace kr::menu {

    // The players panel of the lobby: column titles, the password lock, the spectator divide, the host star
    // and 14 rows of language flag, name, slot type, start location, team, colour, ready sign and ping, and
    // the checkboxes "Host does player setup", "Allow spectators" and "Randomize locations within teams".
    // It is a view of a LobbyPlayers model: show() sets every widget from it, update() reports what the
    // viewer picked without changing the model, so the owner applies the event and shows the model again.
    class PlayersPanel {
    public:
        // Builds the widgets in `panel`, which `bevel` backs; show() resizes both to the panel's height.
        PlayersPanel(ui::UiTree& tree, ui::ControlId panel, ui::ControlId bevel,
                     const data::LocalizedTexts& texts);

        // Sets the panel from `players` as seen by the host (`host`) or a guest. Idempotent; the model's
        // order of slots is shown as it is.
        // A player menu that is open stays only while its target (held by LobbySlot::playerId) holds a row.
        void show(ui::UiTree& tree, const LobbyPlayers& players, bool host);

        // The first pick of this frame's `update`, if any: a slot-type or colour list pick, a click on the
        // "All" column (which also closes the slot box), a location or team pick, a checkbox toggle, or a
        // choice of the player menu (opened by a click on a human's flag). The location value is 0 for
        // "Random", -1 for "Spectate" and the 1-based map location otherwise. A menu choice whose target has
        // left reports nothing.
        [[nodiscard]] PlayersEvent update(ui::UiTree& tree, const ui::UiUpdate& update);

    private:
        struct Row {
            ui::ControlId flag = ui::kNoControl;
            ui::ControlId name = ui::kNoControl;
            ui::ControlId slot = ui::kNoControl;
            ui::ControlId location = ui::kNoControl;
            ui::ControlId download = ui::kNoControl; // the map download bar, in the location box's place
            ui::ControlId team = ui::kNoControl;
            ui::ControlId color = ui::kNoControl;
            ui::ControlId ready = ui::kNoControl;
            ui::ControlId ping = ui::kNoControl;
            // From the last show(): the menu items of the row, and the human's id and mute (id 0: no menu).
            std::vector<PlayerMenuAction> actions;
            std::uint32_t playerId = 0;
            bool muted = false;
        };

        void showRow(ui::UiTree& tree, const LobbyPlayers& players, bool host, int row, int spectators);
        void openMenu(ui::UiTree& tree, const Row& row);
        // The row that holds the open menu's target now, -1 when none.
        [[nodiscard]] int menuRow() const;

        ui::ControlId m_panel;
        ui::ControlId m_bevel;
        ui::ControlId m_lock = ui::kNoControl;
        ui::ControlId m_divide = ui::kNoControl;
        ui::ControlId m_star = ui::kNoControl;
        ui::ControlId m_hostDoesSetup = ui::kNoControl;
        ui::ControlId m_spectators = ui::kNoControl;
        ui::ControlId m_randomize = ui::kNoControl;
        std::array<Row, kLobbySlots> m_rows{};
        std::string m_random;
        std::string m_spectate;
        std::string m_select;
        std::array<std::string, 5> m_menuTexts; // Kick, Ban, Promote, Mute, Unmute
        ui::ControlId m_menu = ui::kNoControl;
        std::uint32_t m_menuPlayer = 0;
        std::vector<PlayerMenuAction> m_menuActions;
    };

}
