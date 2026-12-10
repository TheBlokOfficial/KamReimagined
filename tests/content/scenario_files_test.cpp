#include "scenario_checks.hpp"
#include "scenario_support.hpp"

#include <kr/ai/classic_controller.hpp>
#include <kr/ai/controller.hpp>
#include <kr/content/controller_set.hpp>
#include <kr/content/scenario_expect.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/interfaces/catch_interfaces_test_invoker.hpp>
#include <catch2/internal/catch_test_registry.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

// One generic test over every file in tests/data/scenarios (ADR-0017): a new scenario test is a new JSON
// file. Each file runs to the last tick that matters; its `expect` entries and the shared checks of
// docs/design/scenario-tests.md E8 are evaluated.
namespace {

    namespace fs = std::filesystem;
    using kr::content::CommandLogEntry;
    using kr::content::CommandSource;
    using kr::content::ControllerSet;
    using kr::content::controllerSource;
    using kr::content::makeControllers;
    using kr::content::restoreControllers;
    using kr::content::saveControllers;
    using kr::content::SavedController;
    using kr::content::Scenario;
    using kr::content::ScenarioEvaluator;
    using kr::content::ScenarioRun;
    using kr::content::testing::kHashEvery;
    using kr::content::testing::loadFromMemory;
    using kr::content::testing::loadScenarioFile;
    using kr::content::testing::replayLog;
    using kr::content::testing::saveToMemory;
    using kr::content::testing::scenarioData;
    using kr::content::testing::stateHash;
    using kr::content::testing::UnitWatch;

    std::vector<fs::path> scenarioFiles() {
        const fs::path dir = KR_TEST_SCENARIOS_DIR;
        std::vector<fs::path> files;
        for (const fs::directory_entry& entry : fs::directory_iterator(dir)) {
            if (entry.is_regular_file() && entry.path().extension() == ".json") {
                files.push_back(entry.path());
            }
        }
        std::ranges::sort(files);
        return files;
    }

    // Runs `scenario` to `end` through the command loop into `log`. `observe(world)` is called at tick 0 and
    // after every World::tick(), before the controllers (where the replay, which has none, compares);
    // `settled(world)` after the controllers, where a save keeps what they queued.
    void runRecorded(Scenario& scenario, const ControllerSet& controllers, std::uint32_t end,
                     std::vector<CommandLogEntry>& log, const CommandSource& observe,
                     const CommandSource& settled) {
        ScenarioRun run(scenario, controllerSource(controllers), &log);
        observe(scenario.world);
        run.start();
        settled(scenario.world);
        while (scenario.world.tickCount() < end) {
            run.advance(1, observe);
            settled(scenario.world);
        }
    }

    // The computer hands of a freshly loaded scenario (`players[].ai`).
    ControllerSet freshControllers(const Scenario& scenario) {
        return std::make_shared<std::vector<kr::ai::Assignment>>(
            makeControllers(scenario.aiSetups, scenarioData()->sim.aiTactics));
    }

    // The controllers of a loaded save, rebuilt from their saved parts as the game does.
    ControllerSet restoredControllers(const std::vector<SavedController>& parts,
                                      const kr::sim::World& world) {
        auto restored =
            restoreControllers(parts, kr::ai::classicControllerFactory(scenarioData()->sim.aiTactics), world);
        REQUIRE(restored.has_value());
        return std::make_shared<std::vector<kr::ai::Assignment>>(std::move(*restored));
    }

    struct HashSeries {
        std::vector<std::uint64_t> sampled; // after ticks kHashEvery, 2 * kHashEvery, ...
        std::uint64_t last = 0;             // at the end tick
    };

    // A world saved at `tick`, with the hash it had and its controllers' saved parts.
    struct SavePoint {
        std::uint32_t tick;
        std::vector<std::byte> bytes;
        std::vector<SavedController> controllers;
        std::uint64_t hash;
    };

