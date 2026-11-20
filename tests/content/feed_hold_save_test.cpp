#include "scenario_support.hpp"

#include <kr/content/scenario.hpp>
#include <kr/sim/unit.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>

// Slice 27a: Unit::deliveryHold (the serf's 5-tick stay after a food hand-over) is saved state.
TEST_CASE("A save taken while a serf holds after a food hand-over resumes to the same hashes",
          "[game][scenario][feed][save]") {
    using kr::content::ScenarioRun;
    using kr::content::testing::loadFromMemory;
    using kr::content::testing::saveToMemory;
    using kr::content::testing::stateHash;

    kr::content::Scenario scenario = kr::content::testing::loadTestScenario("feed_hungry_warrior");
    ScenarioRun run(scenario);
    const auto holding = [](const kr::sim::World& world) {
        bool found = false;
        world.units().forEach(
            [&](auto, const kr::sim::Unit& unit) { found = found || unit.deliveryHold > 0; });
        return found;
    };
    // The hand-over lands between ticks 120 and 140 (the scenario's description).
    while (scenario.world.tickCount() < 600 && !holding(scenario.world)) {
        run.advance(1);
    }
    REQUIRE(holding(scenario.world));
    // Mid-hold, not at its first or last tick.
    run.advance(2);
    REQUIRE(holding(scenario.world));

    const auto bytes = saveToMemory(scenario.world);
    const std::uint32_t savedAt = scenario.world.tickCount();
    const std::uint64_t savedHash = stateHash(scenario.world);

    kr::content::Scenario resumed = kr::content::testing::loadTestScenario("feed_hungry_warrior");
    loadFromMemory(bytes, resumed);
    REQUIRE(resumed.world.tickCount() == savedAt);
    CHECK(stateHash(resumed.world) == savedHash);
    CHECK(holding(resumed.world));

    // Past the end of the hold and on, both worlds stay in step.
    ScenarioRun resumedRun(resumed);
    for (int i = 0; i < 40; ++i) {
        run.advance(1);
        resumedRun.advance(1);
        REQUIRE(stateHash(resumed.world) == stateHash(scenario.world));
    }
    CHECK_FALSE(holding(scenario.world));
}
