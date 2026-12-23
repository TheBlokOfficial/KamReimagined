#pragma once

#include <kr/data/rxx_file.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/render/terrain_atlas.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_dirty.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>

namespace kr::render {

    inline constexpr int kTileTexels = 32; // tile edge in tileset texels

    // Vertical offset (ADR-0004, point 10): a vertex of height H is drawn H * 48 / 85 texels higher, i.e.
    // H * 3 / 170 tiles, so the top height 255 lifts it 4.5 tiles. The single source for the terrain shaders
    // (injected into their preamble) and for picking.
    inline constexpr int kLiftTexelsPerHeightNum = 48;
    inline constexpr int kLiftTexelsPerHeightDen = 85;
    static_assert(kTileTexels * 3 * kLiftTexelsPerHeightDen == 170 * kLiftTexelsPerHeightNum,
                  "lift must be H * 3 / 170 tiles");

    // Fog level (R of the fog texture) of an explored tile that is not visible; 0 is unexplored, 255 visible.
    // Between two levels the shaders interpolate the level, then darken: black at 0, the grey look at this
    // level, the plain colour at 255. The owner tunes it (and the grey look in fog_shading.hpp).
    inline constexpr std::uint8_t kFogGreyLevel = 128;

    // What the terrain is looked at from. Owned by game; render only reads it.
    struct TerrainCamera {
        float centreX = 0.0F; // map point in tile units shown at the viewport centre
        float centreY = 0.0F;
        // Screen pixels per tile edge, any positive value: the renderer draws tile texels at
        // pixelsPerTile / kTileTexels pixels each, nearest-sampled, so a fractional scale only makes some
        // texel columns one pixel wider than others.
        float pixelsPerTile = static_cast<float>(kTileTexels);

        // Screen pixels per tileset texel: what the shaders and picking scale texels by.
        [[nodiscard]] constexpr float texelScale() const noexcept {
            return pixelsPerTile / static_cast<float>(kTileTexels);
        }
    };

    struct Viewport {
        int width = 0; // pixels
        int height = 0;
    };

    struct ScreenPoint {
        float x = 0.0F; // pixels, origin at the top-left corner, y down
        float y = 0.0F;
    };

    // Screen position of map texel (0, 0) at height 0, snapped to whole pixels, so a scroll by less than a
    // pixel does not shift the texel-to-pixel pattern (at a whole texel scale every texel edge stays on a
    // pixel edge).
    [[nodiscard]] ScreenPoint terrainOrigin(const TerrainCamera& camera, Viewport viewport) noexcept;

    // Tiles that can cover a pixel of the viewport, clipped to the map. Rows below the screen are included as
    // far as the highest vertex can lift them into view.
    [[nodiscard]] TileRect visibleTiles(const TerrainCamera& camera, Viewport viewport, std::int32_t mapWidth,
                                        std::int32_t mapHeight) noexcept;

    class TerrainRenderer;

    struct TerrainRendererCreateResult;
    struct TerrainPick; // terrain_picking.hpp

    // Draws the vertex terrain with GL 4.6 (ADR-0004, points 5, 6, 10; ADR-0006, points 5-8): the needed
    // tileset sprites as a texture array, heights and tile looks as data textures, vertices pulled from
    // gl_VertexID, each tile composed in one pass (base, animations, masked layers, road or dig stage
    // overlay, light), the overlay picture chosen on the CPU whenever tile looks are uploaded, light computed
    // per vertex in the shader and quantised per tile texel, nearest texel sampling. Needs a current GL
    // context for its whole lifetime.
    class TerrainRenderer {
    public:
        // `tileset`: Tileset.rxx sprites in file order (sprite index i shows tile id i - 1). Only the sprites
        // buildTileAtlas() picks are uploaded; slots that are empty or not 32 x 32 become transparent black
        // layers. Base tile ids past the uploaded base tiles show the last one. Fails when the needed
        // sprites exceed GL_MAX_ARRAY_TEXTURE_LAYERS or `inputs.maskTiles` has a wrong size.
        [[nodiscard]] static TerrainRendererCreateResult create(std::span<const data::RxxSprite> tileset,
                                                                TerrainStyle style,
                                                                const TerrainTileInputs& inputs = {});

        TerrainRenderer(TerrainRenderer&& other) noexcept;
        TerrainRenderer& operator=(TerrainRenderer&& other) noexcept;
        TerrainRenderer(const TerrainRenderer&) = delete;
        TerrainRenderer& operator=(const TerrainRenderer&) = delete;
        ~TerrainRenderer();

        // Tileset sprites uploaded as texture layers (TileAtlas::layerTiles).
        [[nodiscard]] std::size_t tileLayerCount() const noexcept;

