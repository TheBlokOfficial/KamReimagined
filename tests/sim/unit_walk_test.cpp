#include "archive_helpers.hpp"

#include <kr/core/fixed.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using kr::core::ReadError;
using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::StayAction;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitDefinitions;
using kr::sim::UnitType;
using kr::sim::VertexOccupancy;
using kr::sim::WalkAction;
using kr::sim::World;
using kr::sim::test::hashOfState;
using kr::sim::test::loadState;
using kr::sim::test::saveState;

namespace {

    constexpr UnitType kSerf{0};  // Speed 24
    constexpr UnitType kScout{1}; // Speed 40
    constexpr UnitType kStill{2}; // Speed 0: cannot walk

    // Step ticks as stepTicksTable gives them from the shipped movement.json (data tests pin those).
    UnitDefinitions unitDefinitions() {
        UnitDefinitions definitions;
        for (std::uint8_t id = 0; id < 3; ++id) {
            kr::data::UnitTypeDefinition type;
            type.id = id;
            type.key = "type_" + std::to_string(id);
            definitions.types.types.push_back(type);
        }
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.stats.resize(3);
        definitions.stepTicks = {{10, 14, 7, 9}, {6, 8, 4, 6}, {}};
        // No push: a walker blocked by an idle unit just waits (interaction_test covers the rows).
        definitions.interaction.push = 1000;
        return definitions;
    }

    // Every tile walkable: a walk checks its next tile for a new obstacle before each step.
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

    World makeWorld() {
        constexpr std::uint64_t kSeed = 1; // a fixed match seed
        return World(Terrain(10, 10), kSeed, {}, unitDefinitions(), passabilityRules());
    }

    EntityId<Unit> place(World& world, UnitType type, TilePos tile, Direction direction = Direction::S) {
        const EntityId<Unit> id = world.insertUnit(type, 0, tile, direction, 100);
        REQUIRE_FALSE(id.empty());
        return id;
    }

    const Unit& unitOf(const World& world, EntityId<Unit> id) {
        const Unit* unit = world.units().get(id);
        REQUIRE(unit != nullptr);
        return *unit;
    }

    // Ticks after which the unit stands exactly on a node it stepped to, until the walk ends.
    std::vector<std::uint32_t> arrivalTicks(World& world, EntityId<Unit> id, std::uint32_t ticks) {
        std::vector<std::uint32_t> arrivals;
        for (std::uint32_t i = 0; i < ticks; ++i) {
            world.tick();
            const Unit& unit = unitOf(world, id);
            if (unit.stepTotal > 0 && unit.step == unit.stepTotal) {
                arrivals.push_back(world.tickCount());
            }
        }
        return arrivals;
    }

    bool vertexOccupancyIsRebuild(const World& world) {
        VertexOccupancy rebuilt(world.terrain().width(), world.terrain().height());
        return rebuilt.rebuild(world.units()) && rebuilt == world.vertexOccupancy();
    }

    std::size_t uniqueOffset(const std::vector<std::byte>& bytes, const std::vector<std::byte>& pattern) {
        const auto found = std::ranges::search(bytes, pattern);
        REQUIRE(found.begin() != bytes.end());
        REQUIRE(std::ranges::search(found.end(), bytes.end(), pattern.begin(), pattern.end()).empty());
        return static_cast<std::size_t>(found.begin() - bytes.begin());
    }

}

TEST_CASE("makeUnitDefinitions gives each type the step ticks of its speed", "[sim][unit][walk]") {
    kr::data::UnitDatFile dat;
    dat.records.resize(2);
    dat.records[0].stats.speed = 40;
    dat.records[1].stats.speed = 24;
    kr::data::UnitTypeTable table = unitDefinitions().types;
    table.types[0].datRecord = 1;
    table.types[1].datRecord = 0;
    table.types[2].datRecord = 7; // no record: Speed 0
    const kr::data::SpeedRules speed{.divisor = 240, .diagonalPercent = 141, .stormPercent = 150};

    const UnitDefinitions definitions = kr::sim::makeUnitDefinitions(table, dat, speed);
    CHECK(definitions.stepTicksOf(kSerf) == kr::data::StepTicks{10, 14, 7, 9});
    CHECK(definitions.stepTicksOf(kScout) == kr::data::StepTicks{6, 8, 4, 6});
    CHECK(definitions.stepTicksOf(kStill) == kr::data::StepTicks{});
    CHECK(definitions.stepTicksOf(UnitType{3}) == kr::data::StepTicks{});
    // Without movement rules no type can walk.
    CHECK(kr::sim::makeUnitDefinitions(table, dat, {}).stepTicksOf(kSerf) == kr::data::StepTicks{});
}