    // The failures of one file, one line each, empty when it meets everything.
    std::string checkFile(Scenario& scenario, const fs::path& path) {
        const std::string name = path.filename().string();
        std::string report;
        const auto fail = [&](const std::string& text) { report += "\n  " + name + ": " + text; };

        ScenarioEvaluator evaluator(scenario.expect, scenario.ids);
        UnitWatch watch(scenario.checks);

        // The run lasts to the last tick that matters. The tail of one stall threshold lets a walk that
        // starts at the last tick still show a stall.
        std::uint32_t end = evaluator.lastTick();
        std::uint32_t lastOrderTick = 0;
        for (const auto& order : scenario.orders) {
            end = std::max(end, order.tick);
            lastOrderTick = std::max(lastOrderTick, order.tick);
        }
        if (watch.stallOn()) {
            end += watch.stallTicks();
        }
        // Mid-run and before the last order, so the loaded run still has an order to issue; a scenario
        // whose orders all come at tick 0 is saved halfway.
        const std::uint32_t defaultTick = lastOrderTick > 0 ? lastOrderTick / 2 : end / 2;

        // The default tick and the file's `saveAt`, each saved, loaded and run on.
        std::vector<SavePoint> points{{defaultTick, {}, {}, 0}};
        for (const std::uint32_t tick : scenario.saveAt) {
            if (tick > end) {
                fail("saveAt " + std::to_string(tick) + " is after the last tick of the run, " +
                     std::to_string(end));
            } else if (tick != defaultTick) {
                points.push_back({tick, {}, {}, 0});
            }
        }

        HashSeries first;
        const ControllerSet controllers = freshControllers(scenario);
        const std::vector<std::byte> startSnapshot = saveToMemory(scenario.world); // before the first tick
        std::vector<CommandLogEntry> log;
        runRecorded(
            scenario, controllers, end, log,
            [&](const kr::sim::World& world) {
                evaluator.observe(world);
                watch.observe(world);
                const std::uint32_t tick = world.tickCount();
                if (tick > 0 && tick % kHashEvery == 0) {
                    first.sampled.push_back(stateHash(world));
                }
            },
            [&](const kr::sim::World& world) {
                for (SavePoint& point : points) {
                    if (world.tickCount() == point.tick) {
                        point.bytes = saveToMemory(world);
                        point.controllers = saveControllers(*controllers);
                        point.hash = stateHash(world);
                    }
                }
            });
        first.last = stateHash(scenario.world);

        for (const auto& failure : evaluator.failures()) {
            fail(failure.message);
        }
        if (!evaluator.decided()) {
            fail(std::to_string(evaluator.undecided()) + " expect entries were not decided");
        }
        for (const std::string& text : watch.terrainFailures()) {
            fail(text);
        }
        for (const std::string& text : watch.stallFailures()) {
            fail(text);
        }
        for (const std::string& text : watch.occupancyFailures()) {
            fail(text);
        }
        for (const std::string& text : watch.stallCountFailures()) {
            fail(text);
        }

        // replay (ADR-0030): the start snapshot plus the first run's command log, with no controllers and only
        // the scenario's scripted kills re-applied, gives the same hash at every sample.
        {
            Scenario again = loadScenarioFile(path);
            std::size_t index = 0;
            bool differs = false;
            const bool replayed = replayLog(again, startSnapshot, log, end, [&](const kr::sim::World& world) {
                const std::uint32_t tick = world.tickCount();
                if (tick > 0 && tick % kHashEvery == 0 && !differs) {
                    const std::uint64_t hash = stateHash(world);
                    if (index >= first.sampled.size() || hash != first.sampled[index]) {
                        differs = true;
                        fail("replay at tick " + std::to_string(tick) + ": hash " + std::to_string(hash) +
                             " differs from the first run's " +
                             (index < first.sampled.size() ? std::to_string(first.sampled[index]) : "none"));
                    }
                    ++index;
                }
            });
            if (!replayed) {
                fail("replay: the command log does not decode or was not replayed to its end");
            }
        }

        // save/load: the world saved mid-run, loaded into a new scenario and run on, ends as the first run.
        for (const SavePoint& point : points) {
            const std::uint32_t saveTick = point.tick;
            Scenario resumed = loadScenarioFile(path);
            loadFromMemory(point.bytes, resumed);
            if (resumed.world.tickCount() != saveTick) {
                fail("save/load: loaded world is at tick " + std::to_string(resumed.world.tickCount()) +
                     ", saved at " + std::to_string(saveTick));
            } else if (stateHash(resumed.world) != point.hash) {
                fail("save/load at tick " + std::to_string(saveTick) + ": hash after loading " +
                     std::to_string(stateHash(resumed.world)) + " differs from the saved world's " +
                     std::to_string(point.hash));
            } else if (saveToMemory(resumed.world) != point.bytes) {
                // Covers the saved but unhashed state, such as the older chart samples.
                fail("save/load at tick " + std::to_string(saveTick) + ": re-saved bytes differ");
            } else {
                ScenarioRun run(resumed, controllerSource(restoredControllers(point.controllers,
                                                                              resumed.world))); // no start()
                run.advance(end - saveTick);
                const std::uint64_t hash = stateHash(resumed.world);
                if (hash != first.last) {
                    fail("save/load: saved at tick " + std::to_string(saveTick) + ", the hash at tick " +
                         std::to_string(end) + " is " + std::to_string(hash) + ", the continuous run's is " +
                         std::to_string(first.last));
                }
            }
        }

        // mid-tick save/load: saved right after the first orders are queued and before World::tick() applies
        // them, so the queue is in the save (ADR-0024); the loaded run ends as the first run.
        if (!scenario.orders.empty() && scenario.orders.front().tick < end) {
            const std::uint32_t queueTick = scenario.orders.front().tick;
            Scenario queued = loadScenarioFile(path);
            const ControllerSet queuedControllers = freshControllers(queued);
            ScenarioRun run(queued, controllerSource(queuedControllers));
            run.start();
            run.advance(queueTick);
            run.issueDue(queued.world);
            const std::vector<std::byte> bytes = saveToMemory(queued.world);
            const std::vector<SavedController> queuedParts = saveControllers(*queuedControllers);
            Scenario resumed = loadScenarioFile(path);
            loadFromMemory(bytes, resumed);
            if (stateHash(resumed.world) != stateHash(queued.world)) {
                fail("mid-tick save/load at tick " + std::to_string(queueTick) +
                     ": hash after loading differs from the saved world's");
            } else {
                // The loaded queue holds this tick's orders, so the new run starts after the tick applies
                // them.
                resumed.world.tick();
                ScenarioRun rest(resumed, controllerSource(restoredControllers(queuedParts, resumed.world)));
                rest.advance(end - queueTick - 1);
                const std::uint64_t hash = stateHash(resumed.world);
                if (hash != first.last) {
                    fail("mid-tick save/load: saved at tick " + std::to_string(queueTick) +
                         ", the hash at tick " + std::to_string(end) + " is " + std::to_string(hash) +
                         ", the continuous run's is " + std::to_string(first.last));
                }
            }
        }
        return report;
    }

