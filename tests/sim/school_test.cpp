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

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>

// economy-g4-people.md S1-S8: a school turns a queued type and 1 gold into a unit that steps out of its door.

using kr::core::ReadError;
using kr::sim::EntityId;
using kr::sim::House;
using kr::sim::SchoolEnqueue;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::World;

namespace {

    constexpr std::uint8_t kCitizen = 0;
    constexpr std::uint8_t kSerf = 1;  // known, but not on the school's list
    constexpr std::uint64_t kSeed = 7; // a fixed match seed
    constexpr std::uint8_t kGold = 0;
    constexpr std::uint8_t kSchool = 0;
    constexpr std::uint8_t kStore = 1; // a house type that trains nothing
    // S6: 10 initial ticks, phases 0..4 of 29 and phase 5 of 9, 164 in all.
    constexpr std::uint32_t kTrainingTicks = 164;

    // 3x3 houses, position (x, y) covering x-2..x, y-2..y, the entrance at x-1.
    kr::data::HouseTypeTable houseTypes() {
        kr::data::HouseTypeTable table;
        kr::data::HousePlan plan{};
        for (std::size_t row = 1; row < 4; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                plan[row][column] = kr::data::HousePlanTile::House;
            }
        }
        plan[3][1] = kr::data::HousePlanTile::Entrance;
        table.types.push_back({.id = kSchool, .key = "school", .scriptId = 0, .plan = plan});
        table.types.back().trains = {"citizen"};
        table.types.back().trainPhases = {10, 29, 29, 29, 29, 29, 9};
        table.types.push_back({.id = kStore, .key = "store", .scriptId = 1, .plan = plan});
        return table;
    }

    kr::sim::UnitDefinitions unitDefinitions() {
        kr::sim::UnitDefinitions definitions;
        for (const char* key : {"citizen", "serf"}) {
            kr::data::UnitTypeDefinition type;
            type.id = static_cast<std::uint8_t>(definitions.types.types.size());
            type.key = key;
            definitions.types.types.push_back(type);
        }
        // KaM Remake's condition rules (economy-g4-people.md C1, C2).
        definitions.types.rules.maxCondition = 2700;
        definitions.types.rules.decayPeriod = 10;
        definitions.types.rules.startPermille = 600;
        definitions.types.rules.startSpreadPermille = 100;
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.stats.resize(2);
        definitions.stepTicks = {{10, 14, 7, 9}, {10, 14, 7, 9}};
        definitions.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
        definitions.walk.closestTileDepth = 256;
        definitions.houseMaxHealth = {10, 10};
        return definitions;
    }

    kr::sim::PassabilityRules passabilityRules() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return {kinds.table, objects};
    }

    World makeWorld(kr::data::HouseTypeTable types = houseTypes()) {
        kr::data::HouseEconomy school;
        school.inputs = {kGold};
        kr::data::HouseEconomy store;
        store.inputs = {kGold};
        return World(Terrain(24, 24), kSeed, std::move(types), unitDefinitions(), passabilityRules(), {},
                     {school, store});
    }

    // houseTypes() and a barracks equipping serf, then citizen (only the order matters to the sim).
    kr::data::HouseTypeTable withBarracks() {
        kr::data::HouseTypeTable table = houseTypes();
        table.types.push_back({.id = 2, .key = "barracks", .scriptId = 2, .plan = table.types[0].plan});
        table.types.back().equips = {"serf", "citizen"};
        return table;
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

    [[nodiscard]] bool queueEmpty(const House& house) {
        return std::ranges::all_of(house.schoolQueue,
                                   [](std::uint8_t trainee) { return trainee == kr::sim::kNoTrainee; });
    }

    // The graduate's tick sequence (economy-g4-people.md §2): created inside at E = S + 164, stepping out of
    // the door at E + 1, standing on the tile below the entrance after the step.
    EntityId<Unit> graduate(World& world, EntityId<House> id, std::uint32_t start) {
        const House& house = *world.houses().get(id);
        while (world.tickCount() + 1 < start + kTrainingTicks) {
            world.tick();
        }
        CHECK(world.units().size() == 0);
        world.tick();
        REQUIRE(world.tickCount() == start + kTrainingTicks);
        REQUIRE(world.lastEvents().size() == 1);
        const auto* trained = std::get_if<kr::sim::UnitTrained>(world.lastEvents().data());
        REQUIRE(trained != nullptr);
        CHECK(trained->house == id);
        const EntityId<Unit> unitId = trained->unit;
        const Unit& unit = *world.units().get(unitId);
        CHECK((unit.insideHouse && unit.insideOf == id && unit.tile == TilePos{5, 6}));
        CHECK(static_cast<std::uint8_t>(unit.type) == kCitizen);
        // S8: C2's 1350..1890 less the 16 points of decay in (S, E], phased as if created at S.
        CHECK((unit.condition >= 1350 - 16 && unit.condition <= 1890 - 16));
        CHECK(unit.conditionPhase == start % 10);
        // The trainee's reserved gold leaves with it.
        CHECK(house.wareIn[0] == 0);
        CHECK(queueEmpty(house));
        CHECK(house.trainingStart == 0);

        world.tick();
        CHECK((!unit.insideHouse && unit.isStepping() && unit.next == TilePos{5, 7}));
        for (int i = 0; i < 30 && unit.isStepping(); ++i) {
            world.tick();
        }
        CHECK((!unit.isStepping() && unit.tile == TilePos{5, 7} && unit.insideOf.empty()));
        return unitId;
    }

}

