#include <kr/game/original_map.hpp>
#include <kr/game/world_assembly.hpp>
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

    fs::path kamDir() {
        const char* fromEnvironment = std::getenv("KR_KAM_REMAKE_DIR");
        return fromEnvironment != nullptr ? fs::path(fromEnvironment) : fs::path();
    }

    // A 10 x 10 map with one house, one loose unit and a two-man group, built in code.
    kr::game::OriginalMap smallMap() {
        kr::game::OriginalMap map{kr::sim::Terrain(10, 10), {}, {}, {}, {}, {}, {}, {}};
        map.houses.push_back({.type = 0, .owner = 0, .x = 2, .y = 2});
        map.units.push_back({.command = 0,
                             .type = kSerf,
                             .owner = 0,
                             .tile = TilePos{7, 7},
                             .direction = Direction::S,
                             .condition = 0,
                             .fishCount = 0});
        kr::game::MissionGroup group;
        group.command = 1;
        group.owner = 1;
        group.unitsPerRow = 2;
        group.members = {{kMilitia, TilePos{5, 8}, 0}, {kMilitia, TilePos{6, 8}, 0}};
        map.groups.push_back(std::move(group));
        return map;
    }

}

TEST_CASE("sim data loads from our data files and the KaM Remake installation", "[game][world_assembly]") {
    const fs::path kam = kamDir();
    if (kam.empty()) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const auto result = kr::game::loadSimData(KR_ASSETS_DIR, kam);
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

TEST_CASE("a world assembled from sim data holds the map's entities", "[game][world_assembly]") {
    const fs::path kam = kamDir();
    if (kam.empty()) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const auto result = kr::game::loadSimData(KR_ASSETS_DIR, kam);
    INFO(result.error);
    REQUIRE(result.ok());
    kr::game::OriginalMap map = smallMap();
    const kr::sim::World world = kr::game::buildWorld(map, *result.data, kSeed);
    CHECK(world.houses().size() == 1);
    CHECK(world.units().size() == 3); // the serf and the two militia
    CHECK(world.groups().size() == 1);
    CHECK(world.unitAt(TilePos{7, 7}).empty() == false);
    CHECK(world.houseAt(TilePos{2, 2}).empty() == false);
}

TEST_CASE("missing game files are an error, not an empty world", "[game][world_assembly]") {
    const fs::path nowhere = fs::temp_directory_path() / "kr_world_assembly_no_such_dir";
    SECTION("no KaM Remake installation") {
        const auto result = kr::game::loadSimData(KR_ASSETS_DIR, nowhere);
        CHECK_FALSE(result.ok());
        CHECK_FALSE(result.data.has_value());
        CHECK(result.error.find("mapelem.dat") != std::string::npos);
    }
    SECTION("no data directory") {
        const auto result = kr::game::loadSimData(nowhere, nowhere);
        CHECK_FALSE(result.ok());
        CHECK(result.error.find("terrain_kinds.json") != std::string::npos);
    }
}
