#include "archive_helpers.hpp"
#include "unit_condition.hpp"

#include <kr/core/archive.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/group_order_gate.hpp>
#include <kr/sim/placement.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using kr::core::ReadError;
using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::Group;
using kr::sim::GroupOrder;
using kr::sim::GroupOrderContext;
using kr::sim::GroupOrderKind;
using kr::sim::HandController;
using kr::sim::InteractionStatus;
using kr::sim::MemberOrderTask;
using kr::sim::NoTask;
using kr::sim::OrderSource;
using kr::sim::PendingOrder;
using kr::sim::StayAction;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitType;
using kr::sim::WalkAction;
using kr::sim::World;
using kr::sim::test::hashOfState;
using kr::sim::test::loadState;
using kr::sim::test::saveState;

namespace {

    constexpr UnitType kSoldier{0};
    constexpr UnitType kStill{1};      // cannot walk: never reaches its slot
    constexpr std::uint64_t kSeed = 1; // a fixed match seed

    // movement.json's group section (group-orders.md Q2: CheckOrderDone every 7, Stay(50), Round(n^1.07
    // * 2.5)).
    constexpr kr::data::GroupRules kShippedGroup{.orderDoneEvery = 7,
                                                 .fightCheckEvery = 5,
                                                 .pushbackPerMember100 = 250,
                                                 .pushbackExponent100 = 107,
                                                 .turnStay = 50,
                                                 .exactAssignmentMax = 25,
                                                 .greedySwapPasses = 4};
    const kr::sim::PassabilityRules& passabilityRules() {
        static const kr::sim::PassabilityRules rules = [] {
            const auto kinds =
                kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
            REQUIRE(kinds.ok());
            const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
            return kr::sim::PassabilityRules(kinds.table, objects);
        }();
        return rules;
    }

    // `ranged` makes kSoldier a ranged group type (units.json groupType); the others have none.
    World makeWorld(std::uint16_t closestTileDepth = 256, bool ranged = false,
                    const kr::data::InteractionRules& interaction = {}) {
        kr::sim::UnitDefinitions definitions;
        for (std::uint8_t id = 0; id < 2; ++id) {
            kr::data::UnitTypeDefinition type;
            type.id = id;
            type.key = "type_" + std::to_string(id);
            if (UnitType{id} == kSoldier && ranged) {
                type.groupType = kr::data::UnitGroupType::Ranged;
            }
            definitions.types.types.push_back(type);
        }
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        definitions.stats.resize(2);
        definitions.stepTicks = {{10, 14, 7, 9}, {}};
        definitions.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
        definitions.walk.closestTileDepth = closestTileDepth;
        definitions.group = kShippedGroup;
        definitions.types.rules.feedBelow = 1485; // units.json rules (ADR-0020 F2)
        definitions.interaction = interaction;
        // combat.json's ranged ranges, for the station of a ranged group's attack.
        definitions.combat.ranged.minRange100 = 400;
        definitions.combat.ranged.maxRange100 = 1099;
        return World(Terrain(16, 16), kSeed, {}, std::move(definitions), passabilityRules());
    }

    EntityId<Group> placeGroup(World& world, Direction direction, std::uint8_t unitsPerRow,
                               const std::vector<TilePos>& tiles, std::uint8_t owner = 0) {
        std::vector<World::MemberPlacement> members;
        for (const TilePos tile : tiles) {
            members.push_back({.type = kSoldier, .tile = tile, .condition = kFedCondition});
        }
        const EntityId<Group> id = world.insertGroup(owner, direction, unitsPerRow, members);
        REQUIRE_FALSE(id.empty());
        return id;
    }

    const Group& groupOf(const World& world, EntityId<Group> id) {
        const Group* group = world.groups().get(id);
        REQUIRE(group != nullptr);
        return *group;
    }

    const Unit& unitOf(const World& world, EntityId<Unit> id) {
        const Unit* unit = world.units().get(id);
        REQUIRE(unit != nullptr);
        return *unit;
    }

    // Ticks until the group's order ends; fails after `limit` ticks.
    void tickUntilDone(World& world, EntityId<Group> id, std::uint32_t limit = 400) {
        for (std::uint32_t i = 0; i < limit && groupOf(world, id).order != GroupOrder::None; ++i) {
            world.tick();
        }
        REQUIRE(groupOf(world, id).order == GroupOrder::None);
    }

    // Every member stands idle on its formation slot, facing the group's direction.
    void checkFormed(const World& world, EntityId<Group> id) {
        const Group& group = groupOf(world, id);
        for (std::size_t i = 0; i < group.members.size(); ++i) {
            const Unit& unit = unitOf(world, group.members[i]);
            const TilePos offset =
                kr::sim::groupOffset(group.direction, static_cast<std::int32_t>(i), group.unitsPerRow);
            CHECK(unit.tile == TilePos{group.orderTile.x + offset.x, group.orderTile.y + offset.y});
            CHECK(unit.direction == group.direction);
            CHECK(std::holds_alternative<NoTask>(unit.task));
            CHECK_FALSE(unit.isStepping());
        }
    }

    std::size_t uniqueOffset(const std::vector<std::byte>& bytes, const std::vector<std::byte>& pattern) {
        const auto found = std::ranges::search(bytes, pattern);
        REQUIRE(found.begin() != bytes.end());
        REQUIRE(std::ranges::search(found.end(), bytes.end(), pattern.begin(), pattern.end()).empty());
        return static_cast<std::size_t>(found.begin() - bytes.begin());
    }

}

// T11 (movement review §12): group-orders.md Q2 step 4, 1 -> 2 (Delphi's half-to-even Round), 10 -> 29,
// 20 -> 62, 100 -> 345.
TEST_CASE("pushbackLimit is KaM Remake's Round(n^1.07 * 2.5) in fixed point", "[sim][group]") {
    CHECK(kr::sim::pushbackLimit(1, kShippedGroup) == 2);
    CHECK(kr::sim::pushbackLimit(10, kShippedGroup) == 29);
    CHECK(kr::sim::pushbackLimit(20, kShippedGroup) == 62);
    CHECK(kr::sim::pushbackLimit(100, kShippedGroup) == 345);
    for (std::uint32_t n = 1; n <= 300; ++n) {
        const double exact = std::pow(static_cast<double>(n), 1.07) * 2.5;
        CHECK(std::abs(static_cast<double>(kr::sim::pushbackLimit(n, kShippedGroup)) - exact) <= 0.5);
    }
    CHECK(kr::sim::pushbackLimit(0, kShippedGroup) == 0);
    CHECK(kr::sim::pushbackLimit(100, {}) == 0);
    kr::data::GroupRules square = kShippedGroup;
    square.pushbackExponent100 = 200;
    CHECK(kr::sim::pushbackLimit(Group::kMaxMembers, square) == 65535);
}

// T11: CheckOrderDone runs when (tick - bornTick) % 7 == 0, so a member turns to the order direction at
// most 7 ticks after it arrives, then stands for Stay(50) (group-orders.md Q2 steps 2 and 5).
TEST_CASE("A group checks its order every 7 ticks from bornTick and turns members on arrival",
          "[sim][group]") {
    const std::uint32_t born = GENERATE(0U, 3U);
    World world = makeWorld();
    for (std::uint32_t i = 0; i < born; ++i) {
        world.tick();
    }
    const EntityId<Group> id = placeGroup(world, Direction::N, 1, {{3, 3}});
    const EntityId<Unit> leader = groupOf(world, id).members[0];
    REQUIRE(world.orderGroupWalk(id, {5, 3}, Direction::S, OrderSource::Mission));
    CHECK(groupOf(world, id).orderKind == GroupOrderKind::Mission);

    std::optional<std::uint32_t> arrived;
    std::optional<std::uint32_t> turned;
    for (std::uint32_t i = 0; i < 60 && !turned; ++i) {
        world.tick();
        const Unit& unit = unitOf(world, leader);
        if (!arrived && unit.tile == TilePos{5, 3} && std::holds_alternative<StayAction>(unit.action)) {
            arrived = world.tickCount();
        }
        if (unit.direction == Direction::S) {
            turned = world.tickCount();
        }
    }
    REQUIRE(arrived);
    REQUIRE(turned);
    // Two straight steps of 10 ticks from tick born + 1, ending in the update of tick born + 21.
    CHECK(*arrived == born + 21);
    CHECK((*turned - born) % 7 == 0);
    CHECK(*turned > *arrived);
    CHECK(*turned - *arrived <= 7);
    // The turn and the end of the order fall in the same check; the stay already ran once.
    const Unit& unit = unitOf(world, leader);
    CHECK(std::get<StayAction>(unit.action) == StayAction{.ticksLeft = 49, .locked = false});
    CHECK(groupOf(world, id).order == GroupOrder::None);
    CHECK(std::holds_alternative<NoTask>(unit.task));
}

// T11: an idle member off its slot is sent back once per check until the count exceeds pushbackLimit, then
// the order ends anyway and the member turns with the rest (group-orders.md Q2 steps 3 to 5).
TEST_CASE("A group gives up on a member after pushbackLimit corrections", "[sim][group]") {
    World world = makeWorld();
    const std::array<World::MemberPlacement, 2> members{
        {{.type = kSoldier, .tile = {5, 5}, .condition = kFedCondition},
         {.type = kStill, .tile = {5, 6}, .condition = kFedCondition}}};
    const EntityId<Group> id = world.insertGroup(0, Direction::N, 1, members);
    REQUIRE_FALSE(id.empty());
    REQUIRE(world.orderGroupWalk(id, {8, 5}, Direction::S, OrderSource::Player));
    const std::uint16_t limit = kr::sim::pushbackLimit(2, kShippedGroup);
    REQUIRE(limit == 5); // Round(2^1.07 * 2.5) = Round(5.25)
    tickUntilDone(world, id);
    // Corrections in the checks of ticks 7..42; the check of tick 49 finds the limit exceeded.
    CHECK(world.tickCount() == 7 * (limit + 2U));
    CHECK(groupOf(world, id).pushbackCount == limit + 1);
    const Unit& still = unitOf(world, groupOf(world, id).members[1]);
    CHECK(still.tile == TilePos{5, 6});
    CHECK(still.direction == Direction::S);
    CHECK(std::holds_alternative<NoTask>(still.task));
}

