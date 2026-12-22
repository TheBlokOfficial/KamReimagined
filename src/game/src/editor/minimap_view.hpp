#pragma once

#include "../minimap.hpp"
#include "editor_context.hpp"
#include "editor_page.hpp"
#include "minimap_refresh.hpp"

#include <kr/content/map_preview.hpp>
#include <kr/game/minimap_drag.hpp>

#include <cstdint>
#include <vector>

namespace kr::game {

    // The minimap of the edited map, without fog, with the outline of the camera's view and, for every player
    // with a start, their number in their colour there, a team's joined by lines. A left press on it and the
    // drag that follows centre the camera.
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
        std::vector<content::MapPreviewMarker> m_markers; // as last drawn
        std::uint64_t m_markerRevision = 0;               // rises when m_markers changes
        GameUi& m_ui;
        const render::TerrainRenderer& m_terrain;
        Minimap m_image;
        MinimapRefresh m_refresh;
        MinimapDrag m_drag;
    };

}
