#include "unit_condition.hpp"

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
#include <vector>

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
        definitions.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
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
    World makeWorld(kr::sim::UnitDefinitions definitions = unitDefinitions()) {
        Terrain terrain(24, 24);
        terrain.setTileObject(8, 3, kFullTree);
        terrain.setTileObject(2, 12, kFullTree);
        terrain.setTileObject(11, 10, kFullTree);
        kr::data::HouseEconomy woodcutter;
        woodcutter.worker = 0;
        woodcutter.resProduction = 1; // houses.dat ResProductionX: one trunk a trip
        woodcutter.workerRest = 5;
        woodcutter.outputs = {kTrunk};
        woodcutter.fieldWork = {{.kind = kr::data::FieldWorkKind::Chop,
                                 .product = kTrunk,
                                 .phases = {{.animation = kr::data::UnitAction::Work, .cycles = 15}}},
                                {.kind = kr::data::FieldWorkKind::Plant,
                                 .product = {},
                                 .phases = {{.animation = kr::data::UnitAction::Work, .cycles = 12}}}};
        woodcutter.fieldRange = 10;
        World world(std::move(terrain), kSeed, houseTypes(), std::move(definitions), passabilityRules(),
                    treeRules(), {woodcutter});
        const EntityId<House> house = world.insertBuiltHouse(0, 0, 6, 6);
        // On the tile below the entrance (5, 6), GoHome takes it in through enterHouse, a step N
        // (economy-house-go-in-out.md Q1), and lets it rest until its first ask for work; a bare enterHouse
        // would leave it without a task outside, so GoHome would start a walk home under it.
        const EntityId<Unit> worker =
            world.insertUnit(kCitizen, 0, TilePos{5, 7}, Direction::S, kFedCondition);
        REQUIRE(world.assignWorker(worker, house));
        const auto ready = [&] {
            const Unit& unit = *world.units().get(worker);
            // The rest's last tick asks for work (W7), as the first tick after a bare entry did.
            const auto* rest = std::get_if<kr::sim::GoHomeTask>(&unit.task);
            return unit.insideHouse && rest != nullptr && rest->phase == kr::sim::HomePhase::Rest &&
                   rest->ticksLeft == 1;
        };
        for (int i = 0; i < 50 && !ready(); ++i) {
            world.tick();
        }
        REQUIRE(ready());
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

TEST_CASE("A worker step sound fires once per work loop at its step (ADR-0028)", "[sim][economy][audio]") {
    // A synthetic 8-frame Work loop in every facing, sounding at step 3 as the woodcutter's chop
    // (sound/worker_steps.json); an entry limited to no facing never sounds.
    kr::sim::UnitDefinitions definitions = unitDefinitions();
    definitions.combatTraits.resize(1);
    definitions.combatTraits[0].workCount.fill(8);
    definitions.soundSteps = {{{.anim = kr::data::UnitAction::Work, .step = 3, .directions = 0xFF},
                               {.anim = kr::data::UnitAction::Work, .step = 5, .directions = 0}}};
    World world = makeWorld(std::move(definitions));
    EntityId<Unit> worker;
    world.units().forEachAlive([&](EntityId<Unit> id, const Unit& /*unit*/) {
        if (worker.empty()) {
            worker = id;
        }
    });
    const Unit& unit = *world.units().get(worker);
    const auto working = [&] {
        const auto* stay = std::get_if<kr::sim::StayAction>(&unit.action);
        return stay != nullptr && stay->animate && stay->anim == kr::data::UnitAction::Work;
    };

    // The events of the first work stay, by the tick they were raised in.
    std::vector<std::pair<int, kr::sim::WorkerStepSound>> sounds;
    std::uint32_t cycles = 0;
    bool started = false;
    for (int tick = 1; tick <= 2000; ++tick) {
        world.tick();
        if (!working()) {
            if (started) {
                break;
            }
            continue;
        }
        if (!started) {
            started = true;
            const auto& task = std::get<WorkTask>(unit.task);
            cycles = task.field == FieldAction::Chop ? 15 : 12;
        }
        for (const kr::sim::WorldEvent& event : world.lastEvents()) {
            if (const auto* sound = std::get_if<kr::sim::WorkerStepSound>(&event)) {
                sounds.emplace_back(tick, *sound);
            }
        }
    }
    REQUIRE(started);
    REQUIRE(sounds.size() == cycles);
    for (std::size_t i = 1; i < sounds.size(); ++i) {
        CHECK(sounds[i].first - sounds[i - 1].first == 8);
    }
    CHECK(sounds.front().second == kr::sim::WorkerStepSound{.unit = worker,
                                                            .tile = unit.tile,
                                                            .type = kCitizen,
                                                            .anim = kr::data::UnitAction::Work,
                                                            .step = 3,
                                                            .direction = unit.direction});
}