TEST_CASE("A group marches into formation and turns it around the leader", "[sim][group]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::S, 2, {{3, 3}, {4, 3}, {3, 2}, {4, 2}});
    const EntityId<Unit> leader = groupOf(world, id).members[0];

    CHECK_FALSE(world.orderGroupWalk(id, {17, 3}, Direction::E, OrderSource::Player));
    CHECK_FALSE(world.orderGroupWalk(id, {3, -1}, Direction::E, OrderSource::Player));
    CHECK_FALSE(world.orderGroupWalk(EntityId<Group>{}, {5, 5}, Direction::E, OrderSource::Player));
    CHECK(groupOf(world, id).order == GroupOrder::None);

    REQUIRE(world.orderGroupWalk(id, {10, 10}, Direction::E, OrderSource::Player));
    CHECK(groupOf(world, id).order == GroupOrder::WalkTo);
    CHECK(groupOf(world, id).orderKind == GroupOrderKind::Player);
    CHECK(groupOf(world, id).direction == Direction::E);
    CHECK(std::get<MemberOrderTask>(unitOf(world, leader).task).orderTile == TilePos{10, 10});
    tickUntilDone(world, id);
    CHECK(groupOf(world, id).members[0] == leader);
    checkFormed(world, id);

    // A new order to the place the group already stands on changes nothing.
    const std::uint64_t formed = hashOfState(world);
    REQUIRE(world.orderGroupWalk(id, {10, 10}, std::nullopt, OrderSource::Player));
    CHECK(groupOf(world, id).order == GroupOrder::None);

    // Turned twice by 45 degrees with one more unit per row, around the same order tile; the leader stays.
    REQUIRE(world.orderGroupFormation(id, 2, 1));
    CHECK(groupOf(world, id).direction == Direction::S);
    CHECK(groupOf(world, id).unitsPerRow == 3);
    CHECK(groupOf(world, id).manualFormation);
    CHECK(groupOf(world, id).orderKind == GroupOrderKind::Halt);
    CHECK(hashOfState(world) != formed);
    for (std::uint32_t i = 0; i < 400 && groupOf(world, id).order != GroupOrder::None; ++i) {
        world.tick();
        CHECK(unitOf(world, leader).next == TilePos{10, 10});
    }
    CHECK(groupOf(world, id).orderTile == TilePos{10, 10});
    checkFormed(world, id);
}

// pathfinding.md, PathfindingShouldAvoid: a warrior with an order still to take counts as walking, so it adds
// no unit penalty (+15) to a route through it; one without an order, standing, still does. A leader of a
// 10x10 block sent to the tile right behind it walks straight through its own members.
TEST_CASE("A leader ordered behind its block walks through members with orders still to take",
          "[sim][group][pathfinder]") {
    constexpr std::int32_t kCount = 100;
    constexpr std::uint8_t kPerRow = 10;
    TilePos min{0, 0};
    TilePos max{0, 0};
    for (std::int32_t i = 0; i < kCount; ++i) {
        const TilePos offset = kr::sim::groupOffset(Direction::N, i, kPerRow);
        min = {std::min(min.x, offset.x), std::min(min.y, offset.y)};
        max = {std::max(max.x, offset.x), std::max(max.y, offset.y)};
    }
    const TilePos origin{3 - min.x, 1 - min.y};
    std::vector<TilePos> tiles;
    for (std::int32_t i = 0; i < kCount; ++i) {
        const TilePos offset = kr::sim::groupOffset(Direction::N, i, kPerRow);
        tiles.push_back({origin.x + offset.x, origin.y + offset.y});
    }
    const TilePos behind{origin.x, origin.y + max.y + 1};
    REQUIRE(behind.y < 16);
    // Every tile between the leader and `behind` holds a member.
    const auto steps = static_cast<std::size_t>(behind.y - origin.y);
    for (std::int32_t y = origin.y + 1; y < behind.y; ++y) {
        REQUIRE(std::ranges::find(tiles, TilePos{origin.x, y}) != tiles.end());
    }
    const std::vector<std::uint8_t> straight(steps, static_cast<std::uint8_t>(Direction::S));

    SECTION("a group order") {
        World world = makeWorld();
        const EntityId<Group> id = placeGroup(world, Direction::N, kPerRow, tiles);
        const EntityId<Unit> leader = groupOf(world, id).members[0];
        REQUIRE(world.orderGroupWalk(id, behind, Direction::N, OrderSource::Player));
        world.tick();
        const auto* walk = std::get_if<WalkAction>(&unitOf(world, leader).action);
        REQUIRE(walk != nullptr);
        CHECK(walk->route == straight);
    }
    SECTION("members without an order") {
        World world = makeWorld();
        const EntityId<Group> id = placeGroup(world, Direction::N, kPerRow, tiles);
        const EntityId<Unit> leader = groupOf(world, id).members[0];
        REQUIRE(world.walkUnitTo(leader, {.target = behind, .distance100 = 0}));
        const auto* walk = std::get_if<WalkAction>(&unitOf(world, leader).action);
        REQUIRE(walk != nullptr);
        CHECK(walk->route != straight);
    }
}

// group-orders.md Q1: a slot off the map is not exact, so its member walks to the closest free tile and the
// order counts as done once it stops.
TEST_CASE("A formation turned off the map sends members to the closest free tile", "[sim][group]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::N, 1, {{8, 0}, {8, 1}});
    const EntityId<Unit> leader = groupOf(world, id).members[0];
    const EntityId<Unit> member = groupOf(world, id).members[1];

    // Row changes clamp to 1..members and turns wrap; only the last order counts.
    REQUIRE(world.orderGroupFormation(id, -9, -100));
    CHECK(groupOf(world, id).direction == Direction::NW);
    CHECK(groupOf(world, id).unitsPerRow == 1);
    REQUIRE(world.orderGroupFormation(id, 0, 100));
    CHECK(groupOf(world, id).unitsPerRow == 2);
    REQUIRE(world.orderGroupFormation(id, 5, -1));
    CHECK(groupOf(world, id).direction == Direction::S);

    // Facing south from the top edge, the member's slot behind the leader is off the map.
    const auto& order = std::get<MemberOrderTask>(unitOf(world, member).task);
    CHECK(order.orderTile == TilePos{8, -1});
    CHECK_FALSE(order.exact);
    tickUntilDone(world, id);
    CHECK(unitOf(world, leader).tile == TilePos{8, 0});
    const Unit& moved = unitOf(world, member);
    CHECK(moved.tile.y == 0);
    CHECK((moved.tile.x == 7 || moved.tile.x == 9));
    CHECK(moved.direction == Direction::S);
}

// group-orders.md Q1, Q3: KaM Remake's map runs 1..MapX, so an order to the vertex column past the last
// tile is given. No slot there is a tile: each member walks to the first free tile of the spiral around its
// slot, (15, 9) around (16, 8) and (15, 10) around (17, 8), and the order ends once they stop.
TEST_CASE("An order to the last vertex column sends members to the closest free tiles", "[sim][group]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::N, 1, {{4, 9}, {4, 10}});
    const EntityId<Unit> leader = groupOf(world, id).members[0];
    const EntityId<Unit> member = groupOf(world, id).members[1];
    REQUIRE(world.orderGroupWalk(id, {16, 8}, Direction::W, OrderSource::Mission));
    CHECK(groupOf(world, id).orderTile == TilePos{16, 8});
    CHECK_FALSE(std::get<MemberOrderTask>(unitOf(world, leader).task).exact);
    CHECK(std::get<MemberOrderTask>(unitOf(world, member).task).orderTile == TilePos{17, 8});
    CHECK_FALSE(std::get<MemberOrderTask>(unitOf(world, member).task).exact);

    // The order point on the vertex column survives a save.
    World loaded = makeWorld();
    REQUIRE(loadState(saveState(world), loaded) == ReadError::None);
    CHECK(hashOfState(loaded) == hashOfState(world));

    tickUntilDone(world, id);
    CHECK(unitOf(world, leader).tile == TilePos{15, 9});
    CHECK(unitOf(world, member).tile == TilePos{15, 10});
    for (const EntityId<Unit> unit : {leader, member}) {
        CHECK(unitOf(world, unit).direction == Direction::W);
        CHECK(std::holds_alternative<NoTask>(unitOf(world, unit).task));
        CHECK_FALSE(unitOf(world, unit).isStepping());
    }
}

