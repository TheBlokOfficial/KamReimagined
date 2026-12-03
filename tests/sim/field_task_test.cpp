#include "archive_helpers.hpp"
#include "fog_setup.hpp"
#include "unit_condition.hpp"

#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/map_object_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/ware_types.hpp>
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

// The builder's corn and wine field tasks (economy-g2-construction.md F3, F4, F6, F8, F9; research
// economy-construction-road-field.md §1 corn and wine). Scenario files cannot express plans or builders
// until G2-14, so the worlds are built by hand.

using kr::sim::BuildPhase;
using kr::sim::BuildTask;
using kr::sim::Delivery;
using kr::sim::EntityId;
using kr::sim::FieldKind;
using kr::sim::PlanKind;
using kr::sim::TileLock;
using kr::sim::TileOverlay;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::World;
using kr::sim::test::hashOfState;

namespace {

    constexpr std::uint8_t kCrop = 58;   // marked WineOrCorn below
    constexpr std::uint8_t kGrapes = 54; // wine stage 0's object
    constexpr std::uint8_t kWood = 0;
    constexpr TilePos kField{10, 10};

    // House type 0 is a store at (12, 6) covering 10..12, 4..6, its door on (11, 7). A road runs from the
    // door along y = 7 to x = 14 and down x = 11 to the tile NE of kField (as builder_delivery_test.cpp's).
    World makeWorld() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        std::array<kr::data::MapElement, kr::data::kMapElementCount> elements{};
        elements[kCrop].wineOrCorn = true;
        kr::data::FieldStages stages;
        stages.corn = {{.tile = 62, .keepObject = true}};
        stages.wine = {{.tile = 55, .object = kGrapes}};
        kr::data::HouseTypeTable types;
        kr::data::HousePlan plan{};
        for (std::size_t row = 1; row < 4; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                plan[row][column] = kr::data::HousePlanTile::House;
            }
        }
        plan[3][1] = kr::data::HousePlanTile::Entrance;
        types.types.push_back(
            {.id = 0, .key = "store", .scriptId = 0, .plan = plan, .accepts = kr::data::HouseAccepts::Any});
        kr::sim::UnitDefinitions units; // unit type 0 is the builder (A1), 1 the serf
        kr::data::UnitTypeDefinition type;
        type.key = "builder";
        units.types.types.push_back(type);
        type.id = 1;
        type.key = "serf";
        units.types.types.push_back(type);
        units.stats.resize(2);
        units.stepTicks = {{10, 14, 7, 9}, {10, 14, 7, 9}};
        units.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
        units.walk.closestTileDepth = 256;
        units.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        kr::data::WareTable wares;
        wares.types = {{.id = kWood, .key = "timber"}};
        kr::sim::Terrain terrain(24, 24);
        terrain.setTileObject(kField.x, kField.y, kCrop);
        for (std::int32_t x = 11; x <= 14; ++x) {
            terrain.setTileOverlay(x, 7, TileOverlay::Road);
        }
        for (std::int32_t y = 8; y <= 9; ++y) {
            terrain.setTileOverlay(11, y, TileOverlay::Road);
        }
        return withMapExplored(World(std::move(terrain), 7, std::move(types), std::move(units),
                                     {kinds.table, elements}, kr::sim::TreeRules({}, {}, {}, elements, {}),
                                     std::vector<kr::data::HouseEconomy>(1), stages, wares));
    }

    // A builder who walked to a field plan of `kind` on kField and has just run phase 1. With `wood`, a
    // store holding that much wood and two free serfs stand in the world first.
    struct FieldRun {
        World world = makeWorld();
        EntityId<Unit> builder;
        EntityId<kr::sim::House> store;

        explicit FieldRun(PlanKind kind = PlanKind::Corn, std::uint16_t wood = 0) {
            if (wood > 0) {
                store = world.insertBuiltHouse(0, 0, 12, 6);
                REQUIRE(world.addStoreWares(store, kWood, wood));
                REQUIRE_FALSE(
                    world.insertUnit(kr::sim::UnitType{1}, 0, {14, 8}, kr::sim::Direction::S, kFedCondition)
                        .empty());
                REQUIRE_FALSE(
                    world.insertUnit(kr::sim::UnitType{1}, 0, {13, 9}, kr::sim::Direction::S, kFedCondition)
                        .empty());
            }
            builder =
                world.insertUnit(kr::sim::UnitType{0}, 0, {5, 10}, kr::sim::Direction::S, kFedCondition);
            REQUIRE_FALSE(world.addFieldPlan(0, kField, kind).empty());
            runUntil([&] { return lock() == TileLock::FieldWork; });
            REQUIRE(lock() == TileLock::FieldWork);
        }

        [[nodiscard]] std::vector<Delivery> deliveries() const {
            std::vector<Delivery> result;
            world.deliveries().forEachAlive(
                [&](EntityId<Delivery>, const Delivery& d) { result.push_back(d); });
            return result;
        }

        [[nodiscard]] const BuildTask* task() const {
            return std::get_if<BuildTask>(&world.units().get(builder)->task);
        }
        [[nodiscard]] TileLock lock() const { return world.terrain().lockAt(kField.x, kField.y); }
        [[nodiscard]] TileOverlay overlay() const { return world.terrain().overlayAt(kField.x, kField.y); }

        template <class Done> int runUntil(Done done, int limit = 1000) {
            int ticks = 0;
            while (!done() && ticks < limit) {
                world.tick();
                ++ticks;
            }
            return ticks;
        }
    };

}

