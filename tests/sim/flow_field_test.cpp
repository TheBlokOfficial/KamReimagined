#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/flow_field.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

// ADR-0013 pkt 6-7: the corridor, the march field and the slot maps of a Flow group.

using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::FlowField;
using kr::sim::Group;
using kr::sim::kFlowUnreachable;
using kr::sim::MemberOrderTask;
using kr::sim::MovementMode;
using kr::sim::OrderSource;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::UnitType;
using kr::sim::World;

namespace {

    constexpr UnitType kSoldier{0};
    constexpr std::uint64_t kSeed = 5; // a fixed match seed
    constexpr std::int32_t kMapSize = 24;

    kr::sim::UnitDefinitions unitDefinitions() {
        const auto read = kr::data::readMovementRules(KR_UNITS_ASSETS_DIR "/movement.json");
        INFO(read.error.toString());
        REQUIRE(read.ok());
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition soldier;
        soldier.key = "soldier";
        definitions.types.types.push_back(soldier);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.stats.resize(1);
        definitions.stepTicks = {{10, 14, 7, 9}};
        definitions.pathCost = read.rules.pathCost;
        definitions.walk = read.rules.walk;
        definitions.group = read.rules.group;
        definitions.interaction = read.rules.interaction;
        definitions.outOfTheWay = read.rules.outOfTheWay;
        definitions.jam = read.rules.jam;
        definitions.alternative = read.rules.alternative;
        definitions.flow = read.rules.flow;
        return definitions;
    }

    kr::sim::PassabilityRules passabilityRules() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return {kinds.table, objects};
    }

    // Type 0: a wall of three tiles, x-2..x on row y of its position (x, y).
    kr::data::HouseTypeTable wallType() {
        kr::data::HouseTypeTable table;
        kr::data::HousePlan plan{};
        for (std::size_t column = 0; column < 3; ++column) {
            plan[3][column] = kr::data::HousePlanTile::House;
        }
        table.types.push_back(
            {.id = 0, .key = "wall", .scriptId = 0, .plan = plan, .mine = kr::data::MineKind::None});
        return table;
    }

    World makeWorld() {
        return World(Terrain(kMapSize, kMapSize), kSeed, wallType(), unitDefinitions(), passabilityRules(),
                     MovementMode::Flow);
    }

    TilePos targetOf(const World& world, const Group& group, std::size_t slot) {
        const auto* task = std::get_if<MemberOrderTask>(&world.units().get(group.members[slot])->task);
        REQUIRE(task != nullptr);
        return task->orderTile;
    }

    // Every value the group's field gives: by slot over the whole map, then the field and the corridor.
    std::vector<std::uint32_t> allValues(const World& world, EntityId<Group> id) {
        const FlowField* field = world.flowField(id);
        REQUIRE(field != nullptr);
        std::vector<std::uint32_t> values;
        for (std::int32_t y = 0; y < kMapSize; ++y) {
            for (std::int32_t x = 0; x < kMapSize; ++x) {
                for (std::size_t slot = 0; slot < world.groups().get(id)->members.size(); ++slot) {
                    values.push_back(field->value(slot, {x, y}));
                }
                values.push_back(field->fieldValue({x, y}));
                values.push_back(field->inCorridor({x, y}) ? 1 : 0);
            }
        }
        return values;
    }

}

TEST_CASE("Flow field: 0 on every target, 10 a straight and 14 a diagonal step", "[sim][group][flow]") {
    World world = makeWorld();
    const std::vector<World::MemberPlacement> placements{
        {kSoldier, {8, 20}, 100}, {kSoldier, {7, 20}, 100}, {kSoldier, {9, 20}, 100}};
    const EntityId<Group> id = world.insertGroup(0, Direction::N, 3, placements);
    REQUIRE_FALSE(id.empty());
    REQUIRE(world.orderGroupWalk(id, {8, 6}, Direction::N, OrderSource::Player));
    const Group& group = *world.groups().get(id);
    const FlowField* field = world.flowField(id);
    REQUIRE(field != nullptr);

    for (std::size_t slot = 0; slot < group.members.size(); ++slot) {
        INFO("slot " << slot);
        const TilePos target = targetOf(world, group, slot);
        CHECK(field->fieldValue(target) == 0);
        CHECK(field->value(slot, target) == 0);
    }
    // The row of targets is x 7..9 on y 6: the field measures to the nearest of them.
    CHECK(field->fieldValue({8, 7}) == 10);
    CHECK(field->fieldValue({6, 7}) == 14);
    CHECK(field->fieldValue({5, 5}) == 24);
    CHECK(field->fieldValue({8, 16}) == 100); // on the route, outside the arrival zone
    // A slot map measures to its own target only.
    const TilePos leaderTarget = targetOf(world, group, 0);
    CHECK(field->value(0, {leaderTarget.x + 1, leaderTarget.y}) == 10);
    CHECK(field->value(0, {leaderTarget.x + 2, leaderTarget.y + 1}) == 24);

    // Arrival zone: the targets' rectangle grown by formationMargin; the corridor holds it.
    const std::int32_t margin = world.groupRules().flow.formationMargin;
    CHECK(field->inArrivalZone({7 - margin, 6 + margin}));
    CHECK_FALSE(field->inArrivalZone({7 - margin - 1, 6}));
    CHECK(field->inCorridor({7 - margin, 6 + margin}));
    // Outside every part of the corridor (route band, arrival zone, start rectangle): unreachable.
    const std::int32_t halfWidth = world.groupRules().flow.corridorHalfWidth;
    CHECK_FALSE(field->inCorridor({8 + halfWidth + 1, 16}));
    CHECK(field->value(0, {8 + halfWidth + 1, 16}) == kFlowUnreachable);
}

