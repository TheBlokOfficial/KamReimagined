#include "archive_helpers.hpp"
#include "unit_condition.hpp"

#include <kr/core/archive.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/terrain_kind.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <utility>
#include <variant>

using kr::core::ReadError;
using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::kNatureOwner;
using kr::sim::Passability;
using kr::sim::StayAction;
using kr::sim::SteerAction;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitDefinitions;
using kr::sim::UnitOccupancy;
using kr::sim::UnitType;
using kr::sim::VanishTask;
using kr::sim::VertexOccupancy;
using kr::sim::World;
using kr::sim::test::hashOfState;
using kr::sim::test::loadState;
using kr::sim::test::saveState;

namespace {

    constexpr UnitType kSerf{0};
    constexpr UnitType kWolf{1};
    constexpr UnitType kCrab{2};
    constexpr std::uint64_t kSeed = 0; // a fixed match seed

    // movement.json's animal section.
    constexpr kr::data::AnimalRules kShippedAnimal{
        .initialStay = 10, .turnRange = 10, .sideWeight = 6, .otherWeight = 1, .stuckTicks = 200};

    UnitDefinitions unitDefinitions(kr::data::AnimalRules animal, kr::data::StepTicks wolfTicks) {
        UnitDefinitions definitions;
        for (std::uint8_t id = 0; id < 3; ++id) {
            kr::data::UnitTypeDefinition type;
            type.id = id;
            type.key = "type_" + std::to_string(id);
            definitions.types.types.push_back(type);
        }
        definitions.types.types[1].kind = kr::data::UnitKind::Animal;
        definitions.types.types[1].passability = kr::data::UnitPassability::Wolf;
        definitions.types.types[2].kind = kr::data::UnitKind::Animal;
        definitions.types.types[2].passability = kr::data::UnitPassability::Crab;
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        definitions.stats.resize(3);
        definitions.stepTicks = {{10, 14, 7, 9}, wolfTicks, wolfTicks};
        definitions.animal = animal;
        return definitions;
    }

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

    World makeWorld(std::int32_t edge = 10, std::uint64_t seed = kSeed,
                    kr::data::AnimalRules animal = kShippedAnimal,
                    kr::data::StepTicks wolfTicks = {6, 9, 4, 6}) {
        World world(Terrain(edge, edge), seed, {}, unitDefinitions(animal, wolfTicks), passabilityRules());
        REQUIRE(world.passability().passable(0, 0, Passability::Wolf));
        return world;
    }

    EntityId<Unit> placeWolf(World& world, TilePos tile) {
        const EntityId<Unit> id = world.insertUnit(kWolf, kNatureOwner, tile, Direction::S, 0);
        REQUIRE_FALSE(id.empty());
        return id;
    }

    // Idle people on every neighbour of `tile` except those in `free`.
    void surround(World& world, TilePos tile, std::initializer_list<Direction> free) {
        for (std::int32_t code = 0; code < kr::sim::kDirectionCount; ++code) {
            const auto direction = static_cast<Direction>(code);
            if (std::find(free.begin(), free.end(), direction) == free.end()) {
                REQUIRE_FALSE(world
                                  .insertUnit(kSerf, 0, kr::sim::neighbour(tile, direction), Direction::S,
                                              kFedCondition)
                                  .empty());
            }
        }
    }

    struct Crossers {
        EntityId<Unit> leaving;  // on (4, 5), updated first
        EntityId<Unit> crossing; // on (5, 4)
    };

    // Idle people on every neighbour of (4, 4) and (5, 5) but each other, so a wolf placed on (4, 4) paces
    // that diagonal. The two people on the other diagonal of its vertex come first, in slot order.
    Crossers holdAroundPacing(World& world) {
        const Crossers crossers{.leaving = world.insertUnit(kSerf, 0, {4, 5}, Direction::S, kFedCondition),
                                .crossing = world.insertUnit(kSerf, 0, {5, 4}, Direction::S, kFedCondition)};
        REQUIRE_FALSE(crossers.leaving.empty());
        REQUIRE_FALSE(crossers.crossing.empty());
        for (const TilePos tile :
             {TilePos{3, 3}, TilePos{4, 3}, TilePos{5, 3}, TilePos{3, 4}, TilePos{6, 4}, TilePos{3, 5},
              TilePos{6, 5}, TilePos{4, 6}, TilePos{5, 6}, TilePos{6, 6}}) {
            REQUIRE_FALSE(world.insertUnit(kSerf, 0, tile, Direction::S, kFedCondition).empty());
        }
        return crossers;
    }

