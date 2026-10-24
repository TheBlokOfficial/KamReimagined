#include <kr/core/state_hasher.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/placement.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>
#include <vector>

// ADR-0013 pkt 9: tile and target exchanges between the members of a Flow group.

using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::Group;
using kr::sim::GroupOrder;
using kr::sim::MemberOrderTask;
using kr::sim::MovementMode;
using kr::sim::OrderSource;
using kr::sim::Terrain;
using kr::sim::TerrainKind;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitType;
using kr::sim::World;

namespace {

    constexpr UnitType kSoldier{0};
    constexpr std::uint64_t kSeed = 5; // a fixed match seed
    constexpr std::int32_t kMapSize = 32;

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
        definitions.stepTicks = {{10, 14, 7, 9}}; // Speed 24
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

    // A corridor one tile wide along x = 16, walled on the vertex columns 15 and 18 (tiles 14, 15, 17, 18)
    // for the vertex rows [y0, y1], that is the tile rows y0 - 1 to y1.
    Terrain corridor(std::int32_t y0, std::int32_t y1) {
        Terrain terrain(kMapSize, kMapSize);
        for (std::int32_t y = y0; y <= y1; ++y) {
            terrain.setVertexKind(15, y, TerrainKind::Abyss);
            terrain.setVertexKind(18, y, TerrainKind::Abyss);
        }
        return terrain;
    }

    World makeWorld(Terrain terrain) {
        return World(std::move(terrain), kSeed, {}, unitDefinitions(), passabilityRules(),
                     MovementMode::Flow);
    }

    // One to a row, the leader first.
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

    TilePos targetOf(const World& world, EntityId<Unit> id) {
        return std::get<MemberOrderTask>(unitOf(world, id).task).orderTile;
    }

    // The dead end x = 16, y = 12..20, open below row 20 and closed above row 12.
    Terrain deadEnd() {
        Terrain terrain = corridor(11, 20);
        terrain.setVertexKind(16, 11, TerrainKind::Abyss);
        terrain.setVertexKind(17, 11, TerrainKind::Abyss);
        return terrain;
    }

    std::uint64_t stateHash(const World& world) {
        kr::core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

    // A world loaded from a save of `world` goes on with the same hash as `world` for `ticks` ticks.
    void requireReplaysAfterSave(World& world, int ticks) {
        World loaded = makeWorld(Terrain(kMapSize, kMapSize));
        REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(world), loaded) == kr::core::ReadError::None);
        REQUIRE(stateHash(loaded) == stateHash(world));
        for (int tick = 0; tick < ticks; ++tick) {
            world.tick();
            loaded.tick();
            INFO("tick " << world.tickCount());
            REQUIRE(stateHash(loaded) == stateHash(world));
        }
    }

    bool exchangeStarted(const Unit& a, const Unit& b) {
        return a.exchanging && b.exchanging && a.step == 1 && b.step == 1 && a.next == b.tile &&
               b.next == a.tile;
    }

}

// Review R5: the partner fares no worse on the member's tile (it is its target), so the two swap at once
// instead of one pushing the other back down the corridor.
TEST_CASE("Flow swap: two members wanting each other's tiles in a corridor swap them", "[sim][group][flow]") {
    World world = makeWorld(corridor(0, kMapSize - 1));
    REQUIRE_FALSE(world.passability().passable(15, 16, kr::sim::Passability::Walk));
    REQUIRE_FALSE(world.passability().passable(17, 16, kr::sim::Passability::Walk));
    const EntityId<Group> id = placeColumn(world, {{16, 16}, {16, 15}});
    REQUIRE(world.orderGroupWalk(id, {16, 15}, Direction::N, OrderSource::Player));
    const Group& group = *world.groups().get(id);
    const EntityId<Unit> leader = group.members[0];
    const EntityId<Unit> member = group.members[1];
    REQUIRE(targetOf(world, leader) == TilePos{16, 15});
    REQUIRE(targetOf(world, member) == TilePos{16, 16});

    world.tick();
    CHECK(exchangeStarted(unitOf(world, leader), unitOf(world, member)));
    for (int tick = 2; tick <= 30 && group.order != GroupOrder::None; ++tick) {
        world.tick();
        INFO("tick " << tick);
        REQUIRE(unitOf(world, leader).next.y >= 15);
        REQUIRE(unitOf(world, member).next.y <= 16);
    }
    REQUIRE(group.order == GroupOrder::None);
    CHECK(unitOf(world, leader).tile == TilePos{16, 15});
    CHECK(unitOf(world, member).tile == TilePos{16, 16});
}

