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
#include <map>
#include <string>
#include <vector>

// Specification tests of the Flow step phase (ADR-0013 pkt 8, pkt 14; design review alt-movement-v2 R1, R2).

using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::Group;
using kr::sim::GroupOrder;
using kr::sim::MovementMode;
using kr::sim::OrderSource;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitType;
using kr::sim::VertexOccupancy;
using kr::sim::World;

namespace {

    constexpr UnitType kSoldier{0};
    constexpr std::uint64_t kSeed = 5;
    constexpr std::int32_t kMapSize = 64;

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
        definitions.stepTicks = {{10, 14, 7, 9}}; // Speed 24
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

    World makeWorld(MovementMode mode = MovementMode::Flow) {
        return World(Terrain(kMapSize, kMapSize), kSeed, {}, unitDefinitions(), passabilityRules(), mode);
    }

    TilePos slotTile(TilePos origin, Direction direction, std::size_t index, std::int32_t unitsPerRow) {
        const TilePos offset = kr::sim::groupOffset(direction, static_cast<std::int32_t>(index), unitsPerRow);
        return {origin.x + offset.x, origin.y + offset.y};
    }

    EntityId<Group> insertBlock(World& world, TilePos origin, std::size_t count, std::int32_t unitsPerRow) {
        std::vector<World::MemberPlacement> placements;
        for (std::size_t i = 0; i < count; ++i) {
            placements.push_back({kSoldier, slotTile(origin, Direction::N, i, unitsPerRow), 100});
        }
        const EntityId<Group> id =
            world.insertGroup(0, Direction::N, static_cast<std::uint8_t>(unitsPerRow), placements);
        REQUIRE_FALSE(id.empty());
        return id;
    }

