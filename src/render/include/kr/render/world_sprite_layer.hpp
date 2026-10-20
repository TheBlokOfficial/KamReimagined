#pragma once

#include <kr/data/color.hpp>
#include <kr/data/house_dat.hpp>
#include <kr/data/house_types.hpp>
#include <kr/render/map_object_layer.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/sim/terrain.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace kr::render {

    // Finished houses as KaM Remake draws them (docs/research/kam-remake/house-render.md, ADR-0007 pkt 4), in
    // the same sprite pixels and terrain lift as map objects.

    // One finished house to draw; `game` builds the list from the world (and filters it by fog of war).
    struct HouseDrawItem {
        std::uint8_t type = 0;  // HouseTypeDefinition::id
        std::uint8_t owner = 0; // team colour owner + 1 (owner 255 draws without colour)
        std::int32_t x = 0;     // house position, KaM Remake's Position - 1: the bottom right plan tile
        std::int32_t y = 0;
    };

    // How far, in sprite pixels, any layer collectHouses can draw reaches from its house's anchor in any
    // direction, the input of houseClip.
    [[nodiscard]] std::int32_t houseSpriteReach(const data::HouseDatFile& houseDat,
                                                std::span<const SpriteGeometry> sprites);

    // Positions whose house can show in the view, clipped to the map: mapObjectClip with `reach` as the
    // sprite extent, widened by `reach` (rounded up to tiles) to the left, right and top as well.
    [[nodiscard]] TileRect houseClip(const TerrainCamera& camera, Viewport viewport, std::int32_t mapWidth,
                                     std::int32_t mapHeight, std::int32_t reach);

    // Appends the sprites of the houses whose position lies in `clip` to `out` and stable-sorts the appended
    // ones by sortKey. Per house, in this order: the body (StonePic, no team colour), then the Flagpole,
    // Flag1, Flag2 and Flag3 animations that have frames (frame steps[tick mod count], with MoveX / MoveY,
    // team colour owner + 1). Every layer is lifted by the height of the one vertex (x, y + 1) and carries
    // the body's sort key: 40 * y - 20 + the lower bottom edge of StonePic and WoodPic, without the lift.
    // Sprites are global slots: `archiveBase` + houses.dat sprite index, `sprites` being the houses archive.
    // Skipped: unknown types, types without a houses.dat record (marketplace), houses without a body sprite,
    // animations the type hides (HouseTypeDefinition::hiddenActions) and frames whose slot is negative or
    // empty.
    void collectHouses(const sim::TerrainView& view, std::span<const HouseDrawItem> houses,
                       const data::HouseDatFile& houseDat, const data::HouseTypeTable& houseTypes,
                       std::span<const SpriteGeometry> sprites, std::uint32_t archiveBase,
                       const TileRect& clip, std::uint32_t tick, std::vector<SpriteInstance>& out);

    // Map objects and houses of a frame in one sorted list and one draw: on ties of the sort key map objects
    // come first, as in KaM Remake.
    class WorldSpriteLayer {
    public:
        // `renderer` was created from exactly two archives, {Trees_a.rxx, Houses_a.rxx} in this order (either
        // may be empty when its files are missing); `trees` and `houses` are their geometry.
        WorldSpriteLayer(SpriteRenderer renderer, std::vector<SpriteGeometry> trees,
                         std::vector<SpriteGeometry> houses, const MapElementTable& elements,
                         data::HouseDatFile houseDat, data::HouseTypeTable houseTypes);

        // Player colours, index = owner.
        void setTeamColors(std::span<const data::Rgb8> colors);

        // Draws the objects and `houses` visible in the view over what is already drawn; same viewport
        // contract as TerrainRenderer::draw, `tick` is the same simulation tick.
        void draw(const sim::TerrainView& view, std::span<const HouseDrawItem> houses,
                  const TerrainCamera& camera, Viewport viewport, std::uint32_t tick);

    private:
        SpriteRenderer m_renderer;
        std::vector<SpriteGeometry> m_trees;
        std::vector<SpriteGeometry> m_houses;
        MapElementTable m_elements;
        data::HouseDatFile m_houseDat;
        data::HouseTypeTable m_houseTypes;
        std::int32_t m_objectExtent = 0;
        std::int32_t m_houseReach = 0;
        std::vector<SpriteInstance> m_instances; // reused every frame
    };

}