// ADR-0013 pkt 9 and Konsekwencje (review R8): a member arriving at the target of a member standing on it
// takes it; the standing member gets the arriving one's target, deeper in the dead end, and walks on.
TEST_CASE("Flow swap: an arriving member takes the target of the member standing on it",
          "[sim][group][flow]") {
    World world = makeWorld(deadEnd());
    REQUIRE(world.passability().passable(16, 12, kr::sim::Passability::Walk));
    REQUIRE_FALSE(world.passability().passable(16, 11, kr::sim::Passability::Walk));
    REQUIRE_FALSE(world.passability().passable(15, 13, kr::sim::Passability::Walk));
    REQUIRE(world.passability().passable(16, 21, kr::sim::Passability::Walk));

    // The arriving member starts west of the wall, nearer by octile distance to the deeper target, and has
    // to go round through the open end: by then the other one stands on the shallower target.
    constexpr TilePos kDeeper{16, 13};
    constexpr TilePos kShallower{16, 14};
    const EntityId<Group> id = placeColumn(world, {{16, 13}, {16, 15}, {13, 13}});
    const Group& group = *world.groups().get(id);
    const EntityId<Unit> standing = group.members[1];
    const EntityId<Unit> arriving = group.members[2];
    REQUIRE(world.orderGroupWalk(id, {16, 12}, Direction::N, OrderSource::Player));
    REQUIRE(targetOf(world, arriving) == kDeeper);
    REQUIRE(targetOf(world, standing) == kShallower);
    REQUIRE(group.members[1] == arriving); // the slot of the deeper target

    bool stood = false;
    bool exchanged = false;
    for (int tick = 1; tick <= 400 && group.order != GroupOrder::None; ++tick) {
        world.tick();
        INFO("tick " << tick);
        const Unit& b = unitOf(world, standing);
        stood = stood || b.tile == kShallower;
        // The standing member never steps back towards the open end, and the arriving one never passes it.
        REQUIRE(b.next.y <= (stood ? kShallower.y : 15));
        REQUIRE(unitOf(world, arriving).tile != kDeeper);
        if (group.order != GroupOrder::None && targetOf(world, standing) == kDeeper) {
            REQUIRE(targetOf(world, arriving) == kShallower);
            exchanged = true;
        }
    }
    REQUIRE(group.order == GroupOrder::None);
    CHECK(stood);
    CHECK(exchanged);
    CHECK(unitOf(world, arriving).tile == kShallower);
    CHECK(unitOf(world, standing).tile == kDeeper);
    // The index is still the slot: the members traded their entries with their targets.
    CHECK(group.members[1] == standing);
    CHECK(group.members[2] == arriving);
}

// Review R5: turned around in a corridor, the members get past the leader standing on its target. No pair
// swaps tiles back and forth, and once formed the column stays put for the rest of 200 ticks.
TEST_CASE("Flow swap: members passing the leader in a corridor do not oscillate", "[sim][group][flow]") {
    World world = makeWorld(corridor(0, kMapSize - 1));
    const EntityId<Group> id = placeColumn(world, {{16, 16}, {16, 15}, {16, 14}, {16, 13}});
    REQUIRE(world.orderGroupWalk(id, {16, 16}, Direction::N, OrderSource::Player));
    const Group& group = *world.groups().get(id);
    const std::vector<EntityId<Unit>> units = group.members;

    std::vector<int> swaps(units.size() * units.size(), 0);
    int doneTick = 0;
    for (int tick = 1; tick <= 200; ++tick) {
        world.tick();
        INFO("tick " << tick);
        for (std::size_t a = 0; a < units.size(); ++a) {
            for (std::size_t b = a + 1; b < units.size(); ++b) {
                if (exchangeStarted(unitOf(world, units[a]), unitOf(world, units[b]))) {
                    INFO("units " << a << " and " << b);
                    REQUIRE(++swaps[a * units.size() + b] == 1);
                }
            }
        }
        if (doneTick == 0 && group.order == GroupOrder::None) {
            doneTick = tick;
        }
        for (std::size_t i = 0; doneTick != 0 && i < units.size(); ++i) {
            REQUIRE_FALSE(unitOf(world, units[i]).isStepping());
        }
    }
    INFO("done at tick " << doneTick);
    REQUIRE(doneTick != 0);
    CHECK(group.members[0] == units[0]); // the leader is never target-swapped
    for (std::size_t i = 0; i < group.members.size(); ++i) {
        INFO("slot " << i);
        CHECK(unitOf(world, group.members[i]).tile == TilePos{16, 16 + static_cast<std::int32_t>(i)});
    }
}

