#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

namespace kr::game {

    // The first row of the fixed strip: the active player's colour and number. It cannot switch the player,
    // so it is drawn as information rather than as a button.
    class PlayerSelector {
    public:
        // Makes its controls under `strip`, inside `box`.
        PlayerSelector(ui::UiTree& tree, ui::ControlId strip, ui::Box box, const EditorContext& context);

        void handle(const EditorFrame& frame);
        // `everySlot`: the Players page is shown, where the unused slots are listed too.
        void refresh(ui::UiTree& tree, const EditorSession& session, bool everySlot);

    private:
        std::string m_text; // "Player %d"
        ui::ControlId m_swatch = ui::kNoControl;
        ui::ControlId m_label = ui::kNoControl;
    };

}