// T11: Halt is a walk to the leader's next tile in the current direction (group-orders.md Q2).
TEST_CASE("Halt forms the group around the leader's next tile", "[sim][group]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::S, 3, {{2, 8}, {1, 8}, {3, 8}});
    const EntityId<Unit> leader = groupOf(world, id).members[0];
    REQUIRE(world.orderGroupWalk(id, {13, 8}, Direction::E, OrderSource::Player));
    for (std::uint32_t i = 0; i < 25; ++i) {
        world.tick();
    }
    const TilePos next = unitOf(world, leader).next;
    REQUIRE(unitOf(world, leader).isStepping());
    REQUIRE(world.orderGroupHalt(id));
    CHECK(groupOf(world, id).orderTile == next);
    CHECK(groupOf(world, id).orderKind == GroupOrderKind::Halt);
    CHECK(groupOf(world, id).direction == Direction::E);
    tickUntilDone(world, id);
    CHECK(unitOf(world, leader).tile == next);
    checkFormed(world, id);

    // A standing group halts on its last order tile, where it already is.
    REQUIRE(world.orderGroupHalt(id));
    CHECK(groupOf(world, id).orderTile == next);
    CHECK(groupOf(world, id).order == GroupOrder::None);
    CHECK_FALSE(world.orderGroupHalt(EntityId<Group>{}));
}

// group-orders.md Q2 (TakeNextOrder, W:901-911): a new order only redirects a member's walk, so the step in
// progress runs on and the member never stands between the two orders.
TEST_CASE("A new order redirects a walking member without stopping it", "[sim][group]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::E, 1, {{3, 8}});
    const EntityId<Unit> leader = groupOf(world, id).members[0];
    REQUIRE(world.orderGroupWalk(id, {12, 8}, Direction::E, OrderSource::Player));
    for (std::uint32_t i = 0; i < 15; ++i) {
        world.tick();
    }
    // Half way through the second straight step, (4, 8) -> (5, 8).
    REQUIRE(unitOf(world, leader).tile == TilePos{4, 8});
    REQUIRE(unitOf(world, leader).next == TilePos{5, 8});
    const std::uint16_t step = unitOf(world, leader).step;

    REQUIRE(world.orderGroupWalk(id, {5, 12}, Direction::S, OrderSource::Player));
    world.tick();
    CHECK(unitOf(world, leader).next == TilePos{5, 8});
    CHECK(unitOf(world, leader).step == step + 1);
    while (world.tickCount() < 100 && unitOf(world, leader).tile != TilePos{5, 12}) {
        CHECK(std::holds_alternative<WalkAction>(unitOf(world, leader).action));
        world.tick();
    }
    // The step ends in tick 20 and four straight steps of 10 follow, processed on arrival in tick 61.
    CHECK(world.tickCount() == 61);
    CHECK(std::holds_alternative<StayAction>(unitOf(world, leader).action));
    tickUntilDone(world, id);
    checkFormed(world, id);
}

// unit-walk.md "Nowy rozkaz w trakcie kroku" (KaM Remake ChangeWalkTo, CheckForNewDestination): the walk
// keeps its step and its goal until its next node, then plans from there and starts the first step to the
// new goal in the tick it arrives.
TEST_CASE("A redirected member finishes its step and turns on the node", "[sim][group]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::E, 1, {{3, 8}});
    const EntityId<Unit> leader = groupOf(world, id).members[0];
    REQUIRE(world.orderGroupWalk(id, {12, 8}, Direction::E, OrderSource::Player));
    for (std::uint32_t i = 0; i < 15; ++i) {
        world.tick();
    }
    REQUIRE(unitOf(world, leader).tile == TilePos{4, 8});
    REQUIRE(unitOf(world, leader).next == TilePos{5, 8});

    REQUIRE(world.orderGroupWalk(id, {5, 12}, Direction::S, OrderSource::Player));
    world.tick();
    const auto& redirected = std::get<WalkAction>(unitOf(world, leader).action);
    CHECK(redirected.target == TilePos{12, 8});
    CHECK(redirected.newTarget == TilePos{5, 12});
    CHECK(redirected.newDistance100 == 0);
    while (unitOf(world, leader).tile != TilePos{5, 8}) {
        REQUIRE(world.tickCount() < 30);
        CHECK(unitOf(world, leader).direction == Direction::E);
        world.tick();
    }
    // The step ends in tick 20 and its arrival is processed in tick 21, as in the test above.
    CHECK(world.tickCount() == 21);
    const Unit& unit = unitOf(world, leader);
    CHECK(unit.next == TilePos{5, 9});
    CHECK(unit.direction == Direction::S);
    CHECK(unit.step == 1);
    const auto& walk = std::get<WalkAction>(unit.action);
    CHECK(walk.target == TilePos{5, 12});
    CHECK(walk.newDistance100 == WalkAction::kNoGoal);
}

// KaM Remake ChangeWalkTo makes a pushed walk an ordinary one: the member finishes its pushed step and
// takes the order on the tile it was pushed to, in the tick it arrives there.
TEST_CASE("A pushed member takes a new order on the tile it is pushed to", "[sim][group]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::S, 1, {{5, 8}});
    const EntityId<Unit> member = groupOf(world, id).members[0];
    const EntityId<Unit> pusher = world.insertUnit(kSoldier, 1, {4, 8}, Direction::E, kFedCondition);
    REQUIRE_FALSE(pusher.empty());
    const std::array east{Direction::E};
    REQUIRE(world.walkUnit(pusher, east));
    for (std::uint32_t i = 0; i < 10 && !unitOf(world, member).isStepping(); ++i) {
        world.tick();
    }
    REQUIRE(unitOf(world, member).isStepping());
    REQUIRE(std::get<WalkAction>(unitOf(world, member).action).status == InteractionStatus::Pushed);
    const TilePos aside = unitOf(world, member).next;

    REQUIRE(world.orderGroupWalk(id, {5, 12}, Direction::S, OrderSource::Player));
    world.tick();
    const auto& pushed = std::get<WalkAction>(unitOf(world, member).action);
    CHECK(pushed.status == InteractionStatus::None);
    CHECK(pushed.target == aside);
    CHECK(pushed.newTarget == TilePos{5, 12});
    CHECK(unitOf(world, member).next == aside);
    while (unitOf(world, member).tile != aside) {
        REQUIRE(world.tickCount() < 40);
        world.tick();
    }
    CHECK(unitOf(world, member).isStepping());
    CHECK(std::get<WalkAction>(unitOf(world, member).action).target == TilePos{5, 12});
    tickUntilDone(world, id);
    CHECK(unitOf(world, member).tile == TilePos{5, 12});
}

TEST_CASE("A pending goal survives a save and plays on to the same state hash", "[sim][group]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::E, 1, {{3, 8}});
    const EntityId<Unit> leader = groupOf(world, id).members[0];
    REQUIRE(world.orderGroupWalk(id, {12, 8}, Direction::E, OrderSource::Player));
    for (std::uint32_t i = 0; i < 15; ++i) {
        world.tick();
    }
    REQUIRE(world.orderGroupWalk(id, {5, 12}, Direction::S, OrderSource::Player));
    world.tick();
    REQUIRE(std::get<WalkAction>(unitOf(world, leader).action).newDistance100 == 0);

    World loaded = makeWorld();
    REQUIRE(loadState(saveState(world), loaded) == ReadError::None);
    CHECK(unitOf(loaded, leader).action == unitOf(world, leader).action);
    CHECK(hashOfState(loaded) == hashOfState(world));
    for (std::uint32_t i = 0; i < 60; ++i) {
        world.tick();
        loaded.tick();
        REQUIRE(hashOfState(loaded) == hashOfState(world));
    }
    CHECK(unitOf(loaded, leader).tile == TilePos{5, 12});
}

// KaM Remake ChangeWalkTo keeps one pending goal (fNewWalkTo): the newest order replaces an older one that
// the walk has not planned yet.
TEST_CASE("A second order while a goal is pending replaces it", "[sim][group]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::E, 1, {{3, 8}});
    const EntityId<Unit> leader = groupOf(world, id).members[0];
    REQUIRE(world.orderGroupWalk(id, {12, 8}, Direction::E, OrderSource::Player));
    for (std::uint32_t i = 0; i < 15; ++i) {
        world.tick();
    }
    REQUIRE(world.orderGroupWalk(id, {5, 12}, Direction::S, OrderSource::Player));
    world.tick();
    REQUIRE(std::get<WalkAction>(unitOf(world, leader).action).newTarget == TilePos{5, 12});
    REQUIRE(world.orderGroupWalk(id, {9, 4}, Direction::N, OrderSource::Player));
    world.tick();
    CHECK(std::get<WalkAction>(unitOf(world, leader).action).newTarget == TilePos{9, 4});
    tickUntilDone(world, id);
    CHECK(unitOf(world, leader).tile == TilePos{9, 4});
    CHECK(unitOf(world, leader).direction == Direction::N);
}

// unit-walk.md "Kiedy przeliczana trasa": a re-plan from the node without a route ends the walk on that
// node; the group's order check then sends the member again, to the closest tile it can reach.
TEST_CASE("A redirect without a route ends the walk on the node", "[sim][group]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::E, 1, {{3, 8}});
    const EntityId<Unit> leader = groupOf(world, id).members[0];
    REQUIRE(world.orderGroupWalk(id, {12, 8}, Direction::E, OrderSource::Player));
    for (std::uint32_t i = 0; i < 15; ++i) {
        world.tick();
    }
    REQUIRE(unitOf(world, leader).next == TilePos{5, 8});
    REQUIRE(world.orderGroupWalk(id, {5, 12}, Direction::S, OrderSource::Player));
    // The goal is walled in by the time the walk plans from the node.
    for (const TilePos vertex : {TilePos{5, 12}, TilePos{6, 12}, TilePos{5, 13}, TilePos{6, 13}}) {
        world.enqueue(
            kr::sim::SetVertexKind{.x = vertex.x, .y = vertex.y, .kind = kr::sim::TerrainKind::Abyss});
    }
    tickUntilDone(world, id);
    const Unit& unit = unitOf(world, leader);
    CHECK(unit.tile != TilePos{5, 12});
    CHECK(unit.tile.y > 8); // the group's order check sent it on towards the walled slot, as far as it goes
    CHECK(std::holds_alternative<StayAction>(unit.action));
    CHECK_FALSE(unit.isStepping());
}

