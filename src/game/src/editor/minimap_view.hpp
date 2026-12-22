#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

namespace kr::game {

    // The minimap of the edited map. Draws none yet: the control stays hidden, leaving the frame in the
    // panel's stone empty rather than showing the picture another screen left in the renderer.
    class MinimapView {
    public:
        // `minimap` is the panel's minimap control.
        MinimapView(ui::UiTree& tree, ui::ControlId minimap, const EditorContext& context);

        // Whether the column is on screen at all.
        void show(ui::UiTree& tree, bool columnShown);
        void handle(const EditorFrame& frame);

    private:
        ui::ControlId m_minimap;
    };

}
