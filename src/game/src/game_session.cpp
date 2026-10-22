#include "game_session.hpp"

#include <kr/core/fixed.hpp>
#include <kr/platform/gl.hpp>

#include <algorithm>
#include <cmath>

namespace kr::game {

    GameSession::GameSession(render::TerrainRenderer terrainRenderer,
                             std::optional<render::WorldSpriteLayer> sprites,
                             const ApplicationOptions& options, sim::World world,
                             render::SavedTerrainLook look, data::UnitTypeTable unitTypes,
                             data::UnitDatFile unitDat)
        : m_smoothUnits(options.smoothUnits), m_world(std::move(world)), m_unitTypes(std::move(unitTypes)),
          m_unitDat(std::move(unitDat)), m_terrainRenderer(std::move(terrainRenderer)),
          m_sprites(std::move(sprites)) {
        m_terrainRenderer.setTerrain(m_world.terrainView(), options.mapSeed, std::move(look));
    }

    bool GameSession::advance(std::int64_t elapsedNs, const TickCommandSource& commandForTick) {
        const FrameSteps steps = m_loop.advance(elapsedNs);
        m_alpha = steps.alpha;
        bool heightChanged = false;
        for (int i = 0; i < steps.ticks; ++i) {
            heightChanged = simulateTick(commandForTick) || heightChanged;
        }
        return heightChanged;
    }

    bool GameSession::simulateTick(const TickCommandSource& commandForTick) {
        if (const auto command = commandForTick()) {
            m_world.enqueue(*command);
        }
        m_world.tick();
        const sim::TerrainDirty& dirty = m_world.lastTerrainDirty();
        m_terrainRenderer.update(m_world.terrainView(), dirty);
        return sim::hasAny(dirty.mask, sim::TerrainDirtyMask::Height);
    }

    void GameSession::draw(const MapRect& map, const render::TerrainCamera& camera,
                           const std::optional<render::TerrainPick>& hover) {
        glViewport(map.x, 0, map.size.width, map.size.height);
        // Objects animate with the same tick as the terrain (map-objects-render.md §2).
        const auto tick = static_cast<std::uint32_t>(m_world.tickCount());
        m_terrainRenderer.draw(camera, map.size, tick);
        if (m_sprites) {
            drawWorldSprites(map.size, camera, tick);
        }
        if (hover) {
            m_terrainRenderer.drawHighlight(camera, map.size, *hover);
        }
    }

    // Map objects, then units, flags and houses in KaM Remake's order of addition, sorted once
    // (ADR-0008 point 5). The fog of war goes into the filter's visible tiles.
    void GameSession::drawWorldSprites(render::Viewport view, const render::TerrainCamera& camera,
                                       std::uint32_t tick) {
        const sim::TerrainView terrain = m_world.terrainView();
        const auto alphaRaw = static_cast<std::int32_t>(
            std::lround(std::clamp(m_alpha, 0.0F, 1.0F) * static_cast<float>(core::Fixed::kOneRaw)));
        const WorldDrawFilter filter{.unitClip = unitClip(camera, view, terrain.width, terrain.height),
                                     .visibleTiles = {}};
        buildWorldDrawList(m_world, m_unitDat,
                           {m_sprites->geometry(render::WorldArchive::Units),
                            m_sprites->archiveBase(render::WorldArchive::Units)},
                           unitAlpha(core::Fixed::fromRaw(alphaRaw), m_smoothUnits), filter, m_drawList);
        m_sprites->beginFrame(terrain, camera, view, tick);
        addWorldDrawList(m_drawList, *m_sprites);
        m_sprites->finishFrame();
    }

}
