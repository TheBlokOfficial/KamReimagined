#include <kr/core/state_hasher.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/placement.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

// ADR-0013 pkt 4-6: the Flow group order, its assignment and its group route.

using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::Group;
using kr::sim::MemberOrderTask;
using kr::sim::MovementMode;
using kr::sim::OrderSource;
using kr::sim::PendingOrder;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitType;
using kr::sim::World;

namespace {

    constexpr UnitType kSoldier{0};
    constexpr std::uint64_t kSeed = 5; // a fixed match seed

    kr::sim::UnitDefinitions unitDefinitions() {
        const auto read = kr::data::readMovementRules(KR_UNITS_ASSETS_DIR "/movement.json");
        INFO(read.error.toString());
        REQUIRE(read.ok());
        const kr::data::MovementRules& movement = read.rules;
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition soldier;
        soldier.key = "soldier";
        definitions.types.types.push_back(soldier);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.stats.resize(1);
        definitions.stepTicks = {{10, 14, 7, 9}};
        definitions.pathCost = movement.pathCost;
        definitions.walk = movement.walk;
        definitions.group = movement.group;
        definitions.interaction = movement.interaction;
        definitions.outOfTheWay = movement.outOfTheWay;
        definitions.jam = movement.jam;
        definitions.alternative = movement.alternative;
        definitions.flow = movement.flow;
        return definitions;
    }

    kr::sim::PassabilityRules passabilityRules() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return {kinds.table, objects};
    }

    World makeWorld(MovementMode mode) {
        return World(Terrain(16, 16), kSeed, {}, unitDefinitions(), passabilityRules(), mode);
    }

    std::uint64_t stateHash(const World& world) {
        kr::core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

    TilePos slotTile(TilePos origin, Direction direction, std::size_t index, std::int32_t unitsPerRow) {
        const TilePos offset = kr::sim::groupOffset(direction, static_cast<std::int32_t>(index), unitsPerRow);
        return {origin.x + offset.x, origin.y + offset.y};
    }

    const MemberOrderTask& orderOf(const World& world, EntityId<Unit> member) {
        const auto* task = std::get_if<MemberOrderTask>(&world.units().get(member)->task);
        REQUIRE(task != nullptr);
        return *task;
    }

}

TEST_CASE("Flow: a 180 degree turn pours the back row over the front", "[sim][group][flow]") {
    // Two rows of 15, above exactAssignmentMax: each back-row member steps one tile into the front row and
    // each front-row member one tile back, cheaper than the back row walking round the front.
    constexpr std::int32_t kPerRow = 15;
    constexpr TilePos kOrigin{8, 8};
    World world = makeWorld(MovementMode::Flow);
    std::vector<World::MemberPlacement> placements;
    for (std::size_t i = 0; i < 2 * kPerRow; ++i) {
        placements.push_back({kSoldier, slotTile(kOrigin, Direction::N, i, kPerRow), 100});
    }
    const EntityId<Group> id = world.insertGroup(0, Direction::N, kPerRow, placements);
    REQUIRE_FALSE(id.empty());
    const std::vector<EntityId<Unit>> before = world.groups().get(id)->members;

    REQUIRE(world.orderGroupFormation(id, 4, 0));
    const Group& group = *world.groups().get(id);
    CHECK(group.direction == Direction::S);
    CHECK(group.members.front() == before.front());
    // A turn on the spot is a target formation at the same point: the route is the leader's node alone.
    CHECK(group.flowRoute == std::vector{kOrigin});
    const std::vector<EntityId<Unit>> backRow(before.begin() + kPerRow, before.end());
    for (std::size_t i = 0; i < group.members.size(); ++i) {
        INFO("slot " << i);
        if (i > 0 && i < kPerRow) {
            CHECK(std::ranges::find(backRow, group.members[i]) != backRow.end());
        }
        // The index in members still names the slot.
        const MemberOrderTask& task = orderOf(world, group.members[i]);
        CHECK(task.orderTile == slotTile(kOrigin, Direction::S, i, kPerRow));
        CHECK(task.pending == PendingOrder::Walk);
    }
}