    const Unit& unitOf(const World& world, EntityId<Unit> id) {
        const Unit* unit = world.units().get(id);
        REQUIRE(unit != nullptr);
        return *unit;
    }

    void ticks(World& world, std::uint32_t count) {
        for (std::uint32_t i = 0; i < count; ++i) {
            world.tick();
        }
    }

    bool occupancyIsRebuild(const World& world) {
        UnitOccupancy rebuilt(world.terrain().width(), world.terrain().height());
        VertexOccupancy vertices(world.terrain().width(), world.terrain().height());
        return rebuilt.rebuild(world.units()) && rebuilt == world.occupancy() &&
               vertices.rebuild(world.units()) && vertices == world.vertexOccupancy();
    }

    // |observed - n p| within 4 standard deviations (plus one for small counts).
    bool nearExpected(std::int64_t observed, std::int64_t n, double p) {
        const double mean = static_cast<double>(n) * p;
        const double sigma = std::sqrt(mean * (1.0 - p));
        return std::abs(static_cast<double>(observed) - mean) <= 4.0 * sigma + 1.0;
    }

}

// Stay 10 locked, then Steer from animStep 0 (unit-animal-movement.md §Q1, unit-walk-animation.md Q2); a
// diagonal entry costs no tick, as in r16397 (deviations.md #14).
TEST_CASE("T13: a mission animal stands locked for 10 ticks and first moves in tick 11", "[sim][animal]") {
    World world = makeWorld();
    const EntityId<Unit> straight = placeWolf(world, {2, 2});
    surround(world, {2, 2}, {Direction::S});
    const EntityId<Unit> diagonal = placeWolf(world, {6, 6});
    surround(world, {6, 6}, {Direction::SE});
    CHECK(std::get<StayAction>(unitOf(world, straight).action) ==
          StayAction{.ticksLeft = 10, .locked = true});

    ticks(world, 10);
    for (const EntityId<Unit> id : {straight, diagonal}) {
        CHECK_FALSE(unitOf(world, id).isStepping());
        CHECK(std::holds_alternative<SteerAction>(unitOf(world, id).action));
        CHECK(unitOf(world, id).animStep == 0);
    }

    world.tick(); // 11: both move, straight ahead and on the forced turn onto the diagonal
    CHECK(unitOf(world, straight).next == TilePos{2, 3});
    CHECK(unitOf(world, straight).step == 1);
    CHECK(unitOf(world, straight).animStep == 1);
    CHECK(unitOf(world, diagonal).next == TilePos{7, 7});
    CHECK(unitOf(world, diagonal).direction == Direction::SE);
    CHECK(unitOf(world, diagonal).step == 1);
    CHECK(unitOf(world, diagonal).animStep == 1);
    CHECK(world.unitAt({7, 7}) == diagonal);

    // The diagonal takes the wolf's 9 ticks, like a walker's: 9 moving ticks from tick 11.
    ticks(world, 8); // 19
    CHECK(unitOf(world, diagonal).step == 9);
    CHECK(unitOf(world, diagonal).stepTotal == 9);
    CHECK(unitOf(world, diagonal).animStep == 9);
}

