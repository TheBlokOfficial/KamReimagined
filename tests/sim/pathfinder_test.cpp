// Tests T6 and T7 of docs/design/reviews/movement.md §12; the numbers are KaM Remake's from
// docs/research/kam-remake/pathfinding.md (Q2 costs, Q3 goals, Q4 corners and WalkConnect, L1b route shape).

#include "archive_helpers.hpp"
#include "unit_condition.hpp"

#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/map_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/pathfinder.hpp>
#include <kr/sim/placement.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <limits>
#include <optional>
#include <queue>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::PassabilityCache;
using kr::sim::Pathfinder;
using kr::sim::PathView;
using kr::sim::Pool;
using kr::sim::Route;
using kr::sim::RouteGoal;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitOccupancy;
using kr::sim::WalkAction;
using kr::sim::World;

namespace {

    constexpr std::uint8_t kDiagonalBlocker = 7; // walkable, blocks diagonal steps across its corner
    constexpr std::uint8_t kWall = 8;            // blocks the tile
    constexpr kr::data::PathCostRules kCosts{
        .straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};

    const kr::sim::PassabilityRules& passabilityRules() {
        static const kr::sim::PassabilityRules rules = [] {
            const auto kinds =
                kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
            REQUIRE(kinds.ok());
            std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
            objects[kDiagonalBlocker].diagonalBlocked = true;
            objects[kWall].allBlocked = true;
            return kr::sim::PassabilityRules(kinds.table, objects);
        }();
        return rules;
    }

    // An open grass map with units placed straight into the pool and the occupancy.
    struct Fixture {
        Terrain terrain;
        PassabilityCache passability;
        UnitOccupancy occupancy;
        Pool<Unit> units{64};
        Pathfinder pathfinder;

        explicit Fixture(std::int32_t edge = 16) : terrain(edge, edge), occupancy(edge, edge) {}

        void addUnit(TilePos tile, bool walking) {
            Unit unit;
            unit.tile = tile;
            unit.next = tile;
            if (walking) {
                unit.action = WalkAction{};
            }
            occupancy.place(tile, units.create(unit).slot);
        }

        std::optional<Route> find(TilePos from, RouteGoal goal) {
            passability.rebuild(terrain, passabilityRules());
            const PathView view{
                .passability = passability, .occupancy = occupancy, .units = units, .costs = kCosts};
            return pathfinder.findRoute(view, {.from = from, .goal = goal});
        }
    };

    TilePos endOf(const Route& route) {
        TilePos tile = route.origin;
        for (const Direction direction : route.steps) {
            tile = kr::sim::neighbour(tile, direction);
        }
        return tile;
    }

    bool passes(const Route& route, TilePos tile) {
        TilePos at = route.origin;
        for (const Direction direction : route.steps) {
            at = kr::sim::neighbour(at, direction);
            if (at == tile) {
                return true;
            }
        }
        return false;
    }

}

TEST_CASE("Routes on open ground take KaM Remake's shapes (T6, pathfinding.md L1b)", "[sim][pathfinder]") {
    using enum Direction;
    struct Case {
        TilePos offset;
        std::vector<Direction> steps;
        std::int64_t cost;
    };
    // L1b's hand traces of the Remake's heap: diagonals last for three goals, first for (-5, -2).
    const std::vector<Case> cases{
        {{5, 2}, {E, E, E, SE, SE}, 58},
        {{5, -2}, {E, E, E, NE, NE}, 58},
        {{-5, 2}, {W, W, W, SW, SW}, 58},
        {{-5, -2}, {NW, NW, W, W, W}, 58},
        {{0, 6}, std::vector<Direction>(6, S), 60},
        {{6, 0}, std::vector<Direction>(6, E), 60},
    };
    Fixture fixture(32);
    const TilePos from{16, 16};
    for (const Case& c : cases) {
        INFO("offset " << c.offset.x << "," << c.offset.y);
        const auto route = fixture.find(from, {.target = {from.x + c.offset.x, from.y + c.offset.y}});
        REQUIRE(route.has_value());
        CHECK(route->steps == c.steps);
        CHECK(route->cost == c.cost);
    }
    const auto here = fixture.find(from, {.target = from});
    REQUIRE(here.has_value());
    CHECK(here->steps.empty());
}

