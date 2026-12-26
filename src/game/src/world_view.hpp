#pragma once

#include "map_view.hpp"

#include <kr/core/fixed.hpp>
#include <kr/data/color.hpp>
#include <kr/data/saved_terrain_look.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/game/pending_view.hpp>
#include <kr/game/unit_sprites.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/render/world_sprite_layer.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace kr::game {

    // How a world gets to the renderers and on screen. The match and the map editor show their worlds
    // through this.

    // The players' colours for the sprite layers. Without colours or `sprites` (null) nothing changes.
    void uploadTeamColors(render::WorldSpriteLayer* sprites, std::span<const data::Rgb8> playerColors);

    // Uploads all of `world` to the renderers, which every screen shares and which keep whatever was
    // uploaded last. `shown` is the terrain of `world` with the heights it is to be drawn with. `look` and
    // `mapSeed` pick the terrain's tiles. No fog is shown until it is set again.
    void uploadWorld(render::TerrainRenderer& terrain, render::WorldSpriteLayer* sprites,
                     const sim::World& world, const sim::TerrainView& shown,
                     const data::SavedTerrainLook& look, std::uint64_t mapSeed,
                     std::span<const data::Rgb8> playerColors);

    // One frame of the world as its viewer sees it. The references must outlive drawWorld.
    struct WorldScene {
        const sim::World& world;
        sim::TerrainView terrain;                // with the objects and roads the viewer sees
        std::span<const sim::FieldEntry> fields; // likewise
        std::uint8_t hand = sim::kNoHand;        // whose plans are marked on the ground
        const PendingPlans& pending;
        std::span<const std::uint8_t> explored{}; // one byte per tile; empty: all explored
        const data::UnitDatFile& unitDat;
        std::uint32_t animTick = 0; // the clock of everything that moves on the map
        core::Fixed unitAlpha = core::Fixed::fromInt(1);
        WorldDrawFilter filter{}; // drawWorld sets its unitClip
        SelectedFlag flag{};
    };

    // What a screen draws between the world's own layers; an empty function draws nothing.
    struct WorldLayers {
        std::function<void()> onGround; // on the terrain, under the ground decals
        // Over the decals and under the sprites: drawn at once, or added to the sprites' frame.
        std::function<void(render::WorldSpriteLayer&)> underSprites;
        // Added to the frame after the world's sprites; the tiles are those whose units are drawn.
        std::function<void(render::WorldSpriteLayer&, const render::TileRect&)> withSprites;
        std::function<void()> onTop;
    };

    // Reused from frame to frame. Afterwards it holds what was drawn, for picking.
    struct WorldBuffers {
        std::vector<render::GroundDecal> decals;
        WorldDrawList drawList;
        std::vector<std::int32_t> frameSprites; // frame index -> drawList.sprites
    };

    // Draws the map into `map`: terrain, ground decals, then map objects, units and houses, with `layers`
    // between them. Without `sprites` (null) only the terrain, onGround and onTop are drawn.
    void drawWorld(render::TerrainRenderer& terrain, render::WorldSpriteLayer* sprites, const MapRect& map,
                   const render::TerrainCamera& camera, const WorldScene& scene, const WorldLayers& layers,
                   WorldBuffers& buffers);

}
