#include "delayed_wire.hpp"
#include "scenario_support.hpp"

#include <kr/content/command_loop.hpp>
#include <kr/content/scenario.hpp>
#include <kr/host/host.hpp>
#include <kr/host/turn_inbox.hpp>
#include <kr/host/turn_scheduler.hpp>
#include <kr/net/loopback.hpp>
#include <kr/net/message.hpp>
#include <kr/net/transport.hpp>
#include <kr/sim/command_codec.hpp>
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
    using kr::testing::Wire;
    using kr::testing::WireEnd;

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
        bool lost = false;         // the host lost it; it is never stepped again
    };

    // The host tick at which a run with `lose` loses that remote.
    constexpr std::uint64_t kLoseTick = 20;

    struct PacedRun {
        PeerEnd host; // the host's own player beside it
        std::vector<std::unique_ptr<Remote>> remotes;
        std::optional<std::size_t> lose; // index of the remote the host loses before host tick kLoseTick
        std::vector<std::uint64_t> orderTicks; // the host ticks the scripted orders were sent at
        bool hostStalled = false;              // the gate held the host at least once
    };

    // The scenario's orders go to a host at delay `delay` before the first frame of each of its ticks. Each
    // frame the host reads its endpoints, seals and runs at most one tick when mayRun() lets it; each remote
    // then takes what arrived, runs up to its ticks per frame whose turns it has and reports each with a
    // TickDone. Remotes send no intents, so a run with them applies the same commands as one without. With
    // `run.lose`, that remote is lost (Host::peerLost) before host tick kLoseTick and never stepped again,
    // as a peer whose game ended.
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
                       return remote->lost || remote->end.scenario.world.tickCount() >= kEnd;
                   });
        };
        for (int frame = 0; !allDone(); ++frame) {
            REQUIRE(frame < 2000);
            host.poll(*local.first);
            for (const auto& remote : run.remotes) {
                host.poll(remote->hostEnd);
            }
            const std::uint64_t tick = hostWorld.tickCount();
            if (run.lose && tick == kLoseTick && !run.remotes[*run.lose]->lost) {
                REQUIRE(host.peerLost(run.remotes[*run.lose]->id));
                run.remotes[*run.lose]->lost = true;
            }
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
                        REQUIRE((remote->lost || tick <= remote->end.scenario.world.tickCount() + delay));
                    }
                    tickEnd(run.host);
                } else {
                    run.hostStalled = true;
                }
            }

            for (const auto& remote : run.remotes) {
                if (remote->lost) {
                    continue;
                }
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

// A dropped player leaves without being defeated (the network never decides an outcome): the host seals a
// HandLeft for the lost peer's hand into a turn like any command, so every end still in the match reports it
// in the same tick, keeps the host's state hash after each tick and still sees the hand Playing.
TEST_CASE("A peer the host loses is reported as left in the same tick on every end still in the match",
          "[content][host][pacing][determinism]") {
    PacedRun run = makeRun(true);
    run.remotes.push_back(std::make_unique<Remote>(4, 2, 1, 2));
    run.lose = 1; // peer 3, the player of hand 2
    static constexpr std::uint8_t kLostHand = 2;
    runPaced(run, 3);

    const auto leftTicks = [](const std::vector<CommandLogEntry>& log) {
        std::vector<std::uint64_t> ticks;
        for (const CommandLogEntry& entry : log) {
            const auto commands = kr::sim::decodeCommands(entry.commands);
            REQUIRE(commands.has_value());
            for (const kr::sim::IssuedCommand& issued : *commands) {
                if (const auto* left = std::get_if<kr::sim::HandLeft>(&issued.command)) {
                    CHECK(issued.hand == kr::sim::kNoHand);
                    CHECK(left->target == kLostHand);
                    ticks.push_back(entry.tick);
                }
            }
        }
        return ticks;
    };
    REQUIRE(run.host.hashes.size() == kEnd);
    const std::vector<std::uint64_t> hostLefts = leftTicks(run.host.log);
    REQUIRE(hostLefts.size() == 1);
    CHECK(hostLefts[0] >= kLoseTick);
    CHECK(run.host.scenario.world.handOutcome(kLostHand) == kr::sim::HandOutcome::Playing);
    for (std::size_t i = 0; i < run.remotes.size(); ++i) {
        const PeerEnd& end = run.remotes[i]->end;
        if (i == *run.lose) {
            CHECK(end.scenario.world.tickCount() < kEnd);
            continue;
        }
        CHECK(end.hashes == run.host.hashes);
        CHECK(end.log == run.host.log);
        CHECK(leftTicks(end.log) == hostLefts);
        CHECK(end.scenario.world.handOutcome(kLostHand) == kr::sim::HandOutcome::Playing);
    }
}
