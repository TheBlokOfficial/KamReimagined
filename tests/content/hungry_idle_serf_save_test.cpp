#include "scenario_support.hpp"

#include <kr/content/scenario.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/unit.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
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
    using kr::content::ScenarioRun;
    using kr::content::testing::loadFromMemory;
    using kr::content::testing::saveToMemory;
    using kr::content::testing::stateHash;

    kr::content::Scenario scenario = kr::content::testing::loadTestScenario("idle_serf_turns_hungry");
    kr::content::Scenario everyTick = kr::content::testing::loadTestScenario("idle_serf_turns_hungry");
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
    kr::content::Scenario resumed = kr::content::testing::loadTestScenario("idle_serf_turns_hungry");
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

// Risk audit (logistics): a seat freeing in a full inn sets the pass's dirty flag, so a hungry free serf
// waiting outside is sent in that tick, as a pass run every tick sends it (L14, I2, I5).
TEST_CASE(
    "A hungry free serf waiting at a full inn is sent when a seat frees, as an every-tick pass sends it",
    "[game][scenario][inn][save]") {
    using kr::content::ScenarioRun;
    using kr::content::testing::loadFromMemory;
    using kr::content::testing::saveToMemory;
    using kr::content::testing::stateHash;

    kr::content::Scenario scenario = kr::content::testing::loadTestScenario("inn_full_seventh_eater");
    kr::content::Scenario everyTick = kr::content::testing::loadTestScenario("inn_full_seventh_eater");
    everyTick.world.setLogisticsEveryTick(true);
    ScenarioRun run(scenario);
    ScenarioRun everyTickRun(everyTick);
    const auto innId = std::get<kr::sim::EntityId<kr::sim::House>>(scenario.ids.at("inn"));
    const auto waiterId = std::get<kr::sim::EntityId<kr::sim::Unit>>(scenario.ids.at("s4"));
    const std::int32_t hungryBelow = scenario.world.unitDefinitions().types.rules.hungryBelow;
    const auto seated = [innId](const kr::sim::World& world) {
        const auto& eaters = world.houses().get(innId)->eaters;
        return std::ranges::count_if(eaters,
                                     [](const kr::sim::InnEater& eater) { return !eater.unit.empty(); });
    };

    bool waiting = false;
    bool full = false;
    while (scenario.world.tickCount() < 400 && !(full && seated(scenario.world) < 6)) {
        const kr::sim::Unit& waiter = *scenario.world.units().get(waiterId);
        full = seated(scenario.world) == 6;
        waiting = full && std::holds_alternative<kr::sim::NoTask>(waiter.task) && !waiter.insideHouse &&
                  waiter.condition < hungryBelow;
        run.advance(1);
        everyTickRun.advance(1);
        INFO("tick " << scenario.world.tickCount());
        REQUIRE(stateHash(everyTick.world) == stateHash(scenario.world));
    }
    REQUIRE(waiting);
    REQUIRE(seated(scenario.world) < 6);
    // It sets out in the tick the seat frees, not at the end of its idle stay.
    CHECK(std::holds_alternative<kr::sim::EatTask>(scenario.world.units().get(waiterId)->task));

    const auto bytes = saveToMemory(scenario.world);
    kr::content::Scenario resumed = kr::content::testing::loadTestScenario("inn_full_seventh_eater");
    loadFromMemory(bytes, resumed);
    REQUIRE(resumed.world.tickCount() == scenario.world.tickCount());
    CHECK(stateHash(resumed.world) == stateHash(scenario.world));

    // On to the freed seat and the meal, all three in step.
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