    std::uint64_t stateHash(const World& world) {
        kr::core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

    // Ticks until the order ends or `limit` passes; `perTick` sees the world after each tick. Returns the
    // ticks used.
    template <class F> int runOrder(World& world, const Group& group, int limit, F&& perTick) {
        int ticks = 0;
        while (ticks < limit && group.order != GroupOrder::None) {
            world.tick();
            ++ticks;
            perTick(ticks);
        }
        return ticks;
    }

    void checkOnTargets(const World& world, const Group& group, TilePos origin, std::int32_t unitsPerRow) {
        for (std::size_t i = 0; i < group.members.size(); ++i) {
            INFO("slot " << i);
            const Unit& unit = *world.units().get(group.members[i]);
            CHECK(unit.tile == slotTile(origin, group.direction, i, unitsPerRow));
            CHECK_FALSE(unit.isStepping());
        }
    }

    // Diagonal steps in flight must not cross each other, and the world's vertex counts must equal a rebuild
    // from the units (R2: a vertex is entered once per step).
    void checkVertices(const World& world, const Group& group) {
        std::map<std::pair<std::int32_t, std::int32_t>, bool> diagonalOf; // vertex -> true for NW-SE
        for (const EntityId<Unit> id : group.members) {
            const Unit& unit = *world.units().get(id);
            const std::int32_t dx = unit.next.x - unit.tile.x;
            const std::int32_t dy = unit.next.y - unit.tile.y;
            if (dx == 0 || dy == 0) {
                continue;
            }
            const std::pair vertex{std::max(unit.tile.x, unit.next.x), std::max(unit.tile.y, unit.next.y)};
            const bool nwSe = dx == dy;
            const auto [it, fresh] = diagonalOf.try_emplace(vertex, nwSe);
            REQUIRE((fresh || it->second == nwSe));
        }
        VertexOccupancy rebuilt(kMapSize, kMapSize);
        REQUIRE(rebuilt.rebuild(world.units()));
        REQUIRE(rebuilt == world.vertexOccupancy());
    }

}

// Review R1: the phase completes arrived steps, so the period of a Flow member is its step time, 10 and 14.
TEST_CASE("Flow phase: straight steps take 10 ticks and diagonal steps 14 at Speed 24",
          "[sim][group][flow]") {
    World world = makeWorld();
    const EntityId<Group> id = insertBlock(world, {20, 40}, 1, 1);
    REQUIRE(world.orderGroupWalk(id, {32, 30}, Direction::N, OrderSource::Player));
    const Unit& unit = *world.units().get(world.groups().get(id)->members.front());
    int straight = 0;
    int diagonal = 0;
    int lastChange = 0;
    TilePos lastTile = unit.tile;
    for (int tick = 1; tick <= 400 && unit.tile != TilePos{32, 30}; ++tick) {
        world.tick();
        if (unit.tile == lastTile) {
            continue;
        }
        const bool isDiagonal = unit.tile.x != lastTile.x && unit.tile.y != lastTile.y;
        if (lastChange != 0) {
            INFO("arrival at tick " << tick << " on " << unit.tile.x << "," << unit.tile.y);
            CHECK(tick - lastChange == (isDiagonal ? 14 : 10));
            (isDiagonal ? diagonal : straight) += 1;
        }
        lastChange = tick;
        lastTile = unit.tile;
    }
    CHECK(unit.tile == TilePos{32, 30});
    CHECK(diagonal >= 4);
    CHECK(straight >= 1);
}

// Review R2 and R7: diagonal steps enter their vertex once, and no two members cross diagonals of a square.
TEST_CASE("Flow phase: a block marching diagonally and turning never crosses diagonals",
          "[sim][group][flow]") {
    World world = makeWorld();
    const EntityId<Group> id = insertBlock(world, {24, 40}, 16, 4);
    const Group& group = *world.groups().get(id);
    REQUIRE(world.orderGroupWalk(id, {36, 28}, Direction::NE, OrderSource::Player));
    const int march = runOrder(world, group, 600, [&](int) { checkVertices(world, group); });
    REQUIRE(group.order == GroupOrder::None);
    CHECK(march > 100);
    REQUIRE(world.orderGroupFormation(id, 3, 0));
    runOrder(world, group, 600, [&](int) { checkVertices(world, group); });
    REQUIRE(group.order == GroupOrder::None);
    CHECK(world.vertexOccupancy() == VertexOccupancy(kMapSize, kMapSize));
}

TEST_CASE("Flow phase: a 4x4 block turning 90 degrees on the spot ends on its targets",
          "[sim][group][flow]") {
    constexpr TilePos kOrigin{32, 32};
    World world = makeWorld();
    const EntityId<Group> id = insertBlock(world, kOrigin, 16, 4);
    const Group& group = *world.groups().get(id);
    REQUIRE(world.orderGroupFormation(id, 2, 0));
    const int ticks = runOrder(world, group, 400, [](int) {});
    INFO("ticks " << ticks);
    REQUIRE(group.order == GroupOrder::None);
    CHECK(group.direction == Direction::E);
    checkOnTargets(world, group, kOrigin, 4);
    CHECK(world.units().get(group.members[0])->tile == slotTile(kOrigin, Direction::E, 0, 4));
}

// ADR-0013 pkt 8 (no-return), pkt 12: n = 100, 20 tiles away. A member never begins a step back onto the tile
// it arrived from within noReturnTicks, unless that tile is its target or the step is an exchange (pkt 9).
TEST_CASE("Flow phase: a 10x10 block walks 20 tiles into formation without turning back",
          "[sim][group][flow]") {
    constexpr TilePos kStart{30, 50};
    constexpr TilePos kTarget{30, 30};
    constexpr std::int32_t kPerRow = 10;
    const std::uint32_t noReturn = unitDefinitions().flow.noReturnTicks;
    REQUIRE(noReturn > 0);
    World world = makeWorld();
    const EntityId<Group> id = insertBlock(world, kStart, 100, kPerRow);
    REQUIRE(world.orderGroupWalk(id, kTarget, Direction::N, OrderSource::Player));
    const Group& group = *world.groups().get(id);

    struct Watch {
        TilePos tile;
        TilePos left{-1, -1};
        int arrival = 0;
    };
    std::map<std::uint32_t, Watch> watches;
    for (const EntityId<Unit> member : group.members) {
        watches[member.slot].tile = world.units().get(member)->tile;
    }
    int returns = 0;
    int base = 0;
    const auto watch = [&](int sinceOrder) {
        const int tick = base + sinceOrder;
        for (std::size_t i = 0; i < group.members.size(); ++i) {
            const Unit& unit = *world.units().get(group.members[i]);
            Watch& w = watches[group.members[i].slot];
            if (unit.tile != w.tile) {
                w.left = w.tile;
                w.tile = unit.tile;
                w.arrival = tick;
            }
            const bool back = unit.isStepping() && !unit.exchanging && unit.next == w.left &&
                              static_cast<std::uint32_t>(tick - w.arrival) < noReturn &&
                              w.left != slotTile(kTarget, group.direction, i, kPerRow);
            if (back) {
                ++returns;
                INFO("member " << i << " turned back at tick " << tick);
                CHECK_FALSE(back);
            }
        }
    };
    const int ticks = runOrder(world, group, 600, watch);
    base += ticks;
    INFO("ticks " << ticks);
    REQUIRE(group.order == GroupOrder::None);
    CHECK(returns == 0);
    checkOnTargets(world, group, kTarget, kPerRow);
    CHECK(world.units().get(group.members[0])->tile == slotTile(kTarget, group.direction, 0, kPerRow));

    // ADR-0013 pkt 14: the same block turned 90 degrees on the spot.
    REQUIRE(world.orderGroupFormation(id, 2, 0));
    const int turnTicks = runOrder(world, group, 600, watch);
    INFO("turn ticks " << turnTicks);
    REQUIRE(group.order == GroupOrder::None);
    CHECK(returns == 0);
    CHECK(group.direction == Direction::E);
    checkOnTargets(world, group, kTarget, kPerRow);
}

// ADR-0013 pkt 14: a save in mid-march loads to the state of the continuous run.
TEST_CASE("Flow phase: a save in the middle of a march continues to the same hashes", "[sim][group][flow]") {
    World world = makeWorld();
    const EntityId<Group> id = insertBlock(world, {30, 50}, 16, 4);
    REQUIRE(world.orderGroupWalk(id, {30, 36}, Direction::N, OrderSource::Player));
    for (int tick = 0; tick < 45; ++tick) {
        world.tick();
    }
    REQUIRE(world.groups().get(id)->order != GroupOrder::None);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(world), loaded) == kr::core::ReadError::None);
    REQUIRE(stateHash(loaded) == stateHash(world));
    for (int tick = 0; tick < 120; ++tick) {
        world.tick();
        loaded.tick();
        INFO("tick " << tick);
        REQUIRE(stateHash(loaded) == stateHash(world));
    }
}

TEST_CASE("Flow phase: Standard mode groups still walk into formation", "[sim][group][flow]") {
    constexpr TilePos kTarget{30, 40};
    World world = makeWorld(MovementMode::Standard);
    const EntityId<Group> id = insertBlock(world, {30, 46}, 9, 3);
    const Group& group = *world.groups().get(id);
    REQUIRE(world.orderGroupWalk(id, kTarget, Direction::N, OrderSource::Player));
    runOrder(world, group, 600, [](int) {});
    REQUIRE(group.order == GroupOrder::None);
    checkOnTargets(world, group, kTarget, 3);
}