TEST_CASE("T13: only a U-turn along the diagonal just walked waits a tick, with the vertex free",
          "[sim][animal]") {
    // The wolf paces the diagonal (4, 4) - (5, 5): every other neighbour of both tiles is held.
    World world = makeWorld();
    const EntityId<Unit> wolf = placeWolf(world, {4, 4});
    for (const TilePos tile :
         {TilePos{3, 3}, TilePos{4, 3}, TilePos{5, 3}, TilePos{3, 4}, TilePos{5, 4}, TilePos{6, 4},
          TilePos{3, 5}, TilePos{4, 5}, TilePos{6, 5}, TilePos{4, 6}, TilePos{5, 6}, TilePos{6, 6}}) {
        REQUIRE_FALSE(world.insertUnit(kSerf, 0, tile, Direction::S, kFedCondition).empty());
    }
    // (5, 4) -> (4, 5) crosses the vertex the wolf's diagonal crosses.
    const auto crossingFree = [&] { return world.vertexOccupancy().canCross({5, 4}, {4, 5}); };

    ticks(world, 11); // 11: the plain diagonal entry moves at once
    CHECK(unitOf(world, wolf).direction == Direction::SE);
    CHECK(unitOf(world, wolf).step == 1);
    CHECK_FALSE(crossingFree());
    ticks(world, 8); // 19: arrived after 9 moving ticks
    CHECK(unitOf(world, wolf).step == 9);
    const std::uint32_t frame = unitOf(world, wolf).animStep;

    world.tick(); // 20: the U-turn reserves (4, 4) and stands, leaving the vertex free
    CHECK(unitOf(world, wolf).tile == TilePos{5, 5});
    CHECK(unitOf(world, wolf).next == TilePos{4, 4});
    CHECK(unitOf(world, wolf).direction == Direction::NW);
    CHECK(unitOf(world, wolf).step == 0);
    CHECK(unitOf(world, wolf).animStep == frame);
    CHECK(world.unitAt({4, 4}) == wolf);
    CHECK(crossingFree());

    // A save in the waiting tick loads back to the same state, the free vertex included.
    World loaded = makeWorld();
    REQUIRE(loadState(saveState(world), loaded) == ReadError::None);
    CHECK(hashOfState(loaded) == hashOfState(world));
    CHECK(loaded.vertexOccupancy() == world.vertexOccupancy());

    world.tick(); // 21: exactly one idle tick, then the 9 ticks back
    CHECK(unitOf(world, wolf).step == 1);
    CHECK(unitOf(world, wolf).animStep == frame + 1);
    CHECK_FALSE(crossingFree());
    ticks(world, 8); // 29
    CHECK(unitOf(world, wolf).step == 9);
    world.tick(); // 30: back on (4, 4), the next U-turn waits again
    CHECK(unitOf(world, wolf).tile == TilePos{4, 4});
    CHECK(unitOf(world, wolf).direction == Direction::SE);
    CHECK(unitOf(world, wolf).step == 0);
    CHECK(crossingFree());
}

TEST_CASE("T13: a U-turn waits while a step along the other diagonal crosses its vertex", "[sim][animal]") {
    World world = makeWorld();
    const EntityId<Unit> wolf = placeWolf(world, {4, 4});
    const Crossers crossers = holdAroundPacing(world);
    ticks(world, 20); // 20: the U-turn pause, (5, 5) left free
    REQUIRE(unitOf(world, wolf).next == TilePos{4, 4});
    REQUIRE(unitOf(world, wolf).step == 0);
    const std::uint32_t frame = unitOf(world, wolf).animStep;

    // People update before animals: in tick 21 `leaving` frees (4, 5), and `crossing` steps there from
    // (5, 4) through the free vertex before the wolf can take it.
    REQUIRE(world.walkUnit(crossers.leaving, std::array{Direction::E}));
    REQUIRE(world.walkUnit(crossers.crossing, std::array{Direction::SW}));
    world.tick(); // 21
    REQUIRE(unitOf(world, crossers.crossing).next == TilePos{4, 5});
    REQUIRE(unitOf(world, crossers.crossing).step == 1);

    std::uint32_t waited = 0;
    while (unitOf(world, crossers.crossing).isStepping()) {
        CHECK(unitOf(world, wolf).step == 0);
        CHECK(unitOf(world, wolf).animStep == frame);
        CHECK(occupancyIsRebuild(world));
        world.tick();
        ++waited;
        REQUIRE(waited <= 14);
    }
    // The person's 14-tick diagonal ends in tick 35, whose arrival frees the vertex before the wolf's update.
    CHECK(waited == 14);
    CHECK(unitOf(world, wolf).step == 1);
    CHECK(unitOf(world, wolf).animStep == frame + 1);
    CHECK_FALSE(world.vertexOccupancy().canCross({5, 4}, {4, 5}));
    CHECK(occupancyIsRebuild(world));
}