TEST_CASE("Steps take 10/14 ticks at Speed 24 and 6/8 at Speed 40 (T2)", "[sim][unit][walk]") {
    World world = makeWorld();
    const EntityId<Unit> serf = place(world, kSerf, {1, 1});
    const EntityId<Unit> scout = place(world, kScout, {1, 5});
    const std::vector<Direction> route{Direction::E, Direction::E, Direction::SE};
    REQUIRE(world.walkUnit(serf, route));
    REQUIRE(world.walkUnit(scout, route));

    std::vector<std::uint32_t> serfArrivals;
    std::vector<std::uint32_t> scoutArrivals;
    for (int i = 0; i < 40; ++i) {
        world.tick();
        for (auto [id, arrivals] : {std::pair{serf, &serfArrivals}, std::pair{scout, &scoutArrivals}}) {
            const Unit& unit = unitOf(world, id);
            if (unit.stepTotal > 0 && unit.step == unit.stepTotal) {
                arrivals->push_back(world.tickCount());
            }
        }
    }
    CHECK(serfArrivals == std::vector<std::uint32_t>{10, 20, 34});
    CHECK(scoutArrivals == std::vector<std::uint32_t>{6, 12, 20});

    // The tick after the last arrival ends the walk: the unit stands on the last node.
    const Unit& unit = unitOf(world, serf);
    CHECK(unit.tile == TilePos{4, 2});
    CHECK(unit.next == unit.tile);
    CHECK(unit.step == 0);
    CHECK(unit.stepTotal == 0);
    CHECK(std::holds_alternative<StayAction>(unit.action));
    CHECK(world.unitAt({4, 2}) == serf);
}

TEST_CASE("A step reserves the next tile and frees the current one in the tick it starts (T2)",
          "[sim][unit][walk]") {
    World world = makeWorld();
    const EntityId<Unit> serf = place(world, kSerf, {2, 2});
    const std::vector<Direction> route{Direction::E};
    REQUIRE(world.walkUnit(serf, route));
    CHECK(world.unitAt({2, 2}) == serf); // nothing happens before the tick

    world.tick();
    const Unit& unit = unitOf(world, serf);
    CHECK(unit.tile == TilePos{2, 2});
    CHECK(unit.next == TilePos{3, 2});
    CHECK(unit.step == 1);
    CHECK(unit.stepTotal == 10);
    CHECK(world.unitAt({2, 2}).empty());
    CHECK(world.unitAt({3, 2}) == serf);

    // A unit placed later may take the tile left behind at once.
    CHECK_FALSE(world.insertUnit(kSerf, 0, {2, 2}, Direction::N, 1).empty());
}

TEST_CASE("Walks start in the tick after walkUnit and lower slots win a tie for a tile",
          "[sim][unit][walk]") {
    World world = makeWorld();
    const EntityId<Unit> first = place(world, kSerf, {2, 2});
    const EntityId<Unit> second = place(world, kSerf, {4, 2});
    const std::vector<Direction> east{Direction::E};
    const std::vector<Direction> west{Direction::W};
    REQUIRE(world.walkUnit(first, east));
    REQUIRE(world.walkUnit(second, west));
    world.tick();
    CHECK(world.unitAt({3, 2}) == first);
    CHECK(unitOf(world, first).step == 1);
    CHECK_FALSE(unitOf(world, second).isStepping()); // waits, without interactions yet
}

TEST_CASE("The logical tile switches after half of the step's moves (T3)", "[sim][unit][walk]") {
    struct Case {
        UnitType type;
        Direction direction;
        std::uint16_t switchAfter;
    };
    for (const Case c : {Case{kSerf, Direction::E, 5}, Case{kSerf, Direction::SE, 7},
                         Case{kScout, Direction::E, 3}, Case{kScout, Direction::SE, 4}}) {
        World world = makeWorld();
        const EntityId<Unit> id = place(world, c.type, {2, 2});
        const std::vector<Direction> route{c.direction};
        REQUIRE(world.walkUnit(id, route));
        const TilePos target = kr::sim::neighbour({2, 2}, c.direction);
        for (std::uint16_t moves = 1; moves < c.switchAfter; ++moves) {
            world.tick();
            REQUIRE(unitOf(world, id).step == moves);
            CHECK(unitOf(world, id).logicalTile() == TilePos{2, 2});
        }
        world.tick();
        CHECK(unitOf(world, id).logicalTile() == target);
    }
}

