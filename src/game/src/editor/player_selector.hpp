#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

#include <array>
#include <cstddef>

namespace kr::game {

    // The row of players over the tabs: a square in each player's colour with their number, eight to a row,
    // and a plus that adds a player while the map may take another one. A square or a key 1 to 8 makes that
    // player the active one.
    class PlayerSelector {
    public:
        // The rows the squares and the plus of a map with `players` players take, at least one.
        [[nodiscard]] static int rows(std::size_t players) noexcept;

        // Makes its controls under `parent`, whose origin must be the panel's top left corner.
        PlayerSelector(ui::UiTree& tree, ui::ControlId parent, const EditorContext& context);

        void handle(const EditorFrame& frame);
        void refresh(ui::UiTree& tree, const EditorSession& session);

    private:
        struct Square {
            ui::ControlId button = ui::kNoControl;
            ui::ControlId fill = ui::kNoControl;
            ui::ControlId number = ui::kNoControl;
        };

        std::array<Square, content::kMaxPlayers> m_squares{};
        ui::ControlId m_plus = ui::kNoControl;
        ui::ControlId m_chosen = ui::kNoControl; // the frame around the active player's square
    };

}
