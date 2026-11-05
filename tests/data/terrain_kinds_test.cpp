#include <kr/data/kam_tiles.hpp>
#include <kr/data/terrain_kinds.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <string>
#include <vector>

using Catch::Matchers::ContainsSubstring;
using kr::data::parseTerrainKinds;

TEST_CASE("parseTerrainKinds reads kinds in any order", "[data][terrain]") {
    const auto result = parseTerrainKinds(R"({"kinds": [
        {"number": 1, "name": "tkGrass", "baseTile": 0, "order": 1},
        {"number": 0, "name": "tkCustom", "baseTile": 5, "order": 0},
        {"number": 2, "name": "tkWater", "baseTile": 192, "order": -4}
    ]})");
    REQUIRE(result.ok());
    const auto& kinds = result.table.kinds;
    REQUIRE(kinds.size() == 3);
    CHECK(kinds[0].name == "tkCustom");
    CHECK(kinds[0].base.tileId == 5);
    CHECK(kinds[2].base.tileId == 192);
    CHECK(kinds[2].base.order == -4);
    CHECK(result.table.findByName("tkWater") == std::uint8_t{2});
    CHECK_FALSE(result.table.findByName("tkLava"));
    const auto baseTiles = result.table.baseTiles();
    REQUIRE(baseTiles.size() == 3);
    CHECK(baseTiles[1].order == 1);
}

TEST_CASE("parseTerrainKinds reports the line and column of the first error", "[data][terrain]") {
    const auto missingOrder = parseTerrainKinds("{\"kinds\": [\n"
                                                "  {\"number\": 0, \"name\": \"tkCustom\", \"baseTile\": 0}\n"
                                                "]}");
    CHECK(missingOrder.error.line == 2);
    CHECK_THAT(missingOrder.error.message, ContainsSubstring("missing key 'order'"));

    const auto notInteger =
        parseTerrainKinds(R"({"kinds": [{"number": 0, "name": "tkCustom", "baseTile": 1.5, "order": 0}]})");
    CHECK(notInteger.error.column == 58);
    CHECK_THAT(notInteger.error.message, ContainsSubstring("'baseTile' must be an integer in 0..65535"));

    CHECK_THAT(parseTerrainKinds(R"({"kinds": [{"number": 256, "name": "a", "baseTile": 0, "order": 0}]})")
                   .error.message,
               ContainsSubstring("'number' must be an integer in 0..255"));
    CHECK_THAT(parseTerrainKinds(R"({"kinds": [{"number": 0, "name": "a", "baseTile": 0, "order": 40000}]})")
                   .error.message,
               ContainsSubstring("'order'"));
    CHECK_THAT(
        parseTerrainKinds(R"({"kinds": [{"number": 0, "name": "a", "baseTile": 0, "order": 0, "x": 1}]})")
            .error.message,
        ContainsSubstring("unknown key 'x'"));
    CHECK_THAT(
        parseTerrainKinds(R"({"kinds": [{"number": 0, "name": "a", "baseTile": 0, "order": 0, "order": 1}]})")
            .error.message,
        ContainsSubstring("duplicate key 'order'"));
    CHECK_THAT(
        parseTerrainKinds("{\"kinds\": [\n{\"number\": 0, \"name\": \"a\", \"baseTile\": 0, \"order\": 0},\n"
                          "{\"number\": 0, \"name\": \"b\", \"baseTile\": 0, \"order\": 0}]}")
            .error.toString(),
        ContainsSubstring("3:2: kind 0 is already defined on line 2"));
    CHECK_THAT(parseTerrainKinds(R"({"kinds": [{"number": 0, "name": "a", "baseTile": 0, "order": 0},
                                               {"number": 1, "name": "a", "baseTile": 0, "order": 0}]})")
                   .error.message,
               ContainsSubstring("kind name 'a' is already used"));
    CHECK_FALSE(parseTerrainKinds("{\"kinds\": [1,").ok());
    CHECK_THAT(parseTerrainKinds(R"({"kinds": [1]})").error.message, ContainsSubstring("must be an object"));
}

