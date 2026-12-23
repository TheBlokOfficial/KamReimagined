#pragma once

#include "map_tool.hpp"

#include <kr/data/localized_texts.hpp>
#include <kr/mapdoc/resize.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <string>

namespace kr::game {

    // The page that changes the map's size: the tiles to add or cut on each of the four sides, the size
    // that gives, what a cut removes, and the buttons to apply and to go back. Hidden until open().
    class ResizeView {
    public:
        // `texts` must outlive the view.
        ResizeView(ui::UiTree& tree, ui::ControlId parent, const data::LocalizedTexts& texts);

        // Shows the page with `by` in its fields.
        void open(ui::UiTree& tree, const mapdoc::MapResize& by = {});
        void close(ui::UiTree& tree);
        [[nodiscard]] bool isOpen() const noexcept { return m_open; }
        [[nodiscard]] bool hasFocus(const ui::UiTree& tree) const;
        // The numbers in the fields, for the frame on the minimap; all zeros while closed.
        [[nodiscard]] mapdoc::MapResize entered() const noexcept {
            return m_open ? m_entered : mapdoc::MapResize{};
        }
        // The clicks of a frame; applies to the session's map. True when the player went back.
        [[nodiscard]] bool handle(ui::UiTree& tree, const ui::UiUpdate& update, EditorSession& session);
        void refresh(ui::UiTree& tree, const EditorSession& session);

    private:
        struct Side {
            ui::ControlId label = ui::kNoControl;
            ui::ControlId minus = ui::kNoControl;
            ui::ControlId field = ui::kNoControl;
            ui::ControlId plus = ui::kNoControl;
        };

        // Takes the numbers from the fields; a field that is no number counts as 0.
        void read(const ui::UiTree& tree);
        void show(ui::UiTree& tree, bool shown);

        const data::LocalizedTexts& m_texts;
        std::array<Side, 4> m_sides{}; // left, top, right, bottom
        ui::ControlId m_size = ui::kNoControl;
        ui::ControlId m_message = ui::kNoControl;
        ui::ControlId m_apply = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
        mapdoc::MapResize m_entered;
        bool m_open = false;
    };

}
