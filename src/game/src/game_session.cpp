#include "game_session.hpp"

#include <kr/core/fixed.hpp>
#include <kr/platform/gl.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>

namespace kr::game {

    GameSession::GameSession(render::TerrainRenderer terrainRenderer,
                             std::optional<render::WorldSpriteLayer> sprites,
                             const ApplicationOptions& options, sim::World world,
                             render::SavedTerrainLook look, data::UnitDatFile unitDat)
        : m_smoothUnits(options.smoothUnits), m_world(std::move(world)), m_unitDat(std::move(unitDat)),
          m_terrainRenderer(std::move(terrainRenderer)), m_sprites(std::move(sprites)) {
        m_terrainRenderer.setTerrain(m_world.terrainView(), options.mapSeed, std::move(look));
    }

    void GameSession::setScenario(std::vector<data::ScenarioOrder> orders, ScenarioIds ids,
                                  std::vector<data::ScenarioExpect> expect, std::string knownBug) {
        m_scenarioOrders = std::move(orders);
        *m_scenarioIds = std::move(ids);
        m_scenarioCursor = firstDueOrder(m_scenarioOrders, static_cast<std::uint32_t>(m_world.tickCount()));
        m_scenarioExpect = std::move(expect);
        m_knownBug = std::move(knownBug);
        if (!m_scenarioExpect.empty()) {
            m_evaluator = std::make_unique<ScenarioEvaluator>(m_scenarioExpect, *m_scenarioIds);
            observeExpectations();
        }
    }

    void GameSession::observeExpectations() {
        if (!m_evaluator || !m_verdict.empty()) {
            return;
        }
        m_evaluator->observe(m_world);
        if (!m_evaluator->decided()) {
            return;
        }
        const std::vector<ScenarioFailure>& failures = m_evaluator->failures();
        m_verdict = failures.empty() ? "expectations passed"
                                     : "expectations failed: " + std::to_string(failures.size());
        std::printf("scenario: %s%s%s\n", m_verdict.c_str(),
                    m_knownBug.empty() ? "" : ", known bug: ", m_knownBug.c_str());
        for (const ScenarioFailure& failure : failures) {
            std::printf("scenario: %s\n", failure.message.c_str());
        }
        std::fflush(stdout);
    }

    bool GameSession::advance(std::int64_t elapsedNs, int speed, const BeforeTick& beforeTick) {
        const FrameSteps steps = m_loop.advance(elapsedNs, speed);
        m_alpha = steps.alpha;
        bool heightChanged = false;
        m_frameEvents.clear();
        for (int i = 0; i < steps.ticks; ++i) {
            heightChanged = simulateTick(beforeTick) || heightChanged;
        }
        return heightChanged;
    }

    bool GameSession::simulateTick(const BeforeTick& beforeTick) {
        issueDueOrders(m_world, m_scenarioOrders, *m_scenarioIds, m_scenarioCursor);
        beforeTick(m_world);
        m_world.tick();
        observeExpectations();
        const std::span<const sim::WorldEvent> events = m_world.lastEvents();
        m_frameEvents.insert(m_frameEvents.end(), events.begin(), events.end());
        for (const sim::WorldEvent& event : events) {
            if (const auto* felled = std::get_if<sim::TreeFelled>(&event)) {
                m_fallingTrees.push_back({felled->tile.x, felled->tile.y, felled->fall,
                                          static_cast<std::uint32_t>(m_world.tickCount())});
            }
        }
        const sim::TerrainDirty& dirty = m_world.lastTerrainDirty();
        m_terrainRenderer.update(m_world.terrainView(), dirty);
        return sim::hasAny(dirty.mask, sim::TerrainDirtyMask::Height);
    }

    void GameSession::setPlayerColors(std::span<const data::Rgb8> colors) {
        m_playerColors.assign(colors.begin(), colors.end());
    }

    sim::EntityId<sim::Unit> GameSession::unitAt(render::PickPoint point) const {
        if (!m_sprites) {
            return {};
        }
        return pickUnit(m_drawList, m_frameSprites, m_sprites->lastFrameOrder(),
                        m_sprites->geometry(render::WorldArchive::Units),
                        m_sprites->archiveBase(render::WorldArchive::Units), spritePointOf(point),
                        [this](sim::EntityId<sim::Unit> id) { return isPickableUnit(m_world, id); });
    }

    void GameSession::draw(const MapRect& map, const render::TerrainCamera& camera,
                           const std::optional<render::TerrainPick>& hover,
                           sim::EntityId<sim::Group> selectedGroup, std::span<const CursorMark> marks,
                           std::uint8_t hand) {
        glViewport(map.x, 0, map.size.width, map.size.height);
        // Objects animate with the same tick as the terrain (map-objects-render.md §2).
        const auto tick = static_cast<std::uint32_t>(m_world.tickCount());
        m_terrainRenderer.draw(camera, map.size, tick);
        if (m_sprites) {
            drawFieldPlans(camera, map.size, hand);
            drawWorldSprites(map.size, camera, tick, selectedGroup, marks);
        }
        m_quadTiles.clear();
        for (const CursorMark& mark : marks) {
            if (mark.kind == CursorMarkKind::OkQuad) {
                m_quadTiles.push_back(mark.tile);
            }
        }
        m_terrainRenderer.drawTileOutlines(camera, map.size, m_quadTiles, {0.0F, 1.0F, 1.0F, 1.0F});
        if (hover) {
            m_terrainRenderer.drawHighlight(camera, map.size, *hover);
        }
    }

