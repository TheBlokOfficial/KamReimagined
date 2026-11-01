#include "scenario_support.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

namespace {

    using kr::game::ScenarioRun;
    using kr::game::testing::loadFromMemory;
    using kr::game::testing::loadTestScenario;
    using kr::game::testing::runToTick;
    using kr::game::testing::saveToMemory;
    using kr::game::testing::stateHash;

    constexpr std::uint32_t kSaveTick = 300; // after the first march, before the second order (tick 400)
    constexpr std::uint32_t kEndTick = 900;
}

// The pass conditions of march_obstacle are in its JSON (scenario_files_test.cpp); the hash checks below
// move to the shared checks.

TEST_CASE("a scenario run repeats its state hashes tick for tick", "[game][scenario]") {
    const auto hashes = [] {
        auto scenario = loadTestScenario("march_obstacle");
        ScenarioRun run(scenario);
        std::vector<std::uint64_t> series;
        for (std::uint32_t tick = 10; tick <= kEndTick; tick += 10) {
            runToTick(run, scenario, tick);
            series.push_back(stateHash(scenario.world));
        }
        return series;
    };
    CHECK(hashes() == hashes());
}

TEST_CASE("a world saved before the second order and loaded into a new run ends with the same hash",
          "[game][scenario]") {
    auto continuous = loadTestScenario("march_obstacle");
    ScenarioRun continuousRun(continuous);
    runToTick(continuousRun, continuous, kEndTick);

    auto first = loadTestScenario("march_obstacle");
    ScenarioRun firstRun(first);
    runToTick(firstRun, first, kSaveTick);
    REQUIRE(firstRun.cursor() == 1); // the second order is still to come
    const auto bytes = saveToMemory(first.world);

    // A new load gives the same ids; the saved world keeps their slots and generations.
    auto resumed = loadTestScenario("march_obstacle");
    loadFromMemory(bytes, resumed);
    CHECK(resumed.world.tickCount() == kSaveTick);
    CHECK(stateHash(resumed.world) == stateHash(first.world));
    ScenarioRun resumedRun(resumed);
    CHECK(resumedRun.cursor() == 1);
    runToTick(resumedRun, resumed, kEndTick);

    CHECK(stateHash(resumed.world) == stateHash(continuous.world));
}
