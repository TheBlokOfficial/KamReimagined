#pragma once

#include <kr/data/map_elements.hpp>
#include <kr/data/map_object_rules.hpp>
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

    // Appends the sprites of the objects on the tiles of `clip` to `out`, unsorted, in KaM Remake's order of
    // addition (row by row, a tile's sub-sprites in its order); sortKey is the foot y of the object's first
    // animation frame in kSortKeyScale units, for the one stable sort of the whole list. Skipped: no object,
    // the invisible wall (61), objects without frames, frames whose sprite slot is negative or empty in
    // `sprites`. `tick` is the animation step, shared by all objects. Every sprite is shaded by the fog per
    // pixel (fogFootCode) with its foot at the tile's top-left vertex: FogFoot::Tree for an id whose
    // `objectRules` entry is a tree, FogFoot::Ground otherwise and for ids past the end of `objectRules`.
    void collectMapObjects(const sim::TerrainView& view, const MapElementTable& elements,
                           std::span<const SpriteGeometry> sprites, const TileRect& clip, std::uint32_t tick,
                           std::vector<SpriteInstance>& out,
                           std::span<const data::MapObjectRules> objectRules = {});

    // A felled tree's falling animation (economy-woodcutter-render.md): the species' `fall` element played
    // once over the stump from the tick of felling.
    struct FallingTree {
        std::int32_t tileX = 0;
        std::int32_t tileY = 0;
        std::uint8_t element = 0;
        std::uint32_t startTick = 0;
    };

    // Frame of a fall element of `frameCount` frames `tick` after `startTick` (one per tick, not looped), or
    // -1 once it is over: it lives frameCount - 1 ticks.
    [[nodiscard]] std::int32_t fallFrame(std::uint32_t startTick, std::uint32_t tick,
                                         std::uint32_t frameCount) noexcept;

    // Appends the sprites of `trees` to `out` and erases the finished ones. The map-object path, so a fall
    // sorts like an object on its tile and, added after the objects, sits over the stump of a tie.
    void collectFallingTrees(const sim::TerrainView& view, const MapElementTable& elements,
                             std::span<const SpriteGeometry> sprites, std::uint32_t tick,
                             std::vector<FallingTree>& trees, std::vector<SpriteInstance>& out,
                             std::span<const data::MapObjectRules> objectRules = {});

}
