#include "scenario_support.hpp"

#include <kr/game/scenario_expect.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// One generic test over every file in tests/data/scenarios (ADR-0017): a new scenario test is a new JSON
// file. Each file runs to the last tick that matters and its `expect` entries are evaluated.
namespace {

    namespace fs = std::filesystem;
    using kr::game::Scenario;
    using kr::game::ScenarioEvaluator;
    using kr::game::ScenarioRun;
    using kr::game::testing::loadScenarioFile;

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

    // Runs the file's world to the last tick that matters, observing at every tick.
    void runAndEvaluate(Scenario& scenario, ScenarioEvaluator& evaluator) {
        std::uint32_t end = evaluator.lastTick();
        for (const auto& order : scenario.orders) {
            end = std::max(end, order.tick);
        }
        ScenarioRun run(scenario);
        evaluator.observe(scenario.world);
        while (scenario.world.tickCount() < end) {
            run.advance(1);
            evaluator.observe(scenario.world);
        }
    }

    void checkFiles(bool slow) {
        for (const fs::path& path : scenarioFiles()) {
            Scenario scenario = loadScenarioFile(path);
            if (scenario.slow != slow || scenario.expect.empty()) {
                continue;
            }
            const std::string name = path.filename().string();
            ScenarioEvaluator evaluator(scenario.expect, scenario.ids);
            runAndEvaluate(scenario, evaluator);

            std::string report;
            for (const auto& failure : evaluator.failures()) {
                report += "\n  " + failure.message;
            }
            if (!evaluator.decided()) {
                report += "\n  " + std::to_string(evaluator.undecided()) + " entries were not decided";
            }
            if (!scenario.knownBug.empty()) {
                if (evaluator.passed()) {
                    FAIL_CHECK(name << " passes now: remove knownBug (" << scenario.knownBug << ")");
                } else {
                    WARN(name << " is a known bug (" << scenario.knownBug << "):" << report);
                }
                continue;
            }
            INFO(name << ":" << report);
            CHECK(evaluator.passed());
        }
    }

}

TEST_CASE("every scenario file meets its expect entries", "[game][scenario]") {
    checkFiles(false);
}

TEST_CASE("every slow scenario file meets its expect entries", "[game][scenario][slow]") {
    checkFiles(true);
}