TEST_CASE("A mid-walk redirect replays to the same state hash", "[sim][group]") {
    const auto play = [] {
        World world = makeWorld();
        const EntityId<Group> id = placeGroup(world, Direction::E, 2, {{3, 8}, {3, 7}, {3, 9}, {2, 8}});
        std::vector<std::uint64_t> hashes;
        REQUIRE(world.orderGroupWalk(id, {12, 8}, Direction::E, OrderSource::Player));
        for (std::uint32_t i = 0; i < 200; ++i) {
            if (i == 15 || i == 16) {
                REQUIRE(world.orderGroupWalk(id, {i == 15 ? 5 : 10, 12}, Direction::S, OrderSource::Player));
            }
            world.tick();
            hashes.push_back(hashOfState(world));
        }
        return hashes;
    };
    CHECK(play() == play());
}

// group-orders.md Q1: a slot off the map is not exact, so a walking member heads for the closest free tile;
// with a one-tile search there is none, so its target is the tile it steps onto and it stops there.
TEST_CASE("A walking member with nowhere to go stops on its next node", "[sim][group]") {
    World world = makeWorld(1);
    const EntityId<Group> id = placeGroup(world, Direction::S, 1, {{5, 8}, {5, 7}});
    const EntityId<Unit> leader = groupOf(world, id).members[0];
    const EntityId<Unit> member = groupOf(world, id).members[1];
    REQUIRE(world.orderGroupWalk(id, {10, 8}, Direction::S, OrderSource::Player));
    for (std::uint32_t i = 0; i < 15; ++i) {
        world.tick();
    }
    REQUIRE(unitOf(world, member).tile == TilePos{6, 7});
    REQUIRE(unitOf(world, member).next == TilePos{7, 7});

    // Facing west from the right edge, the member's slot behind the leader is off the map.
    REQUIRE(world.orderGroupWalk(id, {15, 8}, Direction::W, OrderSource::Player));
    const auto& order = std::get<MemberOrderTask>(unitOf(world, member).task);
    CHECK(order.orderTile == TilePos{16, 8});
    CHECK_FALSE(order.exact);
    tickUntilDone(world, id);
    CHECK(unitOf(world, leader).tile == TilePos{15, 8});
    CHECK(unitOf(world, member).tile == TilePos{7, 7});
    CHECK_FALSE(unitOf(world, member).isStepping());
    CHECK(unitOf(world, member).direction == Direction::W);
}

// group-orders.md Q1 (HungarianReorderMembers, U:2091-2106): slots go by each member's Position, the tile it
// counts as standing on, not the tile its step leads to. A is in the first half of a step (5, 5) -> (6, 5)
// and B stands on (6, 6); the slots are (4, 4) and (6, 4). From (5, 5) the costs are 199 + 400 = 599
// against 199 + 795 = 994, so A takes (4, 4); from (6, 5) they would be 981 against 895, the other way.
TEST_CASE("A reorder assigns a stepping member from the tile it counts as standing on", "[sim][group]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::N, 3, {{5, 4}, {5, 5}, {6, 6}});
    const EntityId<Unit> a = groupOf(world, id).members[1];
    const EntityId<Unit> b = groupOf(world, id).members[2];
    const std::array east{Direction::E};
    REQUIRE(world.walkUnit(a, east));
    world.tick();
    REQUIRE(unitOf(world, a).next == TilePos{6, 5});
    REQUIRE(unitOf(world, a).logicalTile() == TilePos{5, 5});

    REQUIRE(world.orderGroupWalk(id, {5, 4}, Direction::N, OrderSource::Player));
    CHECK(groupOf(world, id).members[1] == a);
    CHECK(groupOf(world, id).members[2] == b);
    CHECK(std::get<MemberOrderTask>(unitOf(world, a).task).orderTile == TilePos{4, 4});
    CHECK(std::get<MemberOrderTask>(unitOf(world, b).task).orderTile == TilePos{6, 4});
    tickUntilDone(world, id);
    checkFormed(world, id);
}

TEST_CASE("Group orders replay to the same state hash and survive a save", "[sim][group]") {
    const auto play = [](World& world, std::vector<std::uint64_t>& hashes) {
        const EntityId<Group> id =
            placeGroup(world, Direction::N, 3, {{4, 4}, {3, 4}, {5, 4}, {4, 5}, {3, 5}, {5, 5}});
        REQUIRE(world.orderGroupWalk(id, {11, 9}, Direction::W, OrderSource::Ai));
        for (std::uint32_t i = 0; i < 300; ++i) {
            if (i == 30) {
                REQUIRE(world.orderGroupFormation(id, 1, -1));
            }
            if (i == 45) {
                REQUIRE(world.orderGroupHalt(id));
            }
            if (i == 60) {
                REQUIRE(world.orderGroupWalk(id, {2, 12}, std::nullopt, OrderSource::Player));
            }
            world.tick();
            hashes.push_back(hashOfState(world));
        }
        return id;
    };
    World first = makeWorld();
    World second = makeWorld();
    std::vector<std::uint64_t> firstHashes;
    std::vector<std::uint64_t> secondHashes;
    const EntityId<Group> id = play(first, firstHashes);
    play(second, secondHashes);
    CHECK(firstHashes == secondHashes);
    CHECK(groupOf(first, id).order == GroupOrder::None);

    // Saved during a march, the order state loads back and plays on identically. The members march side
    // by side, since blocked walkers wait without bound until the interactions (ADR-0009 pkt 3).
    World marching = makeWorld();
    const EntityId<Group> group = placeGroup(marching, Direction::E, 3, {{3, 8}, {3, 7}, {3, 9}});
    REQUIRE(marching.orderGroupWalk(group, {11, 8}, Direction::E, OrderSource::Player));
    for (std::uint32_t i = 0; i < 12; ++i) {
        marching.tick();
    }
    World loaded = makeWorld();
    REQUIRE(loadState(saveState(marching), loaded) == ReadError::None);
    for (std::uint32_t i = 0; i < 250; ++i) {
        marching.tick();
        loaded.tick();
        REQUIRE(hashOfState(loaded) == hashOfState(marching));
    }
    tickUntilDone(loaded, group, 0);
}

TEST_CASE("A load rejects group order state the orders cannot produce", "[sim][group]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::S, 1, {{4, 4}, {4, 3}});
    const EntityId<Unit> loner = world.insertUnit(kSoldier, 1, {9, 9}, Direction::S, kFedCondition);
    REQUIRE_FALSE(loner.empty());
    const auto bytes = saveState(world);

    SECTION("order tile outside the map") {
        Group group = groupOf(world, id);
        const auto record = saveState(group);
        group.orderTile = {-1, 4};
        const auto broken = saveState(group);
        auto changed = bytes;
        std::ranges::copy(broken, changed.begin() + static_cast<std::ptrdiff_t>(uniqueOffset(bytes, record)));
        World target = makeWorld();
        CHECK(loadState(changed, target) == ReadError::InvalidValue);
    }
    SECTION("member order on a unit outside any group") {
        Unit unit = unitOf(world, loner);
        const auto record = saveState(unit);
        unit.task = MemberOrderTask{};
        const auto broken = saveState(unit);
        auto changed = bytes;
        const auto at = static_cast<std::ptrdiff_t>(uniqueOffset(bytes, record));
        changed.erase(changed.begin() + at,
                      changed.begin() + at + static_cast<std::ptrdiff_t>(record.size()));
        changed.insert(changed.begin() + at, broken.begin(), broken.end());
        World target = makeWorld();
        CHECK(loadState(changed, target) == ReadError::InvalidValue);
    }
}

// Movement review §8.1, §9.3: an order command runs only from the group's owner, with the source of the
// hand's controller; any other changes nothing.
TEST_CASE("A group order command runs only from the hand that owns the group", "[sim][group][command]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::S, 2, {{3, 3}, {4, 3}});
    world.setHandController(0, kr::sim::HandController::Ai);
    const Group before = groupOf(world, id);

    const kr::sim::OrderGroupWalk walk{.group = id, .tile = {10, 10}, .direction = Direction::E};
    world.enqueue(walk);    // no hand
    world.enqueue(1, walk); // not the owner
    world.tick();
    CHECK(groupOf(world, id) == before);

    world.enqueue(0, walk);
    world.tick();
    CHECK(groupOf(world, id).order == GroupOrder::WalkTo);
    CHECK(groupOf(world, id).orderKind == GroupOrderKind::Ai);
    CHECK(groupOf(world, id).orderTile == TilePos{10, 10});
    CHECK(groupOf(world, id).direction == Direction::E);
}

namespace {

    // Abyss on the vertex rectangle [x0, x1] x [y0, y1], applied by one tick.
    void abyss(World& world, std::int32_t x0, std::int32_t y0, std::int32_t x1, std::int32_t y1) {
        for (std::int32_t y = y0; y <= y1; ++y) {
            for (std::int32_t x = x0; x <= x1; ++x) {
                world.enqueue(kr::sim::SetVertexKind{.x = x, .y = y, .kind = kr::sim::TerrainKind::Abyss});
            }
        }
        world.tick();
    }

}

