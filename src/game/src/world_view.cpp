#include "world_view.hpp"

#include <kr/render/sprite_renderer.hpp>
#include <kr/render/terrain_appearance.hpp>

namespace kr::game {

    void uploadTeamColors(render::WorldSpriteLayer* sprites, std::span<const data::Rgb8> playerColors) {
        if (sprites != nullptr && !playerColors.empty()) {
            sprites->setTeamColors(render::withSelectionColors(playerColors));
        }
    }

    void uploadWorld(render::TerrainRenderer& terrain, render::WorldSpriteLayer* sprites,
                     const sim::World& world, const data::SavedTerrainLook& look, std::uint64_t mapSeed,
                     std::span<const data::Rgb8> playerColors) {
        terrain.setFieldGrounds(render::fieldGrounds(world.fields(), world.fieldStages()));
        terrain.setWineSoilTile(render::wineSoilTile(world.fieldStages()));
        terrain.setTerrain(world.terrainView(), mapSeed, look);
        uploadTeamColors(sprites, playerColors);
    }

}
