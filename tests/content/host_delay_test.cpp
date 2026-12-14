#include "scenario_support.hpp"

#include <kr/content/command_loop.hpp>
#include <kr/content/save_file.hpp>
#include <kr/content/scenario.hpp>
#include <kr/host/host.hpp>
#include <kr/host/turn_inbox.hpp>
#include <kr/host/turn_scheduler.hpp>
#include <kr/net/loopback.hpp>
#include <kr/net/message.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <utility>
#include <variant>
#include <vector>

namespace {

    using kr::content::CommandLogEntry;
    using kr::content::Scenario;

    constexpr std::uint32_t kEnd = 60;

    // One peer of the match: its own world of the same scenario and seed, fed only by the turns it receives.
    struct PeerEnd {
        Scenario scenario;
        kr::host::TurnInbox inbox;
        std::vector<CommandLogEntry> log;
        std::vector<std::uint64_t> hashes; // after each tick
    };

    // One tick of `end`, which must have its turn: the turn's commands, the log, the tick, the hash.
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

    std::vector<kr::net::TurnBundle> received(kr::net::Transport& transport) {
        std::vector<kr::net::TurnBundle> bundles;
        for (const kr::net::Received& message : transport.poll()) {
            const auto decoded = kr::net::decodeMessage(message.bytes);
            REQUIRE(decoded.has_value());
            bundles.push_back(std::get<kr::net::TurnBundle>(*decoded));
        }
        return bundles;
    }

    struct DelayRun {
        PeerEnd host;
        PeerEnd client;
        std::vector<std::uint64_t> orderTicks; // the host ticks the scripted orders were sent at
        bool clientStalled = false;            // the client wanted to tick and had no turn
        bool arrivedAhead = false;             // a bundle reached the client before an earlier one
    };

    // The scenario's orders go to a host at delay `delay` as intents before each of the host end's ticks.
    // The host end is the peer beside the host: it gets every turn at once. The client end gets its bundles
    // three host ticks late, in reverse order, and its clock runs ahead, trying three ticks per host tick.
    void runDelay(DelayRun& run, std::uint32_t delay) {
        auto hostLink = kr::net::makeLoopbackPair(0, 1);
        auto clientLink = kr::net::makeLoopbackPair(0, 2);
        kr::host::Host host(kr::host::TurnScheduler(delay, 0));
        host.addPeer(*hostLink.first, 1, kr::sim::kNoHand);
        host.addPeer(*clientLink.first, 2, kr::sim::kNoHand);

        std::size_t cursor = 0;
        std::uint32_t seq = 0;
        std::vector<kr::net::TurnBundle> inTransit;
        kr::sim::World& hostWorld = run.host.scenario.world;
        while (hostWorld.tickCount() < kEnd) {
            const std::uint64_t tick = hostWorld.tickCount();
            for (const kr::sim::IssuedCommand& issued : kr::content::dueOrderCommands(
                     hostWorld, run.host.scenario.orders, run.host.scenario.ids, cursor)) {
                host.scheduler().submit(issued.hand, seq++, issued.command);
                run.orderTicks.push_back(tick);
            }
            static_cast<void>(host.seal(tick));
            CHECK(run.host.inbox.receive(*hostLink.second) == 0);
            tickEnd(run.host);

            for (kr::net::TurnBundle& bundle : received(*clientLink.second)) {
                inTransit.push_back(std::move(bundle));
            }
            if (tick % 3 == 2) {
                for (auto& bundle : std::views::reverse(inTransit)) {
                    run.arrivedAhead = run.arrivedAhead || bundle.key > run.client.inbox.nextKey();
                    REQUIRE(run.client.inbox.push(std::move(bundle)));
                }
                inTransit.clear();
            }
            for (int i = 0; i < 3 && run.client.scenario.world.tickCount() < kEnd; ++i) {
                if (!run.client.inbox.ready(run.client.scenario.world.tickCount())) {
                    run.clientStalled = true;
                    break;
                }
                tickEnd(run.client);
            }
        }
        for (auto& bundle : inTransit) {
            REQUIRE(run.client.inbox.push(std::move(bundle)));
        }
        while (run.client.scenario.world.tickCount() < kEnd) {
            tickEnd(run.client);
        }
    }

    void checkDelay(std::uint32_t delay) {
        DelayRun run{.host = {.scenario = kr::content::testing::loadTestScenario("school_queue_vocabulary"),
                              .inbox = kr::host::TurnInbox(0),
                              .log = {},
                              .hashes = {}},
                     .client = {.scenario = kr::content::testing::loadTestScenario("school_queue_vocabulary"),
                                .inbox = kr::host::TurnInbox(0),
                                .log = {},
                                .hashes = {}},
                     .orderTicks = {},
                     .clientStalled = false,
                     .arrivedAhead = false};
        runDelay(run, delay);

        REQUIRE(run.client.hashes.size() == kEnd);
        CHECK(run.clientStalled);
        CHECK(run.arrivedAhead);
        CHECK(run.client.hashes == run.host.hashes);
        CHECK(run.client.log == run.host.log);

        // An intent sent before tick t is sealed into turn t + D - 1, and the log shows the tick its
        // commands were queued for, so every order runs exactly D - 1 ticks after it was sent.
        REQUIRE_FALSE(run.orderTicks.empty());
        std::vector<std::uint64_t> expected;
        for (const std::uint64_t tick : run.orderTicks) {
            if (expected.empty() || expected.back() != tick + delay - 1) {
                expected.push_back(tick + delay - 1);
            }
        }
        std::vector<std::uint64_t> logged;
        for (const CommandLogEntry& entry : run.client.log) {
            logged.push_back(entry.tick);
        }
        CHECK(logged == expected);
    }

}

// docs/design/multiplayer.md "without bundle k it waits": a peer applies a turn exactly at the tick it was
// sealed for and runs no tick whose turn has not arrived, so a peer whose bundles come late and out of order
// ends with the same state hash after every tick as the peer beside the host.
TEST_CASE("Peers at the host's delay apply each turn at its sealed tick and keep the same hashes",
          "[content][host][determinism]") {
    SECTION("D = 1") {
        checkDelay(1);
    }
    SECTION("D = 2") {
        checkDelay(2);
    }
}
