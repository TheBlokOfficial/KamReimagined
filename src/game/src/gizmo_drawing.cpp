#include "gizmo_drawing.hpp"

#include <kr/sim/terrain.hpp>

#include <algorithm>
#include <utility>

namespace kr::game {

    namespace {

        // Tiles composed beyond the view on each side, so that a scroll does not recompose on every frame.
        constexpr std::int32_t kPadTiles = 8;

    }

    std::optional<GizmoDrawing> GizmoDrawing::create(core::Logger& log) {
        render::MapDrawRendererCreateResult created = render::MapDrawRenderer::create();
        if (!created.ok()) {
            log.log(core::LogLevel::Warning, "no debug layers: {}", created.error);
            return std::nullopt;
        }
        return GizmoDrawing(std::move(*created.renderer));
    }

    GizmoDrawing::GizmoDrawing(render::MapDrawRenderer renderer) noexcept : m_renderer(std::move(renderer)) {
    }

    void GizmoDrawing::drawGround(const gizmo::Registry& registry, const gizmo::Source& source,
                                  std::uint64_t contentStamp, const render::TerrainCamera& camera,
                                  render::Viewport view, std::uint32_t heightsTexture) {
        const std::int32_t width = source.terrain->width();
        const std::int32_t height = source.terrain->height();
        const render::TileRect visible = render::visibleTiles(camera, view, width, height);
        const bool covered = visible.x0 >= m_rect.x0 && visible.y0 >= m_rect.y0 && visible.x1 <= m_rect.x1 &&
                             visible.y1 <= m_rect.y1;
        const int zoom = gizmo::zoomBand(camera.pixelsPerTile);
        // The list holds while nothing it was composed from has changed and it covers the view.
        if (!m_composed || !covered || m_revision != registry.revision() || m_contentStamp != contentStamp ||
            m_zoomBand != zoom) {
            m_zoomBand = zoom;
            m_composed = true;
            m_revision = registry.revision();
            m_contentStamp = contentStamp;
            m_rect = {std::max(visible.x0 - kPadTiles, 0), std::max(visible.y0 - kPadTiles, 0),
                      std::min(visible.x1 + kPadTiles, width), std::min(visible.y1 + kPadTiles, height)};
            gizmo::compose(registry, source, m_rect, camera.pixelsPerTile, m_list);
            m_renderer.upload(m_list);
        }
        m_renderer.drawGround(camera, view, heightsTexture);
    }

    void GizmoDrawing::drawTop(const render::TerrainCamera& camera, render::Viewport view,
                               std::uint32_t heightsTexture) const {
        m_renderer.drawTop(camera, view, heightsTexture);
    }

}
