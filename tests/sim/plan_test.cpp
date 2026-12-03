#include "archive_helpers.hpp"
#include "fog_setup.hpp"
#include "unit_condition.hpp"

#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/sim/build_query.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_event.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

// The plan commands (economy-g2-construction.md P7, P12, P14, X2; g2-4-plans-map.md). Scenario files cannot
// express plan commands until the G2-14 vocabulary, so these are C++ unit tests on a world built by hand.

using kr::sim::AddFieldPlan;
using kr::sim::Command;
using kr::sim::PlaceHousePlan;
using kr::sim::PlanKind;
using kr::sim::PlanPlaced;
using kr::sim::PlanRejected;
using kr::sim::PlanRemoved;
using kr::sim::RemoveFieldPlan;
using kr::sim::RemoveHousePlan;
using kr::sim::TilePos;
using kr::sim::World;
using kr::sim::WorldEvent;
using kr::sim::test::hashOfState;

namespace {

    constexpr std::uint64_t kSeed = 7; // a fixed match seed
    constexpr std::uint8_t kHouse = 0;

    // A 3x3 house in a 4x4 plan: anchor (x, y) covers x-2..x, y-2..y; row y-3 and column x+1 are empty cells.
    kr::data::HouseTypeTable houseTypes() {
        kr::data::HousePlan plan{};
        for (std::size_t row = 1; row < 4; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                plan[row][column] = kr::data::HousePlanTile::House;
            }
        }
        plan[3][1] = kr::data::HousePlanTile::Entrance;
        kr::data::HouseTypeTable table;
        table.types.push_back({.id = kHouse, .key = "sawmill", .scriptId = 0, .plan = plan});
        return table;
    }

    World makeWorld(kr::sim::UnitDefinitions units = {}) {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        kr::data::FieldStages stages;
        stages.corn.resize(1);
        return withMapExplored(World(kr::sim::Terrain(24, 24), kSeed, houseTypes(), std::move(units),
                                     {kinds.table, objects}, {}, {}, stages));
    }

    // Unit type 0 is the builder (A1).
    kr::sim::UnitDefinitions builderDefinitions() {
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition type;
        type.key = "builder";
        definitions.types.types.push_back(type);
        definitions.stats.resize(1);
        definitions.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        definitions.stepTicks = {{10, 14, 7, 9}}; // without them a walk ends before its first step
        definitions.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
        definitions.walk.closestTileDepth = 256;
        return definitions;
    }

    // Runs one tick with `command` from `hand` (none: no hand) and returns that tick's events.
    std::vector<WorldEvent> issue(World& world, std::optional<std::uint8_t> hand, const Command& command) {
        if (hand) {
            world.enqueue(*hand, command);
        } else {
            world.enqueue(command);
        }
        world.tick();
        return {world.lastEvents().begin(), world.lastEvents().end()};
    }

    void makeAllies(World& world, std::uint8_t hand, std::uint8_t other) {
        world.setAlliance(hand, other, kr::sim::Alliance::Ally);
        world.setAlliance(other, hand, kr::sim::Alliance::Ally);
    }

    using Events = std::vector<WorldEvent>;

}

TEST_CASE("A house plan command places a plan the placement query sees; the same place is then rejected",
          "[sim][plan][command]") {
    World world = makeWorld();
    CHECK(issue(world, 0, PlaceHousePlan{.type = kHouse, .x = 10, .y = 10}) ==
          Events{PlanPlaced{.hand = 0, .kind = PlanKind::House, .x = 10, .y = 10, .type = kHouse}});
    REQUIRE(world.plansAt({9, 9}).size() == 1);
    CHECK(world.plansAt({9, 9})[0] == kr::sim::PlanOnTile{.kind = PlanKind::House, .hand = 0});
    CHECK(world.plansAt({9, 7}).empty()); // an empty cell of the 4x4 plan
    CHECK_FALSE(kr::sim::checkHousePlan(world, kr::sim::WorldBuildInputs(world), 0, kHouse, 10, 10).valid);

    World idle = makeWorld();
    static_cast<void>(issue(idle, 0, PlaceHousePlan{.type = kHouse, .x = 10, .y = 10}));
    idle.tick();
    CHECK(issue(world, 0, PlaceHousePlan{.type = kHouse, .x = 10, .y = 10}) ==
          Events{PlanRejected{.hand = 0, .kind = PlanKind::House, .x = 10, .y = 10, .type = kHouse}});
    CHECK(hashOfState(world) == hashOfState(idle));
}

