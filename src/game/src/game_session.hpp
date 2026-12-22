#pragma once

#include "build_cursor.hpp"
#include "content_scenario_driver.hpp"
#include "fog_debug_animation.hpp"
#include "map_view.hpp"
#include "match_gizmo.hpp"
#include "match_pacer.hpp"
#include "notice_log.hpp"
#include "player_intents.hpp"
#include "seen_view.hpp"
#include "viewpoint.hpp"

#include <kr/content/command_loop.hpp>
#include <kr/content/match_request.hpp>
#include <kr/content/save_file.hpp>
#include <kr/data/color.hpp>
#include <kr/data/saved_terrain_look.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/game/fixed_step_loop.hpp>
#include <kr/game/fog_texture.hpp>
#include <kr/game/pending_view.hpp>
#include <kr/game/unit_pick.hpp>
#include <kr/game/unit_sprites.hpp>
#include <kr/host/host.hpp>
#include <kr/host/turn_inbox.hpp>
#include <kr/host/turn_save.hpp>
#include <kr/net/loopback.hpp>
#include <kr/render/terrain_picking.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/render/world_sprite_layer.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <bitset>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace kr::game {

    // Won or Lost when `world` has decided `hand`'s mission outcome, empty while the hand plays on.
    [[nodiscard]] std::optional<sim::HandOutcome> decidedOutcome(const sim::World& world,
                                                                 std::uint8_t hand) noexcept;

    // How a session shows its world; neither value is simulation state.
    struct SessionOptions {
        // Draw units between their positions of the last two ticks, instead of moving them once per tick.
        bool smoothUnits = false;
        // Picks the variants of the terrain's looks computed after editing.
        std::uint64_t mapSeed = content::kDefaultGeneratedSeed;
    };

    // One running match: the simulated world, its fixed-step tick loop and the renderers that draw it. It
    // knows nothing of the window or of how input arrives; commands come in through advance().
    class GameSession {
    public:
        // Called before every tick, after the scenario's due orders: where the player's input queues what it
        // yields for that tick (a held terrain edit). One seam for the scenario script and the player, so the
        // player can give orders next to the script.
        using BeforeTick = std::function<void(sim::World&)>;
        // Called after every tick with the world's new tickCount(): the autosave's per-tick check, since one
        // advance() can run several ticks.
        using AfterTick = std::function<void(std::uint32_t tick)>;

        // The renderers belong to the run and outlive the match; `sprites` null: object, house and unit files
        // missing. The host seals each turn `inputDelay` ticks ahead (1 for a match on this machine alone,
        // for good; the MatchStart's D for a network match, adjusted as it runs) and starts at `speedTenths`
        // (host::Host::setSpeed).
        // `networkStart` retains the lobby's setup metadata (the hosted room's, or the MatchStart a guest
        // got) for future saves of this match.
        // With `guest` the session has no host: the machine at the other end of `guest.toHost` seals
        // the turns, runs the match's pause and speed, and gets this player's
        // intents and a TickDone after every tick; `inputDelay` is then unused and `speedTenths` is the
        // speed the match was started with. The session borrows the active transport until resumeGuest().
        struct GuestLink {
            net::Transport* toHost = nullptr;
            net::PeerId hostPeer = 0;
        };
        GameSession(render::TerrainRenderer& terrainRenderer, render::WorldSpriteLayer* sprites,
                    const SessionOptions& options, sim::World world, data::SavedTerrainLook look,
                    data::UnitDatFile unitDat, std::uint32_t inputDelay = 1,
                    int speedTenths = host::kNormalSpeed, std::optional<GuestLink> guest = std::nullopt,
                    std::optional<net::MatchStart> networkStart = std::nullopt);

        // Uploads this session's world to the shared renderers and forgets the fog and seen-view caches, so
        // the next draw applies them again.
        void bindRenderers();

        // Runs a scenario's script alongside the match: the driver issues its orders before each tick and
        // observes the world at tick 0 and after every tick. Call before the first advance().
        void setScenarioDriver(std::unique_ptr<ContentScenarioDriver> driver);

        // The controllers the host runs after every tick (ADR-0030, ADR-0041); empty: none. Their commands
        // reach the world through the host's turns, like the player's. With `newMatch` they also run once
        // now, before the first tick; a loaded match passes false, since its saved queue already holds what
        // they queued then. Call before the first advance().
        void setControllers(std::vector<ai::Assignment> controllers, bool newMatch);
        // Their parts for a save (ADR-0030 "State"), as they are now; empty for none.
        [[nodiscard]] std::vector<content::SavedController> savedControllers() const;

        // The driver's short verdict, e.g. "expectations passed"; empty until its expectations are all
        // decided and for a match without a driver.
        [[nodiscard]] const std::string& expectVerdict() const noexcept;

        // Runs the ticks that `elapsedNs` of real time adds up to, calling `beforeTick` before each and
        // `afterTick` (if set) after each, at the host's speed(). True when one of them changed the terrain's
        // heights. While paused() it runs no tick and drops the time (holdFrame()); a pause requested by a
        // tick (the hold after the result) stops the ticks still due in this frame, and so does a tick whose
        // turn has not arrived from the host. A guest runs each tick as its turn arrives.
        [[nodiscard]] bool advance(std::int64_t elapsedNs, const BeforeTick& beforeTick,
                                   const AfterTick& afterTick = {});
        // Guest only: keeps a turn bundle read from the host's endpoint until its tick; also before the
        // match has begun. False when refused (the turn was already taken or kept) and in a match with a
        // host of its own. The endpoint has one reader, which calls this; the session never reads it.
        bool pushTurn(net::TurnBundle bundle);

        // Installs the inbox loaded with the guest's snapshot before reporting MatchLoaded.
        void restoreGuestInbox(host::TurnInbox inbox);

        // A guest's first turn not yet run, the world's tick count, used to tell the host where
        // retransmission must start and how far the guest got. A turn a save took into the world early
        // has not run, so it does not count; the host's resend of it is refused as already held.
        [[nodiscard]] std::uint64_t nextTurnKey() const noexcept { return m_world.tickCount(); }
        // Guest only. Borrows the accepted link and replays its missing intents before the next tick.
        void resumeGuest(GuestLink link, std::uint32_t lastIntentSeq);

        // The match's pause and speed, held by its host (host::Host::requestPause, requestSpeed) and
        // requested as the local player, the room owner. A refused request changes nothing; a guest's are
        // always refused.
        bool requestPause(host::PauseSource source, bool on);
        [[nodiscard]] bool paused() const noexcept { return m_host && m_host->paused(); }
        // In tenths of a multiplier (10 = x1, 15 = x1.5; FixedStepLoop::advance), startSpeed() at first. A
        // changed speed re-evaluates the host's D at once (host::Host::adjustDelay).
        bool requestSpeed(int tenths);
        // A host: the highest round-trip time in milliseconds of the remote players still in the match
        // (host::PeerRouter::matchRttMs), which advance() and requestSpeed() re-evaluate D from every
        // host::Host::kDelayAdjustTicks ticks and on a speed change. 0 until set. Ignored on a guest.
        void setPeerRtt(std::uint32_t maxRttMs) noexcept { m_peerRttMs = maxRttMs; }
        [[nodiscard]] int speed() const noexcept { return m_host ? m_host->speed() : m_guestSpeed; }
        // A guest: the speed the host announced (net::GameSpeed); a value below 1 is ignored. Ignored on a
        // host.
        void setGuestSpeed(int tenths) noexcept {
            if (tenths > 0) {
                m_guestSpeed = tenths;
            }
        }
        // The speed the match started at (the lobby's in a network match, x1 in single player): the speed
        // F5 returns to and the one the speed indicator stays hidden at.
        [[nodiscard]] int startSpeed() const noexcept { return m_startSpeed; }
        // True while the match has waited for other players for longer than a moment: advance() found its
        // next tick not ready on more than max(10, speed multiplier) consecutive frames. Presentation only,
        // not hashed and not saved.
        [[nodiscard]] bool waitingForPeers() const noexcept {
            return m_missedTicks > std::max(10, speed() / 10);
        }

        // Freezes the match for good because the host found a state hash mismatch: advance() runs no tick
        // from now on. The first notice is kept, later ones are ignored.
        void setDesync(const net::DesyncNotice& notice) {
            if (!m_desync) {
                m_desync = notice;
            }
        }
        // The notice that froze the match; empty while it runs.
        [[nodiscard]] const std::optional<net::DesyncNotice>& desync() const noexcept { return m_desync; }

        // The hands of the remote players this machine's host waits for before it may run the next tick, in
        // peer order (host::Host::waitedPeers); on a guest, the hands the host last announced
        // (setGuestWaited()). A host in a multiplayer match whose own pause is set also lists its own hand,
        // so the guests' overlay names the host. Presentation only.
        [[nodiscard]] std::vector<std::uint8_t> waitedHands() const;

        // A guest: the hands the host said it waits for (net::Waiting). Ignored on a host.
        void setGuestWaited(std::vector<std::uint8_t> hands) { m_guestWaited = std::move(hands); }

        // Sends `command` to the match's host as an intent of the local hand, for the player's actions right
        // after they happen (ADR-0010 pkt 2); the host seals it into the turn of the next tick, so it runs at
        // the end of that tick. `hand` must be the viewpoint's hand (setViewpoint()): the host stamps the
        // hand of the peer, never the one passed here. Until its turn reaches the world it is in flight, and
        // pendingQueue() shows it. A command host::isHostOnly() names is not sent and changes nothing.
        void enqueue(std::uint8_t hand, const sim::Command& command);
        // The world's queue followed by the intents in flight, in issue order: the queue the pending views
        // (pending_view.hpp) fold, so a click shows at once, also during the active pause.
        [[nodiscard]] std::vector<sim::IssuedCommand> pendingQueue() const;
        // Seals available host intents at the current tick, even while paused or gated, and queues its due
        // turn in the world. The gate and world tick are unchanged. Later turns and waiting intents go in
        // savedTurns(); intents still on the network do not. A guest seals nothing and only queues its due
        // turn when its inbox holds it.
        void sealForSave();
        // What the host and the inbox hold beyond the world's queue right after sealForSave(): the turns
        // sealed for later ticks and the intents still waiting (a second save in the same paused tick), so
        // a load runs each at the tick the continued match would. A guest gives the turns its inbox holds,
        // its networkStart()'s D and no waiting intents (host::saveGuestTurns).
        [[nodiscard]] content::SavedTurns savedTurns() const;
        // True after the world runs a departure event for this hand. Outside the world and its hash.
        [[nodiscard]] bool handDeparted(std::uint8_t hand) const noexcept {
            return hand < m_departedHands.size() && m_departedHands[hand];
        }
        // The lobby's setup as it was at start, retained for the save after the handshake ends.
        [[nodiscard]] const std::optional<net::MatchStart>& networkStart() const noexcept {
            return m_networkStart;
        }
        // True for a match started through a network lobby, including a host starting alone.
        [[nodiscard]] bool isNetworkMatch() const noexcept { return m_networkStart || m_guest; }
        // The commands enqueue() took since the last call, for the unit voices; they are all the local
        // hand's.
        [[nodiscard]] std::vector<sim::Command> takeIssued() { return std::exchange(m_issued, {}); }

        // The players' colours in hand order, which decide the selected flag's colour
        // (render::selectedFlagTeam).
        void setPlayerColors(std::span<const data::Rgb8> colors);
        // The debug layers draw() shows over the ground while the match has one human; null for none.
        void setGizmo(std::unique_ptr<MatchGizmo> gizmo) noexcept { m_gizmo = std::move(gizmo); }
        // The debug layers in force: null without them and once a second human is in the match.
        [[nodiscard]] MatchGizmo* gizmo() const noexcept { return multiplayer() ? nullptr : m_gizmo.get(); }
        // The colour of `hand`, empty for a hand without one.
        [[nodiscard]] std::optional<data::Rgb8> playerColor(std::uint8_t hand) const noexcept {
            return hand < m_playerColors.size() ? std::optional<data::Rgb8>(m_playerColors[hand])
                                                : std::nullopt;
        }

        // Draws the world into `map` of the framebuffer, with `hover` highlighted and the flag of
        // `selectedGroup` (empty: none) in its selection colour. Sets the GL viewport to the map rect, so
        // whatever is drawn after it (the UI) must set its own. `marks` is the build cursor: GUI sprites on
        // top of the world sprites, wire quads on top of those. The road, corn and wine plans of `hand` lie
        // on the terrain, under the sprites.
        // A selected barracks with a rally point (`selectedHouse`) shows its flag and the line to it.
        void draw(const MapRect& map, const render::TerrainCamera& camera,
                  const std::optional<render::TerrainPick>& hover, sim::EntityId<sim::Group> selectedGroup,
                  sim::EntityId<sim::House> selectedHouse, std::span<const CursorMark> marks,
                  std::uint8_t hand, const PendingPlans& pending);

        // The unit nearest to the viewer at `point` in the last drawn frame (dying units and animals
        // skipped), or the empty id: the hit-test of the player's clicks.
        [[nodiscard]] sim::EntityId<sim::Unit> unitAt(render::PickPoint point) const;

        // Where unit `id` is drawn this frame, in tile units (x, y) as Camera's centre; empty for a dead or
        // unknown unit. The slide of a unit swapping tiles is left out.
        [[nodiscard]] std::optional<std::pair<float, float>> unitMapPoint(sim::EntityId<sim::Unit> id) const;

        [[nodiscard]] const sim::World& world() const noexcept { return m_world; }
        // The terrain as the local hand last saw it; current after draw().
        [[nodiscard]] sim::TerrainView seenTerrain() const { return m_seenView.view(m_world); }
        // The tile looks the main view draws, by tile, following seenTerrain() as of the last update.
        [[nodiscard]] std::span<const data::TileLook> tileLooks() const noexcept {
            return m_terrainRenderer.looks();
        }
        // Temporary fog animation debug panel (fog_debug_animation.hpp).
        [[nodiscard]] FogAnimation& fogAnimation() noexcept { return m_fogAnimation; }

        // The viewpoint's hand is the one whose mission outcome ends the match; other hands' outcomes do not.
        // Takes the outcome the world already holds for it (a loaded save of a decided match), unheld; a new
        // match has none yet. Also the hand the host stamps on the player's intents. A viewpoint without a
        // hand has no outcome and no intents. Call once, before the first enqueue().
        void setViewpoint(const Viewpoint& viewpoint);
        // True when the match has more than one human, whose host refuses the hold.
        // True for a remote player's session, which has no host of its own.
        [[nodiscard]] bool isGuest() const noexcept { return m_guest.has_value(); }
        [[nodiscard]] bool multiplayer() const noexcept { return !m_host || m_host->multiplayer(); }
        // The match's host, for a host::PeerRouter that hands the remote players over to it; it lives as
        // long as the session and moves with it. Not for a guest session, which has none.
        [[nodiscard]] host::Host& host() noexcept { return *m_host; }
        // Won or Lost once the local hand's outcome was decided, by a tick this session ran or before the
        // save it was loaded from; it stays so, and the decision is made only once. The world keeps a
        // decision for good, so a loaded match quits with it like the live match after Continue: a won
        // campaign mission that was saved and loaded still records its win (owner's decision, 2026-12-07).
        [[nodiscard]] std::optional<sim::HandOutcome> matchOutcome() const noexcept { return m_outcome; }
        // True from the deciding tick until requestPause(PauseSource::Hold, false): the host holds the match,
        // so advance() runs no tick meanwhile. Never with more than one human, whose host refuses the hold.
        [[nodiscard]] bool outcomeHeld() const noexcept {
            return m_host && m_host->paused(host::PauseSource::Hold);
        }

        // sim::saveWorld() of the world as the session got it, before its first tick, and every command the
        // ticks since then applied: together they replay the match (content::SaveFile).
        // A loaded match carries the history of the save it came from, so its later saves replay from tick 0.
        // Call before the first advance(). `restored` holds the saved scheduler and inbox open at
        // tickCount() + 1 because the save sealed the turn at tickCount() into the loaded world.
        void restoreHistory(std::vector<std::byte> startSnapshot,
                            std::vector<content::CommandLogEntry> commandLog, host::RestoredTurns restored);
        [[nodiscard]] const std::vector<std::byte>& startSnapshot() const noexcept { return m_startSnapshot; }
        [[nodiscard]] const std::vector<content::CommandLogEntry>& commandLog() const noexcept {
            return m_commandLog;
        }

        // The ids of the mission messages the player deleted, which a save keeps so a load does not show
        // them again; presentation state outside the world and its hash.
        void setDeletedMessages(std::vector<std::uint32_t> ids) { m_deletedMessages = std::move(ids); }
        [[nodiscard]] const std::vector<std::uint32_t>& deletedMessages() const noexcept {
            return m_deletedMessages;
        }

        // The local hand's message log as of the last change, which a save keeps (B-039c); presentation
        // state outside the world and its hash, like the deleted messages.
        void setNotices(NoticeLog notices) { m_notices = std::move(notices); }
        [[nodiscard]] const NoticeLog& notices() const noexcept { return m_notices; }

        // A frame that runs no tick (the match is paused): drops the events of the last advance() so the
        // frame's readers do not see them again. The loop's accumulator and the drawing alpha stay, so
        // resuming picks up where it stopped.
        // A host: sends the guests the waited set when it changed since the last send.
        void announceWaited();

        void holdFrame() noexcept {
            m_frameEvents.clear();
            m_frameEventTicks.clear();
        }

        // The world events of every tick the last advance() ran, in order, catch-up ticks included; World
        // keeps only the last tick's. Presentation output, not state: neither saved nor hashed.
        [[nodiscard]] std::span<const sim::WorldEvent> frameEvents() const noexcept { return m_frameEvents; }
        // The tick each of frameEvents() was raised in (World::tickCount() after it), index by index, so a
        // sound's pick does not depend on how ticks fall into frames.
        [[nodiscard]] std::span<const std::uint32_t> frameEventTicks() const noexcept {
            return m_frameEventTicks;
        }

    private:
        // m_alpha as the sprite layers take it, in core::Fixed.
        [[nodiscard]] core::Fixed frameAlpha() const;

        // True when the tick changed the terrain's heights.
        [[nodiscard]] bool simulateTick(const BeforeTick& beforeTick, const AfterTick& afterTick);
        // The turn flow over this session's host, inbox and loopback ends, or a guest's link to its host.
        [[nodiscard]] MatchPacer pacer();
        // Drops the in-flight intent the host's turn acknowledged with `clientSeq`.
        void dropInFlight(std::uint32_t clientSeq);

        void addCursorMarks(const sim::TerrainView& terrain, std::span<const CursorMark> marks);
        void addRallyFlag(const sim::TerrainView& terrain, sim::EntityId<sim::House> selectedHouse);
        void drawRallyLine(const render::TerrainCamera& camera, render::Viewport view,
                           sim::EntityId<sim::House> selectedHouse);
        // Tablets with the house icon on the house plans of `hand` in view, sorted with the objects.
        void addPlanTablets(const sim::TerrainView& terrain, const render::TileRect& visible,
                            std::uint8_t hand, const PendingPlans& pending);
        // Fills m_decals with the ground decals of `hand` in view and draws them.
        // Rebuilds m_fog and uploads it to the terrain when the tick or `hand` changed since the last call.
        void updateFog(std::uint8_t hand);
        // Updates m_seenView and the terrain for the tiles the hand's memory changed since the last frame.
        void updateSeenView(const render::TerrainCamera& camera, render::Viewport view, std::uint8_t hand);
        void drawGroundDecals(const render::TerrainCamera& camera, render::Viewport view, std::uint8_t hand,
                              const PendingPlans& pending);
        void drawWorldSprites(render::Viewport view, const render::TerrainCamera& camera,
                              std::uint32_t animTick, sim::EntityId<sim::Group> selectedGroup,
                              sim::EntityId<sim::House> selectedHouse, std::span<const CursorMark> marks,
                              std::uint8_t hand, const PendingPlans& pending);

        bool m_smoothUnits;
        Viewpoint m_viewpoint = Viewpoint::of(0);
        std::optional<sim::HandOutcome> m_outcome;
        FixedStepLoop m_loop;
        // How far the frame is from the last tick to the next, moving units with --smooth-units; the terrain
        // is static between ticks.
        float m_alpha = 0.0F;
        int m_missedTicks = 0; // consecutive frames whose due tick could not run (waitingForPeers())
        std::optional<net::DesyncNotice> m_desync; // set: the match is frozen
        sim::World m_world;
        // The renderers are shared with other screens and keep neither, so both are needed to upload again.
        data::SavedTerrainLook m_look;
        std::uint64_t m_mapSeed;
        // Not world state: what a save carries so the match replays (ADR-0024), kept in memory for the
        // autosave and saves (m13-map D5).
        std::vector<std::byte> m_startSnapshot;
        std::vector<content::CommandLogEntry> m_commandLog;
        // The solo match's host (ADR-0041): it shares this session's world and seals a turn before each
        // tick advance() runs, at D = 1. The pair's first end is the host's, the second the local player's;
        // both live on the heap, so the host's pointer to its end survives a move of the session. A guest
        // has no host (empty) and sends its intents over m_guest instead of the pair's second end.
        net::LoopbackPair m_link;
        std::optional<host::Host> m_host;
        std::optional<GuestLink> m_guest;
        std::optional<net::MatchStart> m_networkStart;
        std::bitset<sim::kMaxPlayers> m_departedHands;
        int m_guestSpeed = host::kNormalSpeed;
        int m_startSpeed = host::kNormalSpeed;
        std::uint32_t m_peerRttMs = 0;               // a host: the remote players' highest RTT (setPeerRtt())
        std::vector<std::uint8_t> m_guestWaited;     // a guest: the hands the host announced as late
        std::vector<std::uint8_t> m_announcedWaited; // a host: the set last sent to the guests
        // The local player's end of the turns: advance() runs a tick only once its turn is here.
        host::TurnInbox m_inbox;
        bool m_peerAdded = false;
        PlayerIntents m_intents;
        std::vector<std::uint32_t> m_deletedMessages;
        NoticeLog m_notices;
        // The scenario's script, not world state; empty for a match without one.
        std::unique_ptr<ContentScenarioDriver> m_driver;
        // unit.dat (stat patches applied), for drawing units; empty when the file is missing.
        data::UnitDatFile m_unitDat;
        render::TerrainRenderer& m_terrainRenderer;
        render::WorldSpriteLayer* m_sprites;                 // null: object, house and unit files missing
        std::vector<render::SpriteInstance> m_markSprites;   // cursor marks, reused every frame
        std::vector<sim::TilePos> m_quadTiles;               // cyan wire quads, reused every frame
        std::vector<render::SpriteInstance> m_tabletSprites; // house plan tablets, reused every frame
        std::vector<render::GroundDecal> m_decals;           // markups and ropes, reused every frame
        WorldDrawList m_drawList;                            // reused every frame
        std::vector<std::int32_t> m_frameSprites;            // frame index -> m_drawList.sprites, see unitAt
        std::vector<data::Rgb8> m_playerColors;
        std::vector<sim::WorldEvent> m_frameEvents;   // cleared at the start of advance()
        std::vector<std::uint32_t> m_frameEventTicks; // parallel to m_frameEvents
        std::vector<sim::Command> m_issued;           // presentation only, never saved
        // Presentation only, not saved: a load mid-fall drops the animation. Pruned as it is drawn.
        std::vector<render::FallingTree> m_fallingTrees;
        // The local hand's fog (ADR-0029), rebuilt when the tick or the hand changes (updateFog).
        FogBuffers m_fog;
        std::uint64_t m_fogTick = 0;
        std::uint8_t m_fogHand = 0;
        bool m_fogBuilt = false;
        SeenTerrainView m_seenView;           // the hand's remembered objects, roads, fields and locks
        FogAnimation m_fogAnimation;          // temporary, see fog_debug_animation.hpp
        std::vector<std::uint8_t> m_fogShown; // animated RG8 uploaded to the terrain
        std::unique_ptr<MatchGizmo> m_gizmo;  // null: none
    };

}