// ADR-0010 pkt 10, group-orders.md Q3 (CanWalkTo(target, 0)): the target is a tile of the map.
TEST_CASE("canGroupWalkTo is false for a target off the map", "[sim][group]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::S, 1, {{3, 3}});
    CHECK(world.canGroupWalkTo(id, {15, 15}));
    CHECK_FALSE(world.canGroupWalkTo(id, {-1, 3}));
    CHECK_FALSE(world.canGroupWalkTo(id, {3, -1}));
    CHECK_FALSE(world.canGroupWalkTo(id, {16, 3})); // a vertex orderGroupWalk takes, not a tile
    CHECK_FALSE(world.canGroupWalkTo(id, {3, 16}));
}

TEST_CASE("canGroupWalkTo is false for an impassable target", "[sim][group]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::S, 1, {{3, 3}});
    abyss(world, 8, 8, 9, 9);
    REQUIRE_FALSE(world.passability().passable(8, 8, kr::sim::Passability::Walk));
    CHECK_FALSE(world.canGroupWalkTo(id, {8, 8}));
    CHECK(world.canGroupWalkTo(id, {12, 12}));
}

TEST_CASE("canGroupWalkTo is false for a target in another WalkConnect area", "[sim][group]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::S, 1, {{3, 8}});
    abyss(world, 8, 0, 9, 16); // a wall across the map
    REQUIRE(world.passability().passable(12, 8, kr::sim::Passability::Walk));
    CHECK_FALSE(world.canGroupWalkTo(id, {12, 8}));
    CHECK(world.canGroupWalkTo(id, {5, 12}));
}

TEST_CASE("canGroupWalkTo ignores units on the target and changes nothing", "[sim][group]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::S, 2, {{3, 3}, {4, 3}});
    static_cast<void>(placeGroup(world, Direction::S, 1, {{10, 10}}));              // an ally
    static_cast<void>(placeGroup(world, Direction::S, 1, {{12, 12}}, /*owner=*/1)); // an enemy
    const std::uint64_t before = hashOfState(world);
    CHECK(world.canGroupWalkTo(id, {10, 10}));
    CHECK(world.canGroupWalkTo(id, {12, 12}));
    CHECK(world.canGroupWalkTo(id, {4, 3})); // its own member
    CHECK(world.canGroupWalkTo(id, {3, 3})); // the leader's tile
    CHECK(hashOfState(world) == before);
    CHECK(world.orderGroupWalk(id, {10, 10}, std::nullopt, OrderSource::Player));
}

// KaM Remake RouteCanBeMade: the source tile has to be passable too.
TEST_CASE("canGroupWalkTo is false while the leader stands on an impassable tile", "[sim][group]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::S, 1, {{3, 3}});
    abyss(world, 3, 3, 4, 4);
    REQUIRE_FALSE(world.passability().passable(3, 3, kr::sim::Passability::Walk));
    CHECK_FALSE(world.canGroupWalkTo(id, {12, 12}));
    CHECK_FALSE(world.canGroupWalkTo(id, {3, 3}));
}

// KaM Remake compares raw WalkConnect ids, and every single-tile island has none (kNoArea).
TEST_CASE("canGroupWalkTo is true between two single-tile islands", "[sim][group]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::S, 1, {{2, 2}});
    for (std::int32_t y = 0; y <= 16; ++y) {
        for (std::int32_t x = 0; x <= 16; ++x) {
            const bool island =
                (x >= 2 && x <= 3 && y >= 2 && y <= 3) || (x >= 12 && x <= 13 && y >= 12 && y <= 13);
            if (!island) {
                world.enqueue(kr::sim::SetVertexKind{.x = x, .y = y, .kind = kr::sim::TerrainKind::Abyss});
            }
        }
    }
    world.tick();
    for (const TilePos tile : {TilePos{2, 2}, TilePos{12, 12}}) {
        REQUIRE(world.passability().passable(tile.x, tile.y, kr::sim::Passability::Walk));
        REQUIRE(world.passability().walkConnectAt(tile.x, tile.y, kr::sim::Passability::Walk) ==
                kr::sim::kNoArea);
    }
    CHECK(world.canGroupWalkTo(id, {12, 12}));
    CHECK(world.canGroupWalkTo(id, {2, 2}));
}

TEST_CASE("canGroupWalkTo is false for a group that does not exist", "[sim][group]") {
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::S, 1, {{3, 3}});
    CHECK_FALSE(world.canGroupWalkTo(EntityId<Group>{}, {5, 5}));
    CHECK_FALSE(
        world.canGroupWalkTo(EntityId<Group>{.slot = id.slot, .generation = id.generation + 1}, {5, 5}));
    CHECK_FALSE(world.canGroupWalkTo(EntityId<Group>{.slot = id.slot + 1, .generation = 1}, {5, 5}));
}

// T15 (movement review §8.1): Player (ranged or not in a fight) and not blocked; Ai and Script: ranged or
// not in a fight; Mission always.
TEST_CASE("The order gate follows the Remake rule for every source and context", "[sim][group][gate]") {
    const bool ranged = GENERATE(false, true);
    const bool inFight = GENERATE(false, true);
    const bool blocked = GENERATE(false, true);
    const GroupOrderContext context{.ranged = ranged, .inFight = inFight, .blockPlayerOrders = blocked};
    const bool mayLeaveFight = ranged || !inFight;
    CHECK(kr::sim::acceptsGroupOrder(context, OrderSource::Player) == (mayLeaveFight && !blocked));
    CHECK(kr::sim::acceptsGroupOrder(context, OrderSource::Ai) == mayLeaveFight);
    CHECK(kr::sim::acceptsGroupOrder(context, OrderSource::Script) == mayLeaveFight);
    CHECK(kr::sim::acceptsGroupOrder(context, OrderSource::Mission));
}

TEST_CASE("Melee in a fight refuses orders and archers take them", "[sim][group][gate]") {
    const GroupOrderContext melee{.ranged = false, .inFight = true};
    const GroupOrderContext archers{.ranged = true, .inFight = true};
    CHECK_FALSE(kr::sim::acceptsGroupOrder(melee, OrderSource::Player));
    CHECK_FALSE(kr::sim::acceptsGroupOrder(melee, OrderSource::Script));
    CHECK(kr::sim::acceptsGroupOrder(melee, OrderSource::Mission));
    CHECK(kr::sim::acceptsGroupOrder(archers, OrderSource::Player));
    CHECK(kr::sim::acceptsGroupOrder(archers, OrderSource::Script));
    CHECK_FALSE(kr::sim::acceptsGroupOrder({.blockPlayerOrders = true}, OrderSource::Player));
    CHECK(kr::sim::acceptsGroupOrder({.blockPlayerOrders = true}, OrderSource::Ai));
}

TEST_CASE("A group's order context reports ranged only for a ranged group type", "[sim][group][gate]") {
    World archers = makeWorld(256, true);
    const EntityId<Group> ranged = placeGroup(archers, Direction::N, 1, {{3, 3}});
    CHECK(archers.groupOrderContext(ranged).ranged);
    CHECK_FALSE(archers.groupOrderContext(ranged).inFight);

    World melee = makeWorld();
    const EntityId<Group> id = placeGroup(melee, Direction::N, 1, {{3, 3}});
    CHECK_FALSE(melee.groupOrderContext(id).ranged);
    CHECK_FALSE(melee.groupOrderContext(EntityId<Group>{}).ranged);
}

// Movement review §9.3: the order source comes from the hand's controller; the command takes effect with
// the tick it is enqueued for.
TEST_CASE("Group order commands of the owner hand take effect after the tick", "[sim][group][command]") {
    const HandController controller = GENERATE(HandController::Human, HandController::Ai);
    const GroupOrderKind kind =
        controller == HandController::Ai ? GroupOrderKind::Ai : GroupOrderKind::Player;
    World world = makeWorld();
    const EntityId<Group> id = placeGroup(world, Direction::S, 2, {{3, 3}, {4, 3}, {3, 2}, {4, 2}});
    world.setHandController(0, controller);
    CHECK(world.handController(0) == controller);

    world.enqueue(0, kr::sim::OrderGroupWalk{.group = id, .tile = {10, 10}, .direction = Direction::E});
    CHECK(groupOf(world, id).order == GroupOrder::None);
    world.tick();
    CHECK(groupOf(world, id).order == GroupOrder::WalkTo);
    CHECK(groupOf(world, id).orderKind == kind);
    CHECK(groupOf(world, id).orderTile == TilePos{10, 10});
    CHECK(groupOf(world, id).direction == Direction::E);

    for (std::uint32_t i = 0; i < 20; ++i) {
        world.tick();
    }
    world.enqueue(0, kr::sim::OrderGroupHalt{.group = id});
    world.tick();
    CHECK(groupOf(world, id).orderKind == GroupOrderKind::Halt);

    world.enqueue(0, kr::sim::OrderGroupFormation{.group = id, .turnSteps = 2, .rowDelta = 1});
    world.tick();
    CHECK(groupOf(world, id).direction == Direction::S);
    CHECK(groupOf(world, id).unitsPerRow == 3);
    CHECK(groupOf(world, id).manualFormation);
}

