#include "scenario_support.hpp"

#include <kr/game/scenario.hpp>
#include <kr/sim/unit.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <variant>

namespace {

    const kr::sim::Unit& onlyUnit(const kr::sim::World& world) {
        const kr::sim::Unit* found = nullptr;
        world.units().forEach([&](auto, const kr::sim::Unit& unit) { found = &unit; });
        REQUIRE(found != nullptr);
        return *found;
    }

}

// Risk audit (logistics): the pass's dirty flag is saved, and a free serf turning hungry sets it, so a load
// resumes the pass schedule of the uninterrupted run and both match a pass run every tick (L14, I2).
TEST_CASE("A save taken as an idle serf turns hungry mid-stay resumes to the same hashes",
          "[game][scenario][inn][save]") {
    using kr::game::ScenarioRun;
    using kr::game::testing::loadFromMemory;
    using kr::game::testing::saveToMemory;
    using kr::game::testing::stateHash;

    kr::game::Scenario scenario = kr::game::testing::loadTestScenario("idle_serf_turns_hungry");
    kr::game::Scenario everyTick = kr::game::testing::loadTestScenario("idle_serf_turns_hungry");
    everyTick.world.setLogisticsEveryTick(true);
    ScenarioRun run(scenario);
    ScenarioRun everyTickRun(everyTick);
    const std::int32_t hungryBelow = scenario.world.unitDefinitions().types.rules.hungryBelow;

    bool midStay = false;
    while (scenario.world.tickCount() < 400 && onlyUnit(scenario.world).condition >= hungryBelow) {
        const auto* stay = std::get_if<kr::sim::StayAction>(&onlyUnit(scenario.world).action);
        midStay = stay != nullptr && stay->ticksLeft > 1;
        run.advance(1);
        everyTickRun.advance(1);
        INFO("tick " << scenario.world.tickCount());
        REQUIRE(stateHash(everyTick.world) == stateHash(scenario.world));
    }
    REQUIRE(onlyUnit(scenario.world).condition == hungryBelow - 1);
    REQUIRE(midStay);
    // It sets out in the tick it turns hungry, not at the end of its stay.
    CHECK(std::holds_alternative<kr::sim::EatTask>(onlyUnit(scenario.world).task));

    const auto bytes = saveToMemory(scenario.world);
    kr::game::Scenario resumed = kr::game::testing::loadTestScenario("idle_serf_turns_hungry");
    loadFromMemory(bytes, resumed);
    REQUIRE(resumed.world.tickCount() == scenario.world.tickCount());
    CHECK(stateHash(resumed.world) == stateHash(scenario.world));

    // On to the inn and the meal, all three in step.
    ScenarioRun resumedRun(resumed);
    for (int i = 0; i < 150; ++i) {
        run.advance(1);
        everyTickRun.advance(1);
        resumedRun.advance(1);
        INFO("tick " << scenario.world.tickCount());
        REQUIRE(stateHash(resumed.world) == stateHash(scenario.world));
        REQUIRE(stateHash(everyTick.world) == stateHash(scenario.world));
    }
}
