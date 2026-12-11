#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/menu/lobby_players.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <string>

namespace kr::menu {

    // The players panel of the lobby: column titles, the password lock, the spectator divide, the host star
    // and 14 rows of language flag, name, slot type, start location, team, colour, ready sign and ping. It
    // is a view of a LobbyPlayers model: show() sets every widget from it and reports nothing, so the boxes
    // open and list their rows but a pick changes no model.
    class PlayersPanel {
    public:
        // Builds the widgets in `panel`, which `bevel` backs; show() resizes both to the panel's height.
        PlayersPanel(ui::UiTree& tree, ui::ControlId panel, ui::ControlId bevel,
                     const data::LocalizedTexts& texts);

        // Sets the panel from `players` as seen by the host (`host`) or a guest. Idempotent; the model's
        // order of slots is shown as it is.
        void show(ui::UiTree& tree, const LobbyPlayers& players, bool host) const;

    private:
        struct Row {
            ui::ControlId flag = ui::kNoControl;
            ui::ControlId name = ui::kNoControl;
            ui::ControlId slot = ui::kNoControl;
            ui::ControlId location = ui::kNoControl;
            ui::ControlId team = ui::kNoControl;
            ui::ControlId color = ui::kNoControl;
            ui::ControlId ready = ui::kNoControl;
            ui::ControlId ping = ui::kNoControl;
        };

        void showRow(ui::UiTree& tree, const LobbyPlayers& players, bool host, int row, int spectators) const;

        ui::ControlId m_panel;
        ui::ControlId m_bevel;
        ui::ControlId m_lock = ui::kNoControl;
        ui::ControlId m_divide = ui::kNoControl;
        ui::ControlId m_star = ui::kNoControl;
        std::array<Row, kLobbySlots> m_rows{};
        std::string m_random;
        std::string m_spectate;
    };

}