TEST_CASE("Flow: the leader keeps slot 0 and the rest take the nearest slots", "[sim][group][flow]") {
    World world = makeWorld(MovementMode::Flow);
    // A column facing N, ordered south: free, the last member would take slot 0 on the order tile.
    const std::vector<World::MemberPlacement> placements{
        {kSoldier, {8, 8}, 100}, {kSoldier, {8, 9}, 100}, {kSoldier, {8, 10}, 100}};
    const EntityId<Group> id = world.insertGroup(0, Direction::N, 1, placements);
    REQUIRE_FALSE(id.empty());
    const std::vector<EntityId<Unit>> before = world.groups().get(id)->members;

    REQUIRE(world.orderGroupWalk(id, {8, 12}, Direction::S, OrderSource::Player));
    const Group& group = *world.groups().get(id);
    CHECK(group.members == std::vector{before[0], before[2], before[1]});
    CHECK(orderOf(world, group.members[0]).orderTile == TilePos{8, 12});
    CHECK(orderOf(world, group.members[1]).orderTile == TilePos{8, 11});
    CHECK(orderOf(world, group.members[2]).orderTile == TilePos{8, 10});
}

TEST_CASE("Flow: the order plans one group route past units and keeps it through a save",
          "[sim][group][flow][save]") {
    World world = makeWorld(MovementMode::Flow);
    const std::vector<World::MemberPlacement> placements{
        {kSoldier, {8, 12}, 100}, {kSoldier, {7, 12}, 100}, {kSoldier, {9, 12}, 100}};
    const EntityId<Group> id = world.insertGroup(0, Direction::N, 3, placements);
    REQUIRE_FALSE(id.empty());
    // A unit standing on the straight line, which a member's own route would walk around.
    REQUIRE_FALSE(world.insertUnit(kSoldier, 1, {8, 8}, Direction::S, 100).empty());

    REQUIRE(world.orderGroupWalk(id, {8, 4}, Direction::N, OrderSource::Player));
    const Group& group = *world.groups().get(id);
    std::vector<TilePos> straight;
    for (std::int32_t y = 12; y >= 4; --y) {
        straight.push_back({8, y});
    }
    CHECK(group.flowRoute == straight);

    // takeMemberOrder does not run in Flow: no member walks a route of its own; the step phase moves them
    // one step at a time.
    for (int tick = 0; tick < 20; ++tick) {
        world.tick();
    }
    for (std::size_t i = 0; i < group.members.size(); ++i) {
        const Unit& unit = *world.units().get(group.members[i]);
        const auto* walk = std::get_if<kr::sim::WalkAction>(&unit.action);
        CHECK((walk == nullptr ||
               ((walk->flags & kr::sim::WalkAction::kFlow) != 0 && walk->route.size() == 1)));
        CHECK(orderOf(world, group.members[i]).pending == PendingOrder::Walk);
    }

    World loaded = makeWorld(MovementMode::Standard);
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(world), loaded) == kr::core::ReadError::None);
    CHECK(loaded.groups().get(id)->flowRoute == straight);
    CHECK(stateHash(loaded) == stateHash(world));
    for (int tick = 0; tick < 20; ++tick) {
        world.tick();
        loaded.tick();
    }
    CHECK(stateHash(loaded) == stateHash(world));
}

TEST_CASE("Flow: Standard and Alternative orders plan no group route", "[sim][group][flow]") {
    for (const MovementMode mode : {MovementMode::Standard, MovementMode::Alternative}) {
        World world = makeWorld(mode);
        const std::vector<World::MemberPlacement> placements{{kSoldier, {8, 12}, 100},
                                                             {kSoldier, {7, 12}, 100}};
        const EntityId<Group> id = world.insertGroup(0, Direction::N, 2, placements);
        REQUIRE_FALSE(id.empty());
        REQUIRE(world.orderGroupWalk(id, {8, 4}, Direction::N, OrderSource::Player));
        world.tick();
        CHECK(world.groups().get(id)->flowRoute.empty());
        CHECK(world.units().get(world.groups().get(id)->members.front())->next != TilePos{8, 12});
    }
}
