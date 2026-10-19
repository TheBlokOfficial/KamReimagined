// tiles.json reader. The last test runs on the real file and only when KR_KAM_REMAKE_DIR points at a KaM
// Remake installation; otherwise it is skipped.

#include <kr/data/kam_tiles.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

using Catch::Matchers::ContainsSubstring;
using kr::data::parseKamTiles;
using kr::data::TerrainKindTable;

namespace {

    TerrainKindTable testKinds() {
        TerrainKindTable table;
        table.kinds = {{"tkCustom", {}}, {"tkGrass", {}}, {"tkSnow", {}}, {"tkIce", {}}};
        return table;
    }

    TerrainKindTable realKinds() {
        const auto result =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        INFO(result.error.toString());
        REQUIRE(result.ok());
        return result.table;
    }

    std::uint8_t kindNumber(const TerrainKindTable& kinds, const char* name) {
        const auto number = kinds.findByName(name);
        REQUIRE(number);
        return *number;
    }

}

TEST_CASE("parseKamTiles reads every field and defaults missing ones", "[data][tiles]") {
    const auto result = parseKamTiles(R"({"Tiles": [
        {"ID": 1, "Walkable": true, "Stone": 3, "IronMinable": true, "Water": true, "HasWater": true, "Ice": true,
         "Snow": true, "Sand": true, "Soil": true, "Corn": true, "Wine": true, "GoldMinable": true, "Coal": 1,
         "Iron": 2, "Gold": 5, "Roadable": true, "Unknown": "ignored",
         "CornersTerKinds": ["tkIce", "tkGrass", "tkSnow", "tkCustom"],
         "AnimLayers": [{"Frames": 8, "Anims": [5025, 5026]}, {"Frames": 1, "Anims": []}]},
        {"ID": 0, "CornersTerKinds": ["tkGrass", "tkGrass", "tkGrass", "tkGrass"]}
    ]})",
                                      testKinds());
    INFO(result.error.toString());
    REQUIRE(result.ok());
    REQUIRE(result.tiles.size() == 2);

    const auto& plain = result.tiles[0];
    CHECK(plain.id == 0);
    CHECK_FALSE(plain.walkable);
    CHECK_FALSE(plain.roadable);
    CHECK(plain.stone == 0);
    CHECK(plain.cornerKinds == std::array<std::uint8_t, 4>{1, 1, 1, 1});
    CHECK(plain.animLayers.empty());

    const auto& full = result.tiles[1];
    CHECK(full.id == 1);
    CHECK(full.walkable);
    CHECK(full.roadable);
    CHECK(full.stone == 3);
    CHECK(full.coal == 1);
    CHECK(full.iron == 2);
    CHECK(full.gold == 5);
    CHECK((full.ironMinable && full.goldMinable && full.water && full.hasWater && full.ice && full.snow &&
           full.sand && full.soil && full.corn && full.wine));
    CHECK(full.cornerKinds == std::array<std::uint8_t, 4>{3, 1, 2, 0});
    REQUIRE(full.animLayers.size() == 2);
    CHECK(full.animLayers[0].frames == 8);
    CHECK(full.animLayers[0].anims == std::vector<std::uint16_t>{5025, 5026});
    CHECK(full.animLayers[1].anims.empty());
}