TEST_CASE("The snapshot shows the position along the step", "[sim][unit][walk][snapshot]") {
    World world = makeWorld();
    const EntityId<Unit> serf = place(world, kSerf, {2, 2});
    const std::vector<Direction> route{Direction::SE};
    REQUIRE(world.walkUnit(serf, route));
    for (int i = 0; i < 7; ++i) {
        world.tick();
    }
    const auto& current = world.unitSnapshot().current;
    const auto half = kr::core::Fixed::fromRatio(5, 2).raw();
    CHECK(current.posX[serf.slot] == half);
    CHECK(current.posY[serf.slot] == half);
    CHECK(current.flags[serf.slot] == 0);
    CHECK(world.unitSnapshot().previous.posX[serf.slot] == kr::core::Fixed::fromRatio(2 * 14 + 6, 14).raw());
}

TEST_CASE("A diagonal step blocks the crossing diagonal until its arrival is processed (T4)",
          "[sim][unit][walk]") {
    // The first unit crosses vertex (3, 3) NW-SE; the second wants to cross it NE-SW.
    SECTION("the waiting unit has the higher slot: it starts in the arrival's next tick") {
        World world = makeWorld();
        const EntityId<Unit> first = place(world, kSerf, {2, 2});
        const EntityId<Unit> second = place(world, kSerf, {3, 2});
        const std::vector<Direction> southEast{Direction::SE};
        const std::vector<Direction> southWest{Direction::SW};
        REQUIRE(world.walkUnit(first, southEast));
        REQUIRE(world.walkUnit(second, southWest));
        for (int i = 0; i < 14; ++i) {
            world.tick();
            CHECK_FALSE(unitOf(world, second).isStepping());
            CHECK(vertexOccupancyIsRebuild(world));
        }
        REQUIRE(unitOf(world, first).step == 14); // arrived, not yet processed: the vertex is still in use
        world.tick();
        CHECK_FALSE(unitOf(world, first).isStepping());
        CHECK(unitOf(world, second).next == TilePos{2, 3});
        CHECK(unitOf(world, second).step == 1);
        CHECK(vertexOccupancyIsRebuild(world));
    }
    SECTION("the waiting unit has the lower slot: it sees the vertex free one tick later") {
        World world = makeWorld();
        const EntityId<Unit> second = place(world, kSerf, {3, 2});
        const EntityId<Unit> first = place(world, kSerf, {2, 2});
        const std::vector<Direction> southEast{Direction::SE};
        const std::vector<Direction> southWest{Direction::SW};
        REQUIRE(world.walkUnit(first, southEast));
        world.tick(); // the first unit takes the vertex before the second asks for it
        REQUIRE(world.walkUnit(second, southWest));
        for (int i = 0; i < 14; ++i) {
            world.tick();
        }
        CHECK_FALSE(unitOf(world, second).isStepping());
        world.tick();
        CHECK(unitOf(world, second).step == 1);
    }
    SECTION("a straight step beside the diagonal does not wait, and takes the tile just left") {
        World world = makeWorld();
        const EntityId<Unit> first = place(world, kSerf, {2, 2});
        const EntityId<Unit> second = place(world, kSerf, {3, 2});
        const std::vector<Direction> southEast{Direction::SE};
        const std::vector<Direction> west{Direction::W};
        REQUIRE(world.walkUnit(first, southEast));
        REQUIRE(world.walkUnit(second, west));
        world.tick();
        CHECK(unitOf(world, second).next == TilePos{2, 2});
        CHECK(unitOf(world, second).step == 1);
    }
}

