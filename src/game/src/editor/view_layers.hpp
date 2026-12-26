#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

#include <kr/gizmo/registry.hpp>
#include <kr/gizmo/toggle_panel.hpp>

#include <optional>

namespace kr::game {

    // Which parts of the edited map are shown: the box over the top of the map with a checkbox per part. It
    // changes the picture only. Everything starts shown, which is not stored. When the box is open is up to
    // the owner.
    class ViewLayers {
    public:
        static constexpr int kBoxWidth = 150;

        // Makes the box, hidden, as a root of `tree`.
        ViewLayers(ui::UiTree& tree, const EditorContext& context);

        // The box, hidden or shown: while the pointer is over it the map does not get it.
        [[nodiscard]] ui::ControlId box() const noexcept { return m_box; }
        void show(ui::UiTree& tree, bool boxShown);
        // With the box's right edge at `right`, in UI pixels.
        void place(ui::UiTree& tree, int right);
        // True when the player pressed the box's close button.
        [[nodiscard]] bool handle(const EditorFrame& frame);
        void refresh();

        [[nodiscard]] bool mountainsShown() const noexcept;
        [[nodiscard]] bool objectsShown() const noexcept;
        void showMountains(bool shown) noexcept;
        void showObjects(bool shown) noexcept;

    private:
        gizmo::Registry m_registry; // before the panel, which borrows its layers
        std::optional<gizmo::TogglePanel> m_panel;
        ui::ControlId m_box = ui::kNoControl;
    };

}