TEST_CASE("parseKamTiles reports errors with line and column", "[data][tiles]") {
    const auto unknownKind =
        parseKamTiles("{\"Tiles\": [\n"
                      "  {\"ID\": 0, \"CornersTerKinds\": [\"tkGrass\", \"tkLava\", \"tkGrass\", "
                      "\"tkGrass\"]}\n"
                      "]}",
                      testKinds());
    CHECK(unknownKind.error.toString() == "2:44: unknown terrain kind 'tkLava'");

    const auto kinds = testKinds();
    const auto corners = R"("CornersTerKinds": ["tkGrass", "tkGrass", "tkGrass", "tkGrass"])";
    CHECK_THAT(parseKamTiles(std::string(R"({"Tiles": [{"ID": 0, "Walkable": 1, )") + corners + "}]}", kinds)
                   .error.message,
               ContainsSubstring("'Walkable' must be true or false"));
    CHECK_THAT(parseKamTiles(std::string(R"({"Tiles": [{"ID": 0, "Stone": 256, )") + corners + "}]}", kinds)
                   .error.message,
               ContainsSubstring("'Stone' must be an integer in 0..255"));
    CHECK_THAT(
        parseKamTiles(R"({"Tiles": [{"ID": 0, "CornersTerKinds": ["tkGrass"]}]})", kinds).error.message,
        ContainsSubstring("must list 4 kinds"));
    CHECK_THAT(parseKamTiles(R"({"Tiles": [{"ID": 0}]})", kinds).error.message,
               ContainsSubstring("missing key 'CornersTerKinds'"));
    CHECK_THAT(
        parseKamTiles(std::string(R"({"Tiles": [{"ID": 0, )") + corners + "}, {\"ID\": 0, " + corners + "}]}",
                      kinds)
            .error.message,
        ContainsSubstring("tile id 0 is defined twice"));
    CHECK_THAT(parseKamTiles(std::string(R"({"Tiles": [{"ID": 1, )") + corners + "}]}", kinds).error.message,
               ContainsSubstring("tile id 1 is outside 0..0"));
    CHECK_THAT(parseKamTiles(std::string(R"({"Tiles": [{"ID": 0, "AnimLayers": [{"Frames": 1}], )") +
                                 corners + "}]}",
                             kinds)
                   .error.message,
               ContainsSubstring("missing key 'Anims'"));
}

TEST_CASE("readKamTiles reads KaM Remake's tiles.json", "[data][tiles][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const TerrainKindTable kinds = realKinds();
    const auto result =
        kr::data::readKamTiles(std::filesystem::path(dir) / "data" / "defines" / "tiles.json", kinds);
    INFO(result.error.toString());
    REQUIRE(result.ok());
    REQUIRE(result.tiles.size() == 597);

    // {"ID": 4, "Walkable": true, "Roadable": false, "Ice": true, "CornersTerKinds": ["tkIce", "tkIce",
    // "tkSnow",
    //  "tkSnow"], "AnimLayers": [{"Frames": 1, "Anims": [5001, ..., 5008]}]}
    const auto& ice = result.tiles[4];
    CHECK(ice.id == 4);
    CHECK(ice.walkable);
    CHECK_FALSE(ice.roadable);
    CHECK(ice.ice);
    CHECK_FALSE(ice.soil);
    const std::uint8_t tkIce = kindNumber(kinds, "tkIce");
    const std::uint8_t tkSnow = kindNumber(kinds, "tkSnow");
    CHECK(ice.cornerKinds == std::array<std::uint8_t, 4>{tkIce, tkIce, tkSnow, tkSnow});
    REQUIRE(ice.animLayers.size() == 1);
    CHECK(ice.animLayers[0].frames == 1);
    CHECK(ice.animLayers[0].anims ==
          std::vector<std::uint16_t>{5001, 5002, 5003, 5004, 5005, 5006, 5007, 5008});

    // {"ID": 15, "Walkable": false, "Roadable": false, "CornersTerKinds": ["tkGoldMount", "tkLava", "tkLava",
    //  "tkLava"], "AnimLayers": [{"Frames": 8, "Anims": [5025, 5026, 5027]}]}
    const auto& lava = result.tiles[15];
    CHECK_FALSE(lava.walkable);
    CHECK_FALSE(lava.roadable);
    const std::uint8_t tkLava = kindNumber(kinds, "tkLava");
    CHECK(lava.cornerKinds ==
          std::array<std::uint8_t, 4>{kindNumber(kinds, "tkGoldMount"), tkLava, tkLava, tkLava});
    REQUIRE(lava.animLayers.size() == 1);
    CHECK(lava.animLayers[0].frames == 8);
    CHECK(lava.animLayers[0].anims == std::vector<std::uint16_t>{5025, 5026, 5027});

    // {"ID": 155, "Walkable": true, "Roadable": true, "Coal": 4, "CornersTerKinds": ["tkCoal", ...]}
    CHECK(result.tiles[155].coal == 4);
    CHECK(result.tiles[155].cornerKinds[0] == kindNumber(kinds, "tkCoal"));
    CHECK(result.tiles[129].stone == 2);
    CHECK(result.tiles[55].wine);
    CHECK(result.tiles[62].corn);
    CHECK(result.tiles[196].animLayers.size() == 2);

    const auto animated =
        std::count_if(result.tiles.begin(), result.tiles.end(),
                      [](const kr::data::TileDefinition& tile) { return !tile.animLayers.empty(); });
    CHECK(animated == 70);
}