    // GUI.rxx numbers (1-based) of the markup of each field plan kind (plan-markup-geometry.md section 1).
    void GameSession::drawFieldPlans(const render::TerrainCamera& camera, render::Viewport view,
                                     std::uint8_t hand) {
        const auto guiNumber = [](sim::PlanKind kind) -> std::uint32_t {
            switch (kind) {
            case sim::PlanKind::Road:
                return 105;
            case sim::PlanKind::Corn:
                return 107;
            case sim::PlanKind::Wine:
                return 108;
            case sim::PlanKind::House:
                break;
            }
            return 0;
        };
        const sim::TerrainView terrain = m_world.terrainView();
        const render::TileRect visible = render::visibleTiles(camera, view, terrain.width, terrain.height);
        const std::uint32_t base = m_sprites->archiveBase(render::WorldArchive::Gui);
        const std::size_t guiCount = m_sprites->geometry(render::WorldArchive::Gui).size();
        m_decals.clear();
        m_world.fieldPlans().forEachAlive([&](sim::EntityId<sim::FieldPlan>, const sim::FieldPlan& plan) {
            const std::uint32_t number = guiNumber(plan.kind);
            if (plan.hand != hand || number == 0 || number > guiCount || plan.tile.x < visible.x0 ||
                plan.tile.x >= visible.x1 || plan.tile.y < visible.y0 || plan.tile.y >= visible.y1) {
                return;
            }
            m_decals.push_back({plan.tile.x, plan.tile.y, render::DecalShape::Markup, base + number - 1});
        });
        m_sprites->drawDecals(m_decals, m_terrainRenderer.heightsTexture(), camera, view);
    }

    // Map objects, then units, flags and houses in KaM Remake's order of addition, sorted once
    // (ADR-0008 point 5). The fog of war goes into the filter's visible tiles.
    void GameSession::drawWorldSprites(render::Viewport view, const render::TerrainCamera& camera,
                                       std::uint32_t tick, sim::EntityId<sim::Group> selectedGroup,
                                       std::span<const CursorMark> marks) {
        const sim::TerrainView terrain = m_world.terrainView();
        const auto alphaRaw = static_cast<std::int32_t>(
            std::lround(std::clamp(m_alpha, 0.0F, 1.0F) * static_cast<float>(core::Fixed::kOneRaw)));
        const WorldDrawFilter filter{.unitClip = unitClip(camera, view, terrain.width, terrain.height),
                                     .visibleTiles = {}};
        SelectedFlag flag;
        const sim::Group* selected = m_world.groups().get(selectedGroup);
        if (selected != nullptr && selected->owner < m_playerColors.size()) {
            flag = {selectedGroup,
                    render::selectedFlagTeam(m_playerColors.size(), m_playerColors[selected->owner])};
        }
        buildWorldDrawList(m_world, m_unitDat,
                           {m_sprites->geometry(render::WorldArchive::Units),
                            m_sprites->archiveBase(render::WorldArchive::Units)},
                           unitAlpha(core::Fixed::fromRaw(alphaRaw), m_smoothUnits), filter, m_drawList,
                           flag);
        m_sprites->beginFrame(terrain, camera, view, tick);
        m_sprites->addFallingTrees(m_fallingTrees);
        addWorldDrawList(m_drawList, *m_sprites, &m_frameSprites);
        addCursorMarks(terrain, marks);
        m_sprites->finishFrame();
    }

    // GUI.rxx sprite number (1-based) of each mark that is a sprite, 0 for the cyan quad.
    namespace {
        constexpr std::int32_t guiNumberOf(CursorMarkKind kind) noexcept {
            switch (kind) {
            case CursorMarkKind::Entrance:
                return 481;
            case CursorMarkKind::Block:
                return 479;
            case CursorMarkKind::BlockEntrance:
                return 482;
            case CursorMarkKind::BlockMine:
                return 480;
            case CursorMarkKind::OkQuad:
                break;
            }
            return 0;
        }
    }

    // A mark sits on the tile centre, lifted by the terrain height there, against its own pivot, and
    // above everything (sort key at the top). Marks off the map are skipped.
    void GameSession::addCursorMarks(const sim::TerrainView& terrain, std::span<const CursorMark> marks) {
        constexpr std::int32_t kTile = render::kSpritePixelsPerTile;
        constexpr std::int32_t kCentre5 = kTile * render::kSortKeyScale / 2;
        const std::span<const render::SpriteGeometry> geometry =
            m_sprites->geometry(render::WorldArchive::Gui);
        const std::uint32_t base = m_sprites->archiveBase(render::WorldArchive::Gui);
        m_markSprites.clear();
        for (const CursorMark& mark : marks) {
            const std::int32_t number = guiNumberOf(mark.kind);
            if (number <= 0 || static_cast<std::size_t>(number) > geometry.size() || mark.tile.x < 0 ||
                mark.tile.x >= terrain.width || mark.tile.y < 0 || mark.tile.y >= terrain.height) {
                continue;
            }
            const render::SpriteGeometry& sprite = geometry[static_cast<std::size_t>(number - 1)];
            if (sprite.width == 0) {
                continue;
            }
            const std::int32_t anchorY =
                liftedPixelY(terrain, mark.tile.x * kTile * render::kSortKeyScale + kCentre5,
                             mark.tile.y * kTile * render::kSortKeyScale + kCentre5);
            m_markSprites.push_back({.x = mark.tile.x * kTile + kTile / 2 + sprite.pivotX,
                                     .y = anchorY + sprite.pivotY,
                                     .sprite = base + static_cast<std::uint32_t>(number - 1),
                                     .sortKey = std::numeric_limits<std::int32_t>::max()});
        }
        m_sprites->addSprites(m_markSprites);
    }

}
