#include "archive_helpers.hpp"

#include <kr/core/archive.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/placement.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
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
using kr::sim::GroupOrderKind;
using kr::sim::MemberOrderTask;
using kr::sim::NoTask;
using kr::sim::OrderSource;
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

    World makeWorld(std::uint16_t closestTileDepth = 256) {
        kr::sim::UnitDefinitions definitions;
        for (std::uint8_t id = 0; id < 2; ++id) {
            kr::data::UnitTypeDefinition type;
            type.id = id;
            type.key = "type_" + std::to_string(id);
            definitions.types.types.push_back(type);
        }
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.stats.resize(2);
        definitions.stepTicks = {{10, 14, 7, 9}, {}};
        definitions.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
        definitions.walk.closestTileDepth = closestTileDepth;
        definitions.group = kShippedGroup;
        return World(Terrain(16, 16), kSeed, {}, std::move(definitions), passabilityRules());
    }

    EntityId<Group> placeGroup(World& world, Direction direction, std::uint8_t unitsPerRow,
                               const std::vector<TilePos>& tiles) {
        std::vector<World::MemberPlacement> members;
        for (const TilePos tile : tiles) {
            members.push_back({.type = kSoldier, .tile = tile, .condition = 100});
        }
        const EntityId<Group> id = world.insertGroup(0, direction, unitsPerRow, members);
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
    const std::array<World::MemberPlacement, 2> members{{{.type = kSoldier, .tile = {5, 5}, .condition = 100},
                                                         {.type = kStill, .tile = {5, 6}, .condition = 100}}};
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
    const EntityId<Unit> loner = world.insertUnit(kSoldier, 1, {9, 9}, Direction::S, 100);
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
