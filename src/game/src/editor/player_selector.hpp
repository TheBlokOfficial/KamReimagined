#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

namespace kr::game {

    // The first row of the fixed strip: the active player. Shows its number and cannot switch it yet.
    class PlayerSelector {
    public:
        // Makes its controls under `strip`, inside `box`.
        PlayerSelector(ui::UiTree& tree, ui::ControlId strip, ui::Box box, const EditorContext& context);

        void handle(const EditorFrame& frame);
        // `everySlot`: the Players page is shown, where the unused slots are listed too.
        void refresh(ui::UiTree& tree, const EditorSession& session, bool everySlot);

    private:
        std::string m_text; // "Player %d"
        ui::ControlId m_button = ui::kNoControl;
    };

}
