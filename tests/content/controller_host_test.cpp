#include "scenario_support.hpp"

#include <kr/ai/command_sink.hpp>
#include <kr/ai/controller.hpp>
#include <kr/content/command_loop.hpp>
#include <kr/content/save_file.hpp>
#include <kr/content/scenario.hpp>
#include <kr/host/controller_set.hpp>
#include <kr/host/host.hpp>
#include <kr/host/turn_scheduler.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace {

    using kr::content::CommandLogEntry;
    using kr::content::Scenario;

    // Issues a harmless order (a mode switch of no house, refused by validation but logged) on a pattern of
    // its own RNG, so the log shows when and in which order its commands reached the world.
    class CountingController final : public kr::ai::Controller {
    public:
        void update(const kr::sim::PlayerView& /*view*/, kr::ai::CommandSink& sink) override {
            ++m_count;
            m_rng = m_rng * 1'664'525U + 1'013'904'223U;
            if ((m_rng >> 28U) % 3U == 0) {
                if ((m_count & 1U) == 0) {
                    sink.issue(kr::sim::SetDeliveryMode{});
                } else {
                    sink.issue(kr::sim::SetWoodcutterMode{});
                }
            }
        }
        [[nodiscard]] std::uint32_t kind() const noexcept override { return 1; }
        [[nodiscard]] std::uint32_t setupVersion() const noexcept override { return 0; }
        [[nodiscard]] std::vector<std::byte> saveSetup() const override { return {}; }
        [[nodiscard]] std::uint32_t stateVersion() const noexcept override { return 1; }
        [[nodiscard]] std::vector<std::byte> saveState() const override { return {}; }
        [[nodiscard]] bool restoreState(std::uint32_t /*version*/,
                                        std::span<const std::byte> /*bytes*/) override {
            return true;
        }

    private:
        std::uint32_t m_count = 0;
        std::uint32_t m_rng = 12'345;
    };

    using MakeControllers = std::function<std::vector<kr::ai::Assignment>(const Scenario&)>;

    struct RunResult {
        std::vector<std::byte> savedAt; // the world save at the save tick, after the save's seal
        std::vector<CommandLogEntry> log;
        std::uint64_t hash = 0;
    };

    // The headless path: the controllers enqueue straight into the world after every tick.
    RunResult runDirect(Scenario& scenario, const MakeControllers& make, std::uint32_t saveTick,
                        std::uint32_t end) {
        RunResult result;
        kr::content::ScenarioRun run(
            scenario,
            kr::host::controllerSource(std::make_shared<std::vector<kr::ai::Assignment>>(make(scenario))),
            &result.log);
        run.start();
        run.advance(saveTick);
        result.savedAt = kr::content::testing::saveToMemory(scenario.world);
        run.advance(end - saveTick);
        result.hash = kr::content::testing::stateHash(scenario.world);
        return result;
    }

    // The game's path: the host runs the controllers, their commands wait in its scheduler and reach the
    // world in the turn it seals just before each tick, ahead of the scripted orders; a save seals first.
    RunResult runHosted(Scenario& scenario, const MakeControllers& make, std::uint32_t saveTick,
                        std::uint32_t end) {
        RunResult result;
        kr::host::Host host(kr::host::TurnScheduler(1, scenario.world.tickCount()));
        host.setControllers(make(scenario));
        const auto seal = [&](kr::sim::World& world) {
            for (const kr::host::SealedTurn& turn : host.seal(world.tickCount())) {
                REQUIRE(turn.key == world.tickCount());
                for (const kr::host::SealedCommand& command : turn.commands) {
                    world.enqueue(command.issued.hand, command.issued.command);
                }
            }
        };
        std::size_t cursor = 0;
        const kr::content::CommandTick sources{
            .preTick =
                [&](kr::sim::World& world) {
                    seal(world);
                    kr::content::issueDueOrders(world, scenario.orders, scenario.ids, cursor);
                },
            .log = &result.log,
            .observe = {},
            .controllers = [&](kr::sim::World& world) { host.runControllers(world); }};
        host.runControllers(scenario.world);
        for (std::uint32_t i = 0; i < saveTick; ++i) {
            kr::content::runCommandTick(scenario.world, sources);
        }
        seal(scenario.world);
        result.savedAt = kr::content::testing::saveToMemory(scenario.world);
        for (std::uint32_t i = saveTick; i < end; ++i) {
            kr::content::runCommandTick(scenario.world, sources);
        }
        result.hash = kr::content::testing::stateHash(scenario.world);
        return result;
    }

    struct PathCase {
        std::string scenario;
        MakeControllers make;
        bool aiHandZero = false; // hand 0 becomes the AI's, for a scenario without `players[].ai`
        std::uint32_t saveTick = 0;
        std::uint32_t end = 0;
        std::size_t minLogEntries = 0; // proves the controllers really issue within the run
    };

    void checkSamePath(const PathCase& path) {
        Scenario direct = kr::content::testing::loadTestScenario(path.scenario);
        Scenario hosted = kr::content::testing::loadTestScenario(path.scenario);
        if (path.aiHandZero) {
            direct.world.setHandController(0, kr::sim::HandController::Ai);
            hosted.world.setHandController(0, kr::sim::HandController::Ai);
        }
        const RunResult a = runDirect(direct, path.make, path.saveTick, path.end);
        const RunResult b = runHosted(hosted, path.make, path.saveTick, path.end);
        REQUIRE(a.log.size() >= path.minLogEntries);
        CHECK(a.savedAt == b.savedAt);
        CHECK(a.log == b.log);
        CHECK(a.hash == b.hash);
    }

}

// ADR-0041: a controller is a player of the host. At D = 1 its commands, taken through the scheduler, reach
// the same tick in the same order as when it enqueued them directly, so the command log, a save and the
// state hash do not change.
TEST_CASE("Controller commands through the host give the direct run's log, save and hash",
          "[content][host][ai][determinism]") {
    SECTION("a controller on a scripted scenario") {
        checkSamePath({.scenario = "build_road_work",
                       .make =
                           [](const Scenario&) {
                               std::vector<kr::ai::Assignment> controllers;
                               controllers.push_back(
                                   {.hand = 0, .controller = std::make_unique<CountingController>()});
                               return controllers;
                           },
                       .aiHandZero = true,
                       .saveTick = 40,
                       .end = 120,
                       .minLogEntries = 4});
    }
    SECTION("the classic AI in a fight") {
        // The archer's scripted shot (tick 30) is one entry; the victims' retaliation adds the AI's.
        checkSamePath({.scenario = "ai_attack_victim_group_retaliates",
                       .make =
                           [](const Scenario& scenario) {
                               return kr::host::makeControllers(
                                   scenario.aiSetups, kr::content::testing::scenarioData()->sim.aiTactics);
                           },
                       .aiHandZero = false,
                       .saveTick = 100,
                       .end = 200,
                       .minLogEntries = 2});
    }
}

TEST_CASE("The host drops a terrain edit from a controller", "[content][host][ai]") {
    kr::host::Host host;
    host.submitController({.hand = 1, .command = kr::sim::SetVertexHeight{}});
    CHECK(host.dropped() == 1);
    CHECK(host.scheduler().waiting() == 0);
    host.submitController({.hand = 1, .command = kr::sim::SetDeliveryMode{}});
    CHECK(host.dropped() == 1);
    CHECK(host.scheduler().waiting() == 1);
}