        // The effective look of every tile (fields' grounds included), row-major; empty before setTerrain().
        [[nodiscard]] std::span<const data::TileLook> looks() const noexcept;

        // Uploads the whole terrain; mapSeed picks the rotations of computed looks. `saved` is the map
        // file's look (tileLook()); one that does not fit the view is ignored.
        void setTerrain(const sim::TerrainView& view, std::uint64_t mapSeed,
                        data::SavedTerrainLook saved = {});

        // Replaces the saved look of tile (x, y); it shows from the next update() whose dirty rectangle
        // recomputes the tile's look. Ignored off the map and on a map set without a saved look.
        void setSavedLook(std::int32_t x, std::int32_t y, const data::TileLook& look);

        // Replaces the style of tile (x, y) (data::SavedTerrainLook::styles); it shows from the next
        // update() whose dirty rectangle recomputes the tile's look. Ignored off the map.
        void setStyle(std::int32_t x, std::int32_t y, std::uint8_t style);

        // The fields' grounds (fieldGrounds()), drawn over the tiles' looks from the next setTerrain or the
        // next update whose dirty rectangle covers them (TerrainDirtyMask::Field).
        void setFieldGrounds(std::vector<FieldGround> grounds);

        // The tile drawn for sim::TileOverlay::WineSoil (wineSoilTile()), under the field grounds; none draws
        // the tile's own look. Applies from the next setTerrain or update.
        void setWineSoilTile(std::optional<std::uint16_t> tile);

        // Uploads only what `dirty` covers (a size change falls back to setTerrain with the current seed and
        // drops the saved look).
        void update(const sim::TerrainView& view, const sim::TerrainDirty& dirty);

        // Draws the tiles around the vertices of `dirty` with the looks they have in `view` and `styles`
        // (as SavedTerrainLook::styles; empty: no tile has one), in place of the
        // uploaded ones, until clearPreview(), the next setTerrain() or the next update() with changes; a
        // further call replaces the preview. Looks only: heights, overlays and looks() stay as uploaded.
        // Ignored when `view` is not the size of the uploaded terrain.
        void setPreview(const sim::TerrainView& view, const sim::TerrainDirty& dirty,
                        std::span<const std::uint8_t> styles = {});
        void clearPreview();

        // GL name of the vertex heights texture (R8UI, one texel per vertex), 0 before setTerrain(); for
        // passes that lift their geometry like the terrain. Valid until the next setTerrain().
        [[nodiscard]] std::uint32_t heightsTexture() const noexcept;

        // Uploads the fog of war: RG8, `vertexWidth` x `vertexHeight` texels, row by row, one per map vertex
        // (R the explored coverage, G the visible coverage, 0..255 each; steady states are (0, 0) unexplored,
        // (255, 0) explored but not visible, (255, 255) visible, and the fog animation uploads values in
        // between). Two channels so unexplored can fade straight to visible without a grey stop. Ignored
        // when the size is not the terrain's vertex size. setTerrain() resets the fog to all visible.
        void setFog(std::int32_t vertexWidth, std::int32_t vertexHeight, std::span<const std::uint8_t> rg);

        // GL name of the fog texture (RG8, bilinear), 0 before setTerrain(); for passes that darken their
        // sprites like the terrain. Valid until the next setTerrain().
        [[nodiscard]] std::uint32_t fogTexture() const noexcept;

        // Draws into the current framebuffer; the caller sets glViewport to `viewport`. `tick` is the
        // simulation tick, the phase of the tile animations. Nothing is drawn before setTerrain().
        void draw(const TerrainCamera& camera, Viewport viewport, std::uint32_t tick) const;

        // Draws the outline of the shape formed by `tiles` in one colour over what is drawn
        // (buildTileOutline: corners close on sloped terrain). With `innerEdges` an edge shared by two tiles
        // is drawn once, without them only the shape's rim; tiles off the uploaded map are skipped. Same
        // viewport contract as draw().
        void drawTileOutlines(const TerrainCamera& camera, Viewport viewport,
                              std::span<const sim::TilePos> tiles, const std::array<float, 4>& colour,
                              bool innerEdges = true) const;

        // Draws a dashed line between two points given in tileset texels from map vertex (0, 0) at height 0,
        // y down and already lifted, so the caller sets the terrain height at each end. The dashes are 8
        // screen pixels on and 8 off (GL stipple $F0F0 with factor 2), one pixel wide. Same viewport
        // contract.
        void drawDashedLine(const TerrainCamera& camera, Viewport viewport, std::array<float, 2> from,
                            std::array<float, 2> to, const std::array<float, 4>& colour) const;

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