TEST_CASE("Route costs: +15 for a standing unit, none for a walking one or on the target (T6)",
          "[sim][pathfinder]") {
    const TilePos from{2, 5};
    const RouteGoal goal{.target = {8, 5}};

    SECTION("a standing unit in the way is passed round") {
        Fixture fixture;
        fixture.addUnit({5, 5}, false);
        const auto route = fixture.find(from, goal);
        REQUIRE(route.has_value());
        CHECK(route->cost == 68); // 4 straight + 2 diagonal steps beat 60 + 15
        CHECK_FALSE(passes(*route, {5, 5}));
        CHECK(endOf(*route) == goal.target);
    }
    SECTION("a walking unit costs nothing") {
        Fixture fixture;
        fixture.addUnit({5, 5}, true);
        const auto route = fixture.find(from, goal);
        REQUIRE(route.has_value());
        CHECK(route->cost == 60);
        CHECK(passes(*route, {5, 5}));
    }
    SECTION("a unit on the target adds no penalty") {
        Fixture fixture;
        fixture.addUnit(goal.target, false);
        const auto route = fixture.find(from, goal);
        REQUIRE(route.has_value());
        CHECK(route->cost == 60);
    }
    SECTION("a long way round costs more than the penalty") {
        Fixture fixture;
        // A wall across the map, open only at the unit's tile (5, 5).
        for (std::int32_t y = 0; y < 16; ++y) {
            if (y != 5) {
                fixture.terrain.setTileObject(5, y, kWall);
            }
        }
        fixture.addUnit({5, 5}, false);
        const auto route = fixture.find(from, goal);
        REQUIRE(route.has_value());
        CHECK(route->cost == 75);
        CHECK(passes(*route, {5, 5}));
    }
}

TEST_CASE("Diagonal steps cut corners unless the shared corner's object blocks them (T6)",
          "[sim][pathfinder]") {
    Fixture fixture;
    // Walls touching only by corners along x + y = 10: the way across is a diagonal step between two walls.
    for (std::int32_t x = 0; x <= 10; ++x) {
        fixture.terrain.setTileObject(x, 10 - x, kWall);
    }
    // Straight south-east, crossing between the walls (5, 5) and (4, 6).
    const auto cut = fixture.find({2, 3}, {.target = {9, 10}});
    REQUIRE(cut.has_value());
    CHECK(cut->steps == std::vector<Direction>(7, Direction::SE));
    CHECK(cut->cost == 7 * 14);

    // Objects on every corner of a crossing (the lower-right tile, x + y = 11) close the gaps.
    for (std::int32_t x = 0; x <= 11; ++x) {
        fixture.terrain.setTileObject(x, 11 - x, kDiagonalBlocker);
    }
    CHECK_FALSE(fixture.find({2, 3}, {.target = {9, 10}}).has_value());
    CHECK(fixture.pathfinder.lastExpanded() == 0); // WalkConnect rules it out before the search
    // Diagonal steps elsewhere still pass.
    const auto open = fixture.find({2, 2}, {.target = {5, 4}});
    REQUIRE(open.has_value());
    CHECK(open->cost == 10 + 2 * 14);
}

