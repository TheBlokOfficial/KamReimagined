#include "game_packs.hpp"
#include "test_logger.hpp"

#include <kr/content/original_map.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/unit.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

using kr::sim::Direction;
using kr::sim::TilePos;
using kr::sim::UnitType;

namespace {

    constexpr std::uint64_t kSeed = 7;

    // units.json ids; the stats come from the real unit.dat.
    constexpr UnitType kSerf{0};
    constexpr UnitType kMilitia{14};

    // A 10 x 10 map with one house, one loose unit and a two-man group, built in code.
    kr::content::OriginalMap smallMap() {
        kr::content::OriginalMap map{kr::sim::Terrain(10, 10), {}, {}, {}, {}, {}, {}, {}, {}, {}};
        map.houses.push_back({.type = 0, .owner = 0, .x = 2, .y = 2});
        map.units.push_back({.command = 0,
                             .type = kSerf,
                             .owner = 0,
                             .tile = TilePos{7, 7},
                             .direction = Direction::S,
                             .condition = 0,
                             .fishCount = 0});
        kr::content::MissionGroup group;
        group.command = 1;
        group.owner = 1;
        group.unitsPerRow = 2;
        group.members = {{kMilitia, TilePos{5, 8}, 0}, {kMilitia, TilePos{6, 8}, 0}};
        map.groups.push_back(std::move(group));
        return map;
    }

}

TEST_CASE("sim data loads from our data files and the runtime packs", "[game][world_assembly]") {
    const fs::path packDir = kr::content::testing::gamePackDir();
    if (packDir.empty()) {
        SKIP("the packs are not built");
    }
    const auto result = kr::content::loadSimData(KR_ASSETS_DIR, packDir);
    INFO(result.error);
    REQUIRE(result.ok());
    const kr::sim::UnitDefinitions& units = result.data->unitDefinitions;
    CHECK(units.knows(kSerf));
    CHECK(units.knows(kMilitia));
    // Stats and movement rules both arrived: a unit with unit.dat speed has a step length.
    CHECK(units.stepTicksOf(kSerf).straight > 0);
    CHECK_FALSE(units.houseMaxHealth.empty());
    CHECK_FALSE(result.data->houseTypes.types.empty());
}

TEST_CASE("import data loads without a window and feeds the mission rules", "[game][world_assembly]") {
    const fs::path packDir = kr::content::testing::gamePackDir();
    if (packDir.empty()) {
        SKIP("the packs are not built");
    }
    const auto sim = kr::content::loadSimData(KR_ASSETS_DIR, packDir);
    INFO(sim.error);
    REQUIRE(sim.ok());
    const auto result = kr::content::loadImportData(KR_ASSETS_DIR, packDir, *sim.data);
    INFO(result.error);
    REQUIRE(result.ok());
    const kr::content::ImportData& imported = *result.data;
    CHECK_FALSE(imported.tileDefinitions.empty());
    CHECK_FALSE(imported.playerColors.empty());
    CHECK(imported.palette.has_value());
    const kr::content::MissionTerrainRules rules = kr::content::makeMissionRules(*sim.data, imported);
    CHECK(rules.tiles.size() == imported.tileDefinitions.size());
    CHECK(rules.playerColors.size() == imported.playerColors.size());
    CHECK(rules.palette == &*imported.palette);
    CHECK(rules.units == &sim.data->unitDefinitions);
}

TEST_CASE("missing import files are an error naming the file", "[game][world_assembly]") {
    const fs::path nowhere = fs::temp_directory_path() / "kr_world_assembly_no_such_dir";
    // Only the terrain kinds, so the test needs no KaM Remake installation.
    auto kinds = kr::data::readTerrainKinds(fs::path(KR_TERRAIN_KINDS_PATH));
    INFO(kinds.error.toString());
    REQUIRE(kinds.ok());
    kr::content::SimData sim;
    sim.terrainKinds = std::move(kinds.table);
    SECTION("no data directory") {
        const auto result = kr::content::loadImportData(nowhere, nowhere, sim);
        CHECK_FALSE(result.ok());
        CHECK(result.error.find("terrain_transitions.json") != std::string::npos);
    }
    SECTION("no runtime packs") {
        // Our own transitions are there, the pack with the tile definitions is not.
        const auto result = kr::content::loadImportData(KR_ASSETS_DIR, nowhere, sim);
        CHECK_FALSE(result.ok());
        CHECK(result.error.find("defines.krpk") != std::string::npos);
    }
}