TEST_CASE("Plan commands without a player hand change nothing", "[sim][plan][command]") {
    World untouched = makeWorld();
    untouched.tick();
    const std::vector<Command> commands{PlaceHousePlan{.type = kHouse, .x = 10, .y = 10},
                                        AddFieldPlan{.kind = PlanKind::Road, .tile = {5, 5}}};
    for (const Command& command : commands) {
        for (const std::optional<std::uint8_t> hand :
             {std::optional<std::uint8_t>(), std::optional<std::uint8_t>(kr::sim::kNoHand),
              std::optional<std::uint8_t>(kr::sim::kMaxPlayers)}) {
            World world = makeWorld();
            CHECK(issue(world, hand, command).empty());
            CHECK(hashOfState(world) == hashOfState(untouched));
        }
    }
}

TEST_CASE("Field plans take road, corn and wine, one own plan per tile", "[sim][plan][command]") {
    World world = makeWorld();
    CHECK(issue(world, 0, AddFieldPlan{.kind = PlanKind::Road, .tile = {5, 5}}) ==
          Events{PlanPlaced{.hand = 0, .kind = PlanKind::Road, .x = 5, .y = 5}});
    CHECK(issue(world, 0, AddFieldPlan{.kind = PlanKind::Corn, .tile = {6, 5}}) ==
          Events{PlanPlaced{.hand = 0, .kind = PlanKind::Corn, .x = 6, .y = 5}});
    CHECK(issue(world, 0, AddFieldPlan{.kind = PlanKind::House, .tile = {7, 5}}) ==
          Events{PlanRejected{.hand = 0, .kind = PlanKind::House, .x = 7, .y = 5}});
    CHECK(issue(world, 0, AddFieldPlan{.kind = PlanKind::Corn, .tile = {5, 5}}) ==
          Events{PlanRejected{.hand = 0, .kind = PlanKind::Corn, .x = 5, .y = 5}});
    CHECK(world.plansAt({7, 5}).empty());
    CHECK(world.plansAt({5, 5}).size() == 1);
}

TEST_CASE("A non-ally may plan on a tile with another hand's plan, an ally may not", "[sim][plan][command]") {
    // P7: only own or allied plans block a tile.
    World world = makeWorld();
    makeAllies(world, 0, 2);
    REQUIRE(issue(world, 0, AddFieldPlan{.kind = PlanKind::Road, .tile = {5, 5}}).size() == 1);
    CHECK(issue(world, 1, AddFieldPlan{.kind = PlanKind::Corn, .tile = {5, 5}}) ==
          Events{PlanPlaced{.hand = 1, .kind = PlanKind::Corn, .x = 5, .y = 5}});
    CHECK(issue(world, 2, AddFieldPlan{.kind = PlanKind::Road, .tile = {5, 5}}) ==
          Events{PlanRejected{.hand = 2, .kind = PlanKind::Road, .x = 5, .y = 5}});
    CHECK(world.plansAt({5, 5}).size() == 2);
}

TEST_CASE("Only the owner removes a plan, a house plan from a footprint tile", "[sim][plan][command]") {
    World world = makeWorld();
    makeAllies(world, 0, 1);
    REQUIRE(issue(world, 0, PlaceHousePlan{.type = kHouse, .x = 10, .y = 10}).size() == 1);
    REQUIRE(issue(world, 0, AddFieldPlan{.kind = PlanKind::Road, .tile = {5, 5}}).size() == 1);

    CHECK(issue(world, 0, RemoveHousePlan{.tile = {9, 7}}).empty()); // an empty cell of the 4x4 plan
    CHECK(issue(world, 1, RemoveHousePlan{.tile = {9, 9}}).empty()); // an ally's
    CHECK(issue(world, 2, RemoveHousePlan{.tile = {9, 9}}).empty()); // a non-ally's
    CHECK(world.plansAt({9, 9}).size() == 1);
    CHECK(issue(world, 0, RemoveHousePlan{.tile = {8, 8}}) ==
          Events{PlanRemoved{.hand = 0, .kind = PlanKind::House, .x = 10, .y = 10, .type = kHouse}});
    CHECK(world.plansAt({9, 9}).empty());
    CHECK(world.plansAt({10, 10}).empty());

    CHECK(issue(world, 1, RemoveFieldPlan{.tile = {5, 5}}).empty());
    CHECK(world.plansAt({5, 5}).size() == 1);
    CHECK(issue(world, 0, RemoveFieldPlan{.tile = {5, 5}}) ==
          Events{PlanRemoved{.hand = 0, .kind = PlanKind::Road, .x = 5, .y = 5}});
    CHECK(world.plansAt({5, 5}).empty());
}