// An invalid command changes nothing: the state hash equals that of a world that got no command.
TEST_CASE("A group order command from the wrong hand, no hand, a missing group or off the map is ignored",
          "[sim][group][command]") {
    using Build = std::function<kr::sim::Command(EntityId<Group>)>;
    const EntityId<Group> missing{.slot = 9, .generation = 1};
    const auto hashAfter = [](const std::optional<Build>& build, std::optional<std::uint8_t> hand) {
        World world = makeWorld();
        const EntityId<Group> id = placeGroup(world, Direction::S, 2, {{3, 3}, {4, 3}, {3, 2}, {4, 2}});
        REQUIRE(world.orderGroupWalk(id, {10, 10}, Direction::E, OrderSource::Mission));
        for (std::uint32_t i = 0; i < 20; ++i) {
            world.tick();
        }
        if (build && hand) {
            world.enqueue(*hand, (*build)(id));
        } else if (build) {
            world.enqueue((*build)(id));
        }
        world.tick();
        return hashOfState(world);
    };
    const std::uint64_t untouched = hashAfter(std::nullopt, std::nullopt);

    const std::vector<std::pair<std::string, Build>> commands{
        {"walk",
         [](EntityId<Group> id) {
             return kr::sim::OrderGroupWalk{.group = id, .tile = {2, 12}, .direction = std::nullopt};
         }},
        {"halt", [](EntityId<Group> id) { return kr::sim::OrderGroupHalt{.group = id}; }},
        {"formation",
         [](EntityId<Group> id) { return kr::sim::OrderGroupFormation{.group = id, .turnSteps = 3}; }},
    };
    for (const auto& [name, build] : commands) {
        CAPTURE(name);
        CHECK(hashAfter(build, 0) != untouched); // the owner's command is not a no-op
        CHECK(hashAfter(build, 1) == untouched);
        CHECK(hashAfter(build, std::nullopt) == untouched);
        CHECK(hashAfter([&](EntityId<Group>) { return build(missing); }, 0) == untouched);
    }
    const Build offMap = [](EntityId<Group> id) {
        return kr::sim::OrderGroupWalk{.group = id, .tile = {17, 3}, .direction = Direction::W};
    };
    CHECK(hashAfter(offMap, 0) == untouched);
}

TEST_CASE("Hand controllers are saved and part of the state hash", "[sim][group][command]") {
    World world = makeWorld();
    const std::uint64_t humans = hashOfState(world);
    world.setHandController(1, HandController::Ai);
    CHECK(hashOfState(world) != humans);

    World loaded = makeWorld();
    REQUIRE(loadState(saveState(world), loaded) == ReadError::None);
    CHECK(loaded.handController(1) == HandController::Ai);
    CHECK(loaded.handController(0) == HandController::Human);
    CHECK(hashOfState(loaded) == hashOfState(world));
}

namespace {

    struct CompetingRun {
        std::vector<std::uint64_t> hashes;
        std::vector<TilePos> positions; // tile and next of every unit, every tick
    };

    // Two mirrored three-unit groups ordered to the same vertex by two hands: the groups differ only by the
    // owner index, so the outcome must depend on where they stand, not on which hand has the lower index.
    CompetingRun playCompeting(std::uint8_t handA, std::uint8_t handB) {
        World world = makeWorld();
        const EntityId<Group> a = placeGroup(world, Direction::E, 3, {{3, 8}, {3, 7}, {3, 9}}, handA);
        const EntityId<Group> b = placeGroup(world, Direction::W, 3, {{13, 8}, {13, 7}, {13, 9}}, handB);
        world.enqueue(handA, kr::sim::OrderGroupWalk{.group = a, .tile = {8, 8}, .direction = Direction::E});
        world.enqueue(handB, kr::sim::OrderGroupWalk{.group = b, .tile = {8, 8}, .direction = Direction::W});
        CompetingRun run;
        for (std::uint32_t i = 0; i < 300; ++i) {
            world.tick();
            run.hashes.push_back(hashOfState(world));
            for (const EntityId<Group> group : {a, b}) {
                for (const EntityId<Unit> member : groupOf(world, group).members) {
                    run.positions.push_back(unitOf(world, member).tile);
                    run.positions.push_back(unitOf(world, member).next);
                }
            }
        }
        return run;
    }

}

// T16 (movement review §12, H1): the same scenario twice gives the same hash every tick, and swapping the
// hand indices of two competing groups gives the lower hand no advantage.
TEST_CASE("Commands replay identically and the lower hand index gets no advantage", "[sim][group][command]") {
    const CompetingRun first = playCompeting(0, 1);
    const CompetingRun again = playCompeting(0, 1);
    CHECK(first.hashes == again.hashes);
    // Both groups came to the contested vertex, so the swap below compares a real competition.
    for (std::size_t i = first.positions.size() - 12; i < first.positions.size(); ++i) {
        CHECK(std::abs(first.positions[i].x - 8) <= 3);
    }

    const CompetingRun swapped = playCompeting(1, 0);
    CHECK(first.positions.size() == swapped.positions.size());
    const auto mismatch = std::ranges::mismatch(first.positions, swapped.positions);
    INFO("first differing position entry: " << (mismatch.in1 - first.positions.begin()));
    CHECK(first.positions == swapped.positions);
}

TEST_CASE("A group following a walking target gives the same state for the same commands (ADR-0011 pkt 12)",
          "[sim][group]") {
    const auto run = [] {
        World world = makeWorld();
        const EntityId<Group> id = placeGroup(world, Direction::N, 3, {{2, 13}, {3, 13}, {4, 13}});
        const EntityId<Unit> enemy = world.insertUnit(kSoldier, 1, {2, 2}, Direction::E, kFedCondition);
        REQUIRE_FALSE(enemy.empty());
        REQUIRE(world.walkUnitTo(enemy, {.target = {14, 2}, .distance100 = 0}));
        world.tick();
        REQUIRE(world.orderGroupAttackUnit(id, enemy, OrderSource::Player));
        for (int i = 0; i < 100; ++i) {
            world.tick();
        }
        const Group& group = groupOf(world, id);
        CHECK(group.order == GroupOrder::AttackUnit);
        CHECK(group.targetUnit == enemy);
        // The target moved off the order tile at some checks, and each repeat aimed at its new tile.
        CHECK(group.followTicker > 0);
        CHECK(group.orderTile != TilePos{2, 2});
        return hashOfState(world);
    };
    CHECK(run() == run());
}
// ADR-0011 pkt 12: a ranged group shoots from its station, the leader's tile within range.
TEST_CASE("A ranged group's attack stations it on its leader's tile when the target is in range",
          "[sim][group]") {
    World world = makeWorld(256, true);
    const EntityId<Group> id = placeGroup(world, Direction::N, 3, {{3, 10}, {4, 10}, {5, 10}});
    const EntityId<Unit> enemy = world.insertUnit(kSoldier, 1, {3, 3}, Direction::S, kFedCondition);
    REQUIRE_FALSE(enemy.empty());
    const TilePos leaderTile = unitOf(world, groupOf(world, id).members.front()).tile;
    REQUIRE(world.orderGroupAttackUnit(id, enemy, OrderSource::Player));
    const Group& group = groupOf(world, id);
    CHECK(group.order == GroupOrder::AttackUnit);
    CHECK(group.targetUnit == enemy);
    CHECK(group.orderTile == leaderTile);
    CHECK(world.lastEvents().empty());
}

namespace {

    // A ranged group 13 tiles south of an enemy, out of its 10.99 range; returns the group.
    EntityId<Group> archersFarFrom(World& world, EntityId<Unit>& enemy) {
        const EntityId<Group> id = placeGroup(world, Direction::N, 3, {{3, 14}, {4, 14}, {5, 14}});
        enemy = world.insertUnit(kSoldier, 1, {3, 1}, Direction::S, kFedCondition);
        REQUIRE_FALSE(enemy.empty());
        return id;
    }

}

// ADR-0011 pkt 12: out of range, the station is the end of the leader's route to within maxRange100 of the
// target's next tile, and the members form around it.
TEST_CASE("A ranged group out of range marches its formation to a station within range", "[sim][group]") {
    World world = makeWorld(256, true);
    EntityId<Unit> enemy;
    const EntityId<Group> id = archersFarFrom(world, enemy);
    REQUIRE(world.orderGroupAttackUnit(id, enemy, OrderSource::Player));
    // Straight up the column: diagLength100 <= 1099 first at 10 tiles from {3, 1}.
    CHECK(groupOf(world, id).orderTile == TilePos{3, 11});
    for (std::uint32_t i = 0; i < 200; ++i) {
        world.tick();
    }
    const Group& group = groupOf(world, id);
    CHECK(group.order == GroupOrder::AttackUnit);
    CHECK(group.targetUnit == enemy);
    CHECK(group.orderTile == TilePos{3, 11});
    for (std::size_t i = 0; i < group.members.size(); ++i) {
        const Unit& unit = unitOf(world, group.members[i]);
        const TilePos offset =
            kr::sim::groupOffset(group.direction, static_cast<std::int32_t>(i), group.unitsPerRow);
        CHECK(unit.tile == TilePos{group.orderTile.x + offset.x, group.orderTile.y + offset.y});
        CHECK_FALSE(unit.isStepping());
    }
}

// ADR-0011 pkt 12, deviation #17: without a route to the range the order ends with an event.
TEST_CASE("A ranged group's attack without a route ends the order with RangedAttackNoRoute", "[sim][group]") {
    World world = makeWorld(256, true);
    EntityId<Unit> enemy;
    const EntityId<Group> id = archersFarFrom(world, enemy);
    // Tiles 10..12 fall into the abyss: the archers' side ends 12 tiles from the enemy.
    abyss(world, 0, 11, 16, 12);
    const TilePos before = groupOf(world, id).orderTile;
    CHECK_FALSE(world.orderGroupAttackUnit(id, enemy, OrderSource::Player));
    const Group& group = groupOf(world, id);
    CHECK(group.order == GroupOrder::None);
    CHECK(group.targetUnit.empty());
    CHECK(group.targetGroup.empty());
    CHECK(group.orderTile == before);
    REQUIRE(world.lastEvents().size() == 1);
    const auto* event = std::get_if<kr::sim::RangedAttackNoRoute>(&world.lastEvents().front());
    REQUIRE(event != nullptr);
    CHECK(*event == kr::sim::RangedAttackNoRoute{.group = id, .owner = 0});
}