    void checkOneFile(const fs::path& path, bool slowTag) {
        Scenario scenario = loadScenarioFile(path);
        const std::string name = path.filename().string();
        // The tag is read from the text at registration; this keeps it equal to what the parser reads.
        REQUIRE(scenario.slow == slowTag);
        const std::string report = checkFile(scenario, path);

        if (!scenario.knownBug.empty()) {
            if (report.empty()) {
                FAIL_CHECK(name << " passes now: remove knownBug (" << scenario.knownBug << ")");
            } else {
                WARN(name << " is a known bug (" << scenario.knownBug << "):" << report);
            }
            return;
        }
        INFO(report);
        CHECK(report.empty());
    }

    // True when the file's top-level "slow" is true; read as text because registration runs before main().
    bool isSlowText(const fs::path& path) {
        std::ifstream in(path, std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        const std::size_t key = text.find("\"slow\"");
        if (key == std::string::npos) {
            return false;
        }
        const std::size_t colon = text.find_first_not_of(" \t\r\n", key + 6);
        if (colon == std::string::npos || text[colon] != ':') {
            return false;
        }
        const std::size_t value = text.find_first_not_of(" \t\r\n", colon + 1);
        return value != std::string::npos && text.compare(value, 4, "true") == 0;
    }

    class FilesInvoker final : public Catch::ITestInvoker {
    public:
        FilesInvoker(std::vector<fs::path> paths, bool slow) : m_paths(std::move(paths)), m_slow(slow) {}
        void invoke() const override {
            if (scenarioData() == nullptr) {
                SKIP("KR_KAM_REMAKE_DIR is not set");
            }
            for (const fs::path& path : m_paths) {
                checkOneFile(path, m_slow);
            }
        }

    private:
        std::vector<fs::path> m_paths;
        bool m_slow;
    };

    struct Registered {
        std::string name;
        std::string tags;
    };

    // Every ctest test is its own process and loads the game data (~0.4 s), so one case per file made the
    // quick suite slower. The quick files are dealt into kShards cases that ctest runs in parallel (the data
    // loads once per shard); each slow file stays its own case with [slow].
    constexpr std::size_t kShards = 6;
    std::deque<Registered> g_registered;
    std::deque<Catch::AutoReg> g_autoRegs;

    void addCase(std::string name, bool slow, std::vector<fs::path> paths) {
        const Registered& entry = g_registered.emplace_back(
            Registered{std::move(name), slow ? "[game][scenario][slow]" : "[game][scenario]"});
        g_autoRegs.emplace_back(
            Catch::Detail::unique_ptr<Catch::ITestInvoker>(new FilesInvoker(std::move(paths), slow)),
            CATCH_INTERNAL_LINEINFO, Catch::StringRef(), Catch::NameAndTags{entry.name, entry.tags});
    }

    [[maybe_unused]] const bool g_registeredFiles = [] {
        std::error_code error;
        if (!fs::is_directory(fs::path(KR_TEST_SCENARIOS_DIR), error)) {
            return false;
        }
        std::vector<std::vector<fs::path>> shards(kShards);
        std::size_t quick = 0;
        for (const fs::path& path : scenarioFiles()) {
            if (isSlowText(path)) {
                addCase("slow scenario " + path.stem().string(), true, {path});
            } else {
                shards[quick++ % kShards].push_back(path);
            }
        }
        for (std::size_t i = 0; i < kShards; ++i) {
            if (!shards[i].empty()) {
                addCase("scenario files, part " + std::to_string(i + 1) + " of " + std::to_string(kShards),
                        false, std::move(shards[i]));
            }
        }
        return true;
    }();

}
