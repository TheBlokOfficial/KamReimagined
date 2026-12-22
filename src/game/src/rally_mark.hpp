#pragma once

#include <kr/data/color.hpp>
#include <kr/data/house_footprint.hpp>
#include <kr/game/unit_sprites.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/render/world_sprite_layer.hpp>
#include <kr/sim/world.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

// The marks of a selected barracks' flag point, the same in a match and in the editor.
namespace kr::game {

    // Adds the flag: GUI sprite 249 in the owner's colour on the centre of the point's tile, hanging by its
    // pivot like a cursor mark but sorted by the tile's centre line like a world object. Nothing for a house
    // without a point or with an owner past `playerCount`.
    inline void addRallyFlag(render::WorldSpriteLayer& sprites, const sim::TerrainView& terrain,
                             const sim::House& house, std::size_t playerCount) {
        constexpr std::int32_t kTile = render::kSpritePixelsPerTile;
        constexpr std::int32_t kScale = render::kSortKeyScale;
        constexpr std::size_t kFlagNumber = 249;
        const std::span<const render::SpriteGeometry> geometry = sprites.geometry(render::WorldArchive::Gui);
        if (!house.rallyPoint || kFlagNumber > geometry.size() || house.owner >= playerCount) {
            return;
        }
        const render::SpriteGeometry& sprite = geometry[kFlagNumber - 1];
        const sim::TilePos tile = *house.rallyPoint;
        const std::int32_t centreY = tile.y * kTile + kTile / 2;
        const std::int32_t anchorY =
            liftedPixelY(terrain, (tile.x * kTile + kTile / 2) * kScale, centreY * kScale);
        const std::uint32_t slot =
            sprites.archiveBase(render::WorldArchive::Gui) + static_cast<std::uint32_t>(kFlagNumber - 1);
        const render::SpriteInstance flag{
            .x = tile.x * kTile + kTile / 2 + sprite.pivotX,
            // The anchor is the tile centre plus the sprite's pivot, so the pole stands on the tile.
            .y = anchorY + sprite.pivotY,
            .sprite = render::spriteWithTeam(slot, static_cast<std::uint8_t>(house.owner + 1)),
            .sortKey = centreY * kScale};
        sprites.addSprites({&flag, 1});
    }

    // The dotted connector from the entrance to the flag point in `color`, on the terrain under the sprites.
    // Both ends are tile centres lifted by the terrain height there. Nothing for a house without a point.
    inline void drawRallyLine(render::TerrainRenderer& renderer, const render::TerrainCamera& camera,
                              render::Viewport view, const sim::World& world, const sim::House& house,
                              data::Rgb8 color) {
        if (!house.rallyPoint) {
            return;
        }
        const sim::TerrainView terrain = world.terrainView();
        const data::FootprintTile entrance =
            data::entranceTile(world.houseTypes().types[house.type], house.x, house.y);
        // Sprite pixels (40 a tile) of the centre, lifted, to the terrain's 32 texels a tile.
        const auto centre = [&](std::int32_t tileX, std::int32_t tileY) {
            constexpr std::int32_t kTile = render::kSpritePixelsPerTile;
            const std::int32_t x5 = (tileX * kTile + kTile / 2) * render::kSortKeyScale;
            const std::int32_t y5 = (tileY * kTile + kTile / 2) * render::kSortKeyScale;
            constexpr float kToTexels = static_cast<float>(render::kTileTexels) / static_cast<float>(kTile);
            return std::array<float, 2>{static_cast<float>(x5) / render::kSortKeyScale * kToTexels,
                                        static_cast<float>(liftedPixelY(terrain, x5, y5)) * kToTexels};
        };
        renderer.drawDashedLine(camera, view, centre(entrance.x, entrance.y),
                                centre(house.rallyPoint->x, house.rallyPoint->y),
                                {static_cast<float>(color.r) / 255.0F, static_cast<float>(color.g) / 255.0F,
                                 static_cast<float>(color.b) / 255.0F, 1.0F});
    }

}