TEST_CASE("A corn builder closes the plan, hits the tile ten times and leaves a stage 0 field (F3, F6)",
          "[sim][build][field]") {
    FieldRun run;
    CHECK(run.world.plansAt(kField).empty());
    REQUIRE(run.task() != nullptr);
    CHECK_FALSE(run.task()->wareDemand);
    // Hit 1 started at arrival; hits 6 and 8 start 5 and 7 hits of 11 ticks later.
    CHECK(run.runUntil([&] { return run.overlay() == TileOverlay::Dig1; }) == 5 * 11);
    CHECK(run.world.terrain().objectAt(kField.x, kField.y) == kr::sim::Terrain::kNoObject);
    CHECK(run.runUntil([&] { return run.overlay() == TileOverlay::Dig2; }) == 2 * 11);
    // Phase 3 starts after the 10th hit, the task ends after its 5-tick stay: 115 ticks after arrival.
    CHECK(run.runUntil([&] { return run.lock() == TileLock::None; }) == 3 * 11);
    CHECK(run.overlay() == TileOverlay::None);
    const auto field = run.world.fieldAt(kField);
    REQUIRE(field.has_value());
    CHECK(field->kind == kr::sim::FieldKind::Corn);
    CHECK(field->age == 0);
    CHECK_FALSE(field->stubble);
    CHECK(run.runUntil([&] { return run.task() == nullptr; }) == 5);
}

TEST_CASE("A corn builder dying after arrival releases the lock and leaves the dug tile (F8)",
          "[sim][build][field]") {
    FieldRun run;
    run.runUntil([&] { return run.overlay() == TileOverlay::Dig2; });
    run.world.kill(run.builder, kr::sim::kNoHand);
    run.world.tick();
    CHECK(run.lock() == TileLock::None);
    CHECK(run.overlay() == TileOverlay::Dig2);
    CHECK(run.world.plansAt(kField).empty());
    CHECK_FALSE(run.world.fieldAt(kField).has_value());
}

TEST_CASE("A corn task in the hits survives a save and load (F3)", "[sim][build][field][save]") {
    FieldRun run;
    run.runUntil([] { return false; }, 40);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(run.world), loaded) == kr::core::ReadError::None);
    CHECK(hashOfState(loaded) == hashOfState(run.world));
    const auto done = [](const World& world) { return world.fieldAt(kField).has_value(); };
    int ticks = 0;
    for (; ticks < 200 && !done(run.world); ++ticks) {
        run.world.tick();
        loaded.tick();
        CHECK(done(loaded) == done(run.world));
    }
    CHECK(ticks == 115 - 40 - 5);
    CHECK(hashOfState(loaded) == hashOfState(run.world));
}

TEST_CASE("A wine builder gets one wood from the store and leaves a stage 0 vineyard field (F4, F9)",
          "[sim][build][field][economy]") {
    FieldRun run(PlanKind::Wine, 3);
    CHECK(run.world.plansAt(kField).empty());
    REQUIRE(run.task() != nullptr);
    CHECK(run.task()->wareDemand);
    REQUIRE(run.runUntil([&] { return !run.deliveries().empty(); }) < 1000);
    REQUIRE(run.deliveries().size() == 1);
    CHECK(run.deliveries().front().targetUnit == run.builder);
    CHECK(run.deliveries().front().ware == kWood);
    REQUIRE(run.runUntil([&] { return run.task() == nullptr; }, 2000) < 2000);
    const auto field = run.world.fieldAt(kField);
    REQUIRE(field.has_value());
    CHECK(field->kind == FieldKind::Wine);
    CHECK(field->age == 1); // economy-g3-production.md F7
    CHECK(run.world.terrain().objectAt(kField.x, kField.y) == kGrapes);
    CHECK(run.lock() == TileLock::None);
    CHECK(run.overlay() == TileOverlay::None);
    CHECK(run.world.houses().get(run.store)->stock[kWood] == 2);
    CHECK(run.deliveries().empty());
    // The load check accepts the field: its object stands on the tile and the lock is gone.
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(run.world), loaded) == kr::core::ReadError::None);
    CHECK(hashOfState(loaded) == hashOfState(run.world));
}

TEST_CASE("A wine builder without wood keeps waiting in phase 5, also over a save and load (F4)",
          "[sim][build][field][save]") {
    FieldRun run(PlanKind::Wine);
    run.runUntil([] { return false; }, 400);
    REQUIRE(run.task() != nullptr);
    CHECK(run.task()->phase == BuildPhase::FieldWork);
    CHECK(run.task()->step == kr::sim::fieldWorkWaitStep(PlanKind::Wine));
    CHECK(run.lock() == TileLock::FieldWork);
    CHECK_FALSE(run.world.fieldAt(kField).has_value());
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(run.world), loaded) == kr::core::ReadError::None);
    CHECK(hashOfState(loaded) == hashOfState(run.world));
}

TEST_CASE("A wine builder dying after arrival releases the lock and the wood delivery (F8)",
          "[sim][build][field][economy]") {
    FieldRun run(PlanKind::Wine, 3);
    REQUIRE(run.runUntil([&] { return !run.deliveries().empty(); }) < 1000);
    run.world.kill(run.builder, kr::sim::kNoHand);
    run.world.tick();
    CHECK(run.lock() == TileLock::None);
    CHECK(run.deliveries().empty());
    CHECK_FALSE(run.world.fieldAt(kField).has_value());
    CHECK_FALSE(run.world.addFieldPlan(0, kField, PlanKind::Wine).empty());
}