// Scenario files cannot express builders yet, so the builder is assigned on a world built by hand.
TEST_CASE("Removing a plan frees its builder, the same on two worlds (economy-g2-construction.md P14, S4)",
          "[sim][plan][command]") {
    const auto run = [] {
        World world = makeWorld(builderDefinitions());
        const auto builder =
            world.insertUnit(kr::sim::UnitType{0}, 0, {20, 20}, kr::sim::Direction::S, kFedCondition);
        const auto plan = world.placeHousePlan(0, kHouse, 10, 10);
        REQUIRE(world.assignBuilder(builder, plan));
        world.tick();
        REQUIRE(std::holds_alternative<kr::sim::BuildTask>(world.units().get(builder)->task));
        CHECK(issue(world, 0, RemoveHousePlan{.tile = {9, 9}}).size() == 1);
        CHECK(std::holds_alternative<kr::sim::NoTask>(world.units().get(builder)->task));
        for (int i = 0; i < 20; ++i) {
            world.tick();
        }
        CHECK(std::holds_alternative<kr::sim::NoTask>(world.units().get(builder)->task));
        return hashOfState(world);
    };
    CHECK(run() == run());
}

// The assignment pass (economy-g2-construction.md A2-A9). Scenario vocabulary cannot express plans or
// builders until G2-14, so these worlds are built by hand too.
namespace {

    kr::sim::EntityId<kr::sim::Unit> addBuilder(World& world, TilePos tile) {
        return world.insertUnit(kr::sim::UnitType{0}, 0, tile, kr::sim::Direction::S, kFedCondition);
    }

    const kr::sim::BuildTask* buildTaskOf(const World& world, kr::sim::EntityId<kr::sim::Unit> builder) {
        return std::get_if<kr::sim::BuildTask>(&world.units().get(builder)->task);
    }

}

TEST_CASE("A builder takes a house plan before a nearer road plan (A2, #34)", "[sim][plan][builder]") {
    World world = makeWorld(builderDefinitions());
    const auto builder = addBuilder(world, {20, 20});
    REQUIRE_FALSE(world.addFieldPlan(0, {20, 19}, PlanKind::Road).empty());
    const auto plan = world.placeHousePlan(0, kHouse, 10, 10);
    world.tick();
    REQUIRE(buildTaskOf(world, builder) != nullptr);
    CHECK(buildTaskOf(world, builder)->housePlan == plan);
}

TEST_CASE("One plan takes the nearest builder, the lower slot on equal cost (A4, A6)",
          "[sim][plan][builder]") {
    World nearer = makeWorld(builderDefinitions());
    const auto far = addBuilder(nearer, {16, 10});
    const auto near = addBuilder(nearer, {12, 10});
    REQUIRE_FALSE(nearer.addFieldPlan(0, {10, 10}, PlanKind::Road).empty());
    nearer.tick();
    CHECK(buildTaskOf(nearer, far) == nullptr);
    CHECK(buildTaskOf(nearer, near) != nullptr);

    World tied = makeWorld(builderDefinitions());
    const auto first = addBuilder(tied, {14, 10});
    const auto second = addBuilder(tied, {6, 10});
    REQUIRE_FALSE(tied.addFieldPlan(0, {10, 10}, PlanKind::Road).empty());
    tied.tick();
    CHECK(buildTaskOf(tied, first) != nullptr);
    CHECK(buildTaskOf(tied, second) == nullptr);
}

TEST_CASE("One builder takes the cheaper of two house plans (A4, A6)", "[sim][plan][builder]") {
    World world = makeWorld(builderDefinitions());
    const auto builder = addBuilder(world, {20, 20});
    REQUIRE_FALSE(world.placeHousePlan(0, kHouse, 6, 6).empty());
    const auto cheaper = world.placeHousePlan(0, kHouse, 18, 17);
    world.tick();
    REQUIRE(buildTaskOf(world, builder) != nullptr);
    CHECK(buildTaskOf(world, builder)->housePlan == cheaper);
}

TEST_CASE("The same builders and plan commands give the same state on two worlds (A9)",
          "[sim][plan][builder]") {
    const auto run = [] {
        World world = makeWorld(builderDefinitions());
        for (const TilePos tile : {TilePos{20, 20}, TilePos{3, 20}, TilePos{12, 3}}) {
            static_cast<void>(addBuilder(world, tile));
        }
        static_cast<void>(issue(world, 0, PlaceHousePlan{.type = kHouse, .x = 10, .y = 10}));
        static_cast<void>(issue(world, 0, AddFieldPlan{.kind = PlanKind::Road, .tile = {15, 15}}));
        static_cast<void>(issue(world, 0, AddFieldPlan{.kind = PlanKind::Corn, .tile = {5, 15}}));
        for (int i = 0; i < 50; ++i) {
            world.tick();
        }
        return hashOfState(world);
    };
    CHECK(run() == run());
}
