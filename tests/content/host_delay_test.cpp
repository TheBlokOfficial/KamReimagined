#include "scenario_support.hpp"

#include <kr/content/command_loop.hpp>
#include <kr/content/save_file.hpp>
#include <kr/content/scenario.hpp>
#include <kr/host/host.hpp>
#include <kr/host/turn_inbox.hpp>
#include <kr/host/turn_save.hpp>
#include <kr/host/turn_scheduler.hpp>
#include <kr/net/loopback.hpp>
#include <kr/net/message.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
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

namespace {

    // The solo match as GameSession runs it: one peer beside the host, which seals before each tick and
    // whose inbox hands the turn of each tick to the world.
    struct SoloRun {
        explicit SoloRun(kr::host::Host startHost, kr::host::TurnInbox startInbox)
            : link(kr::net::makeLoopbackPair(0, 1)), host(std::move(startHost)) {
            host.addPeer(*link.first, 1, 0);
            end.inbox = std::move(startInbox);
        }

        kr::net::LoopbackPair link;
        kr::host::Host host;
        PeerEnd end{.scenario = kr::content::testing::loadTestScenario("school_queue_vocabulary"),
                    .inbox = kr::host::TurnInbox(0),
                    .log = {},
                    .hashes = {}};
        std::vector<std::byte> startSnapshot = kr::sim::saveWorld(end.scenario.world);
    };

    // GameSession::sealForSave(): the turns through tickCount() + D - 1 sealed even with nothing new, and
    // the turn of tickCount() taken into the world's queue.
    void sealForSave(SoloRun& run) {
        kr::sim::World& world = run.end.scenario.world;
        static_cast<void>(run.host.sealNow(world.tickCount()));
        REQUIRE(run.end.inbox.receive(*run.link.second) == 0);
        if (const std::optional<kr::net::TurnBundle> turn = run.end.inbox.take(world.tickCount())) {
            for (const kr::sim::IssuedCommand& issued : turn->commands) {
                world.enqueue(issued.hand, issued.command);
            }
        }
    }

    // Writes the match as the game's save does, loads it into a new run and continues that run's log and
    // hashes from `run`.
    std::unique_ptr<SoloRun> saveAndLoad(const SoloRun& run, std::uint32_t delay, bool& turnsAhead,
                                         bool& intentsWaiting) {
        const kr::content::testing::ScenarioData* data = kr::content::testing::scenarioData();
        REQUIRE(data != nullptr);
        const auto fingerprint =
            kr::content::rulesFingerprint(KR_ASSETS_DIR, kr::content::testing::gamePackDir());
        REQUIRE(fingerprint.has_value());
        const kr::sim::World& world = run.end.scenario.world;
        kr::content::SaveFile save;
        save.header.rulesFingerprint = *fingerprint;
        save.session.look = run.end.scenario.look;
        save.startSnapshot = run.startSnapshot;
        save.commandLog = run.end.log;
        save.world = kr::sim::saveWorld(world);
        save.turns = kr::host::saveTurns(run.host.scheduler(), run.end.inbox, world.tickCount());
        CHECK(save.turns.delay == delay);
        turnsAhead = turnsAhead || !save.turns.sealed.empty();
        intentsWaiting = intentsWaiting || !save.turns.waiting.empty();

        const std::filesystem::path path = std::filesystem::temp_directory_path() /
                                           ("kr_host_delay_test_" + std::to_string(delay) + ".krsave");
        REQUIRE(kr::content::writeSave(path, save));
        kr::content::LoadSaveResult loaded = kr::content::loadSave(path, data->sim, *fingerprint);
        std::filesystem::remove(path);
        REQUIRE(loaded.status == kr::content::SaveStatus::Ok);

        kr::host::RestoredTurns turns = kr::host::restoreTurns(loaded.save->turns, loaded.world->tickCount());
        auto resumed = std::make_unique<SoloRun>(kr::host::Host(turns.scheduler), std::move(turns.inbox));
        resumed->end.scenario.world = std::move(*loaded.world);
        resumed->end.log = std::move(loaded.save->commandLog);
        resumed->end.hashes = run.end.hashes;
        resumed->startSnapshot = std::move(loaded.save->startSnapshot);
        return resumed;
    }

    struct SaveCheck {
        std::vector<std::uint64_t> hashes;
        std::vector<CommandLogEntry> log;
        bool turnsAhead = false;     // a save held a turn sealed for a later tick with commands
        bool intentsWaiting = false; // a save held intents no turn was sealed for yet
    };

    // The scenario's orders go to the host as the player's intents. At tick 1 the first order is sent, the
    // match saved, the other two sent and the match saved again in the same tick (a second save in a paused
    // tick); at tick 10 it is saved once more. With `reload` each save is written, loaded and continued;
    // without, the match goes on after the seals alone, as a match does after a save.
    SaveCheck runSaves(std::uint32_t delay, bool reload) {
        SaveCheck check;
        auto run = std::make_unique<SoloRun>(kr::host::Host(kr::host::TurnScheduler(delay, 0)),
                                             kr::host::TurnInbox(0));
        const auto save = [&] {
            sealForSave(*run);
            if (reload) {
                run = saveAndLoad(*run, delay, check.turnsAhead, check.intentsWaiting);
            }
        };
        std::size_t cursor = 0;
        std::uint32_t seq = 0;
        while (run->end.scenario.world.tickCount() < kEnd) {
            const std::uint64_t tick = run->end.scenario.world.tickCount();
            const std::vector<kr::sim::IssuedCommand> due = kr::content::dueOrderCommands(
                run->end.scenario.world, run->end.scenario.orders, run->end.scenario.ids, cursor);
            for (std::size_t i = 0; i < due.size(); ++i) {
                run->host.scheduler().submit(due[i].hand, seq++, due[i].command);
                if (tick == 1 && i == 0) {
                    save();
                }
            }
            if (tick == 1 || tick == 10) {
                save();
            }
            static_cast<void>(run->host.seal(run->end.scenario.world.tickCount()));
            REQUIRE(run->end.inbox.receive(*run->link.second) == 0);
            tickEnd(run->end);
        }
        check.hashes = run->end.hashes;
        check.log = run->end.log;
        return check;
    }

    void checkSaveAtDelay(std::uint32_t delay) {
        const SaveCheck continued = runSaves(delay, false);
        const SaveCheck loaded = runSaves(delay, true);
        REQUIRE(continued.hashes.size() == kEnd);
        CHECK(loaded.hashes == continued.hashes);
        CHECK(loaded.log == continued.log);
        CHECK(loaded.intentsWaiting);
        CHECK(loaded.turnsAhead == (delay > 1));
    }

}

// docs/design/multiplayer.md "Scheduler invariants": a save holds every turn the host sealed for a later
// tick and every intent still waiting for a turn, so a loaded match runs each command at the tick the match
// that went on after the save runs it, and both have the same state hash after every tick and the same log.
TEST_CASE("A match saved with turns sealed ahead loads and runs like the match that went on",
          "[content][host][save][determinism]") {
    SECTION("D = 1") {
        checkSaveAtDelay(1);
    }
    SECTION("D = 2") {
        checkSaveAtDelay(2);
    }
    SECTION("D = 3") {
        checkSaveAtDelay(3);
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