TEST_CASE("A goal with a distance ends A* on a straight neighbour at d = 1 (T7)", "[sim][pathfinder]") {
    const TilePos target{8, 8};
    const RouteGoal near{.target = target, .distance100 = 100};
    // GetLengthDiag: 1 straight, 1.41 diagonal; the walk rounds it, A* does not.
    CHECK(kr::sim::routeGoalReached({7, 8}, near));
    CHECK_FALSE(kr::sim::routeGoalReached({7, 7}, near));
    CHECK(kr::sim::walkGoalReached({7, 7}, near));
    CHECK_FALSE(kr::sim::walkGoalReached({6, 7}, near)); // Round(2.41) = 2
    CHECK(kr::sim::routeGoalReached({7, 7}, {.target = target, .distance100 = 150}));

    Fixture fixture;
    const auto straight = fixture.find({2, 8}, near);
    REQUIRE(straight.has_value());
    CHECK(endOf(*straight) == TilePos{7, 8});
    CHECK(straight->cost == 50);

    const auto fromDiagonal = fixture.find({7, 7}, near);
    REQUIRE(fromDiagonal.has_value());
    REQUIRE(fromDiagonal->steps.size() == 1);
    CHECK(kr::sim::routeGoalReached(endOf(*fromDiagonal), near));

    // Like the Remake's A*, the route ends on the goal tile with the least cost plus estimate to the target,
    // not on the cheapest one to reach: from (2, 2) the target (84 + 0) beats its neighbours (80 + 10).
    const auto diagonal = fixture.find({2, 2}, near);
    REQUIRE(diagonal.has_value());
    CHECK(diagonal->steps == std::vector<Direction>(6, Direction::SE));
    CHECK(diagonal->cost == 84);

    // Unreachable within the distance: the WalkConnect test covers every tile of the ring.
    for (std::int32_t y = 6; y <= 10; ++y) {
        for (std::int32_t x = 6; x <= 10; ++x) {
            if (y == 6 || y == 10 || x == 6 || x == 10) {
                fixture.terrain.setTileObject(x, y, kWall);
            }
        }
    }
    CHECK_FALSE(fixture.find({2, 2}, near).has_value());
    CHECK(fixture.pathfinder.lastExpanded() == 0);
    CHECK(fixture.find({8, 7}, near).has_value());
}

TEST_CASE("A house goal ends A* within its distance of the nearest cell (ADR-0011 pkt 13)",
          "[sim][pathfinder]") {
    // A 3 x 3 house at (10, 10): cells x 8..10, y 8..10, walled as a house's tiles are.
    kr::data::HousePlan plan{};
    for (std::size_t row = 1; row < 4; ++row) {
        for (std::size_t column = 0; column < 3; ++column) {
            plan[row][column] = kr::data::HousePlanTile::House;
        }
    }
    const RouteGoal house{
        .target = {10, 10}, .distance100 = 100, .house = kr::sim::houseCells(plan, {10, 10})};
    REQUIRE(house.house.count == 9);
    // Euclid, no rounding: 1 straight from a cell reaches it, 1.41 diagonal does not.
    CHECK(kr::sim::routeGoalReached({7, 9}, house));
    CHECK_FALSE(kr::sim::routeGoalReached({7, 7}, house));
    CHECK_FALSE(kr::sim::walkGoalReached({7, 7}, house));

    Fixture fixture;
    for (std::int32_t y = 8; y <= 10; ++y) {
        for (std::int32_t x = 8; x <= 10; ++x) {
            fixture.terrain.setTileObject(x, y, kWall);
        }
    }
    const auto straight = fixture.find({2, 9}, house);
    REQUIRE(straight.has_value());
    CHECK(endOf(*straight) == TilePos{7, 9});
    CHECK(straight->cost == 50);

    const auto corner = fixture.find({2, 2}, house);
    REQUIRE(corner.has_value());
    CHECK(kr::sim::nearestCellDistance2(endOf(*corner), house.house) == 1);
    CHECK(corner->cost == 80);
}

TEST_CASE("A house goal without cells is never reached (S44)", "[sim][pathfinder]") {
    // Constant-evaluated, so an overflow in the test fails the build rather than passing by chance.
    constexpr RouteGoal empty{.target = {10, 10}, .distance100 = 1099, .house = {}};
    STATIC_CHECK_FALSE(kr::sim::houseGoalReached({10, 10}, empty));
    STATIC_CHECK_FALSE(kr::sim::houseGoalReached({0, 0}, empty));
}

namespace {

    constexpr kr::sim::UnitType kWalker{0};

    World makeWorld(Terrain terrain, kr::data::PathCostRules costs = kCosts,
                    kr::data::HouseTypeTable houses = {}) {
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition type;
        type.key = "walker";
        definitions.types.types.push_back(type);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        definitions.stats.resize(1);
        definitions.stepTicks = {{10, 14, 7, 9}};
        definitions.pathCost = costs;
        definitions.walk.closestTileDepth = 256; // movement.json, GetClosestTile (pathfinding.md Q3)
        return World(std::move(terrain), 1, std::move(houses), std::move(definitions), passabilityRules());
    }

