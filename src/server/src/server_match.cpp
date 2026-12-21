#include <kr/ai/classic_controller.hpp>
#include <kr/content/command_loop.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/content/start_snapshot.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/core/version.hpp>
#include <kr/host/controller_set.hpp>
#include <kr/host/start_snapshot_wire.hpp>
#include <kr/host/turn_save.hpp>
#include <kr/host/wait_timing.hpp>
#include <kr/server/server_match.hpp>
#include <kr/server/soak.hpp>
#include <kr/sim/world_event.hpp>
#include <kr/sim/world_save.hpp>

#include <algorithm>
#include <chrono>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <variant>

namespace kr::server {

    namespace {

        // The id the Host's end of the loopback has at the observer's end; the observer never sends.
        constexpr net::PeerId kHostEnd = 1;

    }

    int TickClock::advance(std::uint64_t nowMs, int speedTenths) noexcept {
        if (!m_lastMs) {
            m_lastMs = nowMs;
            return 0;
        }
        const std::uint64_t elapsed = nowMs > *m_lastMs ? nowMs - *m_lastMs : 0;
        m_lastMs = nowMs;
        m_pendingTenthMs += elapsed * static_cast<std::uint64_t>(std::max(speedTenths, 1));
        constexpr std::uint64_t kTickTenthMs = kTickMs * 10;
        const std::uint64_t due = m_pendingTenthMs / kTickTenthMs;
        m_pendingTenthMs %= kTickTenthMs;
        return static_cast<int>(std::min<std::uint64_t>(due, kMaxTicksPerStep));
    }

    MatchBuild ServerMatch::build(const net::MatchStart& start, std::span<const content::MapEntry> maps,
                                  const host::MapHashLookup& mapHash, const MatchData& data,
                                  core::Logger& log, const SavedStartSource* saved) {
        MatchBuild result;
        // The server holds no slot of its own: peer 0 is never a listener's peer, so no Human slot is it.
        const std::optional<content::MatchRequest> request =
            host::lobbyMatchRequest(start, kObserverPeer, maps, mapHash);
        if (!request) {
            result.failure = net::StartFailedReason::MapHash;
            result.detail = "the map is missing or differs";
            return result;
        }
        content::AssembleResult assembled =
            content::assembleMatch(*request, *data.sim, *data.importData, log);
        if (!assembled.ok()) {
            result.failure = net::StartFailedReason::Other;
            result.detail = std::move(assembled.error);
            return result;
        }
        const content::MatchSetup& setup = *assembled.setup;
        content::SaveFile saveBase;
        saveBase.header.rulesFingerprint = data.rulesFingerprint;
        saveBase.header.mapName = setup.mapName;
        saveBase.header.localHand = sim::kNoHand;
        saveBase.session.seed = start.seed;
        saveBase.session.localHand = sim::kNoHand;
        if (saved != nullptr) {
            host::LoadSavedMatchStartResult loadedSave = host::loadSavedMatchStart(
                saved->path, saved->description, start, setup.startTiles, *data.sim, data.rulesFingerprint);
            if (!loadedSave.match) {
                result.failure = loadedSave.failure;
                result.detail = "the save does not load or no longer matches the room's description";
                return result;
            }
            host::SavedMatchStart& savedStart = *loadedSave.match;
            std::optional<std::vector<ai::Assignment>> controllers =
                host::restoreControllers(savedStart.save.controllers,
                                         ai::classicControllerFactory(data.sim->aiTactics), savedStart.world);
            if (!controllers) {
                result.failure = net::StartFailedReason::Decode;
                result.detail = "the save's AI controllers cannot be restored";
                return result;
            }
            content::SaveSession& session = savedStart.save.session;
            saveBase.header.mode = session.mode;
            saveBase.session.mode = session.mode;
            saveBase.session.playerColors = session.playerColors;
            saveBase.session.look = std::move(session.look);
            // Kept in every save of the match, so the next resume can still seat a player on such a hand.
            saveBase.session.netMatch.hands = std::move(savedStart.absentHands);
            result.match = std::unique_ptr<ServerMatch>(new ServerMatch(std::move(savedStart.world),
                                                                        std::move(savedStart.snapshot), start,
                                                                        std::move(saveBase), log));
            ServerMatch& match = *result.match;
            match.m_host.scheduler() = std::move(savedStart.turns.scheduler);
            match.m_inbox = std::move(savedStart.turns.inbox);
            match.m_host.restoreTurnHistory(match.m_inbox);
            match.m_startSnapshot = std::move(savedStart.save.startSnapshot);
            match.m_commandLog = std::move(savedStart.save.commandLog);
            // No start pass: the controllers' commands of the saved tick are already in the saved turns, and
            // running them again would give the loaded match commands the saved one never had.
            match.m_host.setControllers(std::move(*controllers));
            return result;
        }
        saveBase.header.mode = setup.mode;
        saveBase.session.mode = setup.mode;
        saveBase.session.playerColors = setup.playerColors;
        saveBase.session.look = setup.look;
        // The server plays the world it sends, loaded back by the function every guest loads it with, so all
        // start from one world and a packing fault shows here first.
        const content::StartSnapshot snapshot =
            content::packStartSnapshot(setup, data.rulesFingerprint, start.mapKey, start.mapHash);
        content::LoadStartSnapshotResult loaded =
            content::loadStartSnapshot(snapshot, *data.sim, data.rulesFingerprint, start.mapHash);
        if (!loaded.ok()) {
            result.failure = host::startFailure(loaded.status);
            result.detail = "the start snapshot does not load back";
            return result;
        }
        result.match = std::unique_ptr<ServerMatch>(new ServerMatch(
            std::move(*loaded.world), host::toMatchSnapshot(snapshot, start.startId, start.inputDelay), start,
            std::move(saveBase), log));
        ServerMatch& match = *result.match;
        match.m_startSnapshot = std::move(loaded.worldBytes);
        match.m_host.setControllers(host::makeControllers(setup.aiSetups, data.sim->aiTactics));
        // The controllers' first commands wait in the scheduler until the first turn is sealed.
        content::startCommandLoop(match.m_world,
                                  [&match](sim::World& world) { match.m_host.runControllers(world); });
        return result;
    }

