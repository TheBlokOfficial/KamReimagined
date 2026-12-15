#include "scenario_support.hpp"

#include <kr/content/command_loop.hpp>
#include <kr/content/scenario.hpp>
#include <kr/host/host.hpp>
#include <kr/host/turn_inbox.hpp>
#include <kr/host/turn_scheduler.hpp>
#include <kr/net/loopback.hpp>
#include <kr/net/message.hpp>
#include <kr/net/transport.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <ranges>
#include <utility>
#include <variant>
#include <vector>

namespace {

    using kr::content::CommandLogEntry;
    using kr::content::Scenario;

    constexpr std::uint64_t kEnd = 60;
    constexpr kr::net::PeerId kHostId = 0;
    constexpr kr::net::PeerId kLocalPeer = 1;

    // A world of the scenario fed only by the turns its end receives.
    struct PeerEnd {
        Scenario scenario = kr::content::testing::loadTestScenario("school_queue_vocabulary");
        kr::host::TurnInbox inbox{0};
        std::vector<CommandLogEntry> log;
        std::vector<std::uint64_t> hashes; // after each tick
    };

    void tickEnd(PeerEnd& end) {
        REQUIRE(end.inbox.ready(end.scenario.world.tickCount()));
        const kr::content::CommandTick sources{
            .preTick =
                [&end](kr::sim::World& world) {
                    if (const std::optional<kr::net::TurnBundle> turn = end.inbox.take(world.tickCount())) {
                        for (const kr::sim::IssuedCommand& issued : turn->commands) {
                            world.enqueue(issued.hand, issued.command);
                        }
                    }
                },
            .log = &end.log,
            .observe =
                [&end](const kr::sim::World& world) {
                    end.hashes.push_back(kr::content::testing::stateHash(world));
                },
            .controllers = {}};
        kr::content::runCommandTick(end.scenario.world, sources);
    }

    // The messages between the host and one remote peer, in both directions. What is sent in a frame arrives
    // at the first frame that is a multiple of `batch` at least `lag` frames later; a batch comes out newest
    // first, so messages overtake each other. Nothing is lost.
    struct Wire {
        struct InFlight {
            std::uint64_t due = 0;
            kr::net::PeerId from = 0;
            std::vector<std::byte> bytes;
        };

        std::uint64_t lag = 0;
        std::uint64_t batch = 1;
        std::uint64_t now = 0;
        std::vector<InFlight> toHost;
        std::vector<InFlight> toPeer;
    };

    class WireEnd final : public kr::net::Transport {
    public:
        WireEnd(Wire& wire, std::vector<Wire::InFlight>& out, std::vector<Wire::InFlight>& in,
                kr::net::PeerId self, kr::net::PeerId remote)
            : m_wire(wire), m_out(out), m_in(in), m_self(self), m_remote(remote) {}

        bool send(kr::net::PeerId to, std::vector<std::byte> bytes,
                  kr::net::Lane /*lane*/ = kr::net::Lane::Control) override {
            if (to != m_remote) {
                return false;
            }
            const std::uint64_t earliest = m_wire.now + m_wire.lag;
            const std::uint64_t due = (earliest + m_wire.batch - 1) / m_wire.batch * m_wire.batch;
            m_out.push_back({.due = due, .from = m_self, .bytes = std::move(bytes)});
            return true;
        }

        std::vector<kr::net::Received> poll() override {
            std::vector<kr::net::Received> arrived;
            for (const Wire::InFlight& message : std::views::reverse(m_in)) {
                if (message.due <= m_wire.now) {
                    arrived.push_back({.from = message.from,
                                       .bytes = message.bytes,
                                       .kind = kr::net::ReceivedKind::Data,
                                       .reason = kr::net::DisconnectReason::Closed,
                                       .remoteVersion = 0});
                }
            }
            std::erase_if(m_in, [this](const Wire::InFlight& message) { return message.due <= m_wire.now; });
            return arrived;
        }

        void disconnect(kr::net::PeerId /*to*/, std::uint32_t /*data*/) override {}
        [[nodiscard]] std::uint32_t roundTripMs(kr::net::PeerId /*to*/) const override { return 0; }

    private:
        Wire& m_wire;
        std::vector<Wire::InFlight>& m_out;
        std::vector<Wire::InFlight>& m_in;
        kr::net::PeerId m_self;
        kr::net::PeerId m_remote;
    };

    // A remote human: its world, its two ends of the wire, and how many ticks it tries per frame.
    struct Remote {
        Remote(kr::net::PeerId peerId, std::uint64_t lag, std::uint64_t batch, int ticksPerFrame)
            : id(peerId), wire{.lag = lag, .batch = batch, .now = 0, .toHost = {}, .toPeer = {}},
              hostEnd(wire, wire.toPeer, wire.toHost, kHostId, peerId),
              peerEnd(wire, wire.toHost, wire.toPeer, peerId, kHostId), speed(ticksPerFrame) {}

        kr::net::PeerId id;
        Wire wire;
        WireEnd hostEnd;
        WireEnd peerEnd;
        int speed;
        PeerEnd end;
        bool stalled = false;      // it wanted to tick and had no turn
        bool arrivedAhead = false; // a bundle reached it before an earlier one
    };

    struct PacedRun {
        PeerEnd host; // the host's own player beside it
        std::vector<std::unique_ptr<Remote>> remotes;
        std::vector<std::uint64_t> orderTicks; // the host ticks the scripted orders were sent at
        bool hostStalled = false;              // the gate held the host at least once
    };

