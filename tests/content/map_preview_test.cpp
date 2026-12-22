#include "scenario_support.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/content/map_preview.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string_view>
#include <vector>

namespace {

    using kr::content::MapPreviewImage;
    using kr::content::MapPreviewRules;
    using kr::data::Rgb8;

    // A flat map of `x` x `y` vertices, every tile id 0.
    kr::data::MapFile flatMap(std::int32_t x, std::int32_t y) {
        kr::data::MapFile map;
        map.verticesX = x;
        map.verticesY = y;
        map.tiles.resize(static_cast<std::size_t>(x) * static_cast<std::size_t>(y));
        return map;
    }

    MapPreviewRules testRules() {
        MapPreviewRules rules;
        rules.tileColors = {Rgb8{.r = 100, .g = 50, .b = 20}};
        MapPreviewRules::House house;
        house.plan[3][2] = kr::data::HousePlanTile::Entrance; // the house position
        house.plan[2][1] = kr::data::HousePlanTile::House;
        house.sight = 0;
        rules.houses = {house};
        rules.units = {MapPreviewRules::Unit{.animal = false, .sight = 1},
                       MapPreviewRules::Unit{.animal = true, .sight = 5}};
        rules.groups = {MapPreviewRules::Unit{.animal = false, .sight = 1}};
        return rules;
    }

    std::vector<kr::data::MissionCommand> script(std::string_view text) {
        return kr::data::tokenizeMission(text);
    }

    std::array<std::uint8_t, 4> pixel(const MapPreviewImage& image, int x, int y) {
        const auto at = (static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) +
                         static_cast<std::size_t>(x)) *
                        4;
        return {image.rgba[at], image.rgba[at + 1], image.rgba[at + 2], image.rgba[at + 3]};
    }

    constexpr std::array<std::uint8_t, 4> kBlack{0, 0, 0, 255};
    const std::vector<Rgb8> kHandColors{Rgb8{.r = 200, .g = 0, .b = 0}, Rgb8{.r = 0, .g = 0, .b = 200}};

}

TEST_CASE("renderMapPreview: the whole map shows without any reveal", "[content][maps]") {
    const auto preview = kr::content::renderMapPreview(flatMap(4, 3), script(""), testRules(), std::nullopt,
                                                       kHandColors, true);
    REQUIRE(preview.image.rgba.size() == 3 * 2 * 4);
    CHECK((preview.image.rgba[0] | preview.image.rgba[1] | preview.image.rgba[2]) != 0);
}

TEST_CASE("renderMapPreview: one opaque pixel per tile, unrevealed tiles black", "[content][maps]") {
    const auto map = flatMap(4, 3);
    const auto commands = script("!SET_CURR_PLAYER 1 !CLEAR_UP 255");
    const auto preview = kr::content::renderMapPreview(map, commands, testRules(), 0, kHandColors);
    REQUIRE(preview.image.width == 3);
    REQUIRE(preview.image.height == 2);
    REQUIRE(preview.image.rgba.size() == 3 * 2 * 4);
    for (int y = 0; y < 2; ++y) {
        for (int x = 0; x < 3; ++x) {
            CHECK(pixel(preview.image, x, y) == kBlack); // revealed for location 1 only
        }
    }
    CHECK(kr::content::renderMapPreview(flatMap(1, 1), commands, testRules(), 0, kHandColors)
              .image.rgba.empty());
}

TEST_CASE("playerStandIn: the storehouse, else the first house, else the first unit", "[content][maps]") {
    kr::content::OriginalMap map{kr::sim::Terrain(10, 10), {}, {}, {}, {}, {}, {}, {}, {}, {}};
    kr::data::HouseTypeTable houses;
    houses.types.resize(2);
    houses.types[1].scriptId = 11; // the storehouse
    CHECK_FALSE(kr::content::playerStandIn(map, houses, 0).has_value());

    map.units.push_back({.owner = 1, .tile = {1, 1}});
    map.units.push_back({.owner = 0, .tile = {2, 2}});
    CHECK(kr::content::playerStandIn(map, houses, 0) == kr::sim::TilePos{2, 2});
    map.houses.push_back({.type = 0, .owner = 0, .x = 3, .y = 3});
    CHECK(kr::content::playerStandIn(map, houses, 0) == kr::sim::TilePos{3, 3});
    map.houses.push_back({.type = 1, .owner = 0, .x = 4, .y = 4});
    CHECK(kr::content::playerStandIn(map, houses, 0) == kr::sim::TilePos{4, 4});
}

