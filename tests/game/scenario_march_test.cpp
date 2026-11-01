#include "scenario_support.hpp"

#include <kr/sim/placement.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <variant>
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
    constexpr std::int32_t kPassEnd = 14; // the last mountain column of the pass

    const kr::sim::Group& westGroup(const kr::game::Scenario& scenario) {
        const auto id = std::get<kr::sim::EntityId<kr::sim::Group>>(scenario.ids.find("west")->second);
        const kr::sim::Group* group = scenario.world.groups().get(id);
        REQUIRE(group != nullptr);
        return *group;
    }

}

TEST_CASE("nine swordsmen march through a one-tile pass and form up at the second order",
          "[game][scenario]") {
    auto scenario = loadTestScenario("march_obstacle");
    ScenarioRun run(scenario);
    runToTick(run, scenario, kEndTick);

    const kr::sim::Group& group = westGroup(scenario);
    REQUIRE(group.members.size() == 9);
    CHECK(group.order == kr::sim::GroupOrder::None);
    CHECK(group.orderTile == kr::sim::TilePos{25, 5});
    for (std::size_t i = 0; i < group.members.size(); ++i) {
        const kr::sim::Unit* unit = scenario.world.units().get(group.members[i]);
        REQUIRE(unit != nullptr);
        const kr::sim::TilePos offset =
            kr::sim::groupOffset(group.direction, static_cast<std::int32_t>(i), group.unitsPerRow);
        INFO("member " << i << " at " << unit->tile.x << "," << unit->tile.y);
        CHECK(unit->tile == kr::sim::TilePos{group.orderTile.x + offset.x, group.orderTile.y + offset.y});
        CHECK(unit->tile.x > kPassEnd);
        CHECK(unit->direction == group.direction);
        CHECK(std::holds_alternative<kr::sim::NoTask>(unit->task));
        CHECK_FALSE(unit->isStepping());
    }
}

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