    // The scenario's orders go to a host at delay `delay` before the first frame of each of its ticks. Each
    // frame the host reads its endpoints, seals and runs at most one tick when mayRun() lets it; each remote
    // then takes what arrived, runs up to its ticks per frame whose turns it has and reports each with a
    // TickDone. Remotes send no intents, so a run with them applies the same commands as one without.
    void runPaced(PacedRun& run, std::uint32_t delay) {
        auto local = kr::net::makeLoopbackPair(kHostId, kLocalPeer);
        kr::host::Host host(kr::host::TurnScheduler(delay, 0));
        host.addPeer(*local.first, kLocalPeer, 0);
        std::uint8_t hand = 1;
        for (const auto& remote : run.remotes) {
            host.addPeer(remote->hostEnd, remote->id, hand++, true);
        }

        std::size_t cursor = 0;
        std::uint32_t seq = 0;
        kr::sim::World& hostWorld = run.host.scenario.world;
        const auto allDone = [&run, &hostWorld] {
            return hostWorld.tickCount() >= kEnd && std::ranges::all_of(run.remotes, [](const auto& remote) {
                       return remote->end.scenario.world.tickCount() >= kEnd;
                   });
        };
        for (int frame = 0; !allDone(); ++frame) {
            REQUIRE(frame < 2000);
            host.poll(*local.first);
            for (const auto& remote : run.remotes) {
                host.poll(remote->hostEnd);
            }
            const std::uint64_t tick = hostWorld.tickCount();
            if (tick < kEnd) {
                for (const kr::sim::IssuedCommand& issued : kr::content::dueOrderCommands(
                         hostWorld, run.host.scenario.orders, run.host.scenario.ids, cursor)) {
                    host.scheduler().submit(issued.hand, seq++, issued.command);
                    run.orderTicks.push_back(tick);
                }
                static_cast<void>(host.seal(tick));
                CHECK(run.host.inbox.receive(*local.second) == 0);
                if (host.mayRun(tick)) {
                    for (const auto& remote : run.remotes) {
                        // Reports lag behind the remote's real progress, so this is weaker than the gate.
                        REQUIRE(tick <= remote->end.scenario.world.tickCount() + delay);
                    }
                    tickEnd(run.host);
                } else {
                    run.hostStalled = true;
                }
            }

            for (const auto& remote : run.remotes) {
                for (const kr::net::Received& received : remote->peerEnd.poll()) {
                    const auto decoded = kr::net::decodeMessage(received.bytes);
                    REQUIRE(decoded.has_value());
                    kr::net::TurnBundle bundle = std::get<kr::net::TurnBundle>(*decoded);
                    remote->arrivedAhead = remote->arrivedAhead || bundle.key > remote->end.inbox.nextKey();
                    REQUIRE(remote->end.inbox.push(std::move(bundle)));
                }
                kr::sim::World& world = remote->end.scenario.world;
                for (int i = 0; i < remote->speed && world.tickCount() < kEnd; ++i) {
                    if (!remote->end.inbox.ready(world.tickCount())) {
                        remote->stalled = true;
                        break;
                    }
                    tickEnd(remote->end);
                    REQUIRE(remote->peerEnd.send(
                        kHostId, kr::net::encodeMessage(kr::net::TickDone{.ticks = world.tickCount()})));
                }
                ++remote->wire.now;
            }
        }
    }

    PacedRun makeRun(bool withRemotes) {
        PacedRun run;
        if (withRemotes) {
            // A slow far peer whose messages come late and out of order, and a quick near one.
            run.remotes.push_back(std::make_unique<Remote>(2, 3, 3, 1));
            run.remotes.push_back(std::make_unique<Remote>(3, 1, 1, 3));
        }
        return run;
    }

    void checkPaced(std::uint32_t delay) {
        PacedRun alone = makeRun(false);
        runPaced(alone, delay);
        PacedRun paced = makeRun(true);
        runPaced(paced, delay);

        REQUIRE(alone.host.hashes.size() == kEnd);
        CHECK_FALSE(alone.hostStalled);
        CHECK(paced.hostStalled);
        CHECK(paced.host.hashes == alone.host.hashes);
        CHECK(paced.host.log == alone.host.log);
        for (const auto& remote : paced.remotes) {
            CHECK(remote->end.hashes == alone.host.hashes);
            CHECK(remote->end.log == alone.host.log);
        }
        CHECK(paced.remotes[0]->arrivedAhead);
        CHECK(paced.remotes[1]->stalled);

        // An order sent before host tick t is sealed into turn t + D - 1 and runs in that tick, so its effect
        // shows at tick count t + D; the log shows the tick its commands were queued for.
        REQUIRE_FALSE(paced.orderTicks.empty());
        CHECK(paced.orderTicks == alone.orderTicks);
        std::vector<std::uint64_t> expected;
        for (const std::uint64_t tick : paced.orderTicks) {
            if (expected.empty() || expected.back() != tick + delay - 1) {
                expected.push_back(tick + delay - 1);
            }
        }
        std::vector<std::uint64_t> logged;
        for (const CommandLogEntry& entry : paced.remotes[0]->end.log) {
            logged.push_back(entry.tick);
        }
        CHECK(logged == expected);
    }

}

// docs/design/network-session.md section 5, P1: the host never runs more than D ticks ahead of a remote
// human, and pacing only changes when ticks run, never what they do: with a slow, late, reordering remote and
// a quick one, every end has the state hash after each tick that the host alone has, and each order runs D -
// 1 ticks after the tick it was sent before.
TEST_CASE("A paced host with remote peers runs the same ticks as alone and never passes the gate",
          "[content][host][pacing][determinism]") {
    SECTION("D = 2") {
        checkPaced(2);
    }
    SECTION("D = 3") {
        checkPaced(3);
    }
}
