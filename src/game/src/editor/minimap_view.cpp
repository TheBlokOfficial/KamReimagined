#include "minimap_view.hpp"

#include "../game_ui.hpp"
#include "../startup_assets.hpp"

#include <kr/mapdoc/editor_document.hpp>
#include <kr/render/terrain_renderer.hpp>

#include <algorithm>
#include <utility>

namespace kr::game {

    namespace {

        // Every player, computer-only ones too: the author places them all. One without a start is marked
        // where what they own stands, so that their team shows; one who owns nothing has no marker.
        std::vector<content::MapPreviewMarker> startMarkers(const mapdoc::EditorDocument& document,
                                                            const data::HouseTypeTable& houses) {
            std::vector<content::MapPreviewMarker> markers;
            for (std::size_t player = 0; player < document.playerCount(); ++player) {
                const mapdoc::PlayerSettings settings = document.player(static_cast<std::uint8_t>(player));
                const std::optional<sim::TilePos> at =
                    settings.start ? settings.start
                                   : content::playerStandIn(document.data().map, houses,
                                                            static_cast<std::uint8_t>(player));
                if (at) {
                    markers.push_back({.tile = {at->x, at->y},
                                       .color = settings.color,
                                       .location = static_cast<int>(player),
                                       .team = settings.team});
                }
            }
            return markers;
        }

        bool sameMarker(const content::MapPreviewMarker& a, const content::MapPreviewMarker& b) {
            return a.tile == b.tile && a.color == b.color && a.location == b.location && a.team == b.team;
        }

    }

    MinimapView::MinimapView(ui::UiTree& tree, ui::ControlId minimap, const EditorContext& context)
        : m_minimap(minimap), m_ui(context.ui), m_terrain(context.terrain),
          m_image(context.assets.minimapSettings, context.assets.minimapColours, context.assets.kindWater) {
        tree.control(m_minimap).visible = false;
    }

    void MinimapView::show(ui::UiTree& tree, bool columnShown) {
        tree.control(m_minimap).visible = columnShown;
    }

    void MinimapView::handle(const EditorFrame& frame, const MinimapTint& tint, std::uint32_t tintRevision,
                             bool showStarts) {
        const sim::World& world = frame.session.display.world();
        const sim::TerrainView terrain = world.terrainView();

        // A right button held is a stroke from the map, which a second button must not turn into an aim.
        const bool mayStart = hovered(frame.tree) && !frame.input.isDown(platform::MouseButton::Right);
        const std::optional<platform::PointerPosition> aim =
            m_drag.update(frame.input, mayStart, frame.tree.modalActive(), frame.uiScale);
        if (aim && m_image.fit().imageSize > 0) {
            aimCamera(frame.camera, m_image.fit(), *aim, frame.cameraMap, frame.map.size);
        }

        // A start, a team or a colour of a player without houses or units does not count as a map change.
        std::vector<content::MapPreviewMarker> markers;
        if (showStarts) {
            markers = startMarkers(frame.session.document, world.houseTypes());
        }
        if (!std::ranges::equal(markers, m_markers, sameMarker)) {
            m_markers = std::move(markers);
            ++m_markerRevision;
        }
        if (showStarts != m_showStarts) {
            m_showStarts = showStarts;
            m_refresh = {}; // the player changed the page, so the interval does not hold the drawing back
        }

        const std::int32_t side = m_ui.minimapImageSize();
        // All only rise, so their sum differs whenever one of them does.
        if (m_refresh.due(frame.mapChanges + tintRevision + m_markerRevision, side, frame.nowNs)) {
            // No hand: every object and no fog.
            const MinimapRebuildKey key{.hand = sim::kNoHand, .imageSize = side};
            m_image.rebuild(world, terrain, m_terrain.looks(), key,
                            frame.session.document.data().map.playerColors, tint);
            const std::span<const std::uint8_t> base = m_image.rgba();
            content::MapPreviewImage picture{
                .width = side, .height = side, .rgba = {base.begin(), base.end()}, .markers = {}};
            m_ui.drawMapMarkers(
                picture,
                {.width = terrain.width, .height = terrain.height, .rgba = {}, .markers = m_markers});
            m_ui.setMinimapImage(side, picture.rgba);
        }

        frame.tree.setMinimapEdges(m_minimap, m_ui.minimapEdgeBoxes(minimapCameraEdges(
                                                  m_image.fit(), frame.camera, frame.map.size)));
    }

}