TEST_CASE("renderMapPreview: terrain light, owners and sepia as KaM Remake", "[content][maps]") {
    auto map = flatMap(4, 3);
    map.tiles[1].height = 22; // vertex (1, 0): tile (1, 0) lit +64, tile (2, 0) has it as west neighbour
    const auto commands = script("!SET_CURR_PLAYER 0 !CLEAR_UP 255 !SET_STREET 2 1 !CENTER_SCREEN 1 1");
    const auto preview = kr::content::renderMapPreview(map, commands, testRules(), 0, kHandColors);
    // (100, 50, 20) toned: sepia matrix, then 40 % mixed into 60 % of the original.
    CHECK(pixel(preview.image, 0, 0) == std::array<std::uint8_t, 4>{93, 59, 35, 255});
    CHECK(pixel(preview.image, 1, 0) == std::array<std::uint8_t, 4>{166, 128, 97, 255}); // +64
    CHECK(pixel(preview.image, 2, 0) == std::array<std::uint8_t, 4>{57, 25, 11, 255});   // -32
    CHECK(pixel(preview.image, 2, 1) == std::array<std::uint8_t, 4>{152, 28, 22, 255});  // hand 0's road
    REQUIRE(preview.starts.size() == 2);
    CHECK(preview.starts[0] == kr::content::MapPreviewTile{1, 1});
    CHECK_FALSE(preview.starts[1].has_value());

    const auto again = kr::content::renderMapPreview(map, commands, testRules(), 0, kHandColors);
    CHECK(again.image.rgba == preview.image.rgba);
}

TEST_CASE("renderMapPreview: units and houses own their tiles and reveal discs", "[content][maps]") {
    const auto map = flatMap(8, 8);
    const auto commands = script("!SET_CURR_PLAYER 0 !SET_UNIT 0 1 1 !SET_UNIT 1 5 5 !SET_HOUSE 0 5 2 "
                                 "!SET_CURR_PLAYER 1 !SET_UNIT 0 6 6");
    const auto preview = kr::content::renderMapPreview(map, commands, testRules(), 0, kHandColors);
    const std::array<std::uint8_t, 4> owned{152, 28, 22, 255};
    const std::array<std::uint8_t, 4> terrain{93, 59, 35, 255};
    CHECK(pixel(preview.image, 1, 1) == owned);   // the unit
    CHECK(pixel(preview.image, 0, 1) == terrain); // its sight 1 disc
    CHECK(pixel(preview.image, 1, 2) == terrain);
    CHECK(pixel(preview.image, 0, 0) == kBlack); // outside the disc
    CHECK(pixel(preview.image, 5, 5) == kBlack); // an animal neither owns nor reveals
    CHECK(pixel(preview.image, 5, 2) == owned);  // house position, sight 0 reveals it alone
    CHECK(pixel(preview.image, 4, 1) == kBlack); // owned plan tile, but not revealed
    CHECK(pixel(preview.image, 6, 6) == kBlack); // location 1's unit: not revealed for 0

    const auto forOne = kr::content::renderMapPreview(map, commands, testRules(), 1, kHandColors);
    CHECK(pixel(forOne.image, 6, 6) == std::array<std::uint8_t, 4>{15, 14, 130, 255}); // (0, 0, 200) toned
    CHECK(pixel(forOne.image, 1, 1) == kBlack);
}

TEST_CASE("renderMapPreview: revealing for no location shows every location's part", "[content][maps]") {
    const auto map = flatMap(8, 8);
    const auto commands = script("!SET_CURR_PLAYER 0 !SET_UNIT 0 1 1 !SET_CURR_PLAYER 1 !SET_UNIT 0 6 6 "
                                 "!SET_CURR_PLAYER 2 !CLEAR_UP 3 3 0");
    const auto all = kr::content::renderMapPreview(map, commands, testRules(), std::nullopt, kHandColors);
    CHECK(pixel(all.image, 1, 1) != kBlack);
    CHECK(pixel(all.image, 6, 6) != kBlack);
    CHECK(pixel(all.image, 3, 3) != kBlack); // a CLEAR_UP of a location that has no colour entry
    CHECK(pixel(all.image, 4, 4) == kBlack); // nobody sees it
    const auto forZero = kr::content::renderMapPreview(map, commands, testRules(), 0, kHandColors);
    CHECK(pixel(forZero.image, 6, 6) == kBlack);
}