TEST_CASE("Flow field: a slot map has no local minimum behind an obstacle", "[sim][group][flow]") {
    // A wall right below the target: (8, 10) is a local minimum of the octile distance (20, its free
    // neighbours 24 or more), but the slot map leads round the wall.
    World world = makeWorld();
    REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 9, 9).empty()); // wall x 7..9, y 9
    const std::vector<World::MemberPlacement> placements{{kSoldier, {8, 14}, 100}};
    const EntityId<Group> id = world.insertGroup(0, Direction::N, 1, placements);
    REQUIRE_FALSE(id.empty());
    REQUIRE(world.orderGroupWalk(id, {8, 8}, Direction::N, OrderSource::Player));
    const FlowField* field = world.flowField(id);
    REQUIRE(field != nullptr);
    REQUIRE(field->inArrivalZone({8, 10}));

    CHECK(field->value(0, {8, 10}) == 10 + 14 + 14 + 10); // (7, 10), (6, 9), (7, 8), (8, 8)
    const kr::sim::PassabilityCache& map = world.passability();
    for (std::int32_t y = 0; y < kMapSize; ++y) {
        for (std::int32_t x = 0; x < kMapSize; ++x) {
            const TilePos tile{x, y};
            const std::uint32_t value = field->value(0, tile);
            if (!field->inArrivalZone(tile) || value == 0 || value == kFlowUnreachable) {
                continue;
            }
            INFO("tile " << x << "," << y);
            bool descends = false;
            for (std::int32_t d = 0; d < kr::sim::kDirectionCount; ++d) {
                const TilePos next = kr::sim::neighbour(tile, static_cast<Direction>(d));
                descends = descends || (field->inArrivalZone(next) &&
                                        map.passable(next.x, next.y, kr::sim::Passability::Walk) &&
                                        map.canStepDiagonal(tile, next) && field->value(0, next) < value);
            }
            CHECK(descends);
        }
    }
}

TEST_CASE("Flow field: a slot map reaches a target the way round a wall leaves the arrival zone",
          "[sim][group][flow]") {
    // The target (8, 8) has the zone x 6..10, y 6..10. Two walls close row 9 from x 6 to 11, so the only
    // ways to the target run through x <= 5 or x >= 12: outside the zone.
    World world = makeWorld();
    REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 8, 9).empty());  // wall x 6..8, y 9
    REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 11, 9).empty()); // wall x 9..11, y 9
    const std::vector<World::MemberPlacement> placements{{kSoldier, {8, 14}, 100}};
    const EntityId<Group> id = world.insertGroup(0, Direction::N, 1, placements);
    REQUIRE_FALSE(id.empty());
    REQUIRE(world.orderGroupWalk(id, {8, 8}, Direction::N, OrderSource::Player));
    const FlowField* field = world.flowField(id);
    REQUIRE(field != nullptr);
    REQUIRE(targetOf(world, *world.groups().get(id), 0) == TilePos{8, 8});
    REQUIRE(field->inArrivalZone({6, 10}));
    REQUIRE_FALSE(field->inArrivalZone({5, 10}));

    // Below the wall the field is finite, so the slot map must be too, and it falls along the way out.
    REQUIRE(field->fieldValue({8, 10}) != kFlowUnreachable);
    const std::uint32_t value = field->value(0, {8, 10});
    CHECK(value != kFlowUnreachable);
    CHECK(value > 20); // more than the straight distance through the wall
    CHECK(field->value(0, {7, 10}) < value);
    CHECK(field->value(0, {6, 10}) < field->value(0, {7, 10}));
    CHECK(field->value(0, {8, 9}) == kFlowUnreachable); // the wall itself
    CHECK(field->value(0, {8, 8}) == 0);
}

TEST_CASE("Flow field: a house built in the corridor changes the next read", "[sim][group][flow]") {
    World world = makeWorld();
    const std::vector<World::MemberPlacement> placements{{kSoldier, {8, 14}, 100}};
    const EntityId<Group> id = world.insertGroup(0, Direction::N, 1, placements);
    REQUIRE_FALSE(id.empty());
    REQUIRE(world.orderGroupWalk(id, {8, 4}, Direction::N, OrderSource::Player));
    REQUIRE(world.flowField(id) != nullptr);
    CHECK(world.flowField(id)->fieldValue({8, 10}) == 60);

    REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 9, 9).empty()); // wall x 7..9, y 9, across the route
    // Round the wall: (7, 10), (6, 9), (7, 8), then 14 + 30 to (8, 4).
    CHECK(world.flowField(id)->fieldValue({8, 10}) == 82);
    CHECK(world.flowField(id)->fieldValue({8, 9}) == kFlowUnreachable);
}

TEST_CASE("Flow field: a loaded world builds the same values", "[sim][group][flow][save]") {
    World world = makeWorld();
    REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 9, 9).empty());
    const std::vector<World::MemberPlacement> placements{{kSoldier, {8, 16}, 100},
                                                         {kSoldier, {7, 16}, 100},
                                                         {kSoldier, {9, 16}, 100},
                                                         {kSoldier, {8, 17}, 100}};
    const EntityId<Group> id = world.insertGroup(0, Direction::N, 3, placements);
    REQUIRE_FALSE(id.empty());
    REQUIRE(world.orderGroupWalk(id, {8, 6}, Direction::NE, OrderSource::Player));
    const std::vector<std::uint32_t> before = allValues(world, id);

    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(world), loaded) == kr::core::ReadError::None);
    CHECK(allValues(loaded, id) == before);
}