TEST_CASE("SchoolEnqueue takes only its school's trainable types (S1, S2)", "[sim][economy][school]") {
    World world = makeWorld();
    const EntityId<House> school = world.insertBuiltHouse(kSchool, 0, 6, 6);
    const EntityId<House> store = world.insertBuiltHouse(kStore, 0, 12, 6);
    world.enqueue(0, SchoolEnqueue{.house = store, .unitType = kCitizen, .count = 1});
    world.enqueue(0, SchoolEnqueue{.house = school, .unitType = kSerf, .count = 1});
    world.enqueue(0, SchoolEnqueue{.house = school, .unitType = 200, .count = 1});
    world.enqueue(1, SchoolEnqueue{.house = school, .unitType = kCitizen, .count = 1});
    world.tick();
    CHECK(queueEmpty(*world.houses().get(store)));
    CHECK(queueEmpty(*world.houses().get(school)));

    // Without gold the queue waits (S4); 10 fills the 5 waiting slots and drops the rest (S2).
    world.enqueue(0, SchoolEnqueue{.house = school, .unitType = kCitizen, .count = 10});
    world.tick();
    const House& house = *world.houses().get(school);
    CHECK(house.schoolQueue == std::array<std::uint8_t, kr::sim::kSchoolQueueSlots>{
                                   kr::sim::kNoTrainee, kCitizen, kCitizen, kCitizen, kCitizen, kCitizen});
    CHECK(house.trainingStart == 0);

    // ST3: every queued trainee counts as training until it leaves the queue.
    const auto training = [&] { return world.handStats(0).units[kCitizen].training; };
    CHECK(training() == 5);
    world.enqueue(0, kr::sim::SchoolRemove{.house = school, .slot = 2, .andFollowing = false});
    world.tick();
    CHECK(training() == 4);
    world.destroyHouse(school, kr::sim::kNoHand);
    CHECK(training() == 0);
}

TEST_CASE("A school saved mid-training continues as the uninterrupted run (S4, S6, S8)",
          "[sim][economy][school][save]") {
    World original = makeWorld();
    const EntityId<House> id = original.insertBuiltHouse(kSchool, 0, 6, 6);
    REQUIRE(original.addInputWares(id, kGold, 1));
    original.enqueue(0, SchoolEnqueue{.house = id, .unitType = kCitizen, .count = 1});
    original.tick();
    const House& house = *original.houses().get(id);
    REQUIRE(house.schoolQueue[0] == kCitizen);
    const std::uint32_t start = house.trainingStart;
    CHECK(start == original.tickCount());
    // S4: the reserved gold stays in the input slot.
    CHECK(house.wareIn[0] == 1);
    CHECK(original.handStats(0).units[kCitizen] == kr::sim::UnitStats{.quantity = 0, .training = 1});
    run(original, 80);

    const auto bytes = kr::sim::saveWorld(original);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(original));
    const EntityId<Unit> first = graduate(original, id, start);
    const EntityId<Unit> second = graduate(loaded, id, start);
    CHECK(first == second);
    // ST3: the graduate moves from training to quantity.
    CHECK(loaded.handStats(0).units[kCitizen] == kr::sim::UnitStats{.quantity = 1, .training = 0});
    CHECK(loaded.tickCount() == original.tickCount());
    CHECK(stateHash(loaded) == stateHash(original));
}

