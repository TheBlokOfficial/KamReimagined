#include <kr/core/binary_stream.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/map_object_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/data/work_plans.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>

// economy-g1-production.md T1-T4, C7: a woodcutter's chop or plant plan is a pure function of the state and
// the seed, and a save keeps it.

using kr::core::ReadError;
using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::FieldAction;
using kr::sim::House;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::WorkPhase;
using kr::sim::WorkTask;
using kr::sim::World;

namespace {

    constexpr kr::sim::UnitType kCitizen{0};
    constexpr std::uint64_t kSeed = 11; // a fixed match seed
    constexpr std::uint8_t kTrunk = 0;
    constexpr std::uint8_t kFullTree = 90; // species 0's full stage

    // A 3x3 house, position (x, y) covering x-2..x, y-2..y, its entrance at x-1.
    kr::data::HouseTypeTable houseTypes() {
        kr::data::HouseTypeTable table;
        kr::data::HousePlan plan{};
        for (std::size_t row = 1; row < 4; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                plan[row][column] = kr::data::HousePlanTile::House;
            }
        }
        plan[3][1] = kr::data::HousePlanTile::Entrance;
        table.types.push_back({.id = 0, .key = "woodcutter", .scriptId = 0, .plan = plan});
        return table;
    }

    kr::sim::UnitDefinitions unitDefinitions() {
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition type;
        type.id = 0;
        type.key = "citizen";
        definitions.types.types.push_back(type);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.stats.resize(1);
        definitions.stepTicks = {{10, 14, 7, 9}};
        definitions.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
        definitions.walk.closestTileDepth = 256;
        definitions.houseMaxHealth = {10};
        return definitions;
    }

    kr::sim::PassabilityRules passabilityRules() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return {kinds.table, objects};
    }

    // Species 0 and 1 of the shipped map_objects.json, both planted on grass, the kind of a new Terrain.
    kr::sim::TreeRules treeRules() {
        const std::array<kr::data::TreeSpecies, 2> species{
            {{88, 89, 90, 90, 91, 37}, {97, 98, 99, 100, 101, 41}}};
        const std::array<kr::data::SaplingSet, 1> saplings{
            {{.kinds = {static_cast<std::uint8_t>(kr::sim::TerrainKind::Grass)}, .species = {0, 1}}}};
        std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        objects[91].frameCount = 5;
        objects[101].frameCount = 5;
        return {species, {.age1 = 1, .age2 = 12, .age3 = 25, .full = 40}, saplings, objects};
    }

    // Three full trees in range of the entrance (5, 7), the rest open land to plant on.
    World makeWorld() {
        Terrain terrain(24, 24);
        terrain.setTileObject(8, 3, kFullTree);
        terrain.setTileObject(2, 12, kFullTree);
        terrain.setTileObject(11, 10, kFullTree);
        kr::data::HouseEconomy woodcutter;
        woodcutter.worker = 0;
        woodcutter.resProduction = 1; // houses.dat ResProductionX: one trunk a trip
        woodcutter.workerRest = 5;
        woodcutter.outputs = {kTrunk};
        woodcutter.fieldWork = {{.kind = kr::data::FieldWorkKind::Chop, .workCycle = 15, .product = kTrunk},
                                {.kind = kr::data::FieldWorkKind::Plant, .workCycle = 12, .product = {}}};
        woodcutter.fieldRange = 10;
        World world(std::move(terrain), kSeed, houseTypes(), unitDefinitions(), passabilityRules(),
                    treeRules(), {woodcutter});
        const EntityId<House> house = world.insertBuiltHouse(0, 0, 6, 6);
        const EntityId<Unit> worker = world.insertUnit(kCitizen, 0, TilePos{5, 10}, Direction::S, 0);
        REQUIRE(world.assignWorker(worker, house));
        REQUIRE(world.enterHouse(worker));
        return world;
    }

    // The worker's task after `ticks` ticks; makeWorld's worker is the first unit.
    WorkTask planAfter(World& world, int ticks) {
        for (int i = 0; i < ticks; ++i) {
            world.tick();
        }
        EntityId<Unit> worker;
        world.units().forEachAlive([&](EntityId<Unit> id, const Unit& /*unit*/) {
            if (worker.empty()) {
                worker = id;
            }
        });
        const auto* task = std::get_if<WorkTask>(&world.units().get(worker)->task);
        REQUIRE(task != nullptr);
        return *task;
    }

    std::uint64_t stateHash(const World& world) {
        kr::core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

}

