#pragma once

#include <kr/data/color.hpp>
#include <kr/data/saved_terrain_look.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/render/world_sprite_layer.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>
#include <span>

namespace kr::game {

    // How a world gets to the renderers and on screen. The match and the map editor show their worlds
    // through this.

    // The players' colours for the sprite layers. Without colours or `sprites` (null) nothing changes.
    void uploadTeamColors(render::WorldSpriteLayer* sprites, std::span<const data::Rgb8> playerColors);

    // Uploads all of `world` to the renderers, which every screen shares and which keep whatever was
    // uploaded last. `look` and `mapSeed` pick the terrain's tiles. No fog is shown until it is set again.
    void uploadWorld(render::TerrainRenderer& terrain, render::WorldSpriteLayer* sprites,
                     const sim::World& world, const data::SavedTerrainLook& look, std::uint64_t mapSeed,
                     std::span<const data::Rgb8> playerColors);

}