// ADR-0011 pkt 12: a ranged group follows its target only once the target leaves the range of the station.
TEST_CASE("A ranged group keeps its station while its target moves within range", "[sim][group]") {
    World world = makeWorld(256, true);
    const EntityId<Group> id = placeGroup(world, Direction::N, 3, {{3, 14}, {4, 14}, {5, 14}});
    const EntityId<Unit> enemy = world.insertUnit(kSoldier, 1, {3, 5}, Direction::S, kFedCondition);
    REQUIRE_FALSE(enemy.empty());
    REQUIRE(world.orderGroupAttackUnit(id, enemy, OrderSource::Player));
    REQUIRE(groupOf(world, id).orderTile == TilePos{3, 14});
    // diagLength100 from the station: 923, within 1099.
    REQUIRE(world.walkUnitTo(enemy, {.target = {6, 6}, .distance100 = 0}));
    for (std::uint32_t i = 0; i < 200; ++i) {
        world.tick();
    }
    REQUIRE(unitOf(world, enemy).tile == TilePos{6, 6});
    const Group& group = groupOf(world, id);
    CHECK(group.order == GroupOrder::AttackUnit);
    CHECK(group.targetUnit == enemy);
    CHECK(group.orderTile == TilePos{3, 14});
    // The melee follow counts the checks the target was off the order tile; a ranged group never does.
    CHECK(group.followTicker == 0);
}

// KaM Remake OrderAttackUnit: the formation faces from the station to the target, and members in range stay
// put and turn to the target instead of walking to their slots.
TEST_CASE("A ranged group turned away from its target faces it and its members in range hold their tiles",
          "[sim][group]") {
    World world = makeWorld(256, true);
    const EntityId<Group> id = placeGroup(world, Direction::S, 3, {{3, 14}, {4, 14}, {5, 14}});
    const EntityId<Unit> enemy = world.insertUnit(kSoldier, 1, {3, 5}, Direction::S, kFedCondition);
    REQUIRE_FALSE(enemy.empty());
    std::vector<TilePos> before;
    for (const EntityId<Unit> member : groupOf(world, id).members) {
        before.push_back(unitOf(world, member).tile);
    }
    REQUIRE(world.orderGroupAttackUnit(id, enemy, OrderSource::Player));
    CHECK(groupOf(world, id).direction == Direction::N);
    for (std::uint32_t i = 0; i < 40; ++i) {
        world.tick();
    }
    const Group& group = groupOf(world, id);
    CHECK(group.order == GroupOrder::AttackUnit);
    CHECK(group.direction == Direction::N);
    for (const EntityId<Unit> member : group.members) {
        const Unit& unit = unitOf(world, member);
        CHECK(std::find(before.begin(), before.end(), unit.tile) != before.end());
        CHECK_FALSE(unit.isStepping());
        CHECK(unit.direction == Direction::N);
    }
}

TEST_CASE("A ranged group re-stations once its target leaves the range", "[sim][group]") {
    World world = makeWorld(256, true);
    const EntityId<Group> id = placeGroup(world, Direction::N, 3, {{3, 14}, {4, 14}, {5, 14}});
    const EntityId<Unit> enemy = world.insertUnit(kSoldier, 1, {3, 5}, Direction::S, kFedCondition);
    REQUIRE_FALSE(enemy.empty());
    REQUIRE(world.orderGroupAttackUnit(id, enemy, OrderSource::Player));
    REQUIRE(groupOf(world, id).orderTile == TilePos{3, 14});
    // 13 tiles from the station: the new one is 10 tiles from {3, 1}, straight up the column.
    REQUIRE(world.walkUnitTo(enemy, {.target = {3, 1}, .distance100 = 0}));
    for (std::uint32_t i = 0; i < 300; ++i) {
        world.tick();
    }
    REQUIRE(unitOf(world, enemy).tile == TilePos{3, 1});
    const Group& group = groupOf(world, id);
    CHECK(group.order == GroupOrder::AttackUnit);
    CHECK(group.targetUnit == enemy);
    CHECK(group.orderTile == TilePos{3, 11});
    CHECK(unitOf(world, group.members.front()).tile == TilePos{3, 11});
}

TEST_CASE("A ranged group's attack replays to the same state hash", "[sim][group]") {
    const auto run = [] {
        World world = makeWorld(256, true);
        EntityId<Unit> enemy;
        const EntityId<Group> id = archersFarFrom(world, enemy);
        REQUIRE(world.orderGroupAttackUnit(id, enemy, OrderSource::Player));
        for (std::uint32_t i = 0; i < 120; ++i) {
            world.tick();
        }
        return hashOfState(world);
    };
    CHECK(run() == run());
}

TEST_CASE("The storm gate takes only a storming group type outside a fight", "[sim][group][gate]") {
    CHECK(kr::sim::acceptsStorm({.stormGroup = true}));
    CHECK_FALSE(kr::sim::acceptsStorm({.inFight = true, .stormGroup = true}));
    CHECK_FALSE(kr::sim::acceptsStorm({.stormGroup = false}));
}

namespace {

    // combat.json's storm section (combat.md E15): only melee storms.
    World makeStormWorld(kr::data::UnitGroupType groupType, std::int32_t size = 16) {
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition type;
        type.id = 0;
        type.key = "type_0";
        type.groupType = groupType;
        definitions.types.types.push_back(type);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        definitions.stats.resize(1);
        definitions.stepTicks = {{10, 14, 7, 9}};
        definitions.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
        definitions.walk.closestTileDepth = 256;
        definitions.group = kShippedGroup;
        definitions.combat.storm = {.staminaMin = 12, .staminaRandom = 2, .rowDelay = 5, .groupTypes = {}};
        definitions.combat.storm.groupTypes[static_cast<std::size_t>(kr::data::UnitGroupType::Melee)] = true;
        return World(Terrain(size, size), kSeed, {}, std::move(definitions), passabilityRules());
    }

    // Two rows of 10 facing north.
    std::vector<TilePos> twoRows() {
        std::vector<TilePos> tiles;
        for (std::int32_t row = 0; row < 2; ++row) {
            for (std::int32_t x = 2; x < 12; ++x) {
                tiles.push_back({x, 6 + row});
            }
        }
        return tiles;
    }

}

TEST_CASE("A storm command is refused for pikemen, cavalry and archers (combat.md E15, C74)",
          "[sim][group][command]") {
    const kr::data::UnitGroupType groupType =
        GENERATE(kr::data::UnitGroupType::AntiHorse, kr::data::UnitGroupType::Mounted,
                 kr::data::UnitGroupType::Ranged);
    World world = makeStormWorld(groupType);
    const EntityId<Group> id = placeGroup(world, Direction::N, 10, twoRows());
    CHECK_FALSE(world.groupOrderContext(id).stormGroup);
    world.enqueue(0, kr::sim::OrderGroupStorm{.group = id});
    world.tick();
    CHECK(groupOf(world, id).order == GroupOrder::None);
    for (const EntityId<Unit> member : groupOf(world, id).members) {
        CHECK_FALSE(std::holds_alternative<kr::sim::StormAction>(unitOf(world, member).action));
    }
    CHECK_FALSE(world.orderGroupStorm(id, OrderSource::Mission));
}

TEST_CASE("A storm command gives every member the same delay and stamina for the same seed (combat.md E15)",
          "[sim][group][command]") {
    const auto run = [] {
        World world = makeStormWorld(kr::data::UnitGroupType::Melee);
        const EntityId<Group> id = placeGroup(world, Direction::N, 10, twoRows());
        world.enqueue(0, kr::sim::OrderGroupStorm{.group = id});
        world.tick();
        // The members take the order in the group phase of the next tick.
        world.tick();
        const Group& group = groupOf(world, id);
        CHECK(group.order == GroupOrder::Storm);
        CHECK_FALSE(group.orderTileSet);
        CHECK_FALSE(group.orderFacing);
        std::vector<std::pair<std::uint8_t, std::uint8_t>> runs;
        for (std::size_t i = 0; i < group.members.size(); ++i) {
            const Unit& unit = unitOf(world, group.members[i]);
            const auto* storm = std::get_if<kr::sim::StormAction>(&unit.action);
            REQUIRE(storm != nullptr);
            // C69: the second row waits 5 ticks, the first of them already in this tick's unit phase.
            CHECK(storm->delayLeft == (i < 10 ? 0 : 4));
            CHECK((storm->stamina == 12 || storm->stamina == 13));
            const auto* order = std::get_if<MemberOrderTask>(&unit.task);
            REQUIRE(order != nullptr);
            CHECK(order->pending == PendingOrder::None);
            CHECK(order->faceAny);
            runs.emplace_back(storm->delayLeft, storm->stamina);
        }
        return std::pair{runs, hashOfState(world)};
    };
    CHECK(run() == run());
}

