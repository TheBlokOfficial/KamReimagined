#include "world_view.hpp"

#include "ground_decals.hpp"

#include <kr/platform/gl.hpp>
#include <kr/render/terrain_appearance.hpp>

namespace kr::game {

    void uploadTeamColors(render::WorldSpriteLayer* sprites, std::span<const data::Rgb8> playerColors) {
        if (sprites != nullptr && !playerColors.empty()) {
            sprites->setTeamColors(render::withSelectionColors(playerColors));
        }
    }

    void uploadWorld(render::TerrainRenderer& terrain, render::WorldSpriteLayer* sprites,
                     const sim::World& world, const sim::TerrainView& shown,
                     const data::SavedTerrainLook& look, std::uint64_t mapSeed,
                     std::span<const data::Rgb8> playerColors) {
        terrain.setFieldGrounds(render::fieldGrounds(world.fields(), world.fieldStages()));
        terrain.setWineSoilTile(render::wineSoilTile(world.fieldStages()));
        terrain.setTerrain(shown, mapSeed, look);
        uploadTeamColors(sprites, playerColors);
    }

    void drawWorld(render::TerrainRenderer& terrain, render::WorldSpriteLayer* sprites, const MapRect& map,
                   const render::TerrainCamera& camera, const WorldScene& scene, const WorldLayers& layers,
                   WorldBuffers& buffers) {
        const render::Viewport view = map.size;
        glViewport(map.x, 0, view.width, view.height);
        terrain.draw(camera, view, scene.animTick);
        if (layers.onGround) {
            layers.onGround();
        }
        if (sprites != nullptr) {
            const sim::TerrainView& seen = scene.terrain;
            sprites->setFogTexture(terrain.fogTexture());
            buffers.decals.clear();
            appendGroundDecals(scene.world, seen, scene.fields, scene.hand,
                               render::visibleTiles(camera, view, seen.width, seen.height),
                               sprites->archiveBase(render::WorldArchive::Gui),
                               sprites->geometry(render::WorldArchive::Gui).size(), scene.pending,
                               scene.explored, buffers.decals);
            sprites->drawDecals(buffers.decals, terrain.heightsTexture(), camera, view);
            WorldDrawFilter filter = scene.filter;
            filter.unitClip = unitClip(camera, view, seen.width, seen.height);
            buildWorldDrawList(scene.world, scene.unitDat,
                               {sprites->geometry(render::WorldArchive::Units),
                                sprites->archiveBase(render::WorldArchive::Units)},
                               scene.unitAlpha, scene.animTick, filter, buffers.drawList, scene.flag);
            sprites->beginFrame(seen, camera, view, scene.animTick);
            if (layers.underSprites) {
                layers.underSprites(*sprites);
            }
            addWorldDrawList(buffers.drawList, *sprites, &buffers.frameSprites);
            if (layers.withSprites) {
                layers.withSprites(*sprites, filter.unitClip);
            }
            sprites->finishFrame();
        }
        if (layers.onTop) {
            layers.onTop();
        }
    }

}
