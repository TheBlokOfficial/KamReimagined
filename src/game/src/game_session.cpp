#include "game_session.hpp"

#include "ground_decals.hpp"

#include <kr/core/fixed.hpp>
#include <kr/data/house_footprint.hpp>
#include <kr/game/group_march.hpp>
#include <kr/game/pending_view.hpp>
#include <kr/platform/gl.hpp>
#include <kr/sim/world_save.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>

namespace kr::game {

    GameSession::GameSession(render::TerrainRenderer& terrainRenderer, render::WorldSpriteLayer* sprites,
                             const ApplicationOptions& options, sim::World world, data::SavedTerrainLook look,
                             data::UnitDatFile unitDat)
        : m_smoothUnits(options.smoothUnits), m_world(std::move(world)), m_unitDat(std::move(unitDat)),
          m_terrainRenderer(terrainRenderer), m_sprites(sprites) {
        m_terrainRenderer.setFieldGrounds(render::fieldGrounds(m_world.fields(), m_world.fieldStages()));
        m_terrainRenderer.setWineSoilTile(render::wineSoilTile(m_world.fieldStages()));
        m_terrainRenderer.setTerrain(m_world.terrainView(), options.mapSeed, std::move(look));
        m_startSnapshot = sim::saveWorld(m_world);
    }

    void GameSession::setScenarioDriver(std::unique_ptr<ContentScenarioDriver> driver) {
        m_driver = std::move(driver);
        if (m_driver) {
            m_driver->start(m_world);
        }
    }

    const std::string& GameSession::expectVerdict() const noexcept {
        static const std::string kNone;
        return m_driver ? m_driver->verdict() : kNone;
    }

    bool GameSession::advance(std::int64_t elapsedNs, int speed, const BeforeTick& beforeTick,
                              const AfterTick& afterTick) {
        const FrameSteps steps = m_loop.advance(elapsedNs, speed);
        m_alpha = steps.alpha;
        bool heightChanged = false;
        m_frameEvents.clear();
        for (int i = 0; i < steps.ticks && !m_outcomeHeld; ++i) {
            heightChanged = simulateTick(beforeTick, afterTick) || heightChanged;
            for (const sim::WorldEvent& event : m_world.lastEvents()) {
                if (m_outcome) {
                    break; // decided once; a player who continued is not rechecked
                }
                if (const auto* won = std::get_if<sim::HandWon>(&event); won && won->hand == m_localHand) {
                    m_outcome = sim::HandOutcome::Won;
                } else if (const auto* lost = std::get_if<sim::HandLost>(&event);
                           lost && lost->hand == m_localHand) {
                    m_outcome = sim::HandOutcome::Lost;
                }
                m_outcomeHeld = m_outcome.has_value();
            }
        }
        return heightChanged;
    }

    bool GameSession::simulateTick(const BeforeTick& beforeTick, const AfterTick& afterTick) {
        if (m_driver) {
            m_driver->beforeTick(m_world);
        }
        beforeTick(m_world);
        // Every route a command takes (player, terrain editor, scenario script) ends in the world's queue.
        content::appendCommandLog(m_world, m_commandLog);
        m_world.tick();
        if (m_driver) {
            m_driver->afterTick(m_world);
        }
        const std::span<const sim::WorldEvent> events = m_world.lastEvents();
        m_frameEvents.insert(m_frameEvents.end(), events.begin(), events.end());
        for (const sim::WorldEvent& event : events) {
            if (const auto* felled = std::get_if<sim::TreeFelled>(&event)) {
                m_fallingTrees.push_back({felled->tile.x, felled->tile.y, felled->fall,
                                          static_cast<std::uint32_t>(m_world.tickCount())});
            }
        }
        const sim::TerrainDirty& dirty = m_world.lastTerrainDirty();
        if (sim::hasAny(dirty.mask, sim::TerrainDirtyMask::Field)) {
            m_terrainRenderer.setFieldGrounds(render::fieldGrounds(m_world.fields(), m_world.fieldStages()));
        }
        m_terrainRenderer.update(m_world.terrainView(), dirty);
        if (afterTick) {
            afterTick(m_world.tickCount());
        }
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
                           sim::EntityId<sim::Group> selectedGroup, sim::EntityId<sim::House> selectedHouse,
                           std::span<const CursorMark> marks, std::uint8_t hand,
                           const PendingPlans& pending) {
        glViewport(map.x, 0, map.size.width, map.size.height);
        // Objects animate with the same tick as the terrain (map-objects-render.md §2).
        const auto tick = static_cast<std::uint32_t>(m_world.tickCount());
        m_terrainRenderer.draw(camera, map.size, tick);
        if (m_sprites) {
            drawGroundDecals(camera, map.size, hand, pending);
            drawRallyLine(camera, map.size, selectedHouse);
            drawWorldSprites(map.size, camera, tick, selectedGroup, selectedHouse, marks, hand);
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

    void GameSession::drawGroundDecals(const render::TerrainCamera& camera, render::Viewport view,
                                       std::uint8_t hand, const PendingPlans& pending) {
        const sim::TerrainView terrain = m_world.terrainView();
        const render::TileRect visible = render::visibleTiles(camera, view, terrain.width, terrain.height);
        const std::uint32_t base = m_sprites->archiveBase(render::WorldArchive::Gui);
        const std::size_t guiCount = m_sprites->geometry(render::WorldArchive::Gui).size();
        m_decals.clear();
        appendGroundDecals(m_world, hand, visible, base, guiCount, pending, m_decals);
        m_sprites->drawDecals(m_decals, m_terrainRenderer.heightsTexture(), camera, view);
    }

    core::Fixed GameSession::frameAlpha() const {
        return core::Fixed::fromRaw(static_cast<std::int32_t>(
            std::lround(std::clamp(m_alpha, 0.0F, 1.0F) * static_cast<float>(core::Fixed::kOneRaw))));
    }

    std::optional<std::pair<float, float>> GameSession::unitMapPoint(sim::EntityId<sim::Unit> id) const {
        const sim::Unit* unit = m_world.units().get(id);
        if (unit == nullptr || !m_world.units().isAlive(id)) {
            return std::nullopt;
        }
        const UnitPose pose =
            unitPose(m_world.unitSnapshot(), id, *unit, unitAlpha(frameAlpha(), m_smoothUnits));
        constexpr auto kTileFifths = static_cast<float>(render::kSpritePixelsPerTile * render::kSortKeyScale);
        return std::pair{static_cast<float>(pose.footX5) / kTileFifths,
                         static_cast<float>(pose.footY5) / kTileFifths};
    }

    // Map objects, then units, flags and houses in KaM Remake's order of addition, sorted once
    // (ADR-0008 point 5). The fog of war goes into the filter's visible tiles.
    void GameSession::drawWorldSprites(render::Viewport view, const render::TerrainCamera& camera,
                                       std::uint32_t tick, sim::EntityId<sim::Group> selectedGroup,
                                       sim::EntityId<sim::House> selectedHouse,
                                       std::span<const CursorMark> marks, std::uint8_t hand) {
        const sim::TerrainView terrain = m_world.terrainView();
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
                           unitAlpha(frameAlpha(), m_smoothUnits), filter, m_drawList, flag);
        m_sprites->beginFrame(terrain, camera, view, tick);
        m_sprites->addFallingTrees(m_fallingTrees);
        addWorldDrawList(m_drawList, *m_sprites, &m_frameSprites);
        // The widened unit clip, so a tablet whose entrance is just off screen does not pop in at the edge.
        addPlanTablets(terrain, filter.unitClip, hand);
        addRallyFlag(terrain, selectedHouse);
        addOrderGhosts(terrain, hand);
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

    // A tablet stands upright in front of the plan's entrance (Remake's house plan tablet,
    // economy-g2-build-ui.md W4): its position is relative to the entrance tile, lifted by the terrain height
    // at its ground point, which also gives the sort key (unlifted, like a unit's foot) so objects and units
    // cover or hide it by depth.
    void GameSession::addPlanTablets(const sim::TerrainView& terrain, const render::TileRect& visible,
                                     std::uint8_t hand) {
        constexpr std::int32_t kTile = render::kSpritePixelsPerTile;
        constexpr std::int32_t kScale = render::kSortKeyScale;
        const std::span<const render::SpriteGeometry> geometry =
            m_sprites->geometry(render::WorldArchive::Gui);
        const std::uint32_t base = m_sprites->archiveBase(render::WorldArchive::Gui);
        const auto& types = m_world.houseTypes().types;
        m_tabletSprites.clear();
        m_world.housePlans().forEachAlive([&](sim::EntityId<sim::HousePlan>, const sim::HousePlan& plan) {
            if (plan.hand != hand || plan.type >= types.size() || types[plan.type].guiIcon <= 50) {
                return;
            }
            const std::size_t number = types[plan.type].guiIcon - 50u;
            // Remake draws the tablet at the 1-based plan position, one tile right and down of the 0-based
            // entrance tile (AddHouseTablet).
            data::FootprintTile entrance = data::entranceTile(types[plan.type], plan.x, plan.y);
            ++entrance.x;
            ++entrance.y;
            if (number > geometry.size() || entrance.x < visible.x0 || entrance.x >= visible.x1 ||
                entrance.y < visible.y0 || entrance.y >= visible.y1) {
                return;
            }
            const render::SpriteGeometry& sprite = geometry[number - 1];
            if (sprite.width == 0) {
                return;
            }
            // 0.5 tile = kTile / 2 and 0.45 tile = 18 px; 0.25 tile = 10 px and 0.55 tile = 22 px.
            const std::int32_t groundX = entrance.x * kTile + sprite.pivotX + sprite.width / 2 - kTile / 2;
            const std::int32_t groundY = entrance.y * kTile + sprite.pivotY + sprite.height - 18;
            const std::int32_t lift = groundY - liftedPixelY(terrain, groundX * kScale, groundY * kScale);
            m_tabletSprites.push_back({.x = entrance.x * kTile - 10 + sprite.pivotX,
                                       .y = entrance.y * kTile - 22 + sprite.pivotY - lift,
                                       .sprite = base + static_cast<std::uint32_t>(number - 1),
                                       .sortKey = groundY * kScale});
        });
        m_sprites->addSprites(m_tabletSprites);
    }

    // The rally flag of a selected house (economy-g4-rally-flag.md): GUI sprite 249 in the owner's colour on
    // the rally tile centre, hanging by its pivot like a cursor mark but sorted by the tile's centre line
    // like a world object. Any selected barracks shows it, whoever owns it, as in Remake; only a barracks has
    // a point.
    void GameSession::addRallyFlag(const sim::TerrainView& terrain, sim::EntityId<sim::House> selectedHouse) {
        constexpr std::int32_t kTile = render::kSpritePixelsPerTile;
        constexpr std::int32_t kScale = render::kSortKeyScale;
        constexpr std::size_t kFlagNumber = 249;
        // A queued rally command moves the flag at once (pending_view.hpp).
        const std::optional<sim::House> pending = pendingHouse(m_world, selectedHouse);
        const sim::House* house = pending ? &*pending : nullptr;
        const std::span<const render::SpriteGeometry> geometry =
            m_sprites->geometry(render::WorldArchive::Gui);
        if (house == nullptr || !house->rallyPoint || kFlagNumber > geometry.size() ||
            house->owner >= m_playerColors.size()) {
            return;
        }
        const render::SpriteGeometry& sprite = geometry[kFlagNumber - 1];
        const sim::TilePos tile = *house->rallyPoint;
        const std::int32_t centreY = tile.y * kTile + kTile / 2;
        const std::int32_t anchorY =
            liftedPixelY(terrain, (tile.x * kTile + kTile / 2) * kScale, centreY * kScale);
        const std::uint32_t slot =
            m_sprites->archiveBase(render::WorldArchive::Gui) + static_cast<std::uint32_t>(kFlagNumber - 1);
        const render::SpriteInstance flag{
            .x = tile.x * kTile + kTile / 2 + sprite.pivotX,
            // Remake anchors the flag at the tile centre plus the RX pivot (KM_RenderPool.pas:531,690-691).
            .y = anchorY + sprite.pivotY,
            .sprite = render::spriteWithTeam(slot, static_cast<std::uint8_t>(house->owner + 1)),
            .sortKey = centreY * kScale};
        m_sprites->addSprites({&flag, 1});
    }

    // Ghosts of the march and attack orders `hand` queued (the active pause holds them until resume): the
    // march direction image (GUI.rxx 511 + Direction, 519 without one) on the target tile, the Attack cursor
    // image (GUI.rxx 457) on the target unit's tile or the house's entrance. Placed like the rally flag. They
    // are read from the command queue, so they vanish when it flushes.
    void GameSession::addOrderGhosts(const sim::TerrainView& terrain, std::uint8_t hand) {
        constexpr std::int32_t kTile = render::kSpritePixelsPerTile;
        constexpr std::int32_t kScale = render::kSortKeyScale;
        constexpr std::int32_t kAttackSprite = 457;
        const std::span<const render::SpriteGeometry> geometry =
            m_sprites->geometry(render::WorldArchive::Gui);
        const std::uint32_t base = m_sprites->archiveBase(render::WorldArchive::Gui);
        std::vector<render::SpriteInstance> ghosts;
        const auto add = [&](std::int32_t number, sim::TilePos tile) {
            if (number <= 0 || static_cast<std::size_t>(number) > geometry.size() || tile.x < 0 ||
                tile.x >= terrain.width || tile.y < 0 || tile.y >= terrain.height) {
                return;
            }
            const render::SpriteGeometry& sprite = geometry[static_cast<std::size_t>(number - 1)];
            if (sprite.width == 0) {
                return;
            }
            const std::int32_t centreY = tile.y * kTile + kTile / 2;
            ghosts.push_back(
                {.x = tile.x * kTile + kTile / 2 + sprite.pivotX,
                 .y = liftedPixelY(terrain, (tile.x * kTile + kTile / 2) * kScale, centreY * kScale) +
                      sprite.pivotY,
                 .sprite = base + static_cast<std::uint32_t>(number - 1),
                 .sortKey = centreY * kScale});
        };
        for (const sim::IssuedCommand& issued : m_world.pendingCommands()) {
            if (issued.hand != hand) {
                continue;
            }
            if (const auto* walk = std::get_if<sim::OrderGroupWalk>(&issued.command)) {
                add(marchSprite(walk->direction), walk->tile);
            } else if (const auto* attack = std::get_if<sim::OrderGroupAttackUnit>(&issued.command)) {
                if (const auto point = unitMapPoint(attack->target)) {
                    add(kAttackSprite, {static_cast<std::int32_t>(std::floor(point->first)),
                                        static_cast<std::int32_t>(std::floor(point->second))});
                }
            } else if (const auto* strike = std::get_if<sim::OrderGroupAttackHouse>(&issued.command)) {
                if (const sim::House* house = m_world.houses().get(strike->house);
                    house != nullptr && m_world.houses().isAlive(strike->house)) {
                    const data::FootprintTile entrance =
                        data::entranceTile(m_world.houseTypes().types[house->type], house->x, house->y);
                    add(kAttackSprite, {entrance.x, entrance.y});
                }
            }
        }
        m_sprites->addSprites(ghosts);
    }

    // The dotted connector from the entrance to the rally tile in the owner's colour, on the terrain under
    // the sprites. Both ends are tile centres lifted by the terrain height there.
    void GameSession::drawRallyLine(const render::TerrainCamera& camera, render::Viewport view,
                                    sim::EntityId<sim::House> selectedHouse) {
        const std::optional<sim::House> pending = pendingHouse(m_world, selectedHouse);
        const sim::House* house = pending ? &*pending : nullptr;
        if (house == nullptr || !house->rallyPoint || house->owner >= m_playerColors.size()) {
            return;
        }
        const sim::TerrainView terrain = m_world.terrainView();
        const auto& type = m_world.houseTypes().types[house->type];
        const data::FootprintTile entrance = data::entranceTile(type, house->x, house->y);
        // Sprite pixels (40 a tile) of the centre, lifted, to the terrain's 32 texels a tile.
        const auto centre = [&](std::int32_t tileX, std::int32_t tileY) {
            constexpr std::int32_t kTile = render::kSpritePixelsPerTile;
            const std::int32_t x5 = (tileX * kTile + kTile / 2) * render::kSortKeyScale;
            const std::int32_t y5 = (tileY * kTile + kTile / 2) * render::kSortKeyScale;
            constexpr float kToTexels = static_cast<float>(render::kTileTexels) / static_cast<float>(kTile);
            return std::array<float, 2>{static_cast<float>(x5) / render::kSortKeyScale * kToTexels,
                                        static_cast<float>(liftedPixelY(terrain, x5, y5)) * kToTexels};
        };
        const data::Rgb8 color = m_playerColors[house->owner];
        m_terrainRenderer.drawDashedLine(
            camera, view, centre(entrance.x, entrance.y), centre(house->rallyPoint->x, house->rallyPoint->y),
            {static_cast<float>(color.r) / 255.0F, static_cast<float>(color.g) / 255.0F,
             static_cast<float>(color.b) / 255.0F, 1.0F});
    }

    // A mark sits on the tile centre, lifted by the terrain height there. As in the original it hangs by its
    // pivot from the bottom edge, so the top is the lifted centre minus pivot and height. It goes above
    // everything (sort key at the top). Marks off the map are skipped.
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
                                     .y = anchorY - sprite.pivotY - sprite.height,
                                     .sprite = base + static_cast<std::uint32_t>(number - 1),
                                     .sortKey = std::numeric_limits<std::int32_t>::max()});
        }
        m_sprites->addSprites(m_markSprites);
    }

}
