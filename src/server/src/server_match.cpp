#include <kr/content/command_loop.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/content/start_snapshot.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/host/controller_set.hpp>
#include <kr/host/start_snapshot_wire.hpp>
#include <kr/host/wait_timing.hpp>
#include <kr/server/server_match.hpp>
#include <kr/server/soak.hpp>

#include <algorithm>
#include <optional>
#include <utility>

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
                                  core::Logger& log) {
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
        result.match = std::unique_ptr<ServerMatch>(
            new ServerMatch(std::move(*loaded.world),
                            host::toMatchSnapshot(snapshot, start.startId, start.inputDelay), start, log));
        ServerMatch& match = *result.match;
        match.m_host.setControllers(host::makeControllers(setup.aiSetups, data.sim->aiTactics));
        // The controllers' first commands wait in the scheduler until the first turn is sealed.
        content::startCommandLoop(match.m_world,
                                  [&match](sim::World& world) { match.m_host.runControllers(world); });
        return result;
    }

    ServerMatch::ServerMatch(sim::World world, net::MatchSnapshot snapshot, const net::MatchStart& start,
                             core::Logger& log)
        : m_log(log), m_world(std::move(world)), m_link(net::makeLoopbackPair(kHostEnd, kObserverPeer)),
          m_host(host::TurnScheduler(start.inputDelay, m_world.tickCount())), m_inbox(m_world.tickCount()),
          m_snapshot(std::move(snapshot)) {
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
            .log = nullptr,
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
    }

}
