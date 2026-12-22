#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

#include <array>
#include <cstddef>

namespace kr::game {

    // The rows of players over the tabs: a square in each player's colour with their number, eight to a row,
    // and a plus that adds a player while the map may take another one. A square or a key 1 to 8 makes that
    // player the active one.
    class PlayerSelector {
    public:
        // Where square `index` (from 0, also the plus's) stands, in panel pixels, on a map with `players`
        // players. The squares of any map fit in three rows; with more players than the editor can add they
        // are narrower, nine to a row.
        [[nodiscard]] static ui::Box squareBox(std::size_t index, std::size_t players) noexcept;

        // Makes its controls under `parent`, whose origin must be the panel's top left corner.
        PlayerSelector(ui::UiTree& tree, ui::ControlId parent, const EditorContext& context);

        void handle(const EditorFrame& frame);
        void refresh(ui::UiTree& tree, const EditorSession& session);

    private:
        std::array<ui::ControlId, content::kMaxPlayers> m_squares{};
        ui::ControlId m_plus = ui::kNoControl;
    };

}
