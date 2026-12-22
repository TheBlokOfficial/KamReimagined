#pragma once

#include <kr/render/map_draw_list.hpp>
#include <kr/render/terrain_renderer.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace kr::render {

    struct MapDrawRendererCreateResult;

    // Draws a MapDrawList over the terrain. Needs a current GL 4.6 context for its whole lifetime.
    class MapDrawRenderer {
    public:
        // Fails when the shaders do not build; the result then carries the reason.
        [[nodiscard]] static MapDrawRendererCreateResult create();

        MapDrawRenderer(MapDrawRenderer&& other) noexcept;
        MapDrawRenderer& operator=(MapDrawRenderer&& other) noexcept;
        MapDrawRenderer(const MapDrawRenderer&) = delete;
        MapDrawRenderer& operator=(const MapDrawRenderer&) = delete;
        ~MapDrawRenderer();

        // Keeps a copy of `list` on the GPU, replacing the previous one. The field's rectangle, the lines and
        // the marks must lie on the map drawn over; any part of the list may be empty.
        void upload(const MapDrawList& list);

        // Blends the uploaded tile tints over the ground, each tile following the terrain's heights
        // (TerrainRenderer::heightsTexture(); 0 draws nothing). Same viewport contract as
        // TerrainRenderer::draw().
        void drawGround(const TerrainCamera& camera, Viewport viewport, std::uint32_t heightsTexture) const;

        // Blends the uploaded lines and marks over what is drawn, at the terrain's heights and with the
        // contract of drawGround().
        void drawTop(const TerrainCamera& camera, Viewport viewport, std::uint32_t heightsTexture) const;

    private:
        struct Impl;
        explicit MapDrawRenderer(std::unique_ptr<Impl> impl) noexcept;

        std::unique_ptr<Impl> m_impl;
    };

    // Either a renderer or a readable error.
    struct MapDrawRendererCreateResult {
        std::optional<MapDrawRenderer> renderer;
        std::string error;

        [[nodiscard]] bool ok() const noexcept { return renderer.has_value(); }
    };

}