    ServerMatch::ServerMatch(sim::World world, net::MatchSnapshot snapshot, const net::MatchStart& start,
                             content::SaveFile saveBase, core::Logger& log)
        : m_log(log), m_world(std::move(world)), m_link(net::makeLoopbackPair(kHostEnd, kObserverPeer)),
          m_host(host::TurnScheduler(start.inputDelay, m_world.tickCount())), m_inbox(m_world.tickCount()),
          m_snapshot(std::move(snapshot)), m_start(start), m_saveBase(std::move(saveBase)) {
        for (const net::MatchStartSlot& slot : start.slots) {
            if (slot.kind == net::LobbySlotKind::Human) {
                m_humans.push_back(slot.hand);
            }
        }
        m_host.setSpeed(start.speedTenths);
        m_host.setOwner(start.owner);
        // Receive-only and not paced: the server's own world never holds the guests back.
        m_host.addPeer(*m_link.first, kObserverPeer, sim::kNoHand);
    }

    ServerMatch::~ServerMatch() = default;

    net::MatchSnapshot ServerMatch::takeSnapshot() {
        return std::exchange(m_snapshot, {});
    }

    void ServerMatch::step(std::uint64_t nowMs, std::uint32_t maxRttMs) {
        logFaults();
        bool connected = false;
        bool away = false;
        for (const std::uint8_t hand : m_humans) {
            const host::SlotState state = m_host.slotState(hand);
            connected |= state == host::SlotState::Connected;
            away |= state == host::SlotState::Away;
        }
        if (connected) {
            m_allAwaySinceMs.reset();
        } else if (away && !m_allAwaySinceMs) {
            m_allAwaySinceMs = nowMs;
        }
        m_allLeft = !connected && !away;
        if (deserted(nowMs)) {
            return;
        }
        const int due = m_clock.advance(nowMs, m_host.speed());
        for (int i = 0; i < due; ++i) {
            const std::uint64_t tick = m_world.tickCount();
            static_cast<void>(m_host.seal(tick));
            static_cast<void>(m_inbox.receive(*m_link.second)); // the Host sends its observer nothing else
            // A tick run before its turn arrived would run without its commands; one the Host holds back
            // waits for a guest that is too far behind.
            if (!m_host.mayRun(tick) || !m_inbox.ready(tick)) {
                break;
            }
            runTick();
            // Between two ticks, so the next seal already uses the new D.
            if (m_world.tickCount() % host::Host::kDelayAdjustTicks == 0 && m_host.adjustDelay(maxRttMs)) {
                m_log.log(core::LogLevel::Info, "event=input_delay tick={} delay={} rtt_ms={}",
                          m_world.tickCount(), m_host.scheduler().delay(), maxRttMs);
            }
        }
        watchWaited(nowMs);
    }

    void ServerMatch::logFaults() {
        for (const host::LostPeer& lost : m_host.takeLostPeers()) {
            m_log.log(core::LogLevel::Info, "event=peer_lost peer={} hand={}", lost.peer, lost.hand);
        }
        for (const net::DesyncNotice& desync : m_host.takeDesyncs()) {
            m_log.log(core::LogLevel::Info,
                      "event=desync tick={} peer={} host_hash={:016x} peer_hash={:016x}", desync.ticks,
                      desync.peer, desync.hostHash, desync.peerHash);
        }
    }

