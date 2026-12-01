#include "unit_condition.hpp"

#include <kr/core/binary_stream.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/data/work_plans.hpp>
#include <kr/sim/house_animation.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

// economy-g1-production.md C1, C2: a worker inside a sawmill turns a trunk into timber.

using kr::core::ReadError;
using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::House;
using kr::sim::HouseWorkState;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::World;

namespace {

    constexpr kr::sim::UnitType kCitizen{0};
    constexpr std::uint64_t kSeed = 7; // a fixed match seed
    constexpr std::uint8_t kTrunk = 0;
    constexpr std::uint8_t kTimber = 1;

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
        table.types.push_back({.id = 0, .key = "sawmill", .scriptId = 0, .plan = plan});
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

    // The sawmill's numbers from KaM Remake's data (tests/data/work_plans_kam_remake_test.cpp): Work1, Work2
    // and Work5 of 30, 10 and 30 frames played x1, x25 and x1, ResProductionX 2, WorkerRest 5.
    // Other step lists make the synthetic plans of the C2 timing tests (economy-g3-production.md C2).
    World makeWorld(std::vector<kr::data::WorkHouseStep> steps =
                        {{.action = kr::data::HouseAction::Work1, .repeat = {1, 1}},
                         {.action = kr::data::HouseAction::Work2, .repeat = {25, 1}},
                         {.action = kr::data::HouseAction::Work5, .repeat = {1, 1}}},
                    std::vector<kr::data::HouseSoundStep> soundSteps = {}) {
        kr::data::HouseEconomy sawmill;
        sawmill.soundSteps = std::move(soundSteps);
        sawmill.worker = 0;
        sawmill.resProduction = 2;
        sawmill.workerRest = 5;
        sawmill.inputs = {kTrunk};
        sawmill.outputs = {kTimber};
        sawmill.workFrames = {30, 10, 0, 0, 30};
        sawmill.consumes = {{.ware = kTrunk, .count = 1}};
        sawmill.produces = {kTimber};
        sawmill.houseSteps = std::move(steps);
        return World(Terrain(24, 24), kSeed, houseTypes(), unitDefinitions(), passabilityRules(), {},
                     {sawmill});
    }

    // A sawmill with its worker inside, before its first ask for work, and `trunks` trunks in.
    EntityId<House> staffedSawmill(World& world, std::uint16_t trunks) {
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
        REQUIRE(world.addInputWares(house, kTrunk, trunks));
        return house;
    }

