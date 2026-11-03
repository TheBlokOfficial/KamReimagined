#include <kr/data/scenario_palette.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>

using kr::data::parseScenarioPalette;
using kr::data::readScenarioPalette;

TEST_CASE("the shipped scenario palette names the terrain and the tree the tests use", "[data][scenario]") {
    const auto result = readScenarioPalette(std::filesystem::path(KR_SCENARIOS_ASSETS_DIR) / "palette.json");
    INFO(result.error.toString());
    REQUIRE(result.ok());
    const auto& tiles = result.palette.tiles;
    REQUIRE(tiles.size() == 4);
    CHECK(tiles.at("grass").tile == 0);
    CHECK(tiles.at("grass").kind == "tkGrass");
    CHECK(tiles.at("sand").tile == 29);
    CHECK(tiles.at("mountain").tile == 132);
    CHECK(tiles.at("mountain").kind == "tkStone");
    CHECK(tiles.at("water").tile == 192);
    CHECK(tiles.at("water").kind == "tkWater");
    REQUIRE(result.palette.objects.size() == 2);
    CHECK(result.palette.objects.at("tree").object == 88);
    CHECK(result.palette.objects.at("grown_tree").object == 90);
}

TEST_CASE("a palette with a misspelt or repeated key is rejected with its place", "[data][scenario]") {
    SECTION("unknown key in a tile") {
        const auto result = parseScenarioPalette(
            R"({"tiles": {"grass": {"tile": 0, "kind": "tkGrass", "kinds": 1}}, "objects": {}})");
        REQUIRE_FALSE(result.ok());
        CHECK(result.error.message.find("kinds") != std::string::npos);
        CHECK(result.error.line == 1);
    }
    SECTION("unknown section") {
        const auto result = parseScenarioPalette(R"({"tiles": {}, "objects": {}, "trees": {}})");
        REQUIRE_FALSE(result.ok());
        CHECK(result.error.message.find("trees") != std::string::npos);
    }
    SECTION("repeated name") {
        const auto result = parseScenarioPalette(
            R"({"tiles": {"a": {"tile": 0, "kind": "tkGrass"}, "a": {"tile": 1, "kind": "tkGrass"}}, "objects": {}})");
        REQUIRE_FALSE(result.ok());
        CHECK(result.error.message.find("duplicate") != std::string::npos);
    }
    SECTION("tile id past the original range") {
        const auto result =
            parseScenarioPalette(R"({"tiles": {"a": {"tile": 256, "kind": "tkGrass"}}, "objects": {}})");
        REQUIRE_FALSE(result.ok());
        CHECK(result.error.message.find("'tile'") != std::string::npos);
    }
}

TEST_CASE("reading a missing palette file names the file", "[data][scenario]") {
    const auto result =
        readScenarioPalette(std::filesystem::temp_directory_path() / "kr_no_such_palette.json");
    REQUIRE_FALSE(result.ok());
    CHECK(result.error.toString().find("kr_no_such_palette.json") != std::string::npos);
}
