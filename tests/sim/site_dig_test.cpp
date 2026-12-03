#include "archive_helpers.hpp"
#include "fog_setup.hpp"
#include "unit_condition.hpp"

#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/work_plans.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_event.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <variant>
#include <vector>

// Site creation and digging (economy-g2-construction.md S4-S7, g2-7-dig-map.md). Scenario files cannot
// express builders until the G2-14 vocabulary, so the world is built by hand as in plan_test.cpp.

using kr::sim::BuildState;
using kr::sim::BuildTask;
using kr::sim::TileLock;
using kr::sim::TileOverlay;
using kr::sim::World;
using kr::sim::test::hashOfState;

namespace {

    constexpr std::uint8_t kHouse = 0;

    // A 3x3 house in a 4x4 plan: anchor (10, 10) covers 8..10 x 8..10, entrance (9, 10).
    kr::data::HouseTypeTable houseTypes() {
        kr::data::HousePlan plan{};
        for (std::size_t row = 1; row < 4; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                plan[row][column] = kr::data::HousePlanTile::House;
            }
        }
        plan[3][1] = kr::data::HousePlanTile::Entrance;
        kr::data::HouseTypeTable table;
        table.types.push_back({.id = kHouse, .key = "sawmill", .scriptId = 0, .plan = plan});
        return table;
    }

    constexpr std::uint8_t kCarpenter = 1;

    // `economy` gives the house type a worker post (the carpenter) and wares when set; `entranceRoad` puts a
    // road on the entrance tile (9, 10).
    World makeWorld(std::vector<kr::data::HouseEconomy> economy = {}, bool entranceRoad = false) {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        kr::sim::UnitDefinitions units;
        kr::data::UnitTypeDefinition type;
        type.key = "builder";
        units.types.types.push_back(type);
        type.id = kCarpenter;
        type.key = "carpenter";
        units.types.types.push_back(type);
        units.stats.resize(2);
        units.stepTicks = {{10, 14, 7, 9}};
        units.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
        units.walk.closestTileDepth = 256;
        units.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        kr::data::FieldStages stages;
        stages.corn.resize(1);
        kr::sim::Terrain terrain(24, 24);
        if (entranceRoad) {
            terrain.setTileOverlay(9, 10, TileOverlay::Road);
        }
        return withMapExplored(World(std::move(terrain), 7, houseTypes(), std::move(units),
                                     {kinds.table, objects}, {}, std::move(economy), stages));
    }

    struct Dig {
        World world;
        kr::sim::EntityId<kr::sim::Unit> builder;
        kr::sim::EntityId<kr::sim::HousePlan> plan;

        explicit Dig(std::vector<kr::data::HouseEconomy> economy = {}, bool entranceRoad = false)
            : world(makeWorld(std::move(economy), entranceRoad)) {
            builder =
                world.insertUnit(kr::sim::UnitType{0}, 0, {9, 13}, kr::sim::Direction::N, kFedCondition);
            plan = world.placeHousePlan(0, kHouse, 10, 10);
        }

        [[nodiscard]] const BuildTask* task() const {
            return std::get_if<BuildTask>(&world.units().get(builder)->task);
        }

        // Ticks until `done` holds, at most `limit` ticks; the ticks taken.
        template <class Done> int runUntil(Done done, int limit = 3000) {
            int ticks = 0;
            while (!done() && ticks < limit) {
                world.tick();
                ++ticks;
            }
            return ticks;
        }

        [[nodiscard]] bool digging() const { return task() != nullptr && !task()->site.empty(); }
    };

    // S11: the site is gone and its tiles are unlocked under Dig3, the entrance (9, 10) under `entrance`.
    void checkDemolished(const World& world, kr::sim::EntityId<kr::sim::House> site, TileOverlay entrance) {
        CHECK_FALSE(world.houses().isAlive(site));
        for (std::int32_t y = 8; y <= 10; ++y) {
            for (std::int32_t x = 8; x <= 10; ++x) {
                CHECK(world.terrain().lockAt(x, y) == TileLock::None);
                CHECK(world.terrain().overlayAt(x, y) == (x == 9 && y == 10 ? entrance : TileOverlay::Dig3));
            }
        }
        bool reported = false;
        for (const kr::sim::WorldEvent& event : world.lastEvents()) {
            const auto* destroyed = std::get_if<kr::sim::HouseDestroyed>(&event);
            reported = reported || (destroyed != nullptr && destroyed->house == site &&
                                    destroyed->tiles == kr::sim::TileRect{8, 7, 12, 11});
        }
        CHECK(reported);
    }

}

TEST_CASE("A builder at the entrance closes the plan into a Fenced site (S4)", "[sim][build]") {
    Dig dig;
    dig.runUntil([&] { return dig.digging(); });
    REQUIRE(dig.digging());
    CHECK_FALSE(dig.world.housePlans().isAlive(dig.plan));
    CHECK(dig.world.plansAt({9, 9}).empty());
    const kr::sim::House* site = dig.world.houses().get(dig.task()->site);
    REQUIRE(site != nullptr);
    CHECK(site->buildState == BuildState::Fenced);
    CHECK(dig.world.terrain().lockAt(8, 8) == TileLock::Fenced);
}