    std::uint64_t stateHash(const World& world) {
        kr::core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

    void run(World& world, int ticks) {
        for (int i = 0; i < ticks; ++i) {
            world.tick();
        }
    }

    // Ticks from the tick a cycle takes its trunk to the tick its product appears.
    int cycleTicks(std::vector<kr::data::WorkHouseStep> steps) {
        World world = makeWorld(std::move(steps));
        const House& house = *world.houses().get(staffedSawmill(world, 1));
        world.tick();
        REQUIRE(house.wareIn[0] == 0);
        int ticks = 0;
        while (house.wareOut[0] == 0 && ticks < 2000) {
            world.tick();
            ++ticks;
        }
        return ticks;
    }

}

// economy-g3-production.md C2: action 0 waits T0-1, action k >= 1 waits Tk-1 while k <= N-10 and Tk-2 after,
// then 1 tick to the output.
TEST_CASE("House step waits follow the C2 rule over the step index and the plan length", "[sim][economy]") {
    using kr::data::HouseAction;
    const kr::data::WorkHouseStep work2{.action = HouseAction::Work2, .repeat = {1, 1}}; // 10 frames
    // N = 10: every action after the first is cut by 2.
    CHECK(cycleTicks(std::vector(10, work2)) == 9 + 9 * 8 + 1);
    // N = 14 (bakery, metallurgist): actions 1..4 cut by 1, actions 5..13 by 2.
    CHECK(cycleTicks(std::vector(14, work2)) == 9 + 4 * 9 + 9 * 8 + 1);
    // Half to even: 10 x 5/4 = 12.5 rounds to 12, 30 x 1/4 = 7.5 to 8.
    CHECK(cycleTicks({{.action = HouseAction::Work2, .repeat = {5, 4}},
                      {.action = HouseAction::Work1, .repeat = {1, 4}}}) == 11 + 6 + 1);
}

TEST_CASE("A sawmill turns a trunk into 2 timber 306 ticks after the start, then rests 49 (C1, C2)",
          "[sim][economy]") {
    World world = makeWorld();
    const EntityId<House> id = staffedSawmill(world, 2);
    const House& house = *world.houses().get(id);

    // The first ask passes the gate: the trunk goes at the start (C2, C6).
    world.tick();
    CHECK(house.workState == HouseWorkState::Work);
    CHECK(house.wareIn[0] == 1);

    // economy-work-task.md E4 Â§1: T0+T1+T2-4 = 30 + 250 + 30 - 4 = 306 ticks from the start to the product.
    run(world, 305);
    CHECK(house.wareOut[0] == 0);
    CHECK(house.workState == HouseWorkState::Work);
    world.tick();
    CHECK(house.wareOut[0] == 2);
    CHECK(house.workState == HouseWorkState::Idle);

    // E4 Â§2: a rest of WorkerRest*10-1 = 49 ticks, then the next cycle starts in the same tick.
    run(world, 48);
    CHECK(house.workState == HouseWorkState::Idle);
    CHECK(house.wareIn[0] == 1);
    world.tick();
    CHECK(house.workState == HouseWorkState::Work);
    CHECK(house.wareIn[0] == 0);
}

TEST_CASE("Each house step restarts the work animation and Idle keeps counting (house-render 3.2)",
          "[sim][economy]") {
    using kr::data::HouseAction;
    using kr::sim::HouseAnimation;
    World world = makeWorld();
    const EntityId<House> id = staffedSawmill(world, 1);
    const House& house = *world.houses().get(id);

    // KaM Remake WorkAnimStep: zeroed by the step's start, then 1 more in the same tick.
    world.tick();
    CHECK(kr::sim::houseAnimation(world, house) ==
          HouseAnimation{HouseWorkState::Work, HouseAction::Work1, 1});
    // Work1's wait is T0-1 = 29 ticks (E4 §1).
    run(world, 28);
    CHECK(kr::sim::houseAnimation(world, house) ==
          HouseAnimation{HouseWorkState::Work, HouseAction::Work1, 29});
    world.tick();
    CHECK(kr::sim::houseAnimation(world, house) ==
          HouseAnimation{HouseWorkState::Work, HouseAction::Work2, 1});
    // Work2 waits 250-2, Work5 starts and waits 30-2, then the 1-tick wait still shows Work5.
    run(world, 248 + 28);
    CHECK(kr::sim::houseAnimation(world, house) ==
          HouseAnimation{HouseWorkState::Work, HouseAction::Work5, 29});
    world.tick();
    CHECK(kr::sim::houseAnimation(world, house) == HouseAnimation{HouseWorkState::Idle, std::nullopt, 30});
}

TEST_CASE("A house work sound fires once per animation loop at its step (ADR-0028)",
          "[sim][economy][audio]") {
    using kr::data::HouseAction;
    // Remake's sawmill plays sfxSaw at Work2 step 1 (KM_Houses.pas:2077-2115, sound/house_work.json), read
    // before the tick's increment: Work2 starts at tick 30, so its step 1 is tick 31.
    World world = makeWorld({{.action = HouseAction::Work1, .repeat = {1, 1}},
                             {.action = HouseAction::Work2, .repeat = {25, 1}},
                             {.action = HouseAction::Work5, .repeat = {1, 1}}},
                            {{.work = HouseAction::Work2, .step = 1}});
    const EntityId<House> id = staffedSawmill(world, 1);
    const House& house = *world.houses().get(id);

    std::vector<std::pair<std::uint32_t, kr::sim::HouseWorkSound>> sounds;
    for (std::uint32_t tick = 1; tick <= 306; ++tick) {
        world.tick();
        for (const kr::sim::WorldEvent& event : world.lastEvents()) {
            if (const auto* sound = std::get_if<kr::sim::HouseWorkSound>(&event)) {
                sounds.emplace_back(tick, *sound);
            }
        }
    }
    // Work2's 25 loops of 10 frames, the last cut by 2 ticks (E4 §1), each pass step 1 once.
    REQUIRE(sounds.size() == 25);
    CHECK(sounds.front().first == 31);
    CHECK(sounds[1].first == 41);
    CHECK(sounds.back().first == 271);
    CHECK(sounds.front().second == kr::sim::HouseWorkSound{.house = id,
                                                           .tile = TilePos{.x = house.x, .y = house.y},
                                                           .type = 0,
                                                           .work = HouseAction::Work2,
                                                           .step = 1});
}

TEST_CASE("A save mid-cycle continues as the uninterrupted run (C2)", "[sim][economy][save]") {
    World original = makeWorld();
    const EntityId<House> id = staffedSawmill(original, 2);
    run(original, 150);
    REQUIRE(original.houses().get(id)->workState == HouseWorkState::Work);

    const auto bytes = kr::sim::saveWorld(original);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(original));
    run(original, 400);
    run(loaded, 400);
    CHECK(stateHash(loaded) == stateHash(original));
    CHECK(loaded.houses().get(id)->wareOut[0] == 2);
}
