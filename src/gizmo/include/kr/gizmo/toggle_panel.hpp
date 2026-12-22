#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/gizmo/registry.hpp>
#include <kr/ui/widgets.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace kr::gizmo {

    // The widget that switches a registry's layers: a bevel holding a heading per group, which folds the
    // group on a click, and a checkbox per layer, with the legend of a switched-on layer under it. A group
    // starts open when one of its layers is on. The panel takes the pointer over its whole area, so a host
    // that asks UiTree::hovered() keeps those clicks from the map.
    class TogglePanel {
    public:
        // Adds the controls to `tree` under `parent`, with a checkbox for each layer whose needs are all in
        // `available`, checked as `registry` has it now. `box` is relative to the parent, in the tree's
        // pixels; its height is ignored, the panel is as high as its open rows (see height()). A host that
        // moves the panel moves `parent`. Titles, names and legends are taken from `texts` here, so a change
        // of language needs a new panel. The tree and the registry's layers must outlive the panel.
        TogglePanel(ui::UiTree& tree, ui::ControlId parent, ui::Box box, const Registry& registry,
                    Needs available, const data::LocalizedTexts& texts);

        // Applies this frame's checkbox changes and heading clicks of the tree to the panel and `registry`
        // (other controls' are ignored), then shows the registry's state, so a host that switches layers by
        // other means calls this every frame too.
        void handle(const ui::UiUpdate& update, Registry& registry);

        // In the tree's pixels.
        [[nodiscard]] int height() const noexcept { return m_height; }

    private:
        struct Row {
            ui::ControlId check = ui::kNoControl;
            ui::ControlId rim = ui::kNoControl;    // the outline of the checkbox's square
            ui::ControlId legend = ui::kNoControl; // none for a layer without one
            int legendHeight = 0;
            std::string_view id; // the layer's own string
        };

        struct Group {
            std::string title;
            ui::ControlId band = ui::kNoControl;
            ui::ControlId label = ui::kNoControl;
            ui::ControlId button = ui::kNoControl;
            bool open = false;
            std::vector<Row> rows;
        };

        // Places the open rows under each other and sizes the background to them.
        void layout(const Registry& registry);

        ui::UiTree* m_tree;
        ui::ControlId m_background = ui::kNoControl;
        std::vector<Group> m_groups;
        int m_height = 0;
    };

}