    const Unit& unitOf(const World& world, EntityId<Unit> id) {
        const Unit* unit = world.units().get(id);
        REQUIRE(unit != nullptr);
        return *unit;
    }

}

TEST_CASE("walkUnitTo walks the Pathfinder's route", "[sim][pathfinder][walk]") {
    World world = makeWorld(Terrain(16, 16));
    const EntityId<Unit> id = world.insertUnit(kWalker, 0, {3, 3}, Direction::S, kFedCondition);
    REQUIRE(world.walkUnitTo(id, {.target = {8, 5}}));
    const auto& walk = std::get<WalkAction>(unitOf(world, id).action);
    CHECK(walk.route == std::vector<std::uint8_t>{2, 2, 2, 3, 3}); // E, E, E, SE, SE
    CHECK(walk.target == TilePos{8, 5});
    for (std::int32_t i = 0; i < 100; ++i) {
        world.tick();
    }
    CHECK(unitOf(world, id).tile == TilePos{8, 5});
    CHECK(std::holds_alternative<kr::sim::StayAction>(unitOf(world, id).action));

    // No route leaves the unit as it is.
    CHECK_FALSE(world.walkUnitTo(id, {.target = {-1, 4}}));
    CHECK_FALSE(world.walkUnitTo(id, {.target = {8, 5}, .distance100 = -5}));
    // A target far off any map is refused before any length to it is computed.
    CHECK_FALSE(
        world.walkUnitTo(id, {.target = {std::numeric_limits<std::int32_t>::min(), 0}, .distance100 = 100}));
    CHECK_FALSE(
        world.walkUnitTo(id, {.target = {4, WalkAction::kMaxTargetCoordinate + 1}, .distance100 = 100}));
    CHECK_FALSE(world.walkUnitTo(EntityId<Unit>{}, {.target = {8, 5}}));
    World noCosts = makeWorld(Terrain(16, 16), {});
    const EntityId<Unit> idle = noCosts.insertUnit(kWalker, 0, {3, 3}, Direction::S, kFedCondition);
    CHECK_FALSE(noCosts.walkUnitTo(idle, {.target = {8, 5}}));
    CHECK(std::holds_alternative<kr::sim::StayAction>(unitOf(noCosts, idle).action));
}

TEST_CASE("A walk to a distance ends on a diagonal neighbour A* would not stop on (T7)",
          "[sim][pathfinder][walk]") {
    // The target (8, 8) and three of its straight neighbours are walled, so A* heads for (9, 8); its
    // cheapest way passes (9, 7), diagonal to the target, where Round(1.41) = 1 ends the walk.
    Terrain terrain(16, 16);
    for (const TilePos wall : {TilePos{8, 8}, TilePos{8, 7}, TilePos{7, 8}, TilePos{8, 9}}) {
        terrain.setTileObject(wall.x, wall.y, kWall);
    }
    World world = makeWorld(std::move(terrain));
    const RouteGoal near{.target = {8, 8}, .distance100 = 100};
    const EntityId<Unit> id = world.insertUnit(kWalker, 0, {2, 2}, Direction::S, kFedCondition);
    REQUIRE(world.walkUnitTo(id, near));
    const auto route = std::get<WalkAction>(unitOf(world, id).action).route;
    TilePos end{2, 2};
    for (const std::uint8_t code : route) {
        end = kr::sim::neighbour(end, static_cast<Direction>(code));
    }
    CHECK(end == TilePos{9, 8});
    for (std::int32_t i = 0; i < 200; ++i) {
        world.tick();
    }
    CHECK(unitOf(world, id).tile == TilePos{9, 7});
    CHECK(std::holds_alternative<kr::sim::StayAction>(unitOf(world, id).action));

    // Already on a diagonal neighbour: the walk ends at once, without a step.
    const EntityId<Unit> close = world.insertUnit(kWalker, 0, {7, 9}, Direction::S, kFedCondition);
    REQUIRE(world.walkUnitTo(close, near));
    CHECK(std::get<WalkAction>(unitOf(world, close).action).route.empty());
    world.tick();
    CHECK(unitOf(world, close).tile == TilePos{7, 9});
    CHECK(std::holds_alternative<kr::sim::StayAction>(unitOf(world, close).action));
}

