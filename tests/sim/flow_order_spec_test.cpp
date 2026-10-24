#include <kr/core/state_hasher.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/formation_assignment.hpp>
#include <kr/sim/placement.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

// ADR-0013 pkt 4-6 and 11 (specification), ADR-0012 pkt 6: the Flow order entry. Complements
// flow_order_test.cpp, which pins the 180 degree pour-over, slot 0 and the route save.

using kr::sim::assignmentCost;
using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::Group;
using kr::sim::MemberOrderTask;
using kr::sim::MovementMode;
using kr::sim::OrderSource;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitType;
using kr::sim::World;

namespace {

    constexpr UnitType kSoldier{0};
    constexpr std::uint64_t kSeed = 5;

    kr::sim::UnitDefinitions unitDefinitions() {
        const auto read = kr::data::readMovementRules(KR_UNITS_ASSETS_DIR "/movement.json");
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

    World makeFlowWorld(Terrain terrain = Terrain(16, 16)) {
        return World(std::move(terrain), kSeed, {}, unitDefinitions(), passabilityRules(),
                     MovementMode::Flow);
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

    std::int64_t sumCost(const std::vector<TilePos>& from, const std::vector<TilePos>& to) {
        std::int64_t sum = 0;
        for (std::size_t i = 1; i < from.size(); ++i) {
            sum += assignmentCost(from[i], to[i]);
        }
        return sum;
    }

}

// ADR-0013 pkt 5: "przy remisie członek zostaje na własnym indeksie". Both members are equally far from
// both slots, so every assignment ties.
TEST_CASE("Flow: a tie in the assignment keeps every member on its index", "[sim][group][flow]") {
    World world = makeFlowWorld();
    const std::vector<World::MemberPlacement> placements{
        {kSoldier, {8, 8}, 100}, {kSoldier, {9, 10}, 100}, {kSoldier, {7, 10}, 100}};
    const EntityId<Group> id = world.insertGroup(0, Direction::N, 1, placements);
    REQUIRE_FALSE(id.empty());
    const std::vector<EntityId<Unit>> before = world.groups().get(id)->members;

    REQUIRE(world.orderGroupWalk(id, {8, 8}, Direction::N, OrderSource::Player));
    CHECK(world.groups().get(id)->members == before);
}

// ADR-0013 pkt 5: "Pozycją członka jest next, nie logicalTile". Member B is a step into its way to the
// slot (8,9) while logicalTile() still reads the tile (8,10) it leaves; A stands on (9,9). A cost by `next`
// gives B the slot (8,9) and A (8,10); a cost by logicalTile would give them the other way round.
TEST_CASE("Flow: a member in mid-step is assigned from the node it is going to", "[sim][group][flow]") {
    World world = makeFlowWorld();
    const std::vector<World::MemberPlacement> placements{
        {kSoldier, {8, 8}, 100}, {kSoldier, {9, 9}, 100}, {kSoldier, {8, 10}, 100}};
    const EntityId<Group> id = world.insertGroup(0, Direction::N, 1, placements);
    REQUIRE_FALSE(id.empty());
    const std::vector<EntityId<Unit>> before = world.groups().get(id)->members;
    const EntityId<Unit> walker = before[2];
    REQUIRE(world.walkUnit(walker, std::array{Direction::N}));
    for (int tick = 0; tick < 3 && !world.units().get(walker)->isStepping(); ++tick) {
        world.tick();
    }
    const Unit& unit = *world.units().get(walker);
    REQUIRE(unit.isStepping());
    REQUIRE(unit.next == TilePos{8, 9});
    REQUIRE(unit.logicalTile() == TilePos{8, 10});

    REQUIRE(world.orderGroupWalk(id, {8, 8}, Direction::N, OrderSource::Player));
    CHECK(world.groups().get(id)->members == std::vector{before[0], walker, before[1]});
}

// ADR-0013 pkt 4: a turn on the spot is a target formation at the same point.
TEST_CASE("Flow: a 90 degree turn on the spot keeps one route tile and gives every slot a member",
          "[sim][group][flow]") {
    constexpr std::int32_t kPerRow = 3;
    constexpr TilePos kOrigin{8, 8};
    World world = makeFlowWorld();
    std::vector<World::MemberPlacement> placements;
    for (std::size_t i = 0; i < 7; ++i) {
        placements.push_back({kSoldier, slotTile(kOrigin, Direction::N, i, kPerRow), 100});
    }
    const EntityId<Group> id = world.insertGroup(0, Direction::N, kPerRow, placements);
    REQUIRE_FALSE(id.empty());
    std::vector<EntityId<Unit>> before = world.groups().get(id)->members;

    REQUIRE(world.orderGroupFormation(id, 2, 0));
    const Group& group = *world.groups().get(id);
    CHECK(group.direction == Direction::E);
    CHECK(group.flowRoute == std::vector{kOrigin});
    std::vector<EntityId<Unit>> after = group.members;
    std::ranges::sort(before, {}, &EntityId<Unit>::slot);
    std::ranges::sort(after, {}, &EntityId<Unit>::slot);
    CHECK(after == before);
    for (std::size_t i = 0; i < group.members.size(); ++i) {
        CHECK(orderOf(world, group.members[i]).orderTile == slotTile(kOrigin, Direction::E, i, kPerRow));
    }
}

// ADR-0013 pkt 4 with ADR-0012 pkt 6: a slot no member can reach gets a substitute tile, which is the
// member's target (not exact), reserved by slot.
TEST_CASE("Flow: an impassable slot gets a reachable substitute tile", "[sim][group][flow]") {
    Terrain terrain(16, 16);
    for (const TilePos vertex : {TilePos{8, 10}, TilePos{9, 10}, TilePos{8, 11}, TilePos{9, 11}}) {
        terrain.setVertexKind(vertex.x, vertex.y, kr::sim::TerrainKind::Abyss);
    }
    World world = makeFlowWorld(std::move(terrain));
    const std::vector<World::MemberPlacement> placements{{kSoldier, {8, 4}, 100}, {kSoldier, {8, 5}, 100}};
    const EntityId<Group> id = world.insertGroup(0, Direction::N, 1, placements);
    REQUIRE_FALSE(id.empty());
    REQUIRE_FALSE(world.passability().passable(8, 9, kr::sim::Passability::Walk));
    REQUIRE(world.passability().passable(8, 8, kr::sim::Passability::Walk));

    REQUIRE(world.orderGroupWalk(id, {8, 8}, Direction::N, OrderSource::Player));
    const Group& group = *world.groups().get(id);
    const MemberOrderTask& task = orderOf(world, group.members[1]);
    CHECK(task.orderTile != TilePos{8, 9});
    CHECK(task.orderTile != TilePos{8, 8});
    CHECK_FALSE(task.exact);
    CHECK(world.passability().passable(task.orderTile.x, task.orderTile.y, kr::sim::Passability::Walk));
    REQUIRE(group.reservations.size() == 1);
    CHECK(group.reservations.front().slot == 1);
    CHECK(group.reservations.front().tile == task.orderTile);
}

// ADR-0013 pkt 5: the exact solver runs for every n. 40 scattered members are above the Standard limit
// (25), where the greedy solver is used; the Flow total must equal the exact minimum.
TEST_CASE("Flow: the assignment of 40 members costs the exact minimum", "[sim][group][flow]") {
    constexpr std::int32_t kPerRow = 8;
    constexpr TilePos kOrigin{16, 10};
    constexpr std::size_t kCount = 40;
    World world = makeFlowWorld(Terrain(32, 32));
    std::uint32_t lcg = 12345;
    const auto draw = [&lcg](std::int32_t range) {
        lcg = lcg * 1103515245U + 12345U;
        return static_cast<std::int32_t>((lcg >> 16) % static_cast<std::uint32_t>(range));
    };
    std::vector<World::MemberPlacement> placements;
    std::vector<TilePos> positions;
    while (positions.size() < kCount) {
        const TilePos tile{2 + draw(28), 2 + draw(28)};
        if (std::ranges::find(positions, tile) == positions.end()) {
            positions.push_back(tile);
            placements.push_back({kSoldier, tile, 100});
        }
    }
    const EntityId<Group> id = world.insertGroup(0, Direction::N, kPerRow, placements);
    REQUIRE_FALSE(id.empty());
    std::unordered_map<std::uint32_t, TilePos> positionOf; // by unit slot, no order dependence on hashing
    const std::vector<EntityId<Unit>> before = world.groups().get(id)->members;
    std::vector<TilePos> slots;
    for (std::size_t i = 0; i < kCount; ++i) {
        positionOf[before[i].slot] = positions[i];
        slots.push_back(slotTile(kOrigin, Direction::N, i, kPerRow));
    }

    REQUIRE(world.orderGroupWalk(id, kOrigin, Direction::N, OrderSource::Player));
    std::vector<TilePos> assigned;
    for (const EntityId<Unit> member : world.groups().get(id)->members) {
        assigned.push_back(positionOf.at(member.slot));
    }
    CHECK(assigned.front() == positions.front());

    const std::vector<std::int32_t> exact = kr::sim::assignMembersToSlots(positions, slots, 64, 4);
    const std::vector<std::int32_t> greedy = kr::sim::assignMembersToSlots(positions, slots, 25, 4);
    std::vector<TilePos> exactFrom;
    std::vector<TilePos> greedyFrom;
    for (std::size_t slot = 0; slot < kCount; ++slot) {
        exactFrom.push_back(positions[static_cast<std::size_t>(exact[slot])]);
        greedyFrom.push_back(positions[static_cast<std::size_t>(greedy[slot])]);
    }
    CHECK(sumCost(assigned, slots) == sumCost(exactFrom, slots));
    CHECK(sumCost(assigned, slots) <= sumCost(greedyFrom, slots));
    CHECK(sumCost(exactFrom, slots) < sumCost(greedyFrom, slots));
}

TEST_CASE("Flow: the same seed and orders replay to the same state hash", "[sim][group][flow]") {
    const auto play = [] {
        World world = makeFlowWorld();
        const std::vector<World::MemberPlacement> placements{{kSoldier, {8, 12}, 100},
                                                             {kSoldier, {7, 12}, 100},
                                                             {kSoldier, {9, 12}, 100},
                                                             {kSoldier, {8, 13}, 100}};
        const EntityId<Group> id = world.insertGroup(0, Direction::N, 2, placements);
        REQUIRE_FALSE(id.empty());
        std::vector<std::uint64_t> hashes;
        REQUIRE(world.orderGroupWalk(id, {8, 4}, Direction::N, OrderSource::Player));
        for (int tick = 0; tick < 60; ++tick) {
            if (tick == 20) {
                REQUIRE(world.orderGroupFormation(id, 2, 1));
            }
            world.tick();
            hashes.push_back(stateHash(world));
        }
        return hashes;
    };
    CHECK(play() == play());
}