TEST_CASE("T13: a walk given to an animal in its U-turn pause takes the vertex once", "[sim][animal]") {
    World world = makeWorld();
    const EntityId<Unit> wolf = placeWolf(world, {4, 4});
    holdAroundPacing(world);
    ticks(world, 20); // 20: the U-turn pause
    REQUIRE(unitOf(world, wolf).next == TilePos{4, 4});
    REQUIRE(unitOf(world, wolf).step == 0);
    REQUIRE(world.walkUnit(wolf, std::span<const Direction>{}));

    // A save with the walk in the pause loads back.
    World loaded = makeWorld();
    REQUIRE(loadState(saveState(world), loaded) == ReadError::None);
    CHECK(hashOfState(loaded) == hashOfState(world));

    for (World* each : {&world, &loaded}) {
        each->tick(); // 21: the walk carries the step on, with the vertex taken
        CHECK(unitOf(*each, wolf).step == 1);
        CHECK_FALSE(each->vertexOccupancy().canCross({5, 4}, {4, 5}));
        CHECK(occupancyIsRebuild(*each));
        ticks(*each, 9); // 30: arrived, and the walk with no route left ends
        CHECK(unitOf(*each, wolf).tile == TilePos{4, 4});
        CHECK_FALSE(unitOf(*each, wolf).isStepping());
        CHECK(std::holds_alternative<StayAction>(unitOf(*each, wolf).action));
        CHECK(each->vertexOccupancy().canCross({5, 4}, {4, 5}));
        CHECK(occupancyIsRebuild(*each));
    }
    CHECK(hashOfState(loaded) == hashOfState(world));
}

TEST_CASE("T13: a diagonal after a diagonal in the same direction starts in the arrival tick",
          "[sim][animal]") {
    // From (4, 4) to (5, 5), then on to (6, 6): the only free neighbours are along the diagonal.
    World world = makeWorld();
    const EntityId<Unit> wolf = placeWolf(world, {4, 4});
    for (const TilePos tile :
         {TilePos{3, 3}, TilePos{4, 3}, TilePos{5, 3}, TilePos{3, 4}, TilePos{5, 4}, TilePos{6, 4},
          TilePos{3, 5}, TilePos{4, 5}, TilePos{6, 5}, TilePos{4, 6}, TilePos{5, 6}}) {
        REQUIRE_FALSE(world.insertUnit(kSerf, 0, tile, Direction::S, kFedCondition).empty());
    }
    ticks(world, 11);
    REQUIRE(unitOf(world, wolf).next == TilePos{5, 5});
    // The tile it left is taken, so the step from (5, 5) can only go on to (6, 6).
    REQUIRE_FALSE(world.insertUnit(kSerf, 0, {4, 4}, Direction::S, kFedCondition).empty());
    ticks(world, 8); // 19: arrived
    world.tick();    // 20
    CHECK(unitOf(world, wolf).tile == TilePos{5, 5});
    CHECK(unitOf(world, wolf).next == TilePos{6, 6});
    CHECK(unitOf(world, wolf).step == 1);
    CHECK(unitOf(world, wolf).animStep == 10);
}

TEST_CASE("T14: the turn chance on the k-th step is min(k, 10) / 10", "[sim][animal]") {
    // Without weight for non-side directions every turn is a visible 45 degree change, and an open map's
    // centre keeps the walls out of reach of the first 10 steps.
    kr::data::AnimalRules rules = kShippedAnimal;
    rules.otherWeight = 0;
    constexpr std::int64_t kWorlds = 1500;
    std::array<std::int64_t, 12> reached{};
    std::array<std::int64_t, 12> turned{};
    for (std::int64_t seed = 0; seed < kWorlds; ++seed) {
        World world = makeWorld(32, static_cast<std::uint64_t>(seed), rules, {1, 1, 1, 1});
        const EntityId<Unit> wolf = placeWolf(world, {16, 16});
        ticks(world, 10);
        std::size_t step = 0;
        while (step < 11) {
            const Unit before = unitOf(world, wolf);
            world.tick();
            const Unit& after = unitOf(world, wolf);
            if (after.next == before.next || !after.isStepping()) {
                continue;
            }
            ++step;
            ++reached[step];
            if (after.direction != before.direction) {
                ++turned[step];
                break;
            }
        }
    }
    for (std::size_t k = 1; k <= 10; ++k) {
        INFO("k = " << k << ", reached " << reached[k] << ", turned " << turned[k]);
        CHECK(nearExpected(turned[k], reached[k], static_cast<double>(k) / 10.0));
    }
    CHECK(reached[11] == 0); // never more than 10 steps straight
    CHECK(turned[10] == reached[10]);
}

