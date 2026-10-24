#include <kr/core/state_hasher.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>
#include <vector>

// ADR-0013 pkt 10: a Flow member and the units outside its group.

using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::Group;
using kr::sim::GroupOrder;
using kr::sim::InteractionStatus;
using kr::sim::MemberOrderTask;
using kr::sim::OrderSource;
using kr::sim::Terrain;
using kr::sim::TerrainKind;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::WalkAction;
using kr::sim::World;

namespace {

    constexpr kr::sim::UnitType kSoldier{0};
    constexpr std::int32_t kMapSize = 32;
    constexpr int kStrangerWaitTicks = 20; // movement.json flow.strangerWaitTicks

    World makeWorld(Terrain terrain) {
        const auto read = kr::data::readMovementRules(KR_UNITS_ASSETS_DIR "/movement.json");
        REQUIRE(read.ok());
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition soldier;
        soldier.key = "soldier";
        definitions.types.types.push_back(soldier);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.stats.resize(1);
        definitions.stepTicks = {{10, 14, 7, 9}}; // Speed 24
        definitions.pathCost = read.rules.pathCost;
        definitions.walk = read.rules.walk;
        definitions.group = read.rules.group;
        definitions.interaction = read.rules.interaction;
        definitions.outOfTheWay = read.rules.outOfTheWay;
        definitions.jam = read.rules.jam;
        definitions.animal = read.rules.animal;
        definitions.animal.initialStay = 10000; // an animal that stands for the whole test
        definitions.alternative = read.rules.alternative;
        definitions.flow = read.rules.flow;
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return World(std::move(terrain), 5, {}, definitions, {kinds.table, objects},
                     kr::sim::MovementMode::Flow);
    }

    // A channel one tile wide along x = 16 for the tile rows y0 - 1 to y1, open elsewhere.
    Terrain channel(std::int32_t y0, std::int32_t y1) {
        Terrain terrain(kMapSize, kMapSize);
        for (std::int32_t y = y0; y <= y1; ++y) {
            terrain.setVertexKind(15, y, TerrainKind::Abyss);
            terrain.setVertexKind(18, y, TerrainKind::Abyss);
        }
        return terrain;
    }

    EntityId<Group> placeColumn(World& world, const std::vector<TilePos>& tiles) {
        std::vector<World::MemberPlacement> placements;
        for (const TilePos tile : tiles) {
            placements.push_back({kSoldier, tile, 100});
        }
        const EntityId<Group> id = world.insertGroup(0, Direction::N, 1, placements);
        REQUIRE_FALSE(id.empty());
        return id;
    }

    const Unit& unitOf(const World& world, EntityId<Unit> id) {
        return *world.units().get(id);
    }