TEST_CASE("Each tile takes 44 work ticks, bottom-right first (S5, S6)", "[sim][build]") {
    Dig dig;
    dig.runUntil([&] { return dig.digging() && dig.task()->ticksLeft == kr::sim::kDigTicks; });
    REQUIRE(dig.digging());
    CHECK(dig.runUntil([&] { return dig.task()->tileIndex == 1; }) == kr::sim::kDigTicks);
    CHECK(dig.world.terrain().lockAt(10, 10) == TileLock::Digged);
    CHECK(dig.world.terrain().lockAt(9, 10) == TileLock::Fenced);
    CHECK(dig.world.terrain().lockAt(8, 8) == TileLock::Fenced);
}

TEST_CASE("The entrance gets its road when its own dig ends, not with the first tile (S7)", "[sim][build]") {
    // The entrance (9, 10) is second in the dig order, after (10, 10).
    Dig dig;
    dig.runUntil([&] { return dig.digging() && dig.task()->tileIndex == 1; });
    REQUIRE(dig.digging());
    CHECK(dig.world.terrain().overlayAt(9, 10) != TileOverlay::Road);
    dig.runUntil([&] { return dig.task()->tileIndex == 1 && dig.task()->ticksLeft == 1; });
    CHECK(dig.world.terrain().overlayAt(9, 10) != TileOverlay::Road);
    dig.world.tick();
    CHECK(dig.world.terrain().lockAt(9, 10) == TileLock::Digged);
    CHECK(dig.world.terrain().overlayAt(9, 10) == TileOverlay::Road);
}

TEST_CASE("A save mid-dig continues to the same state (S6)", "[sim][build][save]") {
    Dig dig;
    dig.runUntil([&] { return dig.digging() && dig.task()->tileIndex == 2 && dig.task()->ticksLeft == 20; });
    REQUIRE(dig.digging());
    const std::vector<std::byte> bytes = kr::sim::saveWorld(dig.world);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == kr::core::ReadError::None);
    for (int i = 0; i < 200; ++i) {
        dig.world.tick();
        loaded.tick();
    }
    CHECK(hashOfState(loaded) == hashOfState(dig.world));
}

TEST_CASE("After the last tile the builder walks off the site, which is Wood only then (S9)",
          "[sim][build]") {
    Dig dig;
    dig.runUntil([&] { return dig.digging(); });
    REQUIRE(dig.digging());
    const auto site = dig.task()->site;
    // (8, 8) is the last tile dug (S5).
    dig.runUntil([&] { return dig.world.terrain().lockAt(8, 8) == TileLock::Digged; });
    REQUIRE(dig.task() != nullptr);
    CHECK(dig.task()->phase == kr::sim::BuildPhase::WalkOut);
    CHECK(dig.world.houses().get(site)->buildState == BuildState::Fenced);
    CHECK(dig.runUntil([&] { return dig.task() == nullptr; }) > 0);
    CHECK(dig.world.houses().get(site)->buildState == BuildState::Wood);
    const kr::sim::TilePos at = dig.world.units().get(dig.builder)->tile;
    CHECK(dig.world.terrain().lockAt(at.x, at.y) != TileLock::Digged);
    CHECK(std::max(std::abs(at.x - 8), std::abs(at.y - 8)) == 1);
}

TEST_CASE("A builder dying on the walk-out puts the site live (S10)", "[sim][build][save]") {
    Dig dig;
    dig.runUntil([&] { return dig.digging() && dig.task()->phase == kr::sim::BuildPhase::WalkOut; });
    REQUIRE(dig.digging());
    const auto site = dig.task()->site;
    dig.world.kill(dig.builder, kr::sim::kNoHand);
    REQUIRE(dig.world.houses().isAlive(site));
    CHECK(dig.world.houses().get(site)->buildState == BuildState::Wood);
    CHECK(dig.world.terrain().lockAt(8, 8) == TileLock::Digged);
    dig.runUntil([] { return false; }, 100);
    World loaded = makeWorld();
    CHECK(kr::sim::loadWorld(kr::sim::saveWorld(dig.world), loaded) == kr::core::ReadError::None);
}

TEST_CASE("A bystander on the footprint ends off the dug tiles (S22)", "[sim][build]") {
    Dig dig;
    dig.runUntil([&] { return dig.digging(); });
    REQUIRE(dig.digging());
    const auto site = dig.task()->site;
    // A second, idle builder (the carpenter has no step ticks here). (9, 9) has only footprint tiles
    // around, which a plain push refuses.
    const auto bystander =
        dig.world.insertUnit(kr::sim::UnitType{0}, 0, {9, 9}, kr::sim::Direction::N, kFedCondition);
    dig.runUntil([&] { return dig.task() == nullptr; });
    REQUIRE(dig.task() == nullptr);
    CHECK(dig.world.houses().get(site)->buildState == BuildState::Wood);
    for (std::int32_t y = 8; y <= 10; ++y) {
        for (std::int32_t x = 8; x <= 10; ++x) {
            CHECK(dig.world.terrain().lockAt(x, y) == TileLock::Digged);
        }
    }
    const kr::sim::TilePos at = dig.world.units().get(bystander)->tile;
    CHECK(dig.world.terrain().lockAt(at.x, at.y) != TileLock::Digged);
}