TEST_CASE("parseTerrainKinds rejects gaps and empty tables", "[data][terrain]") {
    const auto gap = parseTerrainKinds(R"({"kinds": [{"number": 0, "name": "a", "baseTile": 0, "order": 0},
                                                     {"number": 2, "name": "b", "baseTile": 0, "order": 0}]})");
    CHECK_FALSE(gap.ok());
    CHECK(gap.table.kinds.empty());
    CHECK_THAT(gap.error.message, ContainsSubstring("kind 1 is missing"));
    CHECK_FALSE(parseTerrainKinds(R"({"kinds": []})").ok());
    CHECK_FALSE(parseTerrainKinds(R"({})").ok());
}

TEST_CASE("readTerrainKinds reports a missing file", "[data][terrain]") {
    const auto result = kr::data::readTerrainKinds("this/file/does/not/exist.json");
    CHECK_FALSE(result.ok());
    CHECK_THAT(result.error.toString(), ContainsSubstring("cannot read"));
}

TEST_CASE("terrain_kinds.json keeps the kind numbers, base tiles and orders of sim::TerrainKind",
          "[data][terrain]") {
    const auto result =
        kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
    INFO(result.error.toString());
    REQUIRE(result.ok());
    const auto& kinds = result.table.kinds;
    REQUIRE(kinds.size() == 30);

    // KaM Remake BASE_TERRAIN and TER_KIND_ORDER (KM_ResTilesetTypes.pas).
    struct Expected {
        const char* name;
        std::uint16_t tileId;
        std::int16_t order;
    };
    static constexpr Expected kExpected[] = {
        {"tkCustom", 0, 0},         {"tkGrass", 0, 1},        {"tkMoss", 8, 2},
        {"tkPaleGrass", 17, 3},     {"tkCoastSand", 32, 4},   {"tkGrassSand1", 26, 5},
        {"tkGrassSand2", 27, 6},    {"tkGrassSand3", 28, 7},  {"tkSand", 29, 8},
        {"tkGrassDirt", 34, 9},     {"tkDirt", 35, 10},       {"tkCobbleStone", 215, 11},
        {"tkGrassyWater", 48, -1},  {"tkSwamp", 40, 13},      {"tkIce", 44, -2},
        {"tkSnowOnGrass", 315, 15}, {"tkSnowOnDirt", 47, 16}, {"tkSnow", 46, 17},
        {"tkDeepSnow", 45, 18},     {"tkStone", 132, 19},     {"tkGoldMount", 159, 20},
        {"tkIronMount", 164, 21},   {"tkAbyss", 245, 22},     {"tkGravel", 20, 23},
        {"tkCoal", 155, 24},        {"tkGold", 147, 25},      {"tkIron", 151, 26},
        {"tkWater", 192, -4},       {"tkFastWater", 209, -3}, {"tkLava", 7, 29},
    };
    for (std::size_t kind = 0; kind < kinds.size(); ++kind) {
        INFO("kind " << kind);
        CHECK(kinds[kind].name == kExpected[kind].name);
        CHECK(kinds[kind].base.tileId == kExpected[kind].tileId);
        CHECK(kinds[kind].base.order == kExpected[kind].order);
    }
}

TEST_CASE("terrain_kinds.json marks mines, lava, abyss and custom as not factorable", "[data][terrain]") {
    const auto read = kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
    REQUIRE(read.ok());
    std::vector<std::string> notFactorable;
    for (const auto& kind : read.table.kinds) {
        if (!kind.factorable) {
            notFactorable.push_back(kind.name);
        }
    }
    CHECK(notFactorable == std::vector<std::string>{"tkCustom", "tkGoldMount", "tkIronMount", "tkAbyss",
                                                    "tkGold", "tkIron", "tkLava"});
    CHECK_FALSE(kr::data::parseTerrainKinds(
                    R"({"kinds": [{"number": 0, "name": "a", "baseTile": 0, "order": 0, "factorable": 1}]})")
                    .ok());
}