TEST_CASE("a missing defines pack is an error naming it", "[game][world_assembly]") {
    const fs::path packDir = kr::content::testing::gamePackDir();
    if (packDir.empty()) {
        SKIP("the packs are not built");
    }
    const auto sim = kr::content::loadSimData(KR_ASSETS_DIR, packDir);
    INFO(sim.error);
    REQUIRE(sim.ok());
    const fs::path nowhere = fs::temp_directory_path() / "kr_world_assembly_no_such_dir";
    const auto result = kr::content::loadImportData(KR_ASSETS_DIR, nowhere, *sim.data);
    CHECK_FALSE(result.ok());
    CHECK(result.error.find("defines.krpk") != std::string::npos);
}

TEST_CASE("a world assembled from sim data holds the map's entities", "[game][world_assembly]") {
    const fs::path packDir = kr::content::testing::gamePackDir();
    if (packDir.empty()) {
        SKIP("the packs are not built");
    }
    const auto result = kr::content::loadSimData(KR_ASSETS_DIR, packDir);
    INFO(result.error);
    REQUIRE(result.ok());
    kr::content::OriginalMap map = smallMap();
    const kr::sim::World world =
        kr::content::buildWorld(map, *result.data, kSeed, kr::content::testing::testLogger());
    CHECK(world.houses().size() == 1);
    CHECK(world.units().size() == 3); // the serf and the two militia
    CHECK(world.groups().size() == 1);
    CHECK(world.unitAt(TilePos{7, 7}).empty() == false);
    CHECK(world.houseAt(TilePos{2, 2}).empty() == false);
}

TEST_CASE("default goals give each placed hand a survive goal and a victory goal per enemy hand",
          "[game][world_assembly]") {
    const fs::path packDir = kr::content::testing::gamePackDir();
    if (packDir.empty()) {
        SKIP("the packs are not built");
    }
    const auto result = kr::content::loadSimData(KR_ASSETS_DIR, packDir);
    INFO(result.error);
    REQUIRE(result.ok());
    // Hand 0 has a house and a serf, hand 1 a militia group; hand 2 has nothing and is no hand.
    using kr::content::DefaultGoals;
    SECTION("no flags, no goals") {
        kr::content::OriginalMap map = smallMap();
        const kr::sim::World world =
            kr::content::buildWorld(map, *result.data, kSeed, kr::content::testing::testLogger());
        CHECK(world.goals(0).empty());
    }
    SECTION("building mission") {
        kr::content::OriginalMap map = smallMap();
        map.defaultGoals = DefaultGoals::Build;
        const kr::sim::World world =
            kr::content::buildWorld(map, *result.data, kSeed, kr::content::testing::testLogger());
        REQUIRE(world.goals(0).size() == 2);
        CHECK(world.goals(0)[0].kind == kr::sim::GoalKind::Survive);
        CHECK(world.goals(0)[1].kind == kr::sim::GoalKind::Victory);
        CHECK(world.goals(0)[0].nodes[0].houses != 0);
        CHECK(world.goals(0)[0].nodes[0].units == 0);
        CHECK(world.goals(1).size() == 2);
        CHECK(world.goals(2).empty());
    }
    SECTION("fighting mission and an allied hand") {
        kr::content::OriginalMap map = smallMap();
        map.defaultGoals = DefaultGoals::Fight;
        map.alliances.push_back({.hand = 0, .other = 1, .alliance = kr::sim::Alliance::Ally});
        const kr::sim::World world =
            kr::content::buildWorld(map, *result.data, kSeed, kr::content::testing::testLogger());
        REQUIRE(world.goals(0).size() == 1); // allies are never listed
        CHECK(world.goals(0)[0].nodes[0].houses == 0);
        CHECK(world.goals(0)[0].nodes[0].units != 0);
    }
}

TEST_CASE("missing game files are an error, not an empty world", "[game][world_assembly]") {
    const fs::path nowhere = fs::temp_directory_path() / "kr_world_assembly_no_such_dir";
    SECTION("no runtime packs") {
        const auto result = kr::content::loadSimData(KR_ASSETS_DIR, nowhere);
        CHECK_FALSE(result.ok());
        CHECK_FALSE(result.data.has_value());
        CHECK(result.error.find("defines.krpk") != std::string::npos);
    }
    SECTION("no data directory") {
        const auto result = kr::content::loadSimData(nowhere, nowhere);
        CHECK_FALSE(result.ok());
        CHECK(result.error.find("terrain_kinds.json") != std::string::npos);
    }
}
