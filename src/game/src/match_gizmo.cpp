#include "match_gizmo.hpp"

#include <algorithm>
#include <utility>

namespace kr::game {

    namespace {

        // Tiles composed beyond the view on each side, so that a scroll does not recompose on every frame.
        constexpr std::int32_t kPadTiles = 8;

    }

    std::unique_ptr<MatchGizmo> MatchGizmo::create(std::span<const std::string> ids, core::Logger& log) {
        render::MapDrawRendererCreateResult created = render::MapDrawRenderer::create();
        if (!created.ok()) {
            log.log(core::LogLevel::Warning, "no debug layers: {}", created.error);
            return nullptr;
        }
        gizmo::Registry registry = gizmo::makeStandardRegistry();
        for (const std::string& id : ids) {
            registry.setEnabled(id, true);
        }
        return std::unique_ptr<MatchGizmo>(new MatchGizmo(std::move(registry), std::move(*created.renderer)));
    }

    MatchGizmo::MatchGizmo(gizmo::Registry registry, render::MapDrawRenderer renderer) noexcept
        : m_registry(std::move(registry)), m_renderer(std::move(renderer)) {
    }

    void MatchGizmo::draw(const sim::World& world, const render::TerrainCamera& camera, render::Viewport view,
                          std::uint32_t heightsTexture) {
        const std::int32_t width = world.terrain().width();
        const std::int32_t height = world.terrain().height();
        const render::TileRect visible = render::visibleTiles(camera, view, width, height);
        const bool covered = visible.x0 >= m_rect.x0 && visible.y0 >= m_rect.y0 && visible.x1 <= m_rect.x1 &&
                             visible.y1 <= m_rect.y1;
        // The map changes only in a tick, so between ticks the list holds while it covers the view.
        if (!m_composed || !covered || m_revision != m_registry.revision() || m_tick != world.tickCount()) {
            m_composed = true;
            m_revision = m_registry.revision();
            m_tick = world.tickCount();
            m_rect = {std::max(visible.x0 - kPadTiles, 0), std::max(visible.y0 - kPadTiles, 0),
                      std::min(visible.x1 + kPadTiles, width), std::min(visible.y1 + kPadTiles, height)};
            gizmo::compose(m_registry, {&world.terrain(), &world.passability(), &world}, m_rect,
                           camera.pixelsPerTile, m_list);
            m_renderer.upload(m_list);
        }
        m_renderer.drawGround(camera, view, heightsTexture);
    }

}
