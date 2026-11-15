#include <kr/core/binary_stream.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/data/ware_types.hpp>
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

// economy-g4-people.md I1-I9: a hungry citizen walks to the inn, eats and leaves; a save mid-meal goes on
// as the uninterrupted run.

using kr::core::ReadError;
using kr::sim::EatPhase;
using kr::sim::EatTask;
using kr::sim::EntityId;
using kr::sim::House;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::World;

namespace {

    constexpr std::uint8_t kCitizen = 0;
    constexpr std::uint8_t kSerf = 1;
    constexpr std::uint64_t kSeed = 7;
    constexpr std::uint8_t kInn = 0;
    constexpr std::uint8_t kWorkshop = 1; // employs the citizen; none is built, so it stays homeless
    constexpr std::uint8_t kStore = 2;
    constexpr std::uint8_t kBread = 0;
    constexpr std::uint8_t kSausage = 1;
    constexpr std::uint8_t kWine = 2;
    constexpr std::uint8_t kFish = 3;
    constexpr std::uint16_t kMealTicks = 116; // I5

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
        table.types.push_back({.id = kInn, .key = "inn", .scriptId = 0, .plan = plan});
        table.types.back().inn =
            kr::data::HouseInnRules{.eaterSlots = 6, .mealTicks = kMealTicks, .mealsPerVisit = 2};
        table.types.push_back({.id = kWorkshop, .key = "workshop", .scriptId = 1, .plan = plan});
        table.types.push_back({.id = kStore, .key = "store", .scriptId = 2, .plan = plan});
        table.types.back().accepts = kr::data::HouseAccepts::Any;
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
        // KaM Remake's condition rules (economy-g4-people.md C1, I5, I6).
        definitions.types.rules.maxCondition = 2700;
        definitions.types.rules.hungryBelow = 900;
        definitions.types.rules.innServesBelow = 2430;
        definitions.types.rules.decayPeriod = 10;
        definitions.types.rules.startPermille = 600;
        definitions.types.rules.startSpreadPermille = 100;
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.stats.resize(2);
        definitions.stepTicks = {{10, 14, 7, 9}, {10, 14, 7, 9}};
        definitions.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
        definitions.walk.closestTileDepth = 256;
        definitions.houseMaxHealth = {10, 10, 10};
        return definitions;
    }

    kr::sim::PassabilityRules passabilityRules() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return {kinds.table, objects};
    }

    kr::data::WareTable wares() {
        kr::data::WareTable table;
        // I6: bread +1080, sausage +1620, wine +810, fish +1350.
        const std::array<std::pair<const char*, std::uint16_t>, 4> foods{
            {{"bread", 1080}, {"sausage", 1620}, {"wine", 810}, {"fish", 1350}}};
        for (const auto& [key, restore] : foods) {
            table.types.push_back({.id = static_cast<std::uint8_t>(table.types.size()),
                                   .key = key,
                                   .group = kr::data::WareGroup::Food,
                                   .foodRestore = restore});
        }
        return table;
    }

    // With `road`, a road joins the doors of an inn at (6, 6) and a store at (16, 6).
    World makeWorld(bool road = false) {
        kr::data::HouseEconomy inn;
        inn.inputs = {kBread, kSausage, kWine, kFish};
        kr::data::HouseEconomy workshop;
        workshop.worker = kCitizen;
        Terrain terrain(24, 24);
        for (std::int32_t x = 5; road && x <= 15; ++x) {
            terrain.setTileOverlay(x, 7, kr::sim::TileOverlay::Road);
        }
        return World(std::move(terrain), kSeed, houseTypes(), unitDefinitions(), passabilityRules(), {},
                     {inn, workshop, {}}, {}, wares());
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

}

TEST_CASE("A citizen saved mid-meal finishes its visit as the uninterrupted run (I5, I6)",
          "[sim][economy][inn][save]") {
    World original = makeWorld();
    const EntityId<House> inn = original.insertBuiltHouse(kInn, 0, 6, 6);
    REQUIRE(original.addInputWares(inn, kBread, 3));
    REQUIRE(original.addInputWares(inn, kSausage, 3));
    REQUIRE(original.addInputWares(inn, kFish, 3));
    const EntityId<Unit> id = original.insertUnit(static_cast<kr::sim::UnitType>(kCitizen), 0,
                                                  TilePos{12, 12}, kr::sim::Direction::S, 300);
    REQUIRE(!id.empty());
    const Unit& unit = *original.units().get(id);
    const House& house = *original.houses().get(inn);
    for (int i = 0; i < 300; ++i) {
        const auto* eat = std::get_if<EatTask>(&unit.task);
        if (eat != nullptr && eat->phase == EatPhase::Eat) {
            break;
        }
        original.tick();
    }
    const auto* eat = std::get_if<EatTask>(&unit.task);
    REQUIRE((eat != nullptr && eat->phase == EatPhase::Eat && unit.insideHouse && unit.insideOf == inn));
    CHECK(house.eaters[eat->slot].unit == id);
    CHECK(house.eaters[eat->slot].ware == kBread);
    CHECK(house.wareIn[0] == 2);
    run(original, kMealTicks / 2);

    const auto bytes = kr::sim::saveWorld(original);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(original));
    // Bread, then sausage (two meals, I5), then out of the door.
    run(original, kMealTicks * 2);
    run(loaded, kMealTicks * 2);
    CHECK(stateHash(loaded) == stateHash(original));
    CHECK(!std::holds_alternative<EatTask>(unit.task));
    CHECK(!unit.insideHouse);
    CHECK(house.wareIn[0] == 2);
    CHECK(house.wareIn[1] == 2);
    CHECK(house.wareIn[3] == 3);
    // I6: capped at 2700 by the sausage, less a few points of decay since.
    CHECK((unit.condition > 2700 - 100 && unit.condition <= 2700));
}

TEST_CASE(
    "A hungry serf delivering bread into an inn with a free slot eats on the delivery tick (I2, I3, I8)",
    "[sim][economy][inn]") {
    World world = makeWorld(true);
    const EntityId<House> inn = world.insertBuiltHouse(kInn, 0, 6, 6);
    const EntityId<House> store = world.insertBuiltHouse(kStore, 0, 16, 6);
    REQUIRE(world.addStoreWares(store, kBread, 1));
    const EntityId<Unit> id = world.insertUnit(static_cast<kr::sim::UnitType>(kSerf), 0, TilePos{12, 12},
                                               kr::sim::Direction::S, 300);
    REQUIRE(!id.empty());
    const Unit& unit = *world.units().get(id);
    const House& house = *world.houses().get(inn);
    // I8: no inn has food, so the hungry serf takes the bread to the inn.
    bool delivering = false;
    for (int i = 0; i < 600 && !std::holds_alternative<EatTask>(unit.task); ++i) {
        delivering = std::holds_alternative<kr::sim::DeliverTask>(unit.task);
        world.tick();
    }
    REQUIRE(delivering);
    const auto* eat = std::get_if<EatTask>(&unit.task);
    REQUIRE(eat != nullptr);
    CHECK(eat->phase == EatPhase::Eat);
    CHECK((unit.insideHouse && unit.insideOf == inn));
    CHECK(house.eaters[eat->slot].unit == id);
    CHECK(house.eaters[eat->slot].ware == kBread);
    CHECK(house.wareIn[0] == 0);
    CHECK(unit.condition > 1080);
}