#include "game_session.hpp"

#include "ground_decals.hpp"

#include <kr/core/fixed.hpp>
#include <kr/data/house_footprint.hpp>
#include <kr/game/pending_view.hpp>
#include <kr/host/turn_save.hpp>
#include <kr/net/message.hpp>
#include <kr/platform/gl.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/sim/world_save.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <variant>

namespace kr::game {

    std::optional<sim::HandOutcome> decidedOutcome(const sim::World& world, std::uint8_t hand) noexcept {
        const sim::HandOutcome outcome = world.handOutcome(hand);
        return outcome == sim::HandOutcome::Playing ? std::nullopt : std::optional<sim::HandOutcome>(outcome);
    }

    namespace {

        // The two ends of the solo match's loopback: the player's end reaches the host under kHostPeer, the
        // host's end the player under kPlayerPeer.
        constexpr net::PeerId kHostPeer = 0;
        constexpr net::PeerId kPlayerPeer = 1;

    }

    GameSession::GameSession(render::TerrainRenderer& terrainRenderer, render::WorldSpriteLayer* sprites,
                             const SessionOptions& options, sim::World world, data::SavedTerrainLook look,
                             data::UnitDatFile unitDat, std::uint32_t inputDelay, int speedTenths,
                             std::optional<GuestLink> guest, std::optional<net::MatchStart> networkStart)
        : m_smoothUnits(options.smoothUnits), m_world(std::move(world)), m_look(std::move(look)),
          m_mapSeed(options.mapSeed), m_link(net::makeLoopbackPair(kHostPeer, kPlayerPeer)), m_guest(guest),
          m_networkStart(std::move(networkStart)), m_guestSpeed(speedTenths), m_startSpeed(speedTenths),
          m_inbox(m_world.tickCount()), m_unitDat(std::move(unitDat)), m_terrainRenderer(terrainRenderer),
          m_sprites(sprites) {
        if (!guest) {
            m_host.emplace(host::TurnScheduler(inputDelay, m_world.tickCount()));
            m_host->setSpeed(speedTenths);
        }
        // Uploaded at once, not first when the match is shown: a guest acknowledges a network start only with
        // the world already on the GPU.
        bindRenderers();
        m_startSnapshot = sim::saveWorld(m_world);
    }

