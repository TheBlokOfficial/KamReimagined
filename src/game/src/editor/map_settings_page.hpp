#pragma once

#include "map_tool.hpp"

#include <kr/data/localized_texts.hpp>
#include <kr/ui/widgets.hpp>

namespace kr::game {

    // What the map sets for every match on it: the fog of war and whether it is locked. A view of the Menu
    // tab under its own title, closed until open().
    class MapSettingsPage {
    public:
        // Makes the controls under `page`, the Menu tab's root; the title goes above its content box.
        MapSettingsPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts);

        [[nodiscard]] bool isOpen() const noexcept { return m_open; }
        void open() noexcept { m_open = true; }
        void close() noexcept { m_open = false; }
        // The frame's clicks and checkbox changes while open: a change is one undo step, "Go back" closes.
        void handle(const ui::UiUpdate& update, EditorSession& session);
        // Shows or hides the controls to match isOpen().
        void showView(ui::UiTree& tree) const;
        // Brings the checkboxes up to the document, which undo changes too.
        void refresh(ui::UiTree& tree, const EditorSession& session) const;

    private:
        ui::ControlId m_title = ui::kNoControl;
        ui::ControlId m_body = ui::kNoControl;
        ui::ControlId m_dynamic = ui::kNoControl;
        ui::ControlId m_locked = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
        bool m_open = false;
    };

}
