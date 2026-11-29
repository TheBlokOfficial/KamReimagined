#include "scenario_checks.hpp"
#include "scenario_support.hpp"

#include <kr/content/scenario_expect.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// One generic test over every file in tests/data/scenarios (ADR-0017): a new scenario test is a new JSON
// file. Each file runs to the last tick that matters; its `expect` entries and the shared checks of
// docs/design/scenario-tests.md E8 are evaluated.
namespace {

    namespace fs = std::filesystem;
    using kr::content::Scenario;
    using kr::content::ScenarioEvaluator;
    using kr::content::ScenarioRun;
    using kr::content::testing::kHashEvery;
    using kr::content::testing::loadFromMemory;
    using kr::content::testing::loadScenarioFile;
    using kr::content::testing::saveToMemory;
    using kr::content::testing::scenarioData;
    using kr::content::testing::stateHash;
    using kr::content::testing::UnitWatch;

    std::vector<fs::path> scenarioFiles() {
        const fs::path dir = KR_TEST_SCENARIOS_DIR;
        REQUIRE(fs::is_directory(dir));
        std::vector<fs::path> files;
        for (const fs::directory_entry& entry : fs::directory_iterator(dir)) {
            if (entry.is_regular_file() && entry.path().extension() == ".json") {
                files.push_back(entry.path());
            }
        }
        std::ranges::sort(files);
        return files;
    }

    // Runs `scenario` to `end`; `onTick(world)` is called at tick 0 and after every World::tick().
    template <class F> void runObserved(Scenario& scenario, std::uint32_t end, F&& onTick) {
        ScenarioRun run(scenario);
        onTick(scenario.world);
        while (scenario.world.tickCount() < end) {
            run.advance(1);
            onTick(scenario.world);
        }
    }

    struct HashSeries {
        std::vector<std::uint64_t> sampled; // after ticks kHashEvery, 2 * kHashEvery, ...
        std::uint64_t last = 0;             // at the end tick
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
        const std::uint32_t saveTick = lastOrderTick > 0 ? lastOrderTick / 2 : end / 2;

        HashSeries first;
        std::vector<std::byte> saved;
        std::uint64_t hashAtSave = 0;
        runObserved(scenario, end, [&](const kr::sim::World& world) {
            evaluator.observe(world);
            watch.observe(world);
            const std::uint32_t tick = world.tickCount();
            if (tick > 0 && tick % kHashEvery == 0) {
                first.sampled.push_back(stateHash(world));
            }
            if (tick == saveTick) {
                saved = saveToMemory(world);
                hashAtSave = stateHash(world);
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

        // replay: a second run from the file gives the same hash at every sample.
        {
            Scenario again = loadScenarioFile(path);
            std::size_t index = 0;
            bool differs = false;
            runObserved(again, end, [&](const kr::sim::World& world) {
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
        }

        // save/load: the world saved mid-run, loaded into a new scenario and run on, ends as the first run.
        {
            Scenario resumed = loadScenarioFile(path);
            loadFromMemory(saved, resumed);
            if (resumed.world.tickCount() != saveTick) {
                fail("save/load: loaded world is at tick " + std::to_string(resumed.world.tickCount()) +
                     ", saved at " + std::to_string(saveTick));
            } else if (stateHash(resumed.world) != hashAtSave) {
                fail("save/load at tick " + std::to_string(saveTick) + ": hash after loading " +
                     std::to_string(stateHash(resumed.world)) + " differs from the saved world's " +
                     std::to_string(hashAtSave));
            } else {
                ScenarioRun run(resumed);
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
            ScenarioRun run(queued);
            run.advance(queueTick);
            run.issueDue(queued.world);
            const std::vector<std::byte> bytes = saveToMemory(queued.world);
            Scenario resumed = loadScenarioFile(path);
            loadFromMemory(bytes, resumed);
            if (stateHash(resumed.world) != stateHash(queued.world)) {
                fail("mid-tick save/load at tick " + std::to_string(queueTick) +
                     ": hash after loading differs from the saved world's");
            } else {
                // The loaded queue holds this tick's orders, so the new run starts after the tick applies
                // them.
                resumed.world.tick();
                ScenarioRun rest(resumed);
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

    void checkFiles(bool slow) {
        for (const fs::path& path : scenarioFiles()) {
            Scenario scenario = loadScenarioFile(path);
            if (scenario.slow != slow) {
                continue;
            }
            const std::string name = path.filename().string();
            const std::string report = checkFile(scenario, path);

            if (!scenario.knownBug.empty()) {
                if (report.empty()) {
                    FAIL_CHECK(name << " passes now: remove knownBug (" << scenario.knownBug << ")");
                } else {
                    WARN(name << " is a known bug (" << scenario.knownBug << "):" << report);
                }
                continue;
            }
            INFO(report);
            CHECK(report.empty());
        }
    }

}

TEST_CASE("every scenario file meets its expect entries and the shared checks", "[game][scenario]") {
    if (scenarioData() == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    checkFiles(false);
}

TEST_CASE("every slow scenario file meets its expect entries and the shared checks",
          "[game][scenario][slow]") {
    if (scenarioData() == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    checkFiles(true);
}
