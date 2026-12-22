#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

#include <kr/render/terrain_renderer.hpp>

namespace kr::game {

    // The Layers button of the fixed strip and the box over the top right of the map. The button is disabled
    // and the box stays hidden: there are no layers yet.
    class Layers {
    public:
        static constexpr int kBoxWidth = 170;
        static constexpr int kBoxMargin = 8;

        // Makes the button under `strip`, inside `button`, and the box as a root of `tree`, so it is made
        // after whatever it must draw over.
        Layers(ui::UiTree& tree, ui::ControlId strip, ui::Box button, const EditorContext& context);

        // The box, hidden or shown: while the pointer is over it the map does not get it.
        [[nodiscard]] ui::ControlId box() const noexcept { return m_box; }
        // Whether the column is on screen at all.
        void show(ui::UiTree& tree, bool columnShown);
        // For a window `windowWidth` UI pixels wide.
        void place(ui::UiTree& tree, int windowWidth);
        void handle(const EditorFrame& frame);
        void refresh(ui::UiTree& tree, const EditorSession& session);
        // What the enabled layers draw on the map, after the world.
        void draw(const EditorSession& session, render::TerrainRenderer& terrain,
                  const render::TerrainCamera& camera, render::Viewport view) const;

    private:
        ui::ControlId m_box = ui::kNoControl;
    };

}