TEST_CASE("A ranged unit too close to a house walks out into its band (ADR-0011 pkt 13, #19)",
          "[sim][pathfinder][walk]") {
    // A 3 x 3 house at (12, 12): cells x 10..12, y 10..12; the band is 4..10.99 tiles from the nearest cell.
    kr::data::HousePlan plan{};
    for (std::size_t row = 1; row < 4; ++row) {
        for (std::size_t column = 0; column < 3; ++column) {
            plan[row][column] = kr::data::HousePlanTile::House;
        }
    }
    kr::data::HouseTypeTable houses;
    houses.types.push_back({.id = 0, .key = "house", .plan = plan});
    World world = makeWorld(Terrain(24, 24), kCosts, std::move(houses));
    const EntityId<kr::sim::House> house = world.insertBuiltHouse(0, 0, 12, 12);
    REQUIRE_FALSE(house.empty());
    const std::optional<RouteGoal> goal = world.houseGoal(house, 1099);
    REQUIRE(goal.has_value());
    const auto inBand = [&](TilePos tile) {
        const std::int64_t d2 = 10000 * kr::sim::nearestCellDistance2(tile, goal->house);
        return d2 >= 400 * 400 && d2 <= 1099 * 1099;
    };

    // The lower bound counts for the route only: the walk's test still takes a tile nearer than it.
    RouteGoal band = *goal;
    band.minDistance100 = 400;
    CHECK_FALSE(kr::sim::routeGoalReached({7, 11}, band)); // 3 tiles
    CHECK(kr::sim::routeGoalReached({6, 11}, band));       // 4 tiles
    CHECK_FALSE(kr::sim::routeGoalReached({0, 0}, band));  // 10 and 10: over 10.99
    CHECK(kr::sim::walkGoalReached({7, 11}, band));

    // One tile from the house: the walk ends on a tile of the band, a plain tile goal.
    const EntityId<Unit> close = world.insertUnit(kWalker, 0, {9, 11}, Direction::S, kFedCondition);
    REQUIRE(world.walkUnitToHouseBand(close, house, 400, 1099));
    const auto walk = std::get<WalkAction>(unitOf(world, close).action);
    CHECK_FALSE(walk.route.empty());
    CHECK(inBand(walk.target));
    CHECK(walk.distance100 == 0);
    CHECK(walk.house.empty());
    for (std::int32_t i = 0; i < 200; ++i) {
        world.tick();
    }
    CHECK(unitOf(world, close).tile == walk.target);
    CHECK(std::holds_alternative<kr::sim::StayAction>(unitOf(world, close).action));

    // Already in the band: the walk ends at once, without a step.
    const EntityId<Unit> placed = world.insertUnit(kWalker, 0, {5, 11}, Direction::S, kFedCondition);
    REQUIRE(world.walkUnitToHouseBand(placed, house, 400, 1099));
    CHECK(std::get<WalkAction>(unitOf(world, placed).action).route.empty());
    CHECK(std::get<WalkAction>(unitOf(world, placed).action).target == TilePos{5, 11});

    // A band upside down or a house that does not resolve leaves the unit as it is.
    const EntityId<Unit> idle = world.insertUnit(kWalker, 0, {9, 13}, Direction::S, kFedCondition);
    CHECK_FALSE(world.walkUnitToHouseBand(idle, house, 500, 400));
    CHECK_FALSE(world.walkUnitToHouseBand(idle, EntityId<kr::sim::House>{}, 400, 1099));
    CHECK(std::holds_alternative<kr::sim::StayAction>(unitOf(world, idle).action));
}

