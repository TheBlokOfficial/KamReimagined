#include "minimap_view.hpp"

#include "../game_ui.hpp"
#include "../startup_assets.hpp"

#include <kr/render/terrain_renderer.hpp>

namespace kr::game {

    MinimapView::MinimapView(ui::UiTree& tree, ui::ControlId minimap, const EditorContext& context)
        : m_minimap(minimap), m_ui(context.ui), m_terrain(context.terrain),
          m_image(context.assets.minimapSettings, context.assets.minimapColours, context.assets.kindWater) {
        tree.control(m_minimap).visible = false;
    }

    void MinimapView::show(ui::UiTree& tree, bool columnShown) {
        tree.control(m_minimap).visible = columnShown;
    }

    void MinimapView::handle(const EditorFrame& frame, const MinimapTint& tint, std::uint32_t tintRevision) {
        const sim::World& world = frame.session.display.world();
        const sim::TerrainView terrain = world.terrainView();

        // A right button held is a stroke from the map, which a second button must not turn into an aim.
        const bool mayStart = hovered(frame.tree) && !frame.input.isDown(platform::MouseButton::Right);
        const std::optional<platform::PointerPosition> aim =
            m_drag.update(frame.input, mayStart, frame.tree.modalActive(), frame.uiScale);
        if (aim && m_image.fit().imageSize > 0) {
            const MinimapPoint tile =
                minimapControlTile(m_image.fit(), aim->x, aim->y, terrain.width, terrain.height);
            constexpr float kOne = static_cast<float>(1 << kMinimapFractionBits);
            const Camera before = frame.camera;
            frame.camera.centreX = static_cast<float>(tile.x) / kOne;
            frame.camera.centreY = static_cast<float>(tile.y) / kOne;
            clampCamera(frame.camera, before, frame.cameraMap, frame.map.size);
        }

        const std::int32_t side = m_ui.minimapImageSize();
        // Both only rise, so their sum differs whenever either does.
        if (m_refresh.due(frame.mapChanges + tintRevision, side, frame.nowNs)) {
            // No hand: every object and no fog.
            const MinimapRebuildKey key{.hand = sim::kNoHand, .imageSize = side};
            m_image.rebuild(world, terrain, m_terrain.looks(), key,
                            frame.session.document.data().map.playerColors, tint);
            m_ui.setMinimapImage(side, m_image.rgba());
        }

        const VisibleTiles view = visibleTiles(frame.camera, frame.map.size);
        frame.tree.setMinimapEdges(
            m_minimap, m_ui.minimapEdgeBoxes(
                           minimapViewEdges(m_image.fit(), {toMinimapFixed(view.x0), toMinimapFixed(view.y0)},
                                            {toMinimapFixed(view.x1), toMinimapFixed(view.y1)})));
    }

}