TEST_CASE("A hand's school and barracks choice takes only listed types and survives a save (X1)",
          "[sim][economy][school][save]") {
    using kr::sim::SetUnitChoice;
    using kr::sim::UnitChooser;
    using kr::sim::UnitType;
    World world = makeWorld(withBarracks());
    // The first entry of each list, as in KaM Remake.
    CHECK(world.unitChoice(0, UnitChooser::School) == UnitType{kCitizen});
    CHECK(world.unitChoice(0, UnitChooser::Barracks) == UnitType{kSerf});
    world.enqueue(0, SetUnitChoice{.building = UnitChooser::School, .unitType = UnitType{kSerf}});
    world.enqueue(0, SetUnitChoice{.building = UnitChooser::Barracks, .unitType = UnitType{kCitizen}});
    world.enqueue(1, SetUnitChoice{.building = UnitChooser::Barracks, .unitType = UnitType{200}});
    world.enqueue(kr::sim::kNoHand,
                  SetUnitChoice{.building = UnitChooser::Barracks, .unitType = UnitType{kCitizen}});
    world.tick();
    CHECK(world.unitChoice(0, UnitChooser::School) == UnitType{kCitizen});
    CHECK(world.unitChoice(0, UnitChooser::Barracks) == UnitType{kCitizen});
    CHECK(world.unitChoice(1, UnitChooser::Barracks) == UnitType{kSerf});

    World loaded = makeWorld(withBarracks());
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(world), loaded) == ReadError::None);
    CHECK(loaded.unitChoice(0, UnitChooser::Barracks) == UnitType{kCitizen});
    CHECK(loaded.unitChoice(1, UnitChooser::Barracks) == UnitType{kSerf});
    CHECK(stateHash(loaded) == stateHash(world));
}

TEST_CASE("training phases split the 164 ticks into 10 idle, 5 x 29 work and 9 idle", "[sim][school]") {
    // S6, S7: houses.json school "trainPhases"; phase 0 and 6 are the idle start and end.
    using kr::sim::TrainingPhase;
    constexpr std::array<std::uint16_t, 7> kPhases{10, 29, 29, 29, 29, 29, 9};
    CHECK(kr::sim::trainingPhase(kPhases, 0) == TrainingPhase{.phase = 0, .ticks = 0});
    CHECK(kr::sim::trainingPhase(kPhases, 9) == TrainingPhase{.phase = 0, .ticks = 9});
    CHECK(kr::sim::trainingPhase(kPhases, 10) == TrainingPhase{.phase = 1, .ticks = 0});
    CHECK(kr::sim::trainingPhase(kPhases, 38) == TrainingPhase{.phase = 1, .ticks = 28});
    CHECK(kr::sim::trainingPhase(kPhases, 39) == TrainingPhase{.phase = 2, .ticks = 0});
    CHECK(kr::sim::trainingPhase(kPhases, 154) == TrainingPhase{.phase = 5, .ticks = 28});
    CHECK(kr::sim::trainingPhase(kPhases, 155) == TrainingPhase{.phase = 6, .ticks = 0});
    CHECK(kr::sim::trainingPhase(kPhases, 163) == TrainingPhase{.phase = 6, .ticks = 8});
    // A full unit pool keeps the trainee in the last phase.
    CHECK(kr::sim::trainingPhase(kPhases, 170) == TrainingPhase{.phase = 6, .ticks = 15});
}
