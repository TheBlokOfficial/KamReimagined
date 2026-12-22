#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

#include <kr/mapdoc/stroke.hpp>

#include <array>
#include <cstddef>

namespace kr::game {

    // The rows of players over the tabs: a square in each player's colour with their number, eight to a row,
    // and a plus that adds a player while the map may take another one. A square or a key 1 to 8 makes that
    // player the active one. Players past the most the editor can add, which only an opened map may have,
    // get no square and cannot be made active.
    class PlayerSelector {
    public:
        static constexpr int kSquareSize = 21; // width and height of a square and of the plus

        // Where square `index` (from 0, also the plus's) stands, in panel pixels. `index` is below
        // mapdoc::kMaxMapPlayers; those squares fit in three rows.
        [[nodiscard]] static ui::Box squareBox(std::size_t index) noexcept;

        // Makes its controls under `parent`, whose origin must be the panel's top left corner.
        PlayerSelector(ui::UiTree& tree, ui::ControlId parent, const EditorContext& context);

        // True when the player chose a square this frame, also the active one's or the plus.
        bool handle(const EditorFrame& frame);
        void refresh(ui::UiTree& tree, const EditorSession& session);

    private:
        std::array<ui::ControlId, mapdoc::kMaxMapPlayers> m_squares{};
        ui::ControlId m_plus = ui::kNoControl;
    };

}
