#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

#include <kr/gizmo/registry.hpp>
#include <kr/gizmo/toggle_panel.hpp>

#include <optional>

namespace kr::game {

    // Which parts of the edited map are shown: the Layers button of the foot and the box over the top of the
    // map with a checkbox per part. It changes the picture only. Everything starts shown and the box closed,
    // and neither is stored.
    class ViewLayers {
    public:
        static constexpr int kBoxWidth = 150;

        // Makes the button under `strip`, inside `button`, and the box as a root of `tree`.
        ViewLayers(ui::UiTree& tree, ui::ControlId strip, ui::Box button, const EditorContext& context);

        // The box, hidden or shown: while the pointer is over it the map does not get it.
        [[nodiscard]] ui::ControlId box() const noexcept { return m_box; }
        // Whether the column is on screen at all.
        void show(ui::UiTree& tree, bool columnShown);
        // With the box's right edge at `right`, in UI pixels.
        void place(ui::UiTree& tree, int right);
        void handle(const EditorFrame& frame);
        void refresh(ui::UiTree& tree);

        void open() noexcept { m_open = true; }
        [[nodiscard]] bool mountainsShown() const noexcept;
        [[nodiscard]] bool objectsShown() const noexcept;
        void showMountains(bool shown) noexcept;
        void showObjects(bool shown) noexcept;

    private:
        gizmo::Registry m_registry; // before the panel, which borrows its layers
        std::optional<gizmo::TogglePanel> m_panel;
        bool m_open = false;
        ui::ControlId m_button = ui::kNoControl;
        ui::ControlId m_box = ui::kNoControl;
    };

}