    void ServerMatch::watchWaited(std::uint64_t nowMs) {
        const std::vector<host::LostPeer> waited = m_host.waitedPeers(m_world.tickCount());
        std::erase_if(m_waited, [&waited](const Waited& known) {
            return std::ranges::none_of(
                waited, [&known](const host::LostPeer& now) { return now.peer == known.peer.peer; });
        });
        std::vector<std::uint8_t> hands;
        for (const host::LostPeer& now : waited) {
            if (std::ranges::none_of(m_waited,
                                     [&now](const Waited& known) { return known.peer.peer == now.peer; })) {
                m_waited.push_back({.peer = now, .sinceMs = nowMs});
            }
            if (now.hand != sim::kNoHand) {
                hands.push_back(now.hand);
            }
        }
        // Sent when the set changes only; the empty set that ends a wait goes out too.
        if (hands != m_announced) {
            m_host.announceWaiting(hands);
            m_announced = std::move(hands);
        }
    }

    std::optional<net::PeerId> ServerMatch::waitedLongEnough(std::uint8_t hand, std::uint64_t nowMs) const {
        const auto waited =
            std::ranges::find_if(m_waited, [hand](const Waited& entry) { return entry.peer.hand == hand; });
        if (waited == m_waited.end() ||
            nowMs - waited->sinceMs < std::uint64_t{host::kWaitDropSeconds} * 1000) {
            return std::nullopt;
        }
        return waited->peer.peer;
    }

    void ServerMatch::runTick() {
        const content::CommandTick sources{
            .preTick =
                [this](sim::World& ticking) {
                    if (const std::optional<net::TurnBundle> bundle = m_inbox.take(ticking.tickCount())) {
                        for (const sim::IssuedCommand& issued : bundle->commands) {
                            ticking.enqueue(issued.hand, issued.command);
                        }
                    }
                },
            .log = &m_commandLog,
            .observe =
                [this](const sim::World& ticked) {
                    const std::uint64_t ticks = ticked.tickCount();
                    if (ticks % kHashEveryTicks != 0) {
                        return;
                    }
                    core::StateHasher hasher;
                    ticked.hashState(hasher);
                    const std::uint64_t hash = hasher.value();
                    if (m_host.hasPacedPeers()) {
                        m_host.recordHash(ticks, hash);
                    }
                    m_log.log(core::LogLevel::Info, "{}", hashLineText(ticks, hash));
                },
            .controllers = [this](const sim::World& ticked) { m_host.runControllers(ticked); }};
        content::runCommandTick(m_world, sources);
        for (const sim::WorldEvent& event : m_world.lastEvents()) {
            if (const auto* dropped = std::get_if<sim::HandDropped>(&event)) {
                m_departed.set(dropped->hand);
            }
        }
    }

    bool ServerMatch::save(const std::filesystem::path& path, const std::string& name) {
        const std::uint64_t tick = m_world.tickCount();
        // The saved world owns turn T, so the turns and the hash below must both come after it is queued.
        static_cast<void>(m_host.sealNow(tick));
        static_cast<void>(m_inbox.receive(*m_link.second));
        if (const std::optional<net::TurnBundle> bundle = m_inbox.take(tick)) {
            for (const sim::IssuedCommand& issued : bundle->commands) {
                m_world.enqueue(issued.hand, issued.command);
            }
        }
        content::SaveFile save = m_saveBase;
        const core::Version version = core::engineVersion();
        save.header.buildId = std::to_string(version.major) + "." + std::to_string(version.minor) + "." +
                              std::to_string(version.patch);
        save.header.saveTime = std::chrono::duration_cast<std::chrono::seconds>(
                                   std::chrono::system_clock::now().time_since_epoch())
                                   .count();
        save.header.gameTicks = static_cast<std::uint32_t>(tick);
        save.session.lastSaveName = name;
        save.startSnapshot = m_startSnapshot;
        save.commandLog = m_commandLog;
        save.world = sim::saveWorld(m_world);
        save.controllers = m_host.savedControllers();
        save.turns = host::saveTurns(m_host.scheduler(), m_inbox, tick);
        content::SaveNetMatch& match = save.session.netMatch;
        match.mapKey = m_start.mapKey;
        match.mapHash = m_start.mapHash;
        match.speedTenths = m_start.speedTenths;
        core::StateHasher hasher;
        m_world.hashState(hasher);
        match.stateHash = hasher.value();
        for (const net::MatchStartSlot& slot : m_start.slots) {
            if (slot.kind == net::LobbySlotKind::Human) {
                match.hands.push_back(
                    {.hand = slot.hand,
                     .location = slot.location,
                     .team = slot.team,
                     .color = slot.color,
                     .name = slot.name,
                     .inMatch = m_world.handOutcome(slot.hand) == sim::HandOutcome::Playing &&
                                !m_departed.test(slot.hand)});
            }
        }
        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
        return content::writeSave(path, save);
    }

}
