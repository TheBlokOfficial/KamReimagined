#pragma once

#include <kr/gizmo/registry.hpp>
#include <kr/ui/widgets.hpp>

#include <span>
#include <string_view>
#include <vector>

namespace kr::gizmo {

    // The widget that switches a registry's layers: a bevel holding a heading per group and a checkbox per
    // layer, with the layer's legend under it. It takes the pointer over its whole area, so a host that asks
    // UiTree::hovered() keeps those clicks from the map.
    class TogglePanel {
    public:
        // Adds the controls to `tree` under `parent`, with a checkbox for each layer whose needs are all in
        // `available`, checked as `registry` has it now. `box` is relative to the parent, in the tree's
        // pixels; its height is ignored, the panel is as high as its rows (see height()). A host that moves
        // the panel moves `parent`. The registry must keep its layers while the panel is used.
        TogglePanel(ui::UiTree& tree, ui::ControlId parent, ui::Box box, const Registry& registry,
                    Needs available);

        // Applies this frame's checkbox changes of the tree to `registry`; other controls' are ignored.
        void handle(std::span<const ui::UiCheckChange> changes, Registry& registry) const;

        // In the tree's pixels.
        [[nodiscard]] int height() const noexcept { return m_height; }

    private:
        struct Entry {
            ui::ControlId control;
            std::string_view id; // the layer's own string
        };

        std::vector<Entry> m_entries;
        int m_height = 0;
    };

}
