#pragma once

#include <kr/data/rxx_file.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_dirty.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>

namespace kr::render {

    inline constexpr int kTileTexels = 32; // tile edge in tileset texels; at zoom 1 also in screen pixels

    // KaM's vertical offset: a vertex of height H is drawn H / 33.333 tiles higher (terrain research, section
    // 4).
    inline constexpr float kHeightPerTile = 33.333F;

    // What the terrain is looked at from. Owned by game; render only reads it.
    struct TerrainCamera {
        float centreX = 0.0F; // map point in tile units shown at the viewport centre
        float centreY = 0.0F;
        float zoom = 1.0F; // screen pixels per tileset texel
    };

    struct Viewport {
        int width = 0; // pixels
        int height = 0;
    };

    struct ScreenPoint {
        float x = 0.0F; // pixels, origin at the top-left corner, y down
        float y = 0.0F;
    };

    // Screen position of map texel (0, 0) at height 0. At integer zoom it is snapped to whole pixels, so
    // texels map onto whole pixels and stay crisp.
    [[nodiscard]] ScreenPoint terrainOrigin(const TerrainCamera& camera, Viewport viewport) noexcept;

    // Tiles that can cover a pixel of the viewport, clipped to the map. Rows below the screen are included as
    // far as the highest vertex can lift them into view.
    [[nodiscard]] TileRect visibleTiles(const TerrainCamera& camera, Viewport viewport, std::int32_t mapWidth,
                                        std::int32_t mapHeight) noexcept;

    class TerrainRenderer;

    struct TerrainRendererCreateResult;
    struct TerrainPick; // terrain_picking.hpp

    // Draws the vertex terrain with GL 4.6 (ADR-0004, points 5, 6, 10): tileset as a texture array, heights
    // and appearance as data textures, vertices pulled from gl_VertexID, light computed per vertex in the
    // shader and quantised per tile texel, sharp bilinear sampling. Needs a current GL context for its whole
    // lifetime.
    class TerrainRenderer {
    public:
        // `tileset`: Tileset.rxx sprites in file order (sprite index i shows tile id i - 1). Slots that are
        // empty or not 32 x 32 become transparent black layers. Sprites beyond GL_MAX_ARRAY_TEXTURE_LAYERS
        // (at least 2048) are not uploaded; tile ids past the last layer show the last layer.
        [[nodiscard]] static TerrainRendererCreateResult create(std::span<const data::RxxSprite> tileset,
                                                                TerrainStyle style);

        TerrainRenderer(TerrainRenderer&& other) noexcept;
        TerrainRenderer& operator=(TerrainRenderer&& other) noexcept;
        TerrainRenderer(const TerrainRenderer&) = delete;
        TerrainRenderer& operator=(const TerrainRenderer&) = delete;
        ~TerrainRenderer();

        // Tileset sprites uploaded as texture layers (tile ids 0 .. count - 1).
        [[nodiscard]] std::size_t tileLayerCount() const noexcept;

        // Uploads the whole terrain; mapSeed picks the tile rotations.
        void setTerrain(const sim::TerrainView& view, std::uint64_t mapSeed);

        // Uploads only what `dirty` covers (a size change falls back to setTerrain with the current seed).
        void update(const sim::TerrainView& view, const sim::TerrainDirty& dirty);

        // Draws into the current framebuffer; the caller sets glViewport to `viewport`. Nothing is drawn
        // before setTerrain().
        void draw(const TerrainCamera& camera, Viewport viewport) const;

        // Draws over the terrain: an outline of the picked tile that follows its heights and a marker on the
        // picked vertex. Same viewport contract as draw(); a pick off the uploaded map draws nothing.
        void drawHighlight(const TerrainCamera& camera, Viewport viewport, const TerrainPick& pick) const;

    private:
        struct Impl;
        explicit TerrainRenderer(std::unique_ptr<Impl> impl) noexcept;

        std::unique_ptr<Impl> m_impl;
    };

    // No exceptions for GL failures (shader compile or link errors, too many tiles): the result carries
    // either a renderer or a readable error.
    struct TerrainRendererCreateResult {
        std::optional<TerrainRenderer> renderer;
        std::string error;

        [[nodiscard]] bool ok() const noexcept { return renderer.has_value(); }
    };

}
