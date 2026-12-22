#pragma once

#include "../minimap.hpp"
#include "editor_context.hpp"
#include "editor_page.hpp"
#include "minimap_refresh.hpp"

#include <kr/game/minimap_drag.hpp>

namespace kr::game {

    // The minimap of the edited map, without fog, with the outline of the camera's view. A left press on it
    // and the drag that follows centre the camera.
    class MinimapView {
    public:
        // `minimap` is the panel's minimap control. `context`'s assets, renderer and UI are borrowed.
        MinimapView(ui::UiTree& tree, ui::ControlId minimap, const EditorContext& context);

        // Whether the column is on screen at all.
        void show(ui::UiTree& tree, bool columnShown);
        // Once a frame: aims the camera, redraws the image when due and places the outline. `tint`, unless
        // empty, goes over the image; `tintRevision` rises whenever what it gives changes without the map.
        void handle(const EditorFrame& frame, const MinimapTint& tint, std::uint32_t tintRevision);
        [[nodiscard]] bool hovered(const ui::UiTree& tree) const { return tree.hovered() == m_minimap; }

    private:
        ui::ControlId m_minimap;
        GameUi& m_ui;
        const render::TerrainRenderer& m_terrain;
        Minimap m_image;
        MinimapRefresh m_refresh;
        MinimapDrag m_drag;
    };

}