TEST_CASE("A storm run takes 87 ticks for 12 tiles and 94 for 13, row by row, the same for the same seed "
          "(combat.md E15, C69, C70, C73)",
          "[sim][group][storm]") {
    // Steps of 10/14 ticks walked and 7/9 stormed: v = 0.1 of combat-group.md §3.2.
    const auto run = [] {
        World world = makeStormWorld(kr::data::UnitGroupType::Melee, 32);
        const std::vector<TilePos> tiles{{4, 20}, {5, 20}, {4, 21}, {5, 21}};
        const EntityId<Group> id = placeGroup(world, Direction::N, 2, tiles);
        world.enqueue(0, kr::sim::OrderGroupStorm{.group = id});
        const std::vector<EntityId<Unit>> members = groupOf(world, id).members;
        std::vector<std::uint32_t> start(members.size(), 0);
        std::vector<std::uint32_t> end(members.size(), 0);
        std::vector<std::uint8_t> stamina(members.size(), 0);
        std::vector<std::uint64_t> hashes;
        for (std::uint32_t tick = 1; tick <= 140; ++tick) {
            world.tick();
            hashes.push_back(hashOfState(world));
            for (std::size_t i = 0; i < members.size(); ++i) {
                const Unit& unit = unitOf(world, members[i]);
                if (const auto* storm = std::get_if<kr::sim::StormAction>(&unit.action)) {
                    stamina[i] = storm->stamina;
                    if (start[i] == 0 && unit.isStepping()) {
                        start[i] = tick;
                    }
                } else if (start[i] != 0 && end[i] == 0) {
                    end[i] = tick;
                }
            }
        }
        for (std::size_t i = 0; i < members.size(); ++i) {
            const Unit& unit = unitOf(world, members[i]);
            REQUIRE(end[i] != 0);
            CHECK(std::holds_alternative<StayAction>(unit.action));
            if (i < 2) {
                // The first row runs free: the stamina's tiles, the last one walked.
                CHECK(end[i] - start[i] == (stamina[i] == 12 ? 87U : 94U));
                CHECK(unit.tile == TilePos{tiles[i].x, tiles[i].y - stamina[i]});
            } else {
                CHECK(start[i] == start[i - 2] + 5);
            }
        }
        // C73: the order stays, nothing repeats it.
        CHECK(groupOf(world, id).order == GroupOrder::Storm);
        return hashes;
    };
    CHECK(run() == run());
}

namespace {

    // Ticks a storming group until every run ends and counts the runs that ended short on a tile a
    // groupmate still running the same way holds: the groupmate ahead at the same pace has always left it by
    // then. The tile's holder is the mate whose `next` it is: a stepping mate's `tile` is the one it left.
    int stormRunsStoppedByRunningMate(World& world, EntityId<Group> id) {
        const std::vector<EntityId<Unit>> members = groupOf(world, id).members;
        int stopped = 0;
        std::vector<std::optional<kr::sim::StormAction>> before(members.size());
        for (std::uint32_t tick = 0; tick < 200; ++tick) {
            world.tick();
            for (std::size_t i = 0; i < members.size(); ++i) {
                const Unit& unit = unitOf(world, members[i]);
                const auto* storm = std::get_if<kr::sim::StormAction>(&unit.action);
                if (storm == nullptr && before[i].has_value() && before[i]->tilesRun < before[i]->stamina) {
                    const TilePos ahead = kr::sim::neighbour(unit.tile, unit.direction);
                    for (const EntityId<Unit> mate : members) {
                        const Unit& other = unitOf(world, mate);
                        const auto* run = std::get_if<kr::sim::StormAction>(&other.action);
                        if (mate != members[i] && run != nullptr && run->delayLeft == 0 &&
                            other.direction == unit.direction && other.next == ahead) {
                            ++stopped;
                        }
                    }
                }
                before[i] = storm != nullptr ? std::optional{*storm} : std::nullopt;
            }
        }
        return stopped;
    }

    // Rows of four facing north, the front row from `front` eastwards and each next one a tile behind it.
    std::vector<TilePos> stormRows(TilePos front, std::int32_t rows) {
        std::vector<TilePos> tiles;
        for (std::int32_t row = 0; row < rows; ++row) {
            for (std::int32_t column = 0; column < 4; ++column) {
                tiles.push_back({front.x + column, front.y + row});
            }
        }
        return tiles;
    }

}

// combat.md E15: rows start rowDelay ticks apart and run at the same pace, so a member never runs into the
// running groupmate ahead of it, whether the group stood or was still walking when the storm was ordered.
// Ordered as the walk ends (116..121), members still stepping to or just standing on their slots run along
// their walk's diagonal and stop on mates crossing it, as in KaM Remake (storm-collision.md); not counted.
TEST_CASE(
    "A storming member never stops on a groupmate running the same way ahead of it (combat.md E15, C69)",
    "[sim][group][storm][storm-repro]") {
    const std::uint32_t walkTicks = GENERATE(0U, 50U, 116U, 117U, 118U, 121U, 171U, 172U, 173U, 174U);
    World world = makeStormWorld(kr::data::UnitGroupType::Melee, 64);
    const EntityId<Group> id = placeGroup(world, Direction::N, 4, stormRows({20, 50}, 3));
    if (walkTicks > 0) {
        REQUIRE(world.orderGroupWalk(id, {21, 40}, Direction::N, OrderSource::Player));
        for (std::uint32_t tick = 0; tick < walkTicks; ++tick) {
            world.tick();
        }
    }
    REQUIRE(world.orderGroupStorm(id, OrderSource::Player));
    CHECK(stormRunsStoppedByRunningMate(world, id) == 0);
}

// KaM Remake gives up a pushed walk for a storm (storm-collision.md, unlike a house attack): the member
// finishes its pushed step as an abandoned walk, stands on the tile it was pushed to and starts its run there
// with its row's delay, the same for the same seed.
TEST_CASE("A pushed member gives up its walk for a storm and runs with its row's delay (combat.md E15)",
          "[sim][group][storm]") {
    const auto run = [] {
        World world = makeStormWorld(kr::data::UnitGroupType::Melee);
        const EntityId<Group> id = placeGroup(world, Direction::N, 1, {{5, 8}, {5, 9}});
        const EntityId<Unit> member = groupOf(world, id).members[1];
        REQUIRE(unitOf(world, member).tile == TilePos{5, 9});
        const EntityId<Unit> pusher = world.insertUnit(kSoldier, 0, {4, 9}, Direction::E, kFedCondition);
        REQUIRE_FALSE(pusher.empty());
        const std::array east{Direction::E};
        REQUIRE(world.walkUnit(pusher, east));
        std::vector<std::uint64_t> hashes;
        for (std::uint32_t i = 0; i < 10 && !unitOf(world, member).isStepping(); ++i) {
            world.tick();
            hashes.push_back(hashOfState(world));
        }
        REQUIRE(unitOf(world, member).isStepping());
        REQUIRE(std::get<WalkAction>(unitOf(world, member).action).status == InteractionStatus::Pushed);
        const TilePos aside = unitOf(world, member).next;

        REQUIRE(world.orderGroupStorm(id, OrderSource::Player));
        REQUIRE(std::get<MemberOrderTask>(unitOf(world, member).task).stormDelay == 5);
        world.tick();
        hashes.push_back(hashOfState(world));
        CHECK(std::holds_alternative<kr::sim::AbandonWalkAction>(unitOf(world, member).action));
        CHECK(std::get<MemberOrderTask>(unitOf(world, member).task).pending == PendingOrder::Storm);
        while (unitOf(world, member).tile != aside) {
            REQUIRE(world.tickCount() < 40);
            world.tick();
            hashes.push_back(hashOfState(world));
        }
        // The abandoned walk stands in the tick it gets there; the run is taken in the next one, whose unit
        // phase already counts the first tick of the row's wait.
        CHECK(std::holds_alternative<StayAction>(unitOf(world, member).action));
        world.tick();
        hashes.push_back(hashOfState(world));
        const auto* storm = std::get_if<kr::sim::StormAction>(&unitOf(world, member).action);
        REQUIRE(storm != nullptr);
        CHECK(storm->delayLeft == 4);
        CHECK(unitOf(world, member).tile == aside);
        CHECK(std::get<MemberOrderTask>(unitOf(world, member).task).pending == PendingOrder::None);
        return hashes;
    };
    CHECK(run() == run());
}

TEST_CASE("The feed order lists the hungry members once and survives a save (ADR-0020 F2, pkt 10)",
          "[sim][group][feed]") {
    World world = makeWorld();
    const std::array<World::MemberPlacement, 3> members{
        {{.type = kSoldier, .tile = {5, 5}, .condition = 100},
         {.type = kSoldier, .tile = {6, 5}, .condition = 1485},
         {.type = kSoldier, .tile = {7, 5}, .condition = 1484}}};
    const EntityId<Group> id = world.insertGroup(0, Direction::S, 3, members);
    REQUIRE_FALSE(id.empty());
    const std::vector<EntityId<Unit>> group = groupOf(world, id).members;
    world.enqueue(0, kr::sim::OrderGroupFeed{id});
    world.tick();
    // Only the members below feedBelow (1485) ask, in unit id order.
    std::vector<EntityId<Unit>> hungry{group[0], group[2]};
    std::ranges::sort(hungry, {}, &EntityId<Unit>::slot);
    CHECK(world.foodDemands() == hungry);
    CHECK(unitOf(world, group[0]).foodRequested);
    CHECK_FALSE(unitOf(world, group[1]).foodRequested);

    // A second press adds nothing for the members still waiting.
    world.enqueue(0, kr::sim::OrderGroupFeed{id});
    world.tick();
    CHECK(world.foodDemands() == hungry);

    World loaded = makeWorld();
    REQUIRE(loadState(saveState(world), loaded) == ReadError::None);
    CHECK(loaded.foodDemands() == hungry);
    CHECK(unitOf(loaded, group[2]).foodRequested);
    CHECK(hashOfState(loaded) == hashOfState(world));
}
