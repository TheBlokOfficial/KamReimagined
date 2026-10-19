#pragma once

#include <kr/data/map_elements.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/sim/terrain.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace kr::render {

    // Map objects (trees, stones, bushes, corn, grapes) as KaM Remake draws them,
    // docs/research/kam-remake/map-objects-render.md. Positions are integer sprite pixels
    // (kSpritePixelsPerTile), heights use the terrain's own lift (kLiftTexelsPerHeightNum / Den).

    using MapElementTable = std::array<data::MapElement, data::kMapElementCount>;

    // Terrain lift in sprite pixels at a point given in half sprite pixels across and sprite pixels down:
    // the bilinear mix of the four corner heights of the tile holding the point (the point is clamped to the
    // map), rounded half up. Half pixels across because a foot sits at the middle of a sprite's bottom edge.
    [[nodiscard]] std::int32_t spriteLiftAt(const sim::TerrainView& view, std::int32_t halfX, std::int32_t y);

    // How far, in sprite pixels, any frame of any object reaches above its anchor (the larger of sprite
    // height and -pivotY), the input of mapObjectClip.
    [[nodiscard]] std::int32_t mapObjectSpriteExtent(const MapElementTable& elements,
                                                     std::span<const SpriteGeometry> sprites);

    // Tiles whose objects can show in the view, clipped to the map: the columns and rows on screen, one row
    // more above (as KaM Remake, map-objects-render.md §7) and below as many rows as the highest terrain lift
    // (height 255, ADR-0004) plus `spriteExtent` can raise into view, instead of KaM Remake's fixed five.
    [[nodiscard]] TileRect mapObjectClip(const TerrainCamera& camera, Viewport viewport,
                                         std::int32_t mapWidth, std::int32_t mapHeight,
                                         std::int32_t spriteExtent);

    // Appends the sprites of the objects on the tiles of `clip` to `out` (row by row, a tile's sub-sprites in
    // KaM Remake's order) and stable-sorts the appended ones by sortKey, the foot y of the object's first
    // animation frame. Skipped: no object, the invisible wall (61), objects without frames, frames whose
    // sprite slot is negative or empty in `sprites`. `tick` is the animation step, shared by all objects.
    void collectMapObjects(const sim::TerrainView& view, const MapElementTable& elements,
                           std::span<const SpriteGeometry> sprites, const TileRect& clip, std::uint32_t tick,
                           std::vector<SpriteInstance>& out);

    // The object layer of a frame: the trees archive on the GPU plus what is needed to place its sprites.
    class MapObjectLayer {
    public:
        // `sprites`: Trees_a.rxx (or Trees.rxx) geometry, the archive `renderer` was created from.
        MapObjectLayer(SpriteRenderer renderer, std::vector<SpriteGeometry> sprites,
                       const MapElementTable& elements);

        // Draws the objects visible in the view over what is already drawn; same viewport contract as
        // TerrainRenderer::draw, `tick` is the same simulation tick.
        void draw(const sim::TerrainView& view, const TerrainCamera& camera, Viewport viewport,
                  std::uint32_t tick);

    private:
        SpriteRenderer m_renderer;
        std::vector<SpriteGeometry> m_sprites;
        MapElementTable m_elements;
        std::int32_t m_spriteExtent = 0;
        std::vector<SpriteInstance> m_instances; // reused every frame
    };

}
