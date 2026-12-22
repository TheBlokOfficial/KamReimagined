#pragma once

#include <kr/core/logger.hpp>
#include <kr/gizmo/registry.hpp>
#include <kr/render/map_draw_renderer.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>
#include <memory>
#include <span>
#include <string>

namespace kr::game {

    // The debug layers of one match: which are on, their composed drawing and its GL objects. It reads the
    // world and changes nothing in it. Needs a current GL context for its whole lifetime.
    class MatchGizmo {
    public:
        // The standard layers with those named in `ids` on; an id no layer has is ignored. Null, with a
        // warning in `log`, when the renderer cannot be made.
        [[nodiscard]] static std::unique_ptr<MatchGizmo> create(std::span<const std::string> ids,
                                                                core::Logger& log);

        // Draws the enabled layers over the ground just drawn with `heightsTexture`. Same viewport contract
        // as render::TerrainRenderer::draw(). `world` is the same one on every call.
        void draw(const sim::World& world, const render::TerrainCamera& camera, render::Viewport view,
                  std::uint32_t heightsTexture);

    private:
        MatchGizmo(gizmo::Registry registry, render::MapDrawRenderer renderer) noexcept;

        gizmo::Registry m_registry;
        render::MapDrawRenderer m_renderer;
        render::MapDrawList m_list;
        // What the uploaded list was composed from.
        bool m_composed = false;
        std::uint32_t m_revision = 0;
        std::uint64_t m_tick = 0;
        render::TileRect m_rect;
    };

}