// Code review of F5: a member stepping back onto the tile it left a few ticks ago by a target exchange
// lifts the no-return rule (ADR-0013 pkt 8 and 9). Bunched up in the dead end, the last one of the four
// overshoots its target and comes back to it by an exchange (tick 113); it must end in its slot.
TEST_CASE("Flow swap: an exchange onto the tile just left completes the order", "[sim][group][flow]") {
    World world = makeWorld(deadEnd());
    const EntityId<Group> id = placeColumn(world, {{16, 17}, {13, 23}, {13, 22}, {14, 23}});
    const Group& group = *world.groups().get(id);
    const std::vector<EntityId<Unit>> units = group.members;
    REQUIRE(world.orderGroupWalk(id, {16, 12}, Direction::N, OrderSource::Player));
    bool exchanged = false;
    for (int tick = 1; tick <= 300 && group.order != GroupOrder::None; ++tick) {
        world.tick();
        exchanged = exchanged || group.members != units;
    }
    REQUIRE(group.order == GroupOrder::None);
    CHECK(exchanged);
    CHECK(group.members[0] == units[0]);
    for (std::size_t i = 0; i < group.members.size(); ++i) {
        INFO("slot " << i);
        CHECK(unitOf(world, group.members[i]).tile == TilePos{16, 12 + static_cast<std::int32_t>(i)});
        CHECK_FALSE(unitOf(world, group.members[i]).isStepping());
    }
}

// ADR-0013 pkt 9, ADR-0009 pkt 1: two diagonal neighbours swapping tiles hold their shared vertex on both
// diagonals while they step, and release it when they arrive.
TEST_CASE("Flow swap: a diagonal tile swap enters and leaves the vertex twice", "[sim][group][flow]") {
    World world = makeWorld(Terrain(kMapSize, kMapSize));
    // Facing NE with two to a row, the second slot is one tile up and to the left of the leader's.
    const std::vector<World::MemberPlacement> placements{{kSoldier, {15, 15}, 100},
                                                         {kSoldier, {16, 16}, 100}};
    const EntityId<Group> id = world.insertGroup(0, Direction::NE, 2, placements);
    REQUIRE_FALSE(id.empty());
    REQUIRE(world.orderGroupWalk(id, {16, 16}, Direction::NE, OrderSource::Player));
    const Group& group = *world.groups().get(id);
    REQUIRE(targetOf(world, group.members[0]) == TilePos{16, 16});
    REQUIRE(targetOf(world, group.members[1]) == TilePos{15, 15});

    world.tick();
    REQUIRE(exchangeStarted(unitOf(world, group.members[0]), unitOf(world, group.members[1])));
    // The other diagonal through the shared vertex is shut while the two step, the swap's own is not.
    CHECK_FALSE(world.vertexOccupancy().canCross({15, 16}, {16, 15}));
    CHECK_FALSE(world.vertexOccupancy().canCross({16, 15}, {15, 16}));
    for (int tick = 2; tick <= 40 && group.order != GroupOrder::None; ++tick) {
        world.tick();
    }
    REQUIRE(group.order == GroupOrder::None);
    CHECK(unitOf(world, group.members[0]).tile == TilePos{16, 16});
    CHECK(unitOf(world, group.members[1]).tile == TilePos{15, 15});
    CHECK(world.vertexOccupancy().canCross({15, 15}, {16, 16}));
    CHECK(world.vertexOccupancy().canCross({16, 16}, {15, 15}));
    CHECK(world.vertexOccupancy().canCross({15, 16}, {16, 15}));
    CHECK(world.vertexOccupancy().canCross({16, 15}, {15, 16}));
}

// Save and load in the middle of a tile exchange and right after a target exchange: the loaded world
// replays to the same hashes.
TEST_CASE("Flow swap: a save during an exchange replays to the same hashes", "[sim][group][flow][save]") {
    {
        World world = makeWorld(corridor(0, kMapSize - 1));
        const EntityId<Group> id = placeColumn(world, {{16, 16}, {16, 15}});
        REQUIRE(world.orderGroupWalk(id, {16, 15}, Direction::N, OrderSource::Player));
        world.tick();
        const Group& group = *world.groups().get(id);
        REQUIRE(exchangeStarted(unitOf(world, group.members[0]), unitOf(world, group.members[1])));
        requireReplaysAfterSave(world, 60);
    }
    World world = makeWorld(deadEnd());
    const EntityId<Group> id = placeColumn(world, {{16, 13}, {16, 15}, {13, 13}});
    REQUIRE(world.orderGroupWalk(id, {16, 12}, Direction::N, OrderSource::Player));
    const Group& group = *world.groups().get(id);
    const std::vector<EntityId<Unit>> units = group.members;
    for (int tick = 1; tick <= 400 && group.members == units; ++tick) {
        world.tick();
    }
    REQUIRE(group.members != units); // a target exchange has just happened
    requireReplaysAfterSave(world, 120);
}