TEST_CASE("Walk animation starts at the still frame, freezes while waiting and keeps the direction (T5)",
          "[sim][unit][walk]") {
    World world = makeWorld();
    const EntityId<Unit> blocker = place(world, kSerf, {3, 3});
    const EntityId<Unit> walker = place(world, kSerf, {2, 2}, Direction::N);
    CHECK(unitOf(world, walker).animStep == 10); // still frame of N
    const std::vector<Direction> route{Direction::E, Direction::S};
    REQUIRE(world.walkUnit(walker, route));

    world.tick();
    CHECK(unitOf(world, walker).direction == Direction::E); // turns with the first move, no turning tick
    CHECK(unitOf(world, walker).animStep == 11);
    arrivalTicks(world, walker, 9);
    REQUIRE(unitOf(world, walker).step == 10);
    CHECK(unitOf(world, walker).animStep == 20);

    // (3, 3) is held: the walker waits on (3, 2) facing east with a frozen frame.
    for (int i = 0; i < 5; ++i) {
        world.tick();
        const Unit& unit = unitOf(world, walker);
        CHECK(unit.tile == TilePos{3, 2});
        CHECK_FALSE(unit.isStepping());
        CHECK(unit.direction == Direction::E);
        CHECK(unit.animStep == 20);
        CHECK(std::holds_alternative<WalkAction>(unit.action));
    }

    // The blocker leaves; the walker, updated after it (higher slot), follows in the same tick.
    const std::vector<Direction> away{Direction::S};
    REQUIRE(world.walkUnit(blocker, away));
    world.tick();
    CHECK(unitOf(world, walker).next == TilePos{3, 3});
    CHECK(unitOf(world, walker).direction == Direction::S);
    CHECK(unitOf(world, walker).animStep == 21);

    // The walk ends standing, with the still frame of the last direction.
    for (int i = 0; i < 30; ++i) {
        world.tick();
    }
    CHECK(std::holds_alternative<StayAction>(unitOf(world, walker).action));
    CHECK(unitOf(world, walker).animStep == 14); // still frame of S
}

TEST_CASE("A walk ends at once for a step off the map or a unit that cannot walk", "[sim][unit][walk]") {
    World world = makeWorld();
    const EntityId<Unit> edge = place(world, kSerf, {0, 0}, Direction::E);
    const EntityId<Unit> still = place(world, kStill, {5, 5}, Direction::E);
    const std::vector<Direction> route{Direction::W};
    REQUIRE(world.walkUnit(edge, route));
    REQUIRE(world.walkUnit(still, route));
    world.tick();
    for (const EntityId<Unit> id : {edge, still}) {
        CHECK(std::holds_alternative<StayAction>(unitOf(world, id).action));
        CHECK_FALSE(unitOf(world, id).isStepping());
        CHECK(unitOf(world, id).animStep == 12);
    }

    CHECK_FALSE(world.walkUnit({}, route));
    const std::vector<Direction> tooLong(WalkAction::kMaxRouteLength + 1, Direction::N);
    CHECK_FALSE(world.walkUnit(edge, tooLong));
}

TEST_CASE("A limited stay ends in the tick its count reaches 0", "[sim][unit]") {
    // Stays with a limit come from tasks later; World starts them only through a load.
    World world = makeWorld();
    const EntityId<Unit> id = place(world, kSerf, {2, 2});
    auto bytes = saveState(world);
    Unit unit = unitOf(world, id);
    const auto record = saveState(unit);
    unit.action = StayAction{.ticksLeft = 2, .locked = true};
    const auto limited = saveState(unit);
    REQUIRE(limited.size() == record.size());
    std::ranges::copy(limited, bytes.begin() + static_cast<std::ptrdiff_t>(uniqueOffset(bytes, record)));
    REQUIRE(loadState(bytes, world) == ReadError::None);

    world.tick();
    CHECK(std::get<StayAction>(unitOf(world, id).action) == StayAction{.ticksLeft = 1, .locked = true});
    world.tick();
    CHECK(std::get<StayAction>(unitOf(world, id).action) == StayAction{});
}