TEST_CASE("fitMapPreview keeps the aspect and centres the shorter side", "[content][maps]") {
    MapPreviewImage image{.width = 4, .height = 2, .rgba = {}, .markers = {}};
    for (std::uint8_t i = 0; i < 8; ++i) {
        image.rgba.insert(image.rgba.end(), {i, 0, 0, 255});
    }
    const auto fitted = kr::content::fitMapPreview(image, 4);
    REQUIRE(fitted.width == 4);
    REQUIRE(fitted.height == 4);
    CHECK(pixel(fitted, 0, 0) == std::array<std::uint8_t, 4>{0, 0, 0, 0}); // transparent margin
    CHECK(pixel(fitted, 0, 1) == std::array<std::uint8_t, 4>{0, 0, 0, 255});
    CHECK(pixel(fitted, 3, 2) == std::array<std::uint8_t, 4>{7, 0, 0, 255});
    CHECK(pixel(fitted, 3, 3) == std::array<std::uint8_t, 4>{0, 0, 0, 0});

    const auto big = kr::content::fitMapPreview(image, 191);
    REQUIRE(big.rgba.size() == std::size_t{191} * 191 * 4);
    CHECK(pixel(big, 0, 46)[3] == 0); // 191 * 2 / 4 = 95.5 rounds to even: 96 rows from row 47
    CHECK(pixel(big, 0, 47)[3] == 255);
    CHECK(pixel(big, 0, 142)[3] == 255);
    CHECK(pixel(big, 0, 143)[3] == 0);
}

TEST_CASE("markerAt maps tiles through the fit, keeps a marker inside and picks the first hit",
          "[content][maps]") {
    // 100 x 50 tiles at 191: painted 191 x 96 (95.5 rounds to even), top margin 47.
    MapPreviewImage image{.width = 100, .height = 50, .rgba = {}, .markers = {}};
    image.markers.push_back({{50, 25}, {}, 2}); // centre (96, 47 + 48)
    image.markers.push_back({{51, 25}, {}, 5}); // overlaps the first one
    image.markers.push_back({{99, 49}, {}, 7}); // pulled in to (183, 47 + 88)
    constexpr int kRadius = 8;
    CHECK(kr::content::markerAt(image, 191, kRadius, 96, 95) == 2);
    CHECK(kr::content::markerAt(image, 191, kRadius, 103, 95) == 2);
    CHECK(kr::content::markerAt(image, 191, kRadius, 104, 95) == 5);
    CHECK(kr::content::markerAt(image, 191, kRadius, 96, 87) == std::nullopt); // distance 8 is outside
    CHECK(kr::content::markerAt(image, 191, kRadius, 183, 135) == 7);
    CHECK(kr::content::markerAt(image, 191, kRadius, 189, 135) == 7);
    CHECK(kr::content::markerAt(image, 191, kRadius, 191, 135) == std::nullopt);
}

TEST_CASE("teamLinks joins each team by a minimum spanning tree and ignores teamless markers",
          "[content][maps]") {
    using kr::content::MapPreviewLink;
    const auto marker = [](int x, int y, int location, int team) {
        kr::content::MapPreviewMarker m;
        m.tile = {x, y};
        m.location = location;
        m.team = team;
        return m;
    };
    // Team 1 on a line 0 - 1 - 2 - 3 (spacing 10, 10, 30): the long hop 0-3 and the all-pairs edges are out.
    // Team 2 is a square of side 10: every side ties, the lowest (from, to) pairs win, three lines in all.
    std::vector<kr::content::MapPreviewMarker> markers = {
        marker(0, 0, 0, 1),     marker(10, 0, 1, 1),   marker(20, 0, 2, 1), marker(50, 0, 3, 1),
        marker(0, 50, 4, 2),    marker(10, 50, 5, 2),  marker(0, 60, 6, 2), marker(10, 60, 7, 2),
        marker(100, 100, 8, 0), marker(101, 100, 9, 0)};
    const std::vector<MapPreviewLink> expected = {{0, 1}, {1, 2}, {2, 3}, {4, 5}, {4, 6}, {5, 7}};
    CHECK(kr::content::teamLinks(markers) == expected);
    std::ranges::reverse(markers);
    CHECK(kr::content::teamLinks(markers) == expected);
}