TEST_CASE("The same state and seed give the same woodcutter plan (T3, T4, C7)", "[sim][economy]") {
    World first = makeWorld();
    World second = makeWorld();
    const WorkTask plan = planAfter(first, 1);
    CHECK(planAfter(second, 1) == plan);
    REQUIRE(plan.phase == WorkPhase::Field);
    if (plan.field == FieldAction::Chop) {
        // T2: the stand tile is one of the four around the tree's vertex.
        CHECK(first.terrain().objectAt(plan.target.x, plan.target.y) == kFullTree);
        CHECK((plan.target.x - plan.stand.x) * (plan.target.x - plan.stand.x - 1) == 0);
        CHECK((plan.target.y - plan.stand.y) * (plan.target.y - plan.stand.y - 1) == 0);
    } else {
        REQUIRE(plan.field == FieldAction::Plant);
        CHECK(plan.stand == plan.target);
        CHECK((plan.sapling == 88 || plan.sapling == 97));
    }
    CHECK(stateHash(first) == stateHash(second));
}

TEST_CASE("A save keeps the woodcutter's plan (T1-T4)", "[sim][economy][save]") {
    World original = makeWorld();
    const WorkTask plan = planAfter(original, 1);
    REQUIRE(plan.phase == WorkPhase::Field);

    const auto bytes = kr::sim::saveWorld(original);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(planAfter(loaded, 0) == plan);
    CHECK(stateHash(loaded) == stateHash(original));
}

namespace {

    // Trunks in the house's output plus saplings on the map: what the field work has made so far.
    int fieldResults(const World& world) {
        int results = 0;
        world.houses().forEachAlive(
            [&](EntityId<House> /*id*/, const House& house) { results += house.wareOut[0]; });
        for (std::int32_t y = 0; y < world.terrain().height(); ++y) {
            for (std::int32_t x = 0; x < world.terrain().width(); ++x) {
                const std::uint8_t object = world.terrain().objectAt(x, y);
                results += object == 88 || object == 97 ? 1 : 0;
            }
        }
        return results;
    }

    bool workerOutside(const World& world) {
        bool outside = false;
        world.units().forEachAlive([&](EntityId<Unit> /*id*/, const Unit& unit) {
            const auto* task = std::get_if<WorkTask>(&unit.task);
            outside = outside || (task != nullptr && task->phase == WorkPhase::Field && !unit.insideHouse);
        });
        return outside;
    }

}

TEST_CASE("A woodcutter's field cycles depend only on the state and the seed (C3, C4)", "[sim][economy]") {
    World first = makeWorld();
    World second = makeWorld();
    bool wentOut = false;
    for (int tick = 0; tick < 1500; ++tick) {
        first.tick();
        second.tick();
        wentOut = wentOut || workerOutside(first);
    }
    CHECK(wentOut);
    CHECK(fieldResults(first) > 0);
    CHECK(stateHash(first) == stateHash(second));
}

TEST_CASE("A save on the way to the tree continues as the uninterrupted run (C3)", "[sim][economy][save]") {
    World original = makeWorld();
    for (int tick = 0; tick < 200 && !workerOutside(original); ++tick) {
        original.tick();
    }
    REQUIRE(workerOutside(original));

    const auto bytes = kr::sim::saveWorld(original);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    for (int tick = 0; tick < 800; ++tick) {
        original.tick();
        loaded.tick();
    }
    CHECK(fieldResults(original) > 0);
    CHECK(stateHash(loaded) == stateHash(original));
}