TEST_CASE("walkUnitTo is deterministic: the same orders give the same state hash every tick",
          "[sim][pathfinder][walk][determinism]") {
    const auto run = [] {
        // A wall across the middle, so the routes go round it and the walkers meet on the way.
        Terrain terrain(16, 16);
        for (std::int32_t y = 2; y < 14; ++y) {
            terrain.setTileObject(8, y, kWall);
        }
        World world = makeWorld(std::move(terrain));
        const std::array<std::pair<TilePos, RouteGoal>, 4> orders{{
            {{2, 2}, {.target = {13, 8}}},
            {{3, 8}, {.target = {12, 3}, .distance100 = 141}},
            {{12, 12}, {.target = {3, 3}, .distance100 = 100}},
            {{4, 13}, {.target = {13, 2}, .distance100 = 300}},
        }};
        for (const auto& [from, goal] : orders) {
            const EntityId<Unit> id = world.insertUnit(kWalker, 0, from, Direction::S, kFedCondition);
            REQUIRE(world.walkUnitTo(id, goal));
        }
        std::vector<std::uint64_t> hashes;
        for (std::int32_t i = 0; i < 300; ++i) {
            world.tick();
            hashes.push_back(kr::sim::test::hashOfState(world));
        }
        return hashes;
    };
    const std::vector<std::uint64_t> first = run();
    CHECK(first.front() != first.back());
    CHECK(run() == first);
}

TEST_CASE(
    "closestTile takes the first of 256 spiral tiles that is walkable, reachable and free (ADR-0009 pkt 6)",
    "[sim][pathfinder][placement]") {
    using kr::sim::positionFromIndex;
    const TilePos target{16, 16};
    const TilePos home{2, 2};

    SECTION("the target itself, another unit's tile is skipped, the walker's own is not") {
        World world = makeWorld(Terrain(32, 32));
        const EntityId<Unit> walker = world.insertUnit(kWalker, 0, home, Direction::S, kFedCondition);
        CHECK(world.closestTile(walker, target) == target);
        CHECK(world.closestTile(walker, home) == home);
        REQUIRE(world.insertUnit(kWalker, 0, target, Direction::S, kFedCondition) != EntityId<Unit>{});
        CHECK(world.closestTile(walker, target) == positionFromIndex(target, 1));
        CHECK(world.closestTile(EntityId<Unit>{}, target) == std::nullopt);
    }
    SECTION("tiles of another WalkConnect area are skipped") {
        // Walls on ring 2 cut the target and ring 1 off; ring 3 starts at index 25, above the target.
        Terrain terrain(32, 32);
        for (std::int32_t index = 9; index < 25; ++index) {
            const TilePos wall = positionFromIndex(target, index);
            terrain.setTileObject(wall.x, wall.y, kWall);
        }
        World world = makeWorld(std::move(terrain));
        const EntityId<Unit> walker = world.insertUnit(kWalker, 0, home, Direction::S, kFedCondition);
        CHECK(world.closestTile(walker, target) == TilePos{16, 13});
    }
    SECTION("the search stops after 256 tiles, then the walker stays") {
        for (const std::int32_t free : {255, 256}) {
            Terrain terrain(32, 32);
            for (std::int32_t index = 0; index < free; ++index) {
                const TilePos wall = positionFromIndex(target, index);
                terrain.setTileObject(wall.x, wall.y, kWall);
            }
            World world = makeWorld(std::move(terrain));
            const EntityId<Unit> walker = world.insertUnit(kWalker, 0, home, Direction::S, kFedCondition);
            INFO("first free index " << free);
            CHECK(world.closestTile(walker, target) == (free < 256 ? positionFromIndex(target, free) : home));
        }
    }
}

