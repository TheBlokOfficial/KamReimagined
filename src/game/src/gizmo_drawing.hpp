#pragma once

#include <kr/core/logger.hpp>
#include <kr/gizmo/registry.hpp>
#include <kr/render/map_draw_renderer.hpp>

#include <cstdint>
#include <optional>

namespace kr::game {

    // The enabled layers of a registry as drawn over one map view: composes them, only when something they
    // show has changed, and owns the GL objects. Needs a current GL context for its whole lifetime.
    class GizmoDrawing {
    public:
        // Nothing, with a warning in `log`, when the renderer cannot be made.
        [[nodiscard]] static std::optional<GizmoDrawing> create(core::Logger& log);

        // Composes the layers for this view and draws their tile tints over the ground just drawn with
        // `heightsTexture`. Same viewport contract as render::TerrainRenderer::draw(). `source` holds the
        // terrain; `contentStamp` differs whenever what it holds has changed since the last call.
        void drawGround(const gizmo::Registry& registry, const gizmo::Source& source,
                        std::uint64_t contentStamp, const render::TerrainCamera& camera,
                        render::Viewport view, std::uint32_t heightsTexture);

        // Draws the lines and marks composed by the frame's drawGround() over what was drawn since.
        void drawTop(const render::TerrainCamera& camera, render::Viewport view,
                     std::uint32_t heightsTexture) const;

    private:
        explicit GizmoDrawing(render::MapDrawRenderer renderer) noexcept;

        render::MapDrawRenderer m_renderer;
        render::MapDrawList m_list;
        // What the uploaded list was composed from.
        bool m_composed = false;
        std::uint32_t m_revision = 0;
        std::uint64_t m_contentStamp = 0;
        int m_zoomBand = 0;
        render::TileRect m_rect;
    };

}