TEST_CASE("renderMapPreview: out-of-range ids and positions in the script change nothing and do not fault",
          "[content][maps]") {
    const auto map = flatMap(8, 8);
    const auto commands =
        script("!SET_CURR_PLAYER 0 !SET_UNIT 99 1 1 !SET_UNIT 0 -5 -5 !SET_UNIT 0 100 100 "
               "!SET_HOUSE 99 3 3 !SET_HOUSE 0 -2 900 !SET_GROUP 77 0 4 4 !SET_STREET 400 400 "
               "!CENTER_SCREEN 999 999 !CLEAR_UP 5000 5000 1 !SET_CURR_PLAYER 250 "
               "!SET_UNIT 0 2 2 !SET_CURR_PLAYER -3 !SET_UNIT 0 3 3");
    const auto preview = kr::content::renderMapPreview(map, commands, testRules(), std::nullopt, kHandColors);
    REQUIRE(preview.image.width == 7);
    REQUIRE(preview.image.height == 7);
    CHECK(preview.image.rgba.size() == 7 * 7 * 4);
    CHECK(pixel(preview.image, 1, 1) == kBlack); // unit type 99 does not exist
}
TEST_CASE("renderMapPreview: a map of the own format draws as the Remake map it was made from",
          "[content][maps][kr_map]") {
    const auto* data = kr::content::testing::scenarioData();
    if (data == nullptr) {
        SKIP("the game packs are not built");
    }
    // Flat grass around the mission, one hill away from it, a different colour for every tile id.
    auto map = flatMap(41, 41);
    map.vertexKinds.assign(map.tiles.size(), static_cast<std::uint8_t>(kr::sim::TerrainKind::Grass));
    map.tiles[30 * 41 + 30].height = 23;
    map.tiles[30 * 41 + 31].height = 7;
    std::vector<Rgb8> colors;
    for (int i = 0; i < 600; ++i) {
        colors.push_back({static_cast<std::uint8_t>(60 + i % 100), 90, 40});
    }
    const auto rules = kr::content::makeMapPreviewRules(data->sim, data->import, colors);
    kr::data::MissionScript mission;
    mission.commands = script("!SET_CURR_PLAYER 0 !CENTER_SCREEN 8 8 !SET_HOUSE 11 8 8 !SET_UNIT 0 14 12 "
                              "!SET_GROUP 14 20 8 4 3 5 !CLEAR_UP 30 30 6 "
                              "!SET_CURR_PLAYER 1 !CENTER_SCREEN 30 20 !SET_HOUSE 11 30 20 !CLEAR_UP 255");
    const auto missionRules = kr::content::makeMissionRules(data->sim, data->import);
    auto loaded = kr::content::loadOriginalMap(map, data->import.transitions, mission, missionRules);
    REQUIRE(loaded.ok());
    REQUIRE(loaded.map->houses.size() == 2);
    REQUIRE(loaded.map->groups.size() == 1);

    const auto dir = std::filesystem::temp_directory_path() / "kr_map_preview_own";
    std::filesystem::remove_all(dir);
    const kr::content::KrMapRules mapRules{.tiles = data->import.tileDefinitions,
                                           .houses = data->sim.houseTypes,
                                           .units = data->sim.unitDefinitions.types,
                                           .wares = data->sim.wares,
                                           .fieldStages = data->sim.fieldStages,
                                           .playerColors = data->import.playerColors};
    const bool withLook = GENERATE(true, false);
    kr::content::MapDocument document{.map = std::move(*loaded.map)};
    document.meta.locations = {{.human = true}, {.human = true}};
    if (!withLook) {
        document.map.look = {};
    }
    REQUIRE(kr::content::writeKrMap(dir, "m", document, mapRules).empty());
    const auto source = kr::content::readMapPreview(dir / "m.krmap", rules);
    REQUIRE(source);

    for (const std::optional<int> revealFor :
         {std::optional<int>{0}, std::optional<int>{1}, std::optional<int>{}}) {
        const auto expected =
            kr::content::renderMapPreview(map, mission.commands, rules, revealFor, kHandColors);
        const auto actual = kr::content::renderMapPreview(*source, rules, revealFor, kHandColors);
        CHECK(actual.image.width == expected.image.width);
        CHECK(actual.image.rgba == expected.image.rgba);
        CHECK(actual.starts == expected.starts);
    }

    // Damaged and missing files give no preview.
    std::filesystem::resize_file(dir / "m.krlayers", 40);
    CHECK_FALSE(kr::content::readMapPreview(dir / "m.krmap", rules));
    std::filesystem::remove(dir / "m.krlayers");
    CHECK_FALSE(kr::content::readMapPreview(dir / "m.krmap", rules));
    for (const char* file : {"m.krmap", "m.map", "m.dat"}) {
        std::ofstream(dir / file, std::ios::binary | std::ios::trunc) << "not a map";
    }
    CHECK_FALSE(kr::content::readMapPreview(dir / "m.krmap", rules));
    CHECK_FALSE(kr::content::readMapPreview(dir / "m.map", rules));
}