TEST_CASE("parseTerrainKinds reads the optional passability flags", "[data][terrain]") {
    const auto result = parseTerrainKinds(R"({"kinds": [
        {"number": 0, "name": "a", "baseTile": 0, "order": 0},
        {"number": 1, "name": "b", "baseTile": 0, "order": 0, "walkable": true, "water": true, "sand": true,
         "soil": true, "impassableCorner": true, "roadable": true, "noRoadCorner": true}
    ]})");
    REQUIRE(result.ok());
    const auto& plain = result.table.kinds[0];
    CHECK_FALSE((plain.walkable || plain.water || plain.sand || plain.soil || plain.impassableCorner ||
                 plain.roadable || plain.noRoadCorner));
    const auto& all = result.table.kinds[1];
    CHECK((all.walkable && all.water && all.sand && all.soil && all.impassableCorner && all.roadable &&
           all.noRoadCorner));
    CHECK_THAT(
        parseTerrainKinds(R"({"kinds": [{"number": 0, "name": "a", "baseTile": 0, "order": 0, "soil": 1}]})")
            .error.message,
        ContainsSubstring("'soil'"));
    CHECK_THAT(parseTerrainKinds(
                   R"({"kinds": [{"number": 0, "name": "a", "baseTile": 0, "order": 0, "roadable": "yes"}]})")
                   .error.message,
               ContainsSubstring("'roadable'"));
}

TEST_CASE("terrain_kinds.json pins the passability flags of every kind", "[data][terrain]") {
    const auto read = kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
    REQUIRE(read.ok());
    // One letter per flag: walkable, water, sand, soil, impassable corner; '-' = false. Values of the base
    // tiles in KaM Remake's tiles.json (checked against the file by the kam-remake test below).
    static constexpr const char* kExpected[] = {
        "W--S-", "W--S-", "W--S-", "W--S-", "W-s--", "W--S-", "W--S-", "W--S-", "W----", "W--S-",
        "W--S-", "W----", "-w---", "-----", "W----", "W--S-", "W--S-", "W----", "W----", "-----",
        "-----", "-----", "----X", "W--S-", "W----", "-----", "-----", "-w---", "-w---", "----X",
    };
    REQUIRE(read.table.kinds.size() == std::size(kExpected));
    for (std::size_t kind = 0; kind < read.table.kinds.size(); ++kind) {
        const auto& info = read.table.kinds[kind];
        const std::string flags{info.walkable ? 'W' : '-', info.water ? 'w' : '-', info.sand ? 's' : '-',
                                info.soil ? 'S' : '-', info.impassableCorner ? 'X' : '-'};
        CHECK(flags == std::string(kExpected[kind]));
    }
}

TEST_CASE("terrain_kinds.json passability flags match the base tiles of KaM Remake's tiles.json",
          "[data][terrain][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const auto kinds = kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
    REQUIRE(kinds.ok());
    const auto tiles =
        kr::data::readKamTiles(std::filesystem::path(dir) / "data" / "defines" / "tiles.json", kinds.table);
    INFO(tiles.error.toString());
    REQUIRE(tiles.ok());
    for (const auto& kind : kinds.table.kinds) {
        INFO(kind.name);
        REQUIRE(kind.base.tileId < tiles.tiles.size());
        const auto& tile = tiles.tiles[kind.base.tileId];
        CHECK(kind.walkable == tile.walkable);
        CHECK(kind.water == tile.water);
        CHECK(kind.sand == tile.sand);
        CHECK(kind.soil == tile.soil);
        CHECK(kind.roadable == tile.roadable);
    }
}
