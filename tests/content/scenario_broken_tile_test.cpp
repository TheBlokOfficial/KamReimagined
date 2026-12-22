#include "scenario_support.hpp"

#include <catch2/catch_test_macros.hpp>

#include <variant>

using kr::content::ScenarioRun;
using kr::content::testing::loadTestScenario;
using kr::content::testing::runToTick;
using kr::sim::TilePos;

TEST_CASE("a unit whose tile turns too steep to walk still leaves it", "[game][scenario]") {
    auto scenario = loadTestScenario("local/unit_on_broken_tile");
    ScenarioRun run(scenario);
    kr::sim::World& world = scenario.world;
    const auto mason = std::get<kr::sim::EntityId<kr::sim::Unit>>(scenario.ids.at("mason"));
    const auto guard = std::get<kr::sim::EntityId<kr::sim::Group>>(scenario.ids.at("guard"));
    const TilePos stand{10, 5};
    std::uint32_t tick = 0;
    while (world.units().get(mason)->tile != stand && tick < 2000) {
        runToTick(run, scenario, ++tick);
    }
    REQUIRE(world.units().get(mason)->tile == stand);

    // The vertex shared by the stand tile and the militiaman's tile.
    world.enqueue(kr::sim::kNoHand, kr::sim::SetVertexHeight{.x = 10, .y = 6, .height = 80});
    runToTick(run, scenario, ++tick);
    REQUIRE_FALSE(world.passability().passable(stand.x, stand.y, kr::sim::Passability::Walk));
    REQUIRE_FALSE(world.passability().passable(9, 6, kr::sim::Passability::Walk));

    const auto soldier = world.groups().get(guard)->members.front();
    REQUIRE(world.orderGroupWalk(guard, {14, 10}, std::nullopt, kr::sim::OrderSource::Player));
    bool home = false;
    for (const std::uint32_t end = tick + 600; tick < end;) {
        runToTick(run, scenario, ++tick);
        home = home || world.units().get(mason)->insideHouse;
    }
    CHECK(home);
    CHECK(world.units().get(soldier)->tile == TilePos{14, 10});
}
