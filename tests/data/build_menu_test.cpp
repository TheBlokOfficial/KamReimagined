#include <kr/data/build_menu.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>

using kr::data::parseBuildMenu;

TEST_CASE("build_menu.json lists 28 houses in the original's grid order", "[data][houses]") {
    const auto types = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    REQUIRE(types.ok());
    const auto read = kr::data::readBuildMenu(KR_HOUSES_ASSETS_DIR "/build_menu.json", types.table);
    INFO(read.error.toString());
    REQUIRE(read.ok());
    REQUIRE(read.menu.houses.size() == 28);
    const auto keyAt = [&](std::size_t i) { return types.table.types[read.menu.houses[i]].key; };
    CHECK(keyAt(0) == "school");
    CHECK(keyAt(4) == "sawmill");
    CHECK(keyAt(25) == "fisherman");
    CHECK(keyAt(27) == "town_hall");
    for (std::size_t i = 0; i < read.menu.houses.size(); ++i) {
        CHECK(keyAt(i) != "siege_workshop");
    }
}

TEST_CASE("a build menu rejects an unknown or repeated house", "[data][houses]") {
    const auto types = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    REQUIRE(types.ok());
    CHECK(parseBuildMenu(R"({"houses": ["school", "inn"]})", types.table).ok());
    CHECK_FALSE(parseBuildMenu(R"({"houses": ["school", "castle"]})", types.table).ok());
    CHECK_FALSE(parseBuildMenu(R"({"houses": ["school", "inn", "school"]})", types.table).ok());
}
