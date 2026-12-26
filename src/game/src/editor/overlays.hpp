#pragma once

#include "../gizmo_drawing.hpp"
#include "../minimap.hpp"
#include "editor_context.hpp"
#include "editor_page.hpp"

#include <kr/gizmo/registry.hpp>
#include <kr/gizmo/toggle_panel.hpp>
#include <kr/render/terrain_renderer.hpp>

#include <optional>

namespace kr::game {

    // The overlays on the edited map: the Overlays button of the foot with the number of layers on, the
    // box over the top right of the map that switches them, L and G, and what the enabled layers draw. The
    // button and L also stand for the Layers box beside it, which is open whenever this one is. Which are on
    // and whether the box is open are kept in the player's settings, except the flat terrain switch, which
    // the box also holds and which starts off. Needs a current GL context for its whole lifetime.
    class Overlays {
    public:
        static constexpr int kBoxWidth = 170;
        static constexpr int kBoxMargin = 8;

        // Makes the button under `strip`, inside `button`, and the box as a root of `tree`, so it is made
        // after whatever it must draw over. The settings of `context` must outlive this.
        Overlays(ui::UiTree& tree, ui::ControlId strip, ui::Box button, const EditorContext& context);

        // The box, hidden or shown: while the pointer is over it the map does not get it.
        [[nodiscard]] ui::ControlId box() const noexcept { return m_box; }
        // Whether the column is on screen at all.
        void show(ui::UiTree& tree, bool columnShown);
        // For a window `windowWidth` UI pixels wide.
        void place(ui::UiTree& tree, int windowWidth);
        void handle(const EditorFrame& frame);
        void refresh(ui::UiTree& tree, const EditorSession& session);

        // Whether the player has the box open; it is off the screen all the same while the column is.
        [[nodiscard]] bool isOpen() const noexcept { return m_settings->editor.layersOpen; }
        void open() noexcept { m_settings->editor.layersOpen = true; }
        void close() noexcept { m_settings->editor.layersOpen = false; }

        // The tint of the enabled layers on the minimap, reading the world `session` shows now; empty with
        // none on. Valid while this and that world live.
        [[nodiscard]] MinimapTint minimapTint(const EditorSession& session) const;
        // Whether the map is to be shown flat; showFlat() ticks that checkbox.
        [[nodiscard]] bool flatView() const noexcept;
        void showFlat() noexcept;
        // Differs after every switch of a layer.
        [[nodiscard]] std::uint32_t revision() const noexcept { return m_registry.revision(); }

        // What the enabled layers draw on the map: the tile tints go over the ground just drawn, the lines
        // and marks over the world. `mapChanges` differs whenever the shown map does. A frame calls
        // drawGround() before drawTop(), with the same camera and viewport.
        void drawGround(const EditorSession& session, render::TerrainRenderer& terrain,
                        const render::TerrainCamera& camera, render::Viewport view, std::uint64_t mapChanges);
        void drawTop(const render::TerrainRenderer& terrain, const render::TerrainCamera& camera,
                     render::Viewport view) const;

    private:
        // How many of the layers offered here are on.
        [[nodiscard]] int enabledCount() const;
        void storeEnabled();

        data::Settings* m_settings;
        gizmo::Registry m_registry; // before the panel, which borrows its layers
        std::optional<GizmoDrawing> m_drawing;
        std::optional<gizmo::TogglePanel> m_panel;
        std::uint32_t m_storedRevision = 0;
        ui::ControlId m_button = ui::kNoControl;
        ui::ControlId m_box = ui::kNoControl;
    };

}