    void GameSession::bindRenderers() {
        m_terrainRenderer.setFieldGrounds(render::fieldGrounds(m_world.fields(), m_world.fieldStages()));
        m_terrainRenderer.setWineSoilTile(render::wineSoilTile(m_world.fieldStages()));
        m_terrainRenderer.setTerrain(m_world.terrainView(), m_mapSeed, m_look);
        // No colours yet during construction; the renderer then keeps what it has.
        if (m_sprites && !m_playerColors.empty()) {
            m_sprites->setTeamColors(render::withSelectionColors(m_playerColors));
        }
        // The upload shows the live world without fog; the caches would hold the next draw back.
        m_fogBuilt = false;
        m_seenView = SeenTerrainView{};
        m_fogAnimation.reset();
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

    std::vector<std::uint8_t> GameSession::waitedHands() const {
        std::vector<std::uint8_t> hands;
        if (m_host) {
            for (const host::LostPeer& peer : m_host->waitedPeers(m_world.tickCount())) {
                if (peer.hand != sim::kNoHand) {
                    hands.push_back(peer.hand);
                }
            }
        } else {
            hands = m_guestWaited;
        }
        // The host's own pause stalls the guests like a missing report; the overlay names the host's hand.
        if (m_host && m_host->multiplayer() && m_host->paused(host::PauseSource::Key) && m_viewpoint.hand) {
            hands.push_back(*m_viewpoint.hand);
        }
        return hands;
    }

    bool GameSession::advance(std::int64_t elapsedNs, const BeforeTick& beforeTick,
                              const AfterTick& afterTick) {
        if (m_desync) {
            m_missedTicks = 0;
            holdFrame();
            return false;
        }
        if (paused()) {
            m_missedTicks = 0;
            holdFrame();
            // The guests learn of the host's own pause only from this set; the tick loop below never runs.
            announceWaited();
            return false;
        }
        const FrameSteps steps = m_loop.advance(elapsedNs, speed());
        m_alpha = steps.alpha;
        bool heightChanged = false;
        m_frameEvents.clear();
        m_frameEventTicks.clear();
        // A held host seals no turn, so a tick run while paused would run without its turn and lose the
        // intents sent for it; the hold after the deciding tick must stop the ticks still due this frame.
        for (int i = 0; i < steps.ticks && !paused(); ++i) {
            pacer().deliverTurns(m_world.tickCount(), false);
            // Leaving the loop drops the frame time still due: a host waiting for a remote peer's report, or
            // a turn that has not arrived, does not catch up afterwards.
            if (!pacer().mayTick(m_world.tickCount())) {
                ++m_missedTicks;
                break;
            }
            m_missedTicks = 0;
            heightChanged = simulateTick(beforeTick, afterTick) || heightChanged;
            // Between two ticks, so the next seal already uses the new D.
            if (m_host && m_world.tickCount() % host::Host::kDelayAdjustTicks == 0) {
                static_cast<void>(m_host->adjustDelay(m_peerRttMs));
            }
            for (const sim::WorldEvent& event : m_world.lastEvents()) {
                if (m_outcome) {
                    break; // decided once; a player who continued is not rechecked
                }
                if (const auto* won = std::get_if<sim::HandWon>(&event);
                    won && won->hand == m_viewpoint.hand) {
                    m_outcome = sim::HandOutcome::Won;
                } else if (const auto* lost = std::get_if<sim::HandLost>(&event);
                           lost && lost->hand == m_viewpoint.hand) {
                    m_outcome = sim::HandOutcome::Lost;
                }
                if (m_outcome) {
                    // Refused with more than one human: the result is kept and the match goes on.
                    static_cast<void>(requestPause(host::PauseSource::Hold, true));
                }
            }
        }
        announceWaited();
        return heightChanged;
    }

    void GameSession::announceWaited() {
        if (m_host) {
            // Every frame, not only while the overlay shows: the empty set that ends the wait must go out
            // too.
            std::vector<std::uint8_t> waited = waitedHands();
            if (waited != m_announcedWaited) {
                m_host->announceWaiting(waited);
                m_announcedWaited = std::move(waited);
            }
        }
    }

    void GameSession::setControllers(std::vector<ai::Assignment> controllers, bool newMatch) {
        if (!m_host) {
            return; // the host's controllers send their commands with its turns
        }
        m_host->setControllers(std::move(controllers));
        if (newMatch) {
            // The commands wait in the scheduler; the first tick's turn seals them.
            m_host->runControllers(m_world);
        }
    }

    std::vector<content::SavedController> GameSession::savedControllers() const {
        return m_host ? m_host->savedControllers() : std::vector<content::SavedController>{};
    }

    bool GameSession::simulateTick(const BeforeTick& beforeTick, const AfterTick& afterTick) {
        // Every route a command takes (scenario script, player, terrain editor, controllers) ends in the
        // world's queue, and the shared loop logs it before the tick that applies it.
        pacer().runTick(m_world, {.beforeTick =
                                      [&](sim::World& world) {
                                          if (m_driver) {
                                              m_driver->beforeTick(world);
                                          }
                                          beforeTick(world);
                                      },
                                  .observe =
                                      [this](const sim::World& world) {
                                          if (m_driver) {
                                              m_driver->afterTick(world);
                                          }
                                      },
                                  .log = &m_commandLog,
                                  .acked = [this](std::uint32_t seq) { dropInFlight(seq); },
                                  .hashOverride = {}});
        const std::span<const sim::WorldEvent> events = m_world.lastEvents();
        m_frameEvents.insert(m_frameEvents.end(), events.begin(), events.end());
        m_frameEventTicks.insert(m_frameEventTicks.end(), events.size(),
                                 static_cast<std::uint32_t>(m_world.tickCount()));
        for (const sim::WorldEvent& event : events) {
            if (const auto* dropped = std::get_if<sim::HandDropped>(&event)) {
                m_departedHands.set(dropped->hand);
            }
            const auto* felled = std::get_if<sim::TreeFelled>(&event);
            // A tree felled where the viewer cannot see falls unseen; its stump is what the memory shows
            // later.
            if (felled != nullptr && (!m_fogBuilt || m_world.fog().isVertexLit(m_fogHand, felled->tile))) {
                m_fallingTrees.push_back({felled->tile.x, felled->tile.y, felled->fall,
                                          static_cast<std::uint32_t>(m_world.tickCount())});
            }
        }
        const sim::TerrainDirty& dirty = m_world.lastTerrainDirty();
        m_seenView.syncDirty(m_world, dirty);
        if (sim::hasAny(dirty.mask, sim::TerrainDirtyMask::Field)) {
            m_terrainRenderer.setFieldGrounds(
                render::fieldGrounds(m_seenView.fields(m_world), m_world.fieldStages()));
        }
        m_terrainRenderer.update(m_seenView.view(m_world), dirty);
        if (afterTick) {
            afterTick(m_world.tickCount());
        }
        return sim::hasAny(dirty.mask, sim::TerrainDirtyMask::Height);
    }

    MatchPacer GameSession::pacer() {
        if (m_guest) {
            return MatchPacer::forPeer(m_inbox, *m_guest->toHost, m_guest->hostPeer);
        }
        return MatchPacer::forHost(*m_host, m_inbox, *m_link.first, *m_link.second);
    }

    void GameSession::dropInFlight(std::uint32_t clientSeq) {
        m_intents.acknowledge(clientSeq);
    }

    void GameSession::enqueue(std::uint8_t hand, const sim::Command& command) {
        // The host drops a host-only command without an ack, so sending one would leave it in flight, shown
        // as pending, for good.
        if (host::isHostOnly(command)) {
            return;
        }
        m_issued.push_back(command);
        if (m_guest) {
            m_intents.send(*m_guest->toHost, m_guest->hostPeer, hand, command);
        } else {
            m_intents.send(*m_link.second, kHostPeer, hand, command);
        }
    }

    void GameSession::resumeGuest(GuestLink link, std::uint32_t lastIntentSeq) {
        m_guest = link;
        m_intents.resume(*link.toHost, link.hostPeer, lastIntentSeq, m_world.tickCount());
    }

    bool GameSession::pushTurn(net::TurnBundle bundle) {
        return m_guest && pacer().pushTurn(std::move(bundle));
    }

    void GameSession::restoreGuestInbox(host::TurnInbox inbox) {
        m_inbox = std::move(inbox);
    }

    std::vector<sim::IssuedCommand> GameSession::pendingQueue() const {
        const std::span<const sim::IssuedCommand> queued = m_world.pendingCommands();
        std::vector<sim::IssuedCommand> queue(queued.begin(), queued.end());
        m_intents.appendPending(queue);
        return queue;
    }

    void GameSession::sealForSave() {
        const auto acked = [this](std::uint32_t seq) { dropInFlight(seq); };
        if (!m_host) {
            // A guest seals nothing, but turn T must go into the world: the save's turns block starts after
            // T, so a held turn T left in the inbox would be lost.
            pacer().enqueueDueTurn(m_world, acked);
            return;
        }
        pacer().sealForSave(m_world, acked);
    }

    content::SavedTurns GameSession::savedTurns() const {
        if (!m_host) {
            return host::saveGuestTurns(m_inbox, m_networkStart ? m_networkStart->inputDelay : 1U,
                                        m_world.tickCount());
        }
        return host::saveTurns(m_host->scheduler(), m_inbox, m_world.tickCount());
    }

    void GameSession::setViewpoint(const Viewpoint& viewpoint) {
        m_viewpoint = viewpoint;
        m_outcome = viewpoint.hand ? decidedOutcome(m_world, *viewpoint.hand) : std::nullopt;
        if (m_host && !m_peerAdded) {
            m_host->addPeer(*m_link.first, kPlayerPeer, viewpoint.hand.value_or(sim::kNoHand));
            m_host->setOwner(kPlayerPeer);
            m_peerAdded = true;
        }
    }

    bool GameSession::requestPause(host::PauseSource source, bool on) {
        return m_host && m_host->requestPause(kPlayerPeer, source, on, m_world);
    }

    bool GameSession::requestSpeed(int tenths) {
        if (!m_host) {
            return false;
        }
        const int before = m_host->speed();
        const bool accepted = m_host->requestSpeed(kPlayerPeer, tenths);
        // D counts ticks and the RTT is real time, so the same RTT spans more ticks at a higher speed.
        if (m_host->speed() != before) {
            static_cast<void>(m_host->adjustDelay(m_peerRttMs));
        }
        return accepted;
    }

    void GameSession::restoreHistory(std::vector<std::byte> startSnapshot,
                                     std::vector<content::CommandLogEntry> commandLog,
                                     host::RestoredTurns restored) {
        if (!m_host) {
            return;
        }
        m_startSnapshot = std::move(startSnapshot);
        m_commandLog = std::move(commandLog);
        m_host->scheduler() = std::move(restored.scheduler);
        m_inbox = std::move(restored.inbox);
        m_host->restoreTurnHistory(m_inbox);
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
        // The animation clock of the whole map: it follows the game speed and stops with a pause.
        const auto animTick = static_cast<std::uint32_t>(m_world.tickCount());
        updateFog(hand);
        updateSeenView(camera, map.size, hand);
        m_terrainRenderer.draw(camera, map.size, animTick);
        // Under the plans, sprites and cursor, which stay readable. Asked again each frame: the layers ignore
        // the fog, so they go dark as soon as a second human is in the match.
        if (m_gizmo && !multiplayer()) {
            m_gizmo->drawGround(m_world, camera, map.size, m_terrainRenderer.heightsTexture());
        }
        if (m_sprites) {
            drawGroundDecals(camera, map.size, hand, pending);
            drawRallyLine(camera, map.size, selectedHouse);
            drawWorldSprites(map.size, camera, animTick, selectedGroup, selectedHouse, marks, hand, pending);
        }
        m_quadTiles.clear();
        for (const CursorMark& mark : marks) {
            if (mark.kind == CursorMarkKind::OkQuad) {
                m_quadTiles.push_back(mark.tile);
            }
        }
        m_terrainRenderer.drawTileOutlines(camera, map.size, m_quadTiles, {0.0F, 1.0F, 1.0F, 1.0F});
        if (m_gizmo && !multiplayer()) {
            m_gizmo->drawTop(camera, map.size, m_terrainRenderer.heightsTexture());
        }
        if (hover) {
            m_terrainRenderer.drawHighlight(camera, map.size, *hover);
        }
    }

    void GameSession::updateFog(std::uint8_t hand) {
        const std::uint64_t tick = m_world.tickCount();
        const sim::TerrainView terrain = m_world.terrainView();
        if (!m_fogBuilt || m_fogTick != tick || m_fogHand != hand) {
            if (m_fogHand != hand) {
                m_fogAnimation.reset();
            }
            buildFogVertices(m_world.fog(), hand, terrain.width, terrain.height, m_fog);
            m_fogTick = tick;
            m_fogHand = hand;
            m_fogBuilt = true;
        }
        // Wall-clock time: the animation is presentation only, the sim never sees it.
        const std::int64_t nowNs = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                       std::chrono::steady_clock::now().time_since_epoch())
                                       .count();
        if (m_fogAnimation.step(m_fog.vertices, terrain.vertexWidth(), nowNs, m_fogShown)) {
            m_terrainRenderer.setFog(terrain.vertexWidth(), terrain.vertexHeight(), m_fogShown);
        }
    }

    // Brings the hand's view of the map (remembered objects, roads, fields, locks) in step with its memory:
    // the tiles whose entry appeared, changed or went get an extra renderer update, and the tiles on screen
    // take the live state of what changed without a dirty report (object stages, locks).
    void GameSession::updateSeenView(const render::TerrainCamera& camera, render::Viewport view,
                                     std::uint8_t hand) {
        const SeenTerrainView::Change change = m_seenView.update(m_world, hand);
        if (!change.empty()) {
            const render::TileRect& changed = change.tiles;
            m_terrainRenderer.setFieldGrounds(
                render::fieldGrounds(m_seenView.fields(m_world), m_world.fieldStages()));
            sim::TerrainDirty extra;
            if (!changed.empty()) {
                extra.include(changed.x0, changed.y0, sim::TerrainDirtyMask::Overlay);
                extra.include(changed.x1, changed.y1,
                              sim::TerrainDirtyMask::Field | sim::TerrainDirtyMask::Deposit);
            }
            if (!change.vertices.empty()) {
                extra.include(change.vertices.x0, change.vertices.y0,
                              sim::TerrainDirtyMask::Height | sim::TerrainDirtyMask::Kind);
                extra.include(change.vertices.x1 - 1, change.vertices.y1 - 1,
                              sim::TerrainDirtyMask::Height | sim::TerrainDirtyMask::Kind);
            }
            m_terrainRenderer.update(m_seenView.view(m_world), extra);
        }
        const sim::TerrainView live = m_world.terrainView();
        const render::TileRect visible = render::visibleTiles(camera, view, live.width, live.height);
        m_seenView.syncRect(m_world, {visible.x0 - 1, visible.y0 - 1, visible.x1 + 1, visible.y1 + 1});
    }

    void GameSession::drawGroundDecals(const render::TerrainCamera& camera, render::Viewport view,
                                       std::uint8_t hand, const PendingPlans& pending) {
        const sim::TerrainView terrain = m_seenView.view(m_world);
        const render::TileRect visible = render::visibleTiles(camera, view, terrain.width, terrain.height);
        const std::uint32_t base = m_sprites->archiveBase(render::WorldArchive::Gui);
        const std::size_t guiCount = m_sprites->geometry(render::WorldArchive::Gui).size();
        m_decals.clear();
        appendGroundDecals(m_world, terrain, m_seenView.fields(m_world), hand, visible, base, guiCount,
                           pending, m_fog.exploredTiles, m_decals);
        m_sprites->setFogTexture(m_terrainRenderer.fogTexture());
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

    // Map objects, then units, flags and houses hand by hand, sorted once. The fog of war goes into the
    // filter's visible tiles.
    void GameSession::drawWorldSprites(render::Viewport view, const render::TerrainCamera& camera,
                                       std::uint32_t animTick, sim::EntityId<sim::Group> selectedGroup,
                                       sim::EntityId<sim::House> selectedHouse,
                                       std::span<const CursorMark> marks, std::uint8_t hand,
                                       const PendingPlans& pending) {
        const sim::TerrainView terrain = m_world.terrainView();
        const WorldDrawFilter filter{.unitClip = unitClip(camera, view, terrain.width, terrain.height),
                                     .visibleTiles = m_fog.visibleTiles,
                                     .ownHand = hand,
                                     .seenHouses = m_world.fog().seenHouses(hand)};
        SelectedFlag flag;
        const sim::Group* selected = m_world.groups().get(selectedGroup);
        if (selected != nullptr && selected->owner < m_playerColors.size()) {
            flag = {selectedGroup,
                    render::selectedFlagTeam(m_playerColors.size(), m_playerColors[selected->owner])};
        }
        buildWorldDrawList(m_world, m_unitDat,
                           {m_sprites->geometry(render::WorldArchive::Units),
                            m_sprites->archiveBase(render::WorldArchive::Units)},
                           unitAlpha(frameAlpha(), m_smoothUnits), animTick, filter, m_drawList, flag);
        m_sprites->setFogTexture(m_terrainRenderer.fogTexture());
        // Map objects come from the hand's memory: under grey fog a tree keeps its last seen stage and a
        // felled forest stays standing until the tile is seen again.
        m_sprites->beginFrame(m_seenView.view(m_world), camera, view, animTick);
        m_sprites->addFallingTrees(m_fallingTrees);
        addWorldDrawList(m_drawList, *m_sprites, &m_frameSprites);
        // The widened unit clip, so a tablet whose entrance is just off screen does not pop in at the edge.
        addPlanTablets(terrain, filter.unitClip, hand, pending);
        addRallyFlag(terrain, selectedHouse);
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
                                     std::uint8_t hand, const PendingPlans& pending) {
        constexpr std::int32_t kTile = render::kSpritePixelsPerTile;
        constexpr std::int32_t kScale = render::kSortKeyScale;
        const std::span<const render::SpriteGeometry> geometry =
            m_sprites->geometry(render::WorldArchive::Gui);
        const std::uint32_t base = m_sprites->archiveBase(render::WorldArchive::Gui);
        const auto& types = m_world.houseTypes().types;
        m_tabletSprites.clear();
        const auto tabletOf = [&](const sim::HousePlan& plan) {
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
            // A plan on unexplored ground is not drawn.
            if (!m_fog.exploredTiles.empty() &&
                m_fog.exploredTiles[static_cast<std::size_t>(entrance.y) *
                                        static_cast<std::size_t>(terrain.width) +
                                    static_cast<std::size_t>(entrance.x)] == 0) {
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
                                       .sortKey = groundY * kScale,
                                       .reserved0 = render::fogTileCode(entrance.x, entrance.y)});
        };
        // The queue counts as planned, so a plan placed in pause shows its sign at once.
        m_world.housePlans().forEachAlive([&](sim::EntityId<sim::HousePlan>, const sim::HousePlan& plan) {
            if (std::ranges::find(pending.removedHouses(), plan) == pending.removedHouses().end()) {
                tabletOf(plan);
            }
        });
        for (const sim::HousePlan& plan : pending.addedHouses()) {
            tabletOf(plan);
        }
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
        const std::optional<sim::House> pending = pendingHouse(m_world, pendingQueue(), selectedHouse);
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

    // The dotted connector from the entrance to the rally tile in the owner's colour, on the terrain under
    // the sprites. Both ends are tile centres lifted by the terrain height there.
    void GameSession::drawRallyLine(const render::TerrainCamera& camera, render::Viewport view,
                                    sim::EntityId<sim::House> selectedHouse) {
        const std::optional<sim::House> pending = pendingHouse(m_world, pendingQueue(), selectedHouse);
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