TEST_CASE("Step fields and the route are saved and hashed; caches are rebuilt on load", "[sim][unit][walk]") {
    World world = makeWorld();
    const EntityId<Unit> serf = place(world, kSerf, {2, 2});
    const std::vector<Direction> route{Direction::SE, Direction::E};
    REQUIRE(world.walkUnit(serf, route));
    for (int i = 0; i < 4; ++i) {
        world.tick();
    }
    const auto bytes = saveState(world);
    World loaded = makeWorld();
    REQUIRE(loadState(bytes, loaded) == ReadError::None);
    CHECK(saveState(loaded) == bytes);
    CHECK(hashOfState(loaded) == hashOfState(world));
    CHECK(loaded.occupancy() == world.occupancy());
    CHECK(loaded.vertexOccupancy() == world.vertexOccupancy());
    CHECK(loaded.unitAt({3, 3}) == serf);

    // Both continue alike.
    for (int i = 0; i < 30; ++i) {
        world.tick();
        loaded.tick();
        REQUIRE(hashOfState(loaded) == hashOfState(world));
    }
    CHECK(unitOf(loaded, serf).tile == TilePos{4, 3});

    // Every step field and the route are in the hash.
    Unit walking;
    walking.next = {1, 0};
    walking.step = 3;
    walking.stepTotal = 10;
    walking.action = WalkAction{.route = {3, 2}, .routeIndex = 1, .target = {4, 4}, .distance100 = 100};
    const auto hash = hashOfState(walking);
    auto changed = [&](auto&& change) {
        Unit copy = walking;
        change(copy);
        return hashOfState(copy) != hash;
    };
    CHECK(changed([](Unit& u) { u.next.x = 0; }));
    CHECK(changed([](Unit& u) { u.next.y = 1; }));
    CHECK(changed([](Unit& u) { ++u.step; }));
    CHECK(changed([](Unit& u) { ++u.stepTotal; }));
    CHECK(changed([](Unit& u) { u.exchanging = true; }));
    CHECK(changed([](Unit& u) { std::get<WalkAction>(u.action).route[1] = 4; }));
    CHECK(changed([](Unit& u) { std::get<WalkAction>(u.action).routeIndex = 2; }));
    CHECK(changed([](Unit& u) { std::get<WalkAction>(u.action).target.y = 5; }));
    CHECK(changed([](Unit& u) { std::get<WalkAction>(u.action).distance100 = WalkAction::kNoGoal; }));
}

TEST_CASE("World load rejects inconsistent steps", "[sim][unit][walk][archive]") {
    World world = makeWorld();
    const EntityId<Unit> serf = place(world, kSerf, {2, 2});
    const std::vector<Direction> route{Direction::E};
    REQUIRE(world.walkUnit(serf, route));
    world.tick();
    const auto bytes = saveState(world);
    const std::size_t at = uniqueOffset(bytes, saveState(unitOf(world, serf)));
    World target = makeWorld();
    const auto before = saveState(target);

    // Record offsets as in unit_test.cpp: next x at +30, step (2) at +38, stepTotal (2) at +40.
    SECTION("step beyond stepTotal") {
        auto broken = bytes;
        broken[at + 38] = std::byte{11};
        CHECK(loadState(broken, target) == ReadError::InvalidValue);
    }
    SECTION("step 0 while stepping") {
        auto broken = bytes;
        broken[at + 38] = std::byte{0};
        CHECK(loadState(broken, target) == ReadError::InvalidValue);
    }
    SECTION("next not a neighbour") {
        auto broken = bytes;
        broken[at + 30] = std::byte{5};
        CHECK(loadState(broken, target) == ReadError::InvalidValue);
    }
    SECTION("route code out of range") {
        auto broken = bytes;
        // After the record's fixed part: action index 1, route length (4), the code.
        REQUIRE(broken[at + 43] == std::byte{1});
        REQUIRE(broken[at + 44] == std::byte{1});
        broken[at + 48] = std::byte{8};
        CHECK(loadState(broken, target) == ReadError::InvalidValue);
    }
    SECTION("goal target far off the map") {
        // After the code: routeIndex (2), target x and y (4 each), distance100 (4); kNoGoal, no target yet.
        auto broken = bytes;
        for (std::size_t i = 51; i < 59; ++i) {
            REQUIRE(broken[at + i] == std::byte{0});
        }
        for (std::size_t i = 59; i < 63; ++i) {
            REQUIRE(broken[at + i] == std::byte{0xFF});
            broken[at + i] = std::byte{0};
        }
        broken[at + 59] = std::byte{100}; // distance100 = 100: a goal at (0, 0)
        World valid = makeWorld();
        REQUIRE(loadState(broken, valid) == ReadError::None);
        broken[at + 54] = std::byte{0x80}; // target x = INT32_MIN
        CHECK(loadState(broken, target) == ReadError::InvalidValue);
    }
    CHECK(saveState(target) == before);
}