TEST_CASE("Routes on a KaM Remake campaign map are walkable and within 10% of Dijkstra's cost (T6)",
          "[sim][pathfinder][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const auto kinds = kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
    REQUIRE(kinds.ok());
    const auto objects =
        kr::data::readMapElements(std::filesystem::path(dir) / "data" / "defines" / "mapelem.dat");
    REQUIRE(objects.ok());
    const kr::sim::PassabilityRules rules(kinds.table, objects.elements);
    const auto file = kr::data::readMap(std::filesystem::path(dir) / "Campaigns" / "The Shattered Kingdom" /
                                        "TSK01" / "TSK01.map");
    REQUIRE(file.ok());
    Terrain terrain(file.file.verticesX - 1, file.file.verticesY - 1);
    for (std::int32_t y = 0; y < file.file.verticesY; ++y) {
        for (std::int32_t x = 0; x < file.file.verticesX; ++x) {
            const auto& tile = file.file.tiles[static_cast<std::size_t>(y * file.file.verticesX + x)];
            terrain.setVertexHeight(x, y, tile.height);
            terrain.setVertexKind(
                x, y,
                static_cast<kr::sim::TerrainKind>(
                    file.file.vertexKinds[static_cast<std::size_t>(y * file.file.verticesX + x)]));
            if (x < terrain.width() && y < terrain.height() && tile.object <= 255) {
                terrain.setTileObject(x, y, static_cast<std::uint8_t>(tile.object));
            }
        }
    }
    PassabilityCache map;
    map.rebuild(terrain, rules, kr::sim::HeightScale::Remake);
    const std::int32_t width = map.width();
    const auto indexOf = [&](TilePos tile) { return static_cast<std::size_t>(tile.y * width + tile.x); };
    std::vector<TilePos> walkable;
    for (std::int32_t y = 0; y < map.height(); ++y) {
        for (std::int32_t x = 0; x < width; ++x) {
            if (map.passable(x, y, kr::sim::Passability::Walk)) {
                walkable.push_back({x, y});
            }
        }
    }
    REQUIRE(walkable.size() > 1000);

    const UnitOccupancy occupancy(width, map.height());
    const Pool<Unit> units{1};
    const PathView view{.passability = map, .occupancy = occupancy, .units = units, .costs = kCosts};
    Pathfinder pathfinder;
    for (const std::size_t sevenths : {1U, 3U, 5U}) {
        const TilePos from = walkable[sevenths * walkable.size() / 7];
        // Dijkstra over the same steps: no estimate, no tie rules, so it checks the A*'s cost independently.
        std::vector<std::int64_t> best(static_cast<std::size_t>(width * map.height()), -1);
        using Entry = std::pair<std::int64_t, TilePos>;
        const auto later = [](const Entry& a, const Entry& b) { return a.first > b.first; };
        std::priority_queue<Entry, std::vector<Entry>, decltype(later)> open(later);
        best[indexOf(from)] = 0;
        open.push({0, from});
        while (!open.empty()) {
            const auto [cost, tile] = open.top();
            open.pop();
            if (cost > best[indexOf(tile)]) {
                continue;
            }
            for (std::int32_t code = 0; code < kr::sim::kDirectionCount; ++code) {
                const auto direction = static_cast<Direction>(code);
                const TilePos next = kr::sim::neighbour(tile, direction);
                if (!occupancy.contains(next) || !map.passable(next.x, next.y, kr::sim::Passability::Walk) ||
                    !map.canStepDiagonal(tile, next)) {
                    continue;
                }
                const std::int64_t reached = cost + (kr::sim::isDiagonal(direction) ? 14 : 10);
                if (best[indexOf(next)] < 0 || reached < best[indexOf(next)]) {
                    best[indexOf(next)] = reached;
                    open.push({reached, next});
                }
            }
        }
        for (std::size_t goal = 0; goal < walkable.size(); goal += walkable.size() / 25) {
            const TilePos to = walkable[goal];
            INFO("from " << from.x << "," << from.y << " to " << to.x << "," << to.y);
            const auto route = pathfinder.findRoute(view, {.from = from, .goal = {.target = to}});
            REQUIRE(route.has_value() == (best[indexOf(to)] >= 0));
            if (!route) {
                CHECK(pathfinder.lastExpanded() == 0);
                continue;
            }
            // The Remake's heap does not sift a node again when its cost drops, so a route may cost a few
            // percent more than the cheapest (pathfinding.md L1b).
            CHECK(route->cost >= best[indexOf(to)]);
            CHECK(route->cost <= best[indexOf(to)] * 110 / 100);
            TilePos at = from;
            std::int64_t cost = 0;
            bool walkableSteps = true;
            for (const Direction direction : route->steps) {
                const TilePos next = kr::sim::neighbour(at, direction);
                walkableSteps = walkableSteps && map.passable(next.x, next.y, kr::sim::Passability::Walk) &&
                                map.canStepDiagonal(at, next);
                cost += kr::sim::isDiagonal(direction) ? 14 : 10;
                at = next;
            }
            CHECK(walkableSteps);
            CHECK(at == to);
            CHECK(cost == route->cost);
        }
    }
}
