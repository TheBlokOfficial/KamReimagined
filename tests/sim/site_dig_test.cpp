#include "archive_helpers.hpp"

#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/work_plans.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_event.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>
#include <vector>

// Site creation and digging (economy-g2-construction.md S4-S7, g2-7-dig-map.md). Scenario files cannot
// express builders until the G2-14 vocabulary, so the world is built by hand as in plan_test.cpp.

using kr::sim::BuildState;
using kr::sim::BuildTask;
using kr::sim::TileLock;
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

    // `economy` gives the house type a worker post (the carpenter) and wares when set.
    World makeWorld(std::vector<kr::data::HouseEconomy> economy = {}) {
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
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        kr::data::FieldStages stages;
        stages.corn.resize(1);
        return World(kr::sim::Terrain(24, 24), 7, houseTypes(), std::move(units), {kinds.table, objects}, {},
                     std::move(economy), stages);
    }

    struct Dig {
        World world;
        kr::sim::EntityId<kr::sim::Unit> builder;
        kr::sim::EntityId<kr::sim::HousePlan> plan;

        explicit Dig(std::vector<kr::data::HouseEconomy> economy = {})
            : world(makeWorld(std::move(economy))) {
            builder = world.insertUnit(kr::sim::UnitType{0}, 0, {9, 13}, kr::sim::Direction::N, 0);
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

TEST_CASE("After the last tile the site is Wood and the task ends (S9 stub)", "[sim][build]") {
    Dig dig;
    dig.runUntil([&] { return dig.digging(); });
    REQUIRE(dig.digging());
    const auto site = dig.task()->site;
    dig.runUntil([&] { return dig.task() == nullptr; });
    REQUIRE(dig.task() == nullptr);
    CHECK(dig.world.houses().get(site)->buildState == BuildState::Wood);
    CHECK(dig.world.terrain().lockAt(8, 8) == TileLock::Digged);
}

TEST_CASE("A builder dying mid-dig leaves a Fenced site that saves and loads (S4)", "[sim][build][save]") {
    Dig dig;
    dig.runUntil([&] { return dig.digging() && dig.task()->tileIndex == 1; });
    REQUIRE(dig.digging());
    const auto site = dig.task()->site;
    dig.world.kill(dig.builder, kr::sim::kNoHand);
    dig.runUntil([] { return false; }, 100);
    CHECK(dig.world.houses().get(site)->buildState == BuildState::Fenced);
    World loaded = makeWorld();
    CHECK(kr::sim::loadWorld(kr::sim::saveWorld(dig.world), loaded) == kr::core::ReadError::None);
}

TEST_CASE("A Fenced site is no home, workplace or ware source and target (S4)", "[sim][build]") {
    kr::data::HouseEconomy economy;
    economy.worker = kCarpenter;
    economy.inputs = {0};
    economy.outputs = {1};
    Dig dig({economy});
    dig.runUntil([&] { return dig.digging(); });
    REQUIRE(dig.digging());
    const auto site = dig.task()->site;
    dig.world.kill(dig.builder, kr::sim::kNoHand);
    const auto carpenter =
        dig.world.insertUnit(kr::sim::UnitType{kCarpenter}, 0, {20, 20}, kr::sim::Direction::N, 0);
    bool unstaffed = false;
    for (std::uint32_t tick = 0; tick <= kr::sim::kHouseUnstaffedTicks; ++tick) {
        dig.world.tick();
        for (const kr::sim::WorldEvent& event : dig.world.lastEvents()) {
            unstaffed = unstaffed || std::holds_alternative<kr::sim::HouseUnstaffed>(event);
        }
    }
    REQUIRE(dig.world.houses().get(site)->buildState == BuildState::Fenced);
    CHECK(dig.world.units().get(carpenter)->home.empty());
    CHECK_FALSE(unstaffed);
    CHECK_FALSE(dig.world.addInputWares(site, 0, 1));
    CHECK(dig.world.openDemand(site, 0) == 0);
    CHECK(dig.world.offeredWares(site, 1) == 0);
}