TEST_CASE("The walk-out is deterministic and survives a save (S9, A9)", "[sim][build][save]") {
    Dig dig;
    Dig again;
    const auto walkingOut = [](const Dig& run) {
        return run.digging() && run.task()->phase == kr::sim::BuildPhase::WalkOut;
    };
    dig.runUntil([&] { return walkingOut(dig); });
    again.runUntil([&] { return walkingOut(again); });
    REQUIRE(walkingOut(dig));
    const std::vector<std::byte> bytes = kr::sim::saveWorld(dig.world);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == kr::core::ReadError::None);
    for (int i = 0; i < 200; ++i) {
        dig.world.tick();
        again.world.tick();
        loaded.tick();
    }
    CHECK(dig.task() == nullptr);
    CHECK(hashOfState(loaded) == hashOfState(dig.world));
    CHECK(hashOfState(again.world) == hashOfState(dig.world));
}

TEST_CASE("A builder dying mid-dig demolishes the Fenced site (S11)", "[sim][build][save]") {
    Dig dig;
    dig.runUntil([&] { return dig.digging() && dig.task()->tileIndex == 2; });
    REQUIRE(dig.digging());
    REQUIRE(dig.world.terrain().overlayAt(9, 10) == TileOverlay::Road);
    const auto site = dig.task()->site;
    dig.world.kill(dig.builder, kr::sim::kNoHand);
    checkDemolished(dig.world, site, TileOverlay::Dig3);
    dig.runUntil([] { return false; }, 100);
    World loaded = makeWorld();
    CHECK(kr::sim::loadWorld(kr::sim::saveWorld(dig.world), loaded) == kr::core::ReadError::None);
}

TEST_CASE("A demolished Fenced site keeps the road it was placed over (S11)", "[sim][build]") {
    // Once the entrance tile (second in the dig order) recorded the road, and before it, when the dig has
    // laid none yet.
    for (const std::uint8_t tileIndex : {std::uint8_t{2}, std::uint8_t{1}}) {
        Dig dig({}, true);
        dig.runUntil([&] { return dig.digging() && dig.task()->tileIndex == tileIndex; });
        REQUIRE(dig.digging());
        const auto site = dig.task()->site;
        dig.world.kill(dig.builder, kr::sim::kNoHand);
        checkDemolished(dig.world, site, TileOverlay::Road);
    }
}

TEST_CASE("Any damage destroys a Fenced site and frees its builder (S16, S21)", "[sim][build][save]") {
    Dig dig;
    dig.runUntil([&] { return dig.digging() && dig.task()->tileIndex == 2 && dig.task()->ticksLeft == 20; });
    REQUIRE(dig.digging());
    const auto site = dig.task()->site;
    dig.world.damageHouse(site, 1, 1);
    checkDemolished(dig.world, site, TileOverlay::Dig3);
    CHECK(dig.task() == nullptr);
    dig.runUntil([] { return false; }, 100);
    CHECK(dig.task() == nullptr);
    World loaded = makeWorld();
    CHECK(kr::sim::loadWorld(kr::sim::saveWorld(dig.world), loaded) == kr::core::ReadError::None);
}

TEST_CASE("An unfinished site is no home, workplace or ware source and target (S4)", "[sim][build]") {
    kr::data::HouseEconomy economy;
    economy.worker = kCarpenter;
    economy.inputs = {0};
    economy.outputs = {1};
    // A cost, as a type that costs nothing is Done at the walk-out's end (S15).
    economy.cost = {.wood = 1};
    Dig dig({economy});
    dig.runUntil([&] { return dig.digging(); });
    REQUIRE(dig.digging());
    const auto site = dig.task()->site;
    // Fenced while the builder digs, Wood after (S11: his death would demolish it).
    CHECK_FALSE(dig.world.addInputWares(site, 0, 1));
    CHECK(dig.world.openDemand(site, 0) == 0);
    CHECK(dig.world.offeredWares(site, 1) == 0);
    const auto carpenter = dig.world.insertUnit(kr::sim::UnitType{kCarpenter}, 0, {20, 20},
                                                kr::sim::Direction::N, kFedCondition);
    bool unstaffed = false;
    for (std::uint32_t tick = 0; tick <= kr::sim::kHouseUnstaffedTicks; ++tick) {
        dig.world.tick();
        for (const kr::sim::WorldEvent& event : dig.world.lastEvents()) {
            unstaffed = unstaffed || std::holds_alternative<kr::sim::HouseUnstaffed>(event);
        }
    }
    REQUIRE(dig.world.houses().get(site)->buildState != BuildState::Done);
    CHECK(dig.world.units().get(carpenter)->home.empty());
    CHECK_FALSE(unstaffed);
}