TEST_CASE("T14: a turn weighs the two 45 degree neighbours 6 and the rest 1", "[sim][animal]") {
    // The tile ahead (S) is held, which forces the turn on the first step.
    constexpr std::int64_t kWorlds = 1700;
    std::array<std::int64_t, kr::sim::kDirectionCount> chosen{};
    for (std::int64_t seed = 0; seed < kWorlds; ++seed) {
        World world = makeWorld(10, static_cast<std::uint64_t>(seed));
        const EntityId<Unit> wolf = placeWolf(world, {5, 5});
        REQUIRE_FALSE(world.insertUnit(kSerf, 0, {5, 6}, Direction::S, kFedCondition).empty());
        ticks(world, 11);
        REQUIRE(unitOf(world, wolf).isStepping());
        ++chosen[static_cast<std::size_t>(unitOf(world, wolf).direction)];
    }
    CHECK(chosen[static_cast<std::size_t>(Direction::S)] == 0);
    for (std::int32_t code = 0; code < kr::sim::kDirectionCount; ++code) {
        const auto direction = static_cast<Direction>(code);
        if (direction == Direction::S) {
            continue;
        }
        const bool side = direction == Direction::SE || direction == Direction::SW;
        INFO("direction " << code << ": " << chosen[static_cast<std::size_t>(code)]);
        CHECK(nearExpected(chosen[static_cast<std::size_t>(code)], kWorlds, side ? 6.0 / 17.0 : 1.0 / 17.0));
    }
}

// TKMTaskDie.Create runs phase 1 at once for a visible unit, so the kill comes one tick after the stuck test.
TEST_CASE("T14: an animal with no free neighbour after its stay vanishes silently in the next tick",
          "[sim][animal]") {
    World world = makeWorld();
    const EntityId<Unit> wolf = placeWolf(world, {4, 4});
    surround(world, {4, 4}, {});
    ticks(world, 10); // 10: the stay ends and the stuck test fails
    CHECK(std::holds_alternative<VanishTask>(unitOf(world, wolf).task));
    CHECK(std::get<StayAction>(unitOf(world, wolf).action).locked);
    CHECK(world.units().isAlive(wolf));
    CHECK(world.unitAt({4, 4}) == wolf);
    world.tick(); // 11: killed and swept
    CHECK(world.units().get(wolf) == nullptr);
    CHECK(world.unitAt({4, 4}).empty());
    CHECK(world.unitSnapshot().current.generation[wolf.slot] == 0);
    CHECK(occupancyIsRebuild(world));
}

TEST_CASE("T14: a vanishing animal frees its tile for the units updated after it in the same tick",
          "[sim][animal]") {
    World world = makeWorld();
    const EntityId<Unit> doomed = placeWolf(world, {4, 4});
    surround(world, {4, 4}, {Direction::E});
    world.tick();
    // Placed a tick later, its stay ends in tick 11, when `doomed` (a lower slot) is killed before it.
    const EntityId<Unit> later = placeWolf(world, {5, 4});
    for (const TilePos tile : {TilePos{6, 3}, TilePos{6, 4}, TilePos{6, 5}}) {
        REQUIRE_FALSE(world.insertUnit(kSerf, 0, tile, Direction::S, kFedCondition).empty());
    }
    ticks(world, 9); // 10
    REQUIRE(std::holds_alternative<VanishTask>(unitOf(world, doomed).task));
    world.tick(); // 11
    CHECK(world.units().get(doomed) == nullptr);
    CHECK(std::holds_alternative<SteerAction>(unitOf(world, later).action));
    CHECK(std::holds_alternative<kr::sim::NoTask>(unitOf(world, later).task));
}

TEST_CASE("T14: an animal blocked for more than 200 ticks dies", "[sim][animal]") {
    World world = makeWorld();
    const EntityId<Unit> wolf = placeWolf(world, {4, 4});
    surround(world, {4, 4}, {Direction::N});
    ticks(world, 10); // the stuck test passes: N is free
    REQUIRE(std::holds_alternative<SteerAction>(unitOf(world, wolf).action));
    REQUIRE_FALSE(world.insertUnit(kSerf, 0, {4, 3}, Direction::S, kFedCondition).empty());

    ticks(world, 200); // ticks 11..210: stuckFor 1..200
    CHECK(std::get<SteerAction>(unitOf(world, wolf).action).stuckFor == 200);
    world.tick(); // 211: aborted, stuck, vanishing
    CHECK(std::holds_alternative<VanishTask>(unitOf(world, wolf).task));
    CHECK(world.units().isAlive(wolf));
    world.tick(); // 212
    CHECK(world.units().get(wolf) == nullptr);
    CHECK(world.unitAt({4, 4}).empty());
    CHECK(occupancyIsRebuild(world));
}

TEST_CASE("T14: a wolf steps onto a road, a crab keeps off it", "[sim][animal]") {
    // The road south of the animal is the only neighbour the wolf could take; the crab has north as well.
    const auto worldOf = [](kr::sim::TerrainKind kind) {
        Terrain terrain(10, 10);
        for (std::int32_t y = 0; y <= 10; ++y) {
            for (std::int32_t x = 0; x <= 10; ++x) {
                terrain.setVertexKind(x, y, kind);
            }
        }
        terrain.setTileOverlay(4, 5, kr::sim::TileOverlay::Road);
        return World(std::move(terrain), kSeed, {}, unitDefinitions(kShippedAnimal, {6, 9, 4, 6}),
                     passabilityRules());
    };

    World grass = worldOf(kr::sim::TerrainKind::Grass);
    REQUIRE(grass.passability().passable(4, 5, Passability::Wolf));
    const EntityId<Unit> wolf = placeWolf(grass, {4, 4});
    surround(grass, {4, 4}, {Direction::S});
    ticks(grass, 11);
    CHECK(unitOf(grass, wolf).next == TilePos{4, 5});

    World sand = worldOf(kr::sim::TerrainKind::CoastSand);
    REQUIRE(sand.passability().passable(4, 3, Passability::Crab));
    REQUIRE_FALSE(sand.passability().passable(4, 5, Passability::Crab));
    const EntityId<Unit> crab = sand.insertUnit(kCrab, kNatureOwner, {4, 4}, Direction::S, 0);
    REQUIRE_FALSE(crab.empty());
    surround(sand, {4, 4}, {Direction::N, Direction::S});
    ticks(sand, 11); // facing the road, it must turn
    CHECK(unitOf(sand, crab).next == TilePos{4, 3});
}

TEST_CASE("Steering is saved, hashed and replays from the seed", "[sim][animal][archive]") {
    const auto run = [](std::uint64_t seed) {
        World world = makeWorld(24, seed);
        for (std::int32_t i = 0; i < 6; ++i) {
            placeWolf(world, {3 + 3 * i, 3 + 2 * i});
        }
        return world;
    };
    World world = run(7);
    ticks(world, 60);
    const auto bytes = saveState(world);
    World loaded = makeWorld(24, 0);
    REQUIRE(loadState(bytes, loaded) == ReadError::None);
    CHECK(loaded.seed() == 7);
    CHECK(hashOfState(loaded) == hashOfState(world));

    World again = run(7);
    ticks(again, 60);
    World other = run(8);
    ticks(other, 60);
    CHECK(hashOfState(other) != hashOfState(world));
    for (int i = 0; i < 300; ++i) {
        world.tick();
        loaded.tick();
        again.tick();
        REQUIRE(hashOfState(loaded) == hashOfState(world));
        REQUIRE(hashOfState(again) == hashOfState(world));
    }
    CHECK(occupancyIsRebuild(world));
    std::size_t moved = 0;
    world.units().forEach([&](EntityId<Unit>, const Unit& unit) { moved += unit.animStep > 17 ? 1U : 0U; });
    CHECK(moved > 0);
}
