#include "scenario_support.hpp"

#include <kr/content/scenario.hpp>
#include <kr/sim/unit.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <variant>

// Slice 29: HungryWalkTask (economy-g4-people.md I8) is saved state.
TEST_CASE("A save taken while a hungry citizen stands outside its home resumes to the same hashes",
          "[game][scenario][inn][save]") {
    using kr::content::ScenarioRun;
    using kr::content::testing::loadFromMemory;
    using kr::content::testing::saveToMemory;
    using kr::content::testing::stateHash;
    using kr::sim::HungryPhase;
    using kr::sim::HungryWalkTask;

    kr::content::Scenario scenario = kr::content::testing::loadTestScenario("hungry_walk_no_inn");
    ScenarioRun run(scenario);
    const auto inPhase = [](const kr::sim::World& world, HungryPhase phase) {
        bool found = false;
        world.units().forEach([&](auto, const kr::sim::Unit& unit) {
            const auto* task = std::get_if<HungryWalkTask>(&unit.task);
            found = found || (task != nullptr && task->phase == phase);
        });
        return found;
    };
    while (scenario.world.tickCount() < 400 && !inPhase(scenario.world, HungryPhase::Stand)) {
        run.advance(1);
    }
    REQUIRE(inPhase(scenario.world, HungryPhase::Stand));
    // Mid-stand, with its count running.
    run.advance(2);
    REQUIRE(inPhase(scenario.world, HungryPhase::Stand));

    const auto bytes = saveToMemory(scenario.world);
    const std::uint32_t savedAt = scenario.world.tickCount();
    const std::uint64_t savedHash = stateHash(scenario.world);

    kr::content::Scenario resumed = kr::content::testing::loadTestScenario("hungry_walk_no_inn");
    loadFromMemory(bytes, resumed);
    REQUIRE(resumed.world.tickCount() == savedAt);
    CHECK(stateHash(resumed.world) == savedHash);
    CHECK(inPhase(resumed.world, HungryPhase::Stand));

    // Back in, through the drawn last stay and into the next loop, both worlds stay in step.
    ScenarioRun resumedRun(resumed);
    for (int i = 0; i < 80; ++i) {
        run.advance(1);
        resumedRun.advance(1);
        REQUIRE(stateHash(resumed.world) == stateHash(scenario.world));
    }
    // Still looping: no inn appeared.
    CHECK((inPhase(scenario.world, HungryPhase::Stay1) || inPhase(scenario.world, HungryPhase::Out) ||
           inPhase(scenario.world, HungryPhase::Stand) || inPhase(scenario.world, HungryPhase::In) ||
           inPhase(scenario.world, HungryPhase::Stay2)));
}