    std::uint64_t stateHash(const World& world) {
        kr::core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

    // A lone member walking north to (16, 4) up a channel (tile rows 10 to 12) an animal stands in.
    EntityId<Group> orderPastAnimal(World& world, EntityId<Unit>& animal) {
        animal = world.insertUnit(kSoldier, kr::sim::kNatureOwner, {16, 10}, Direction::S, 100);
        REQUIRE_FALSE(animal.empty());
        const EntityId<Group> id = placeColumn(world, {{16, 14}});
        REQUIRE(world.orderGroupWalk(id, {16, 4}, Direction::N, OrderSource::Player));
        return id;
    }

}

TEST_CASE("Flow stranger: a stranger standing in the way is gone round after strangerWaitTicks",
          "[sim][group][flow]") {
    World world = makeWorld(channel(11, 12));
    EntityId<Unit> animal;
    const Group& group = *world.groups().get(orderPastAnimal(world, animal));
    const EntityId<Unit> leader = group.members[0];
    int blocked = 0; // the tick it stood below the animal
    int detour = 0;  // the tick it stepped back to go round
    for (int tick = 1; tick <= 400 && group.order != GroupOrder::None; ++tick) {
        world.tick();
        const Unit& unit = unitOf(world, leader);
        if (blocked == 0 && unit.tile == TilePos{16, 11} && !unit.isStepping()) {
            blocked = tick;
        }
        if (blocked != 0 && detour == 0) {
            if (unit.isStepping()) {
                detour = tick;
                CHECK(unit.next == TilePos{16, 12});
            } else {
                // Facing the stranger with its step not taken, so a stranger's exchange can see it.
                const auto* walk = std::get_if<WalkAction>(&unit.action);
                REQUIRE((walk != nullptr && walk->routeIndex < walk->route.size()));
                CHECK(walk->route[walk->routeIndex] == static_cast<std::uint8_t>(Direction::N));
            }
        }
    }
    REQUIRE(group.order == GroupOrder::None);
    CHECK(detour - blocked == kStrangerWaitTicks);
    CHECK(unitOf(world, leader).tile == TilePos{16, 4});
    CHECK(unitOf(world, animal).tile == TilePos{16, 10});
}

TEST_CASE("Flow stranger: a stranger walking head-on exchanges tiles with a member", "[sim][group][flow]") {
    World world = makeWorld(channel(0, kMapSize - 1));
    const EntityId<Unit> stranger = world.insertUnit(kSoldier, 1, {16, 8}, Direction::S, 100);
    REQUIRE(world.walkUnit(stranger, std::vector<Direction>(14, Direction::S)));
    const EntityId<Group> id = placeColumn(world, {{16, 20}});
    const Group& group = *world.groups().get(id);
    const EntityId<Unit> leader = group.members[0];
    REQUIRE(world.orderGroupWalk(id, {16, 4}, Direction::N, OrderSource::Player));
    bool exchanged = false;
    for (int tick = 1; tick <= 300 && group.order != GroupOrder::None; ++tick) {
        world.tick();
        const Unit& a = unitOf(world, leader);
        const Unit& b = unitOf(world, stranger);
        exchanged = exchanged || (a.exchanging && b.exchanging && a.next == b.tile && b.next == a.tile);
    }
    REQUIRE(group.order == GroupOrder::None);
    CHECK(exchanged);
    CHECK(unitOf(world, leader).tile == TilePos{16, 4});
    CHECK(unitOf(world, stranger).tile == TilePos{16, 22});
}

// Groupmates never push each other (ADR-0013 pkt 9): a member a stranger pushes towards a groupmate waits
// for the tile or picks another, it never pushes the groupmate.
TEST_CASE("Flow stranger: a member pushed by a stranger pushes no groupmate", "[sim][group][flow]") {
    World world = makeWorld(channel(0, kMapSize - 1));
    const EntityId<Unit> stranger = world.insertUnit(kSoldier, 1, {16, 10}, Direction::S, 100);
    const Group& group = *world.groups().get(placeColumn(world, {{16, 12}, {16, 13}, {16, 14}}));
    REQUIRE(world.walkUnit(stranger, std::vector<Direction>(8, Direction::S)));
    bool pushed = false;
    for (int tick = 1; tick <= 1000 && std::holds_alternative<WalkAction>(unitOf(world, stranger).action);
         ++tick) {
        world.tick();
        for (const EntityId<Unit> member : group.members) {
            if (const auto* walk = std::get_if<WalkAction>(&unitOf(world, member).action)) {
                INFO("tick " << tick);
                REQUIRE(walk->status != InteractionStatus::Pushing);
                pushed = pushed || walk->status == InteractionStatus::Pushed;
            }
        }
    }
    CHECK(pushed);
    CHECK(unitOf(world, stranger).tile == TilePos{16, 18});
}

// The back of a column plans its front as pushed; the front faces the stranger all the same, so two Flow
// groups head-on in a corridor one tile wide exchange their way through each other (ADR-0013 pkt 8, 10).
TEST_CASE("Flow stranger: two Flow groups head-on pass through each other", "[sim][group][flow]") {
    World world = makeWorld(channel(0, kMapSize - 1));
    const EntityId<Group> northId = placeColumn(world, {{16, 20}, {16, 21}, {16, 22}, {16, 23}});
    const std::vector<World::MemberPlacement> placements{{kSoldier, {16, 8}, 100},
                                                         {kSoldier, {16, 7}, 100},
                                                         {kSoldier, {16, 6}, 100},
                                                         {kSoldier, {16, 5}, 100}};
    const EntityId<Group> southId = world.insertGroup(1, Direction::S, 1, placements);
    const Group& north = *world.groups().get(northId);
    const Group& south = *world.groups().get(southId);
    REQUIRE(world.orderGroupWalk(northId, {16, 4}, Direction::N, OrderSource::Player));
    REQUIRE(world.orderGroupWalk(southId, {16, 24}, Direction::S, OrderSource::Player));
    for (int tick = 1; tick <= 1000 && (north.order != GroupOrder::None || south.order != GroupOrder::None);
         ++tick) {
        world.tick();
    }
    for (std::size_t i = 0; i < 4; ++i) {
        CHECK(unitOf(world, north.members[i]).tile.y <= 7);
        CHECK(unitOf(world, south.members[i]).tile.y >= 21); // its column ends behind the leader on 24
    }
}

// A stranger that comes onto the detour's next tile ends the detour after detourCommitTicks, and the member
// looks for another way instead of standing until stallTicks. Three channels (tile rows 10 to 12) at x = 12,
// 16 and 20: the detour round the animal in the middle one takes a side one, which a second animal closes.
TEST_CASE("Flow stranger: a stranger on the detour ends it", "[sim][group][flow]") {
    Terrain terrain(kMapSize, kMapSize);
    for (std::int32_t x = 8; x <= 24; ++x) {
        if (x % 4 != 0 && x % 4 != 1) {
            terrain.setVertexKind(x, 11, TerrainKind::Abyss);
            terrain.setVertexKind(x, 12, TerrainKind::Abyss);
        }
    }
    World world = makeWorld(std::move(terrain));
    EntityId<Unit> animal;
    const Group& group = *world.groups().get(orderPastAnimal(world, animal));
    const auto route = [&] {
        const auto* task = std::get_if<MemberOrderTask>(&unitOf(world, group.members[0]).task);
        return task != nullptr ? task->detourRoute : std::vector<TilePos>{};
    };
    for (int tick = 1; tick <= 200 && route().empty(); ++tick) {
        world.tick();
    }
    const std::vector<TilePos> first = route();
    const auto top = std::ranges::find_if(first, [](TilePos tile) { return tile.y == 10; });
    REQUIRE(top != first.end());
    REQUIRE_FALSE(world.insertUnit(kSoldier, kr::sim::kNatureOwner, *top, Direction::S, 100).empty());
    bool rerouted = false;
    for (int tick = 1; tick <= 200 && !rerouted && group.order != GroupOrder::None; ++tick) {
        world.tick();
        rerouted = !route().empty() && route() != first;
    }
    CHECK(rerouted);
}

// ADR-0013 pkt 6: a member on a corridor tile walled off from the rest of the corridor, which its field
// does not reach, goes round into the corridor at once.
TEST_CASE("Flow stranger: a member off the corridor detours into it at once", "[sim][group][flow]") {
    Terrain terrain(kMapSize, kMapSize);
    for (const std::int32_t x : {26, 27}) {
        terrain.setVertexKind(x, 20, TerrainKind::Abyss);
        terrain.setVertexKind(x, 21, TerrainKind::Abyss);
    }
    World world = makeWorld(std::move(terrain));
    const EntityId<Group> id = placeColumn(world, {{16, 20}, {28, 20}});
    const Group& group = *world.groups().get(id);
    const EntityId<Unit> member = group.members[1];
    REQUIRE(world.orderGroupWalk(id, {16, 4}, Direction::N, OrderSource::Player));
    world.tick();
    CHECK(unitOf(world, member).isStepping());
    CHECK_FALSE(std::get<MemberOrderTask>(unitOf(world, member).task).detourRoute.empty());
    for (int tick = 1; tick <= 600 && group.order != GroupOrder::None; ++tick) {
        world.tick();
    }
    CHECK(unitOf(world, member).tile == TilePos{16, 5});
}

TEST_CASE("Flow stranger: a save during a detour replays to the same hashes", "[sim][group][flow][save]") {
    World world = makeWorld(channel(11, 12));
    EntityId<Unit> animal;
    const Group& group = *world.groups().get(orderPastAnimal(world, animal));
    const auto detouring = [&] {
        const auto* task = std::get_if<MemberOrderTask>(&unitOf(world, group.members[0]).task);
        return task != nullptr && !task->detourRoute.empty();
    };
    for (int tick = 1; tick <= 200 && !detouring(); ++tick) {
        world.tick();
    }
    REQUIRE(detouring());
    for (int tick = 0; tick < 15; ++tick) {
        world.tick(); // into the second step of the detour
    }
    REQUIRE(detouring());
    World loaded = makeWorld(Terrain(kMapSize, kMapSize));
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(world), loaded) == kr::core::ReadError::None);
    for (int tick = 0; tick < 200; ++tick) {
        INFO("tick " << tick);
        REQUIRE(stateHash(loaded) == stateHash(world));
        world.tick();
        loaded.tick();
    }
    CHECK(group.order == GroupOrder::None);
}
