#include "populate_failures_string.hpp"

#include <kr/content/mine_sites.hpp>
#include <kr/content/original_map.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/kam_tiles.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/map_file.hpp>
#include <kr/data/palette.hpp>
#include <kr/data/player_colors.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/terrain_transitions.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/data/ware_types.hpp>
#include <kr/data/work_plans.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/terrain_kind.hpp>
#include <kr/sim/unit.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

using kr::content::loadOriginalMap;
using kr::content::MissionHouse;
using kr::content::scaleMapHeight;
using kr::sim::TileOverlay;

namespace {

    constexpr std::uint64_t kSeed = 1;              // a fixed match seed
    constexpr std::int32_t kEdge = 10;              // test maps: 10 x 10 tiles
    constexpr std::int32_t kVertexEdge = kEdge + 1; // 11 x 11 vertex records
    constexpr std::uint16_t kWaterTile = 192;       // not walkable
    constexpr std::uint16_t kCornTile = 60;         // corn field
    constexpr std::uint16_t kIronMinableTile = 101; // IronMinable base tile
    constexpr std::uint16_t kIronTopTile = 102;     // not minable; iron kinds on corners NW, NE, grass below
    constexpr std::uint8_t kTree = 30;              // any map object

    const kr::data::TerrainKindTable& kindTable() {
        static const kr::data::TerrainKindTable table = [] {
            auto read = kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
            REQUIRE(read.ok());
            return std::move(read.table);
        }();
        return table;
    }

    const kr::data::TerrainTransitions& transitions() {
        static const kr::data::TerrainTransitions loaded = [] {
            auto read = kr::data::readTerrainTransitions(KR_TERRAIN_TRANSITIONS_PATH, kindTable());
            REQUIRE(read.ok());
            return std::move(read.transitions);
        }();
        return loaded;
    }

    const kr::data::MapObjectRuleTable& objectRules() {
        static const kr::data::MapObjectRuleTable table = [] {
            auto read = kr::data::readMapObjectRules(KR_OBJECTS_ASSETS_DIR "/map_objects.json");
            REQUIRE(read.ok());
            return std::move(read.table);
        }();
        return table;
    }

    const kr::data::HouseTypeTable& houseTypes() {
        static const kr::data::HouseTypeTable table = [] {
            auto read = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
            REQUIRE(read.ok());
            return std::move(read.table);
        }();
        return table;
    }

    const std::vector<kr::data::Rgb8>& defaultColors() {
        static const std::vector<kr::data::Rgb8> colors = [] {
            auto read = kr::data::readPlayerColors(KR_PLAYERS_ASSETS_DIR "/player_colors.json");
            REQUIRE(read.ok());
            return std::move(read.colors);
        }();
        return colors;
    }

    std::uint8_t typeOf(std::uint8_t scriptId) {
        const auto type = houseTypes().typeOfScriptId(scriptId);
        REQUIRE(type.has_value());
        return static_cast<std::uint8_t>(*type);
    }

    // Synthetic tiles.json: every tile walkable, roadable grass; then the special tiles above.
    const std::vector<kr::data::TileDefinition>& tileDefinitions() {
        static const std::vector<kr::data::TileDefinition> tiles = [] {
            std::vector<kr::data::TileDefinition> list(256);
            for (std::size_t id = 0; id < list.size(); ++id) {
                list[id].id = static_cast<std::uint16_t>(id);
                list[id].walkable = true;
                list[id].roadable = true;
                list[id].cornerKinds.fill(static_cast<std::uint8_t>(kr::sim::TerrainKind::Grass));
            }
            list[kWaterTile].walkable = false;
            list[kCornTile].corn = true;
            list[kIronMinableTile].ironMinable = true;
            list[kIronTopTile].cornerKinds = {static_cast<std::uint8_t>(kr::sim::TerrainKind::Iron),
                                              static_cast<std::uint8_t>(kr::sim::TerrainKind::IronMount),
                                              static_cast<std::uint8_t>(kr::sim::TerrainKind::Grass),
                                              static_cast<std::uint8_t>(kr::sim::TerrainKind::Grass)};
            return list;
        }();
        return tiles;
    }

    const std::array<kr::data::MapElement, kr::data::kMapElementCount>& mapElements() {
        static const std::array<kr::data::MapElement, kr::data::kMapElementCount> elements{};
        return elements;
    }

    // kEdge x kEdge flat grass tiles, base tile 0 without layers, no objects.
    kr::data::MapFile flatMap() {
        kr::data::MapFile map;
        map.format = kr::data::MapFormat::Remake;
        map.revision = 16000;
        map.verticesX = kVertexEdge;
        map.verticesY = kVertexEdge;
        map.tiles.resize(static_cast<std::size_t>(kVertexEdge * kVertexEdge));
        map.vertexKinds.assign(map.tiles.size(), static_cast<std::uint8_t>(kr::sim::TerrainKind::Grass));
        return map;
    }

    kr::data::MapTile& record(kr::data::MapFile& map, std::int32_t x, std::int32_t y) {
        return map.tiles[static_cast<std::size_t>(y * kVertexEdge + x)];
    }

    const kr::data::WareTable& wareTable() {
        static const kr::data::WareTable table = [] {
            auto read = kr::data::readWares(KR_ASSETS_DIR "/wares/wares.json");
            REQUIRE(read.ok());
            return std::move(read.table);
        }();
        return table;
    }

    const kr::data::UnitTypeTable& unitTypes() {
        static const kr::data::UnitTypeTable table = [] {
            auto read = kr::data::readUnitTypes(KR_UNITS_ASSETS_DIR "/units.json");
            REQUIRE(read.ok());
            return std::move(read.table);
        }();
        return table;
    }

    // Without unit.dat: every type has zero stats, enough for placement.
    const kr::sim::UnitDefinitions& unitDefinitions() {
        static const kr::sim::UnitDefinitions definitions =
            kr::sim::makeUnitDefinitions(unitTypes(), kr::data::UnitDatFile{}, {});
        return definitions;
    }

    kr::content::OriginalMapResult load(const kr::data::MapFile& map, std::string_view text,
                                        const kr::data::Palette* palette = nullptr,
                                        const kr::sim::UnitDefinitions* units = nullptr) {
        kr::content::MissionTerrainRules rules{objectRules(), kindTable(),  tileDefinitions(),
                                               mapElements(), houseTypes(), defaultColors(),
                                               palette,       units};
        rules.wares = &wareTable();
        auto result = loadOriginalMap(map, transitions(),
                                      {.encoded = false, .commands = kr::data::tokenizeMission(text)}, rules);
        INFO(result.error);
        REQUIRE(result.ok());
        return result;
    }

    // One SET_HOUSE on `map`; true when the house was placed.
    bool placed(const kr::data::MapFile& map, std::string_view house) {
        const auto result = load(map, "!SET_CURR_PLAYER 0 " + std::string(house));
        CHECK(result.mission.houses + result.mission.housesRejected == 1);
        CHECK(result.mission.warnings.size() == result.mission.housesRejected);
        return result.mission.houses == 1;
    }

}

TEST_CASE("SET_HOUSE places a house: entrance road, objects cleared", "[game][mission][house]") {
    kr::data::MapFile map = flatMap();
    record(map, 2, 3).object = kTree; // under the storehouse plan (x 2..4, y 3..5)
    record(map, 4, 5).object = 0;
    record(map, 5, 5).object = kTree; // next to it
    const auto result = load(map, "!SET_CURR_PLAYER 2 !SET_HOUSE 11 4 5");
    REQUIRE(result.map->houses ==
            std::vector<MissionHouse>{{.type = typeOf(11), .owner = 2, .x = 4, .y = 5}});
    CHECK(result.mission.houses == 1);
    CHECK(result.mission.housesRejected == 0);
    const kr::sim::Terrain& terrain = result.map->terrain;
    CHECK(terrain.overlayAt(3, 5) == TileOverlay::Road); // the entrance, plan column 1
    CHECK(std::ranges::count(terrain.overlays(), std::uint8_t{5}) == 1);
    CHECK(terrain.objectAt(2, 3) == kr::sim::Terrain::kNoObject);
    CHECK(terrain.objectAt(4, 5) == kr::sim::Terrain::kNoObject);
    CHECK(terrain.objectAt(5, 5) == kTree);
    // Locks are World's: the import leaves the terrain unlocked.
    CHECK(std::ranges::count(terrain.locks(), std::uint8_t{0}) == kEdge * kEdge);

    kr::sim::World world(result.map->terrain, kSeed, houseTypes());
    REQUIRE_FALSE(world.insertBuiltHouse(typeOf(11), 2, 4, 5).empty());
    CHECK(world.terrain().lockAt(2, 3) == kr::sim::TileLock::House);
    CHECK(world.terrain().lockAt(2, 2) == kr::sim::TileLock::None); // plan row 0 is empty
}

TEST_CASE("a damaged house of a mission keeps its start values", "[game][mission][house]") {
    kr::sim::UnitDefinitions units = unitDefinitions();
    units.houseMaxHealth.assign(houseTypes().types.size(), 550);
    const auto result = load(flatMap(),
                             "!SET_CURR_PLAYER 0 !SET_HOUSE 21 4 5 !SET_HOUSE_DAMAGE 100 "
                             "!SET_HOUSE_DAMAGE 50 !SET_HOUSE_DELIVERY_MODE 2 "
                             "!SET_HOUSE_CLOSED_FOR_WORKER !SET_RALLY_POINT 2 8 "
                             "!SET_HOUSE 9 4 8 !SET_HOUSE_DAMAGE 9999 !SET_HOUSE_DELIVERY_MODE 0 "
                             "!SET_HOUSE_CLOSED_FOR_WORKER !SET_RALLY_POINT 2 8",
                             nullptr, &units);
    MissionHouse barracks{.type = typeOf(21), .owner = 0, .x = 4, .y = 5};
    barracks.damage = 150;
    barracks.deliveryMode = kr::sim::DeliveryMode::TakeOut;
    barracks.rallyPoint = kr::sim::TilePos{2, 8};
    // The woodcutter takes no wares and keeps no flag point; its damage stops short of destroying it.
    MissionHouse woodcutter{.type = typeOf(9), .owner = 0, .x = 4, .y = 8};
    woodcutter.damage = 549;
    woodcutter.closedForWorker = true;
    CHECK(result.map->houses == std::vector<MissionHouse>{barracks, woodcutter});
    CHECK(result.mission.warnings.size() == 2);
}

TEST_CASE("SET_HOUSE is rejected where KaM Remake refuses it", "[game][mission][house]") {
    const kr::data::MapFile flat = flatMap();
    CHECK(placed(flat, "!SET_HOUSE 11 3 3"));       // storehouse x 1..3, y 1..3 (plan row 0 is empty)
    CHECK_FALSE(placed(flat, "!SET_HOUSE 11 3 2")); // y 0..2: row 0 is too close to the edge
    CHECK_FALSE(placed(flat, "!SET_HOUSE 11 2 5")); // x 0..2: column 0 is too close to the edge
    CHECK(placed(flat, "!SET_HOUSE 11 3 8"));       // y 6..8: row 8 = H - 2 is allowed
    CHECK_FALSE(placed(flat, "!SET_HOUSE 11 3 9")); // row 9 is not
    CHECK_FALSE(placed(flat, "!SET_HOUSE 9 9 5"));  // woodcutter x 7..9

    CHECK_FALSE(placed(flat, "!SET_HOUSE 26 4 5")); // no type: a warning
    CHECK(placed(flat, "!SET_HOUSE 29 4 5"));       // marketplace x 2..5: its plan is in houses.json
    // Ids outside KaM's table are skipped without a word, as KaM Remake does.
    for (const std::string_view outside : {"!SET_HOUSE 30 4 5", "!SET_HOUSE -1 4 5"}) {
        const auto skipped = load(flat, "!SET_CURR_PLAYER 0 " + std::string(outside));
        CHECK(skipped.mission.houses + skipped.mission.housesRejected == 0);
        CHECK(skipped.mission.warnings.empty());
    }

    kr::data::MapFile water = flatMap();
    record(water, 4, 4).terrain = kWaterTile;
    CHECK_FALSE(placed(water, "!SET_HOUSE 11 4 5"));
    CHECK(placed(water, "!SET_HOUSE 11 3 5")); // x 1..3 misses the water tile

    kr::data::MapFile corn = flatMap();
    record(corn, 3, 3).terrain = kCornTile;
    CHECK_FALSE(placed(corn, "!SET_HOUSE 11 4 5"));
    record(corn, 3, 3).overlay = 5; // a road over it is no field any more
    CHECK(placed(corn, "!SET_HOUSE 11 4 5"));

    // Iron mine: plan "0121", tiles x 4..6 on row 5.
    kr::data::MapFile iron = flatMap();
    CHECK_FALSE(placed(iron, "!SET_HOUSE 4 5 5"));
    record(iron, 4, 5).terrain = kIronMinableTile;
    record(iron, 5, 5).terrain = kIronMinableTile;
    CHECK_FALSE(placed(iron, "!SET_HOUSE 4 5 5"));
    record(iron, 6, 5).terrain = kIronMinableTile;
    CHECK(placed(iron, "!SET_HOUSE 4 5 5"));
    record(iron, 6, 5).rotation = 1; // a rotated minable tile does not count
    CHECK_FALSE(placed(iron, "!SET_HOUSE 4 5 5"));

    // The same rule gives the terrain's mine-site bits: a minable unrotated tile, or iron on both top
    // corners.
    record(iron, 2, 2).terrain = kIronTopTile;
    record(iron, 3, 2).terrain = kIronTopTile;
    record(iron, 3, 2).rotation = 2; // iron corners now at the bottom
    record(iron, 7, 2).terrain = kIronTopTile;
    record(iron, 7, 2).rotation = 1; // NW corner is now grass
    const auto loadedIron = load(iron, "");
    const kr::sim::Terrain& sites = loadedIron.map->terrain;
    CHECK(sites.mineSiteAt(4, 5) == kr::sim::kMineSiteIron);
    CHECK(sites.mineSiteAt(6, 5) == 0); // rotation 1
    CHECK(sites.mineSiteAt(2, 2) == kr::sim::kMineSiteIron);
    CHECK(sites.mineSiteAt(3, 2) == 0);
    CHECK(sites.mineSiteAt(7, 2) == 0);
    CHECK(std::ranges::count(sites.mineSites(), std::uint8_t{0}) == kEdge * kEdge - 3);

    // A second house must leave a free tile between the plans.
    const auto twoHouses = [](std::string_view second) {
        return load(flatMap(),
                    "!SET_CURR_PLAYER 0 !SET_HOUSE 11 4 5 !SET_CURR_PLAYER 1 " + std::string(second));
    };
    const auto touching = twoHouses("!SET_HOUSE 11 7 5"); // x 5..7, next to x 4
    CHECK(touching.mission.houses == 1);
    CHECK(touching.mission.housesRejected == 1);
    REQUIRE(touching.mission.warnings.size() == 1);
    CHECK(touching.mission.warnings[0].find("SET_HOUSE 11 7 5 (player 1)") == 0);
    CHECK(touching.map->terrain.overlayAt(6, 5) == TileOverlay::None);
    CHECK(twoHouses("!SET_HOUSE 11 7 8").mission.housesRejected == 1); // x 5..7, y 6..8: diagonal neighbour
    CHECK(twoHouses("!SET_HOUSE 11 8 5").mission.houses == 2);         // x 6..8, gap at x 5

    // Without SET_CURR_PLAYER or with the position outside the map, nothing happens and nothing is said.
    const auto silent = load(flatMap(), "!SET_HOUSE 11 4 5 !SET_CURR_PLAYER 0 !SET_HOUSE 11 11 5");
    CHECK(silent.mission.houses + silent.mission.housesRejected == 0);
    CHECK(silent.mission.warnings.empty());
}

TEST_CASE("A house flattens its plan tile by tile with KaM Remake's vertex locks", "[game][mission][house]") {
    // house-placement.md §6.1: tiles in row order, each moves only the corners no earlier tile refreshed.
    kr::data::MapFile map = flatMap();
    record(map, 3, 4).height = 100; // plan vertex (1, 1) of the storehouse at (4, 5): plan x 2..4, y 3..5
    const auto result = load(map, "!SET_CURR_PLAYER 0 !SET_HOUSE 11 4 5");
    // Worked by hand in KaM Remake units (averages of 12 vertices, halves to even):
    // tile (2,3): avg 8, moves (2,3) (3,3) (2,4) -> 4 and (3,4) -> 54; tile (3,3): avg 6, (4,3) (4,4) -> 3;
    // tile (4,3): avg 5, (5,3) (5,4) -> 2; tile (2,4): avg 6, (2,5) (3,5) -> 3; tile (3,4): avg 6, (4,5) ->
    // 3; tile (4,4): avg 6, (5,5) -> 3; tile (2,5): avg 6, (2,6) (3,6) -> 3; tile (3,5): avg 6, (4,6) -> 3;
    // tile (4,5): avg 2, (5,6) -> 1.
    const std::array<std::array<std::uint8_t, 4>, 4> expected{{{4, 4, 3, 2}, // y 3, x 2..5
                                                               {4, 54, 3, 2},
                                                               {3, 3, 3, 3},
                                                               {3, 3, 3, 1}}};
    const kr::sim::Terrain& terrain = result.map->terrain;
    for (std::int32_t y = 0; y < kVertexEdge; ++y) {
        for (std::int32_t x = 0; x < kVertexEdge; ++x) {
            const bool inPlan = x >= 2 && x <= 5 && y >= 3 && y <= 6;
            const std::uint8_t remake =
                inPlan ? expected[static_cast<std::size_t>(y - 3)][static_cast<std::size_t>(x - 2)] : 0;
            INFO("vertex " << x << "," << y);
            CHECK(terrain.heightAt(x, y) == scaleMapHeight(remake));
        }
    }
}

TEST_CASE("Mission roads do not move vertices touching a house", "[game][mission][house]") {
    kr::data::MapFile map = flatMap();
    record(map, 6, 7).height = 100;
    // The road comes first in the script but is laid after every house; tile (5, 6) touches the storehouse
    // corner (5, 6) only.
    const auto result = load(map, "!SET_CURR_PLAYER 0 !SET_STREET 5 6 !SET_HOUSE 11 4 5");
    REQUIRE(result.mission.houses == 1);
    const kr::sim::Terrain& terrain = result.map->terrain;
    // 4 corners + 8 neighbours, all factorable: avg = round(100 / 12) = 8.
    CHECK(terrain.heightAt(5, 6) == 0); // a house corner
    CHECK(terrain.heightAt(6, 6) == scaleMapHeight(4));
    CHECK(terrain.heightAt(5, 7) == scaleMapHeight(4));
    CHECK(terrain.heightAt(6, 7) == scaleMapHeight(54));
    CHECK(terrain.overlayAt(5, 6) == TileOverlay::Road);
}

TEST_CASE("SET_STOCK places a storehouse at (x, y) without checks, roads below the entrance",
          "[game][mission][house]") {
    kr::data::MapFile map = flatMap();
    record(map, 3, 4).object = kTree;
    record(map, 2, 3).terrain = kWaterTile; // SET_HOUSE would refuse this place
    const auto result = load(map, "!SET_CURR_PLAYER 1 !SET_STOCK 4 5 !SET_CURR_PLAYER 3 !SET_STOCK 1 1");
    const std::uint8_t store = typeOf(11);
    // The second reaches off the map: its ground is prepared, but no match can hold the house.
    CHECK(result.map->houses == std::vector<MissionHouse>{{.type = store, .owner = 1, .x = 4, .y = 5}});
    CHECK(result.mission.houses == 1);
    const kr::sim::Terrain& terrain = result.map->terrain;
    CHECK(terrain.objectAt(3, 4) == kr::sim::Terrain::kNoObject);
    CHECK(terrain.overlayAt(3, 5) == TileOverlay::Road); // entrance (x - 1, y)
    for (const std::int32_t x : {2, 3, 4}) {
        CHECK(terrain.overlayAt(x, 6) == TileOverlay::Road);
    }
    CHECK(terrain.overlayAt(0, 1) == TileOverlay::Road); // the second storehouse's entrance
    CHECK(std::ranges::count(terrain.overlays(), std::uint8_t{5}) == 2 + 3 + 2); // (-1, 2) is outside
}

TEST_CASE("SET_HOUSE_REPAIR_MODE turns repair on for the player's last house only",
          "[game][mission][house]") {
    const auto result = load(flatMap(), "!SET_CURR_PLAYER 0 !SET_HOUSE_REPAIR_MODE !SET_HOUSE 11 4 5 "
                                        "!SET_HOUSE_REPAIR_MODE !SET_STOCK 8 7 !SET_STOCK 8 3 "
                                        "!SET_CURR_PLAYER 1 !SET_HOUSE_REPAIR_MODE");
    REQUIRE(result.map->houses.size() == 3);
    CHECK(result.map->houses[0].repair);
    CHECK_FALSE(result.map->houses[1].repair);
    CHECK_FALSE(result.map->houses[2].repair);

    kr::sim::World world(result.map->terrain, kSeed, houseTypes());
    kr::content::PopulatedIds ids;
    REQUIRE(kr::content::populateWorld(world, *result.map, &ids) == kr::content::PopulateFailures{});
    CHECK(world.houses().get(ids.houses[0])->repair);
    CHECK_FALSE(world.houses().get(ids.houses[1])->repair);
}

TEST_CASE("A SET_STOCK house off the map or on another house's tiles is left out, and populateWorld "
          "skips such a house",
          "[game][mission][house]") {
    // SET_STOCK is unchecked; an overlap would leave the living house without locks once the other is
    // destroyed, and every later save would fail to load.
    const auto result = load(flatMap(), "!SET_CURR_PLAYER 0 !SET_STOCK 4 5 !SET_CURR_PLAYER 1 !SET_STOCK 5 5 "
                                        "!SET_STOCK 1 1 !SET_STOCK 8 5");
    REQUIRE(result.map->houses.size() == 2);
    CHECK(result.map->houses[0].x == 4);
    CHECK(result.map->houses[1].x == 8);
    CHECK(result.mission.houses == 2);

    kr::content::OriginalMap unfit = *result.map;
    MissionHouse overlapping = unfit.houses[0];
    overlapping.x = 5;
    MissionHouse outside = unfit.houses[0];
    outside.x = 1;
    outside.y = 1;
    unfit.houses.insert(unfit.houses.begin() + 1, {overlapping, outside});
    kr::sim::World world(result.map->terrain, kSeed, houseTypes());
    kr::content::PopulatedIds ids;
    CHECK(kr::content::populateWorld(world, unfit, &ids) == kr::content::PopulateFailures{.houses = 2});
    REQUIRE(ids.houses.size() == 4);
    CHECK_FALSE(ids.houses[0].empty());
    CHECK(ids.houses[1].empty()); // x 3..5 overlaps x 2..4
    CHECK(ids.houses[2].empty()); // x -1..1, y -1..1
    CHECK_FALSE(ids.houses[3].empty());
    CHECK(world.houses().size() == 2);
    CHECK(world.terrain().lockAt(4, 5) == kr::sim::TileLock::House);
    CHECK(world.terrain().lockAt(5, 5) == kr::sim::TileLock::None);
}

TEST_CASE("ADD_WARE and ADD_WARE_TO_SECOND fill the current player's first and second storehouse",
          "[game][mission][house]") {
    // economy-store.md 1.9: the amount is EnsureRange(n, -1, 65535), -1 meaning 65535; stock saturates.
    const auto result =
        load(flatMap(), "!ADD_WARE 0 5 !SET_CURR_PLAYER 0 !ADD_WARE 0 7 "        // no store yet
                        "!SET_STOCK 4 3 !ADD_WARE_TO_SECOND 1 9 !SET_STOCK 8 7 " // no second yet
                        "!ADD_WARE 0 10 !ADD_WARE 0 -1 !ADD_WARE 2 70000 !ADD_WARE 27 4 "
                        "!ADD_WARE 28 4 !ADD_WARE -1 4 "
                        "!ADD_WARE_TO_SECOND 1 3 !ADD_WARE_TO_SECOND 1 2 "
                        "!SET_CURR_PLAYER 1 !SET_STOCK 4 8 !ADD_WARE 5 6");
    REQUIRE(result.map->houses.size() == 3);
    std::array<std::array<std::uint16_t, kr::sim::kWareCount>, 3> expected{};
    expected[0][0] = 65535;
    expected[0][2] = 65535;
    expected[0][27] = 4;
    expected[1][1] = 5;
    expected[2][5] = 6;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        CHECK(result.map->houses[i].stock == expected[i]);
    }

    kr::sim::World world(result.map->terrain, kSeed, houseTypes());
    kr::content::PopulatedIds ids;
    REQUIRE(kr::content::populateWorld(world, *result.map, &ids) == kr::content::PopulateFailures{});
    for (std::size_t i = 0; i < expected.size(); ++i) {
        CHECK(world.houses().get(ids.houses[i])->stock == expected[i]);
    }
    CHECK(world.addStoreWares(ids.houses[1], 1, 65535));
    CHECK(world.houses().get(ids.houses[1])->stock[1] == 65535);
    CHECK_FALSE(world.addStoreWares(ids.houses[1], kr::sim::kWareCount, 1));
}

TEST_CASE("ADD_WEAPON and ADD_WARE_TO_LAST stock a barracks with arms wares only", "[game][mission][house]") {
    constexpr std::size_t kSword = 21;
    constexpr std::size_t kAxe = 20;
    constexpr std::size_t kPike = 23;
    constexpr std::size_t kBow = 24;
    constexpr std::size_t kHorse = 26;
    constexpr std::size_t kStone = 1;
    const auto result =
        load(flatMap(), "!SET_CURR_PLAYER 0 !ADD_WEAPON 21 5 "                             // no barracks yet
                        "!SET_HOUSE 21 6 8 !ADD_WARE_TO_LAST 21 10 !ADD_WARE_TO_LAST 1 5 " // stone: not arms
                        "!ADD_WARE_TO_LAST 23 -1 !ADD_WARE_TO_LAST 23 5 "                  // saturates
                        "!SET_STOCK 2 3 !ADD_WARE_TO_LAST 1 4 " // a store takes any ware
                        "!ADD_WEAPON 21 20 !ADD_WEAPON 1 9 !ADD_WEAPON 26 70000 !ADD_WEAPON 24 -1 "
                        "!ADD_WEAPON 20 0 !ADD_WEAPON 28 3 !ADD_WEAPON -1 3 "
                        "!SET_CURR_PLAYER 1 !ADD_WEAPON 21 4"); // player 1 has no barracks
    REQUIRE(result.map->houses.size() == 2);
    const auto& barracks = result.map->houses[0];
    CHECK(barracks.type == typeOf(21));
    std::array<std::uint16_t, kr::sim::kWareCount> expected{};
    expected[kSword] = 30;
    expected[kPike] = 65535;
    expected[kHorse] = 65535;
    expected[kBow] = 65535;
    CHECK(barracks.stock == expected);
    CHECK(barracks.stock[kStone] == 0);
    CHECK(barracks.stock[kAxe] == 0);
    CHECK(result.map->houses[1].stock[kStone] == 4);
    CHECK(result.map->houses[1].stock[kSword] == 0);

    kr::sim::World world(result.map->terrain, kSeed, houseTypes(), {}, {}, {}, {}, {}, wareTable());
    kr::content::PopulatedIds ids;
    REQUIRE(kr::content::populateWorld(world, *result.map, &ids) == kr::content::PopulateFailures{});
    CHECK(world.houses().get(ids.houses[0])->stock == expected);
}

TEST_CASE("ADD_WARE_TO_LAST fills recipe-house slots as KaM Remake caps them; ADD_UNIT_TO_LAST adds recruits",
          "[game][mission][house]") {
    constexpr std::size_t kCorn = 9;
    constexpr std::size_t kFlour = 11;
    constexpr std::size_t kGold = 7;
    const auto& wares = wareTable();
    REQUIRE(wares.idOfKey("corn") == kCorn);
    REQUIRE(wares.idOfKey("flour") == kFlour);
    REQUIRE(wares.idOfKey("gold") == kGold);
    const auto result =
        load(flatMap(),
             "!SET_CURR_PLAYER 0 !SET_HOUSE 22 3 2 "          // mill: corn in, flour out
             "!ADD_WARE_TO_LAST 9 3 !ADD_WARE_TO_LAST 9 99 "  // input saturates at 5
             "!ADD_WARE_TO_LAST 11 3 !ADD_WARE_TO_LAST 11 4 " // output topped up to 5
             "!ADD_WARE_TO_LAST 11 1 !ADD_WARE_TO_LAST 7 5 "  // full slot; not a mill ware
             "!ADD_UNIT_TO_LAST 13 "                          // not a barracks
             "!SET_HOUSE 21 6 8 !ADD_UNIT_TO_LAST 13 !ADD_UNIT_TO_LAST 13 !ADD_UNIT_TO_LAST 13 "
             "!ADD_UNIT_TO_LAST 0 !ADD_WARE_TO_LAST 9 5 " // serf: refused; corn: not arms
             "!SET_CURR_PLAYER 1 !ADD_UNIT_TO_LAST 13",   // no house yet for this player
             nullptr, &unitDefinitions());
    REQUIRE(result.map->houses.size() == 2);
    const auto& mill = result.map->houses[0];
    CHECK(mill.input[kCorn] == 5);
    CHECK(mill.output[kFlour] == 5);
    CHECK(mill.input[kFlour] == 0);
    CHECK(mill.output[kCorn] == 0);
    CHECK(mill.input[kGold] == 0);
    CHECK(mill.output[kGold] == 0);
    CHECK(mill.recruits == 0);
    const auto& barracks = result.map->houses[1];
    CHECK(barracks.recruits == 3);
    CHECK(barracks.input[kCorn] == 0);
    CHECK(barracks.stock[kCorn] == 0);
    CHECK(result.mission.warnings.size() == 3);

    std::vector<kr::data::HouseEconomy> economy(houseTypes().types.size());
    for (const auto& type : houseTypes().types) {
        for (const auto& key : type.inputs) {
            economy[type.id].inputs.push_back(static_cast<std::uint8_t>(*wares.idOfKey(key)));
        }
        for (const auto& key : type.outputs) {
            economy[type.id].outputs.push_back(static_cast<std::uint8_t>(*wares.idOfKey(key)));
        }
    }
    const auto recruit = unitTypes().idOfKey("recruit");
    REQUIRE(recruit.has_value());
    economy[typeOf(21)].resident = static_cast<std::uint8_t>(*recruit);
    kr::sim::World world(result.map->terrain, kSeed, houseTypes(), unitDefinitions(),
                         kr::sim::PassabilityRules(kindTable(), mapElements()), {}, economy, {}, wares);
    kr::content::PopulatedIds ids;
    REQUIRE(kr::content::populateWorld(world, *result.map, &ids) == kr::content::PopulateFailures{});
    CHECK(world.houses().get(ids.houses[0])->wareIn[0] == 5);
    CHECK(world.houses().get(ids.houses[0])->wareOut[0] == 5);
    CHECK(world.houses().get(ids.houses[1])->recruits.size() == 3);

    const auto hall = load(flatMap(), "!SET_CURR_PLAYER 0 !SET_HOUSE 18 5 5 !ADD_WARE_TO_LAST 7 -1");
    REQUIRE(hall.map->houses.size() == 1);
    CHECK(hall.map->houses[0].input[kGold] == 65535); // a town hall is not slot-capped
}

TEST_CASE("Player colours: defaults, SET_MAP_COLOR from pal0, SET_RGB_COLOR as BBGGRR, last wins",
          "[game][mission][house]") {
    kr::data::Palette palette{};
    palette[7] = {.r = 1, .g = 2, .b = 3};
    palette[8] = {.r = 4, .g = 5, .b = 6};
    const auto result = load(flatMap(),
                             "!SET_MAP_COLOR 7 !SET_CURR_PLAYER 0 !SET_MAP_COLOR 7 !SET_CURR_PLAYER 1 "
                             "!SET_RGB_COLOR 1193046 !SET_CURR_PLAYER 2 !SET_RGB_COLOR 255 !SET_MAP_COLOR 8 "
                             "!SET_CURR_PLAYER 3 !SET_MAP_COLOR 7 !SET_RGB_COLOR 16711680",
                             &palette);
    const auto& colors = result.map->playerColors;
    CHECK(colors[0] == kr::data::Rgb8{1, 2, 3});
    CHECK(colors[1] == kr::data::Rgb8{0x56, 0x34, 0x12}); // 1193046 = $123456
    CHECK(colors[2] == kr::data::Rgb8{4, 5, 6});
    CHECK(colors[3] == kr::data::Rgb8{0, 0, 0xFF});
    REQUIRE(defaultColors().size() > 4);
    CHECK(colors[4] == defaultColors()[4]);
    CHECK(result.mission.warnings.empty());

    const auto noPalette = load(flatMap(), "!SET_CURR_PLAYER 0 !SET_MAP_COLOR 7");
    CHECK(noPalette.map->playerColors[0] == defaultColors()[0]);
    CHECK(noPalette.mission.warnings.size() == 1);
}

namespace {

    // KaM Remake CheckHeightPass(hpWalking) on the 4 corners of tile (x, y), in its height units
    // (house-placement.md §6.3); `heights` is (w + 1) x (h + 1), row-major.
    bool walkingHeightPass(const std::vector<std::uint8_t>& heights, std::int32_t vertexWidth, std::int32_t x,
                           std::int32_t y) {
        const auto at = [&](std::int32_t vx, std::int32_t vy) {
            return static_cast<int>(heights[static_cast<std::size_t>(vy * vertexWidth + vx)]);
        };
        const int h1 = at(x, y);
        const int h2 = at(x + 1, y);
        const int h3 = at(x, y + 1);
        const int h4 = at(x + 1, y + 1);
        return std::abs(h1 - h2) < 25 && std::abs(h3 - h4) < 25 && std::abs(h1 - h3) < 25 &&
               std::abs(h2 - h4) < 50 && std::abs(h1 - h4) < 25 && std::abs(h2 - h3) < 50;
    }

    // Our heights back to KaM Remake units: exact for 0..150, since scaleMapHeight steps by 1.7.
    std::uint8_t remakeHeight(std::uint8_t height) {
        return static_cast<std::uint8_t>((height * 20 + 17) / 34);
    }

}

TEST_CASE("A mine site by corners: ore on both top corners, roadable kinds on both bottom ones",
          "[content][mine]") {
    // Each kind's base tile takes a road exactly when the kind does.
    std::vector<kr::data::TileDefinition> tiles(512);
    for (const kr::data::TerrainKindInfo& kind : kindTable().kinds) {
        REQUIRE(kind.base.tileId < tiles.size());
        tiles[kind.base.tileId].roadable = kind.roadable;
    }
    const auto count = static_cast<std::uint8_t>(kindTable().kinds.size());
    using Kind = kr::sim::TerrainKind;
    std::size_t wrong = 0;
    for (std::uint8_t a = 0; a < count; ++a) {
        for (std::uint8_t b = 0; b < count; ++b) {
            for (std::uint8_t c = 0; c < count; ++c) {
                for (std::uint8_t d = 0; d < count; ++d) {
                    const bool ground = kindTable().kinds[c].roadable && kindTable().kinds[d].roadable;
                    const auto top = [a, b](Kind plain, Kind mount) {
                        return (Kind{a} == plain || Kind{a} == mount) &&
                               (Kind{b} == plain || Kind{b} == mount);
                    };
                    std::uint8_t expected = 0;
                    if (ground && top(Kind::Iron, Kind::IronMount)) {
                        expected = kr::sim::kMineSiteIron;
                    } else if (ground && top(Kind::Gold, Kind::GoldMount)) {
                        expected = kr::sim::kMineSiteGold;
                    }
                    wrong += kr::content::mineSiteFromCorners({Kind{a}, Kind{b}, Kind{c}, Kind{d}},
                                                              kindTable(), tiles) != expected
                                 ? 1U
                                 : 0U;
                }
            }
        }
    }
    CHECK(wrong == 0);
}

TEST_CASE("Installed maps: mine sites away from minable pictures are the corner rule of the tile picture",
          "[content][mine][kam][slow]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const fs::path defines = fs::path(kamDir) / "data" / "defines";
    const auto elements = kr::data::readMapElements(defines / "mapelem.dat");
    REQUIRE(elements.ok());
    const auto tiles = kr::data::readKamTiles(defines / "tiles.json", kindTable());
    REQUIRE(tiles.ok());
    const kr::content::MissionTerrainRules rules{objectRules(),     kindTable(),  tiles.tiles,
                                                 elements.elements, houseTypes(), defaultColors(),
                                                 nullptr,           nullptr};
    const kr::data::MissionScript noCommands{.encoded = false, .commands = {}};

    // The kind drawn in corner `corner` (clockwise from the top left): the first layer owning it, else the
    // base picture. These are not always the map's vertex kinds.
    const auto drawnKind = [&tiles](const kr::data::TileLook& look, std::uint8_t corner) {
        for (const kr::data::TileLayerLook& layer : look.layers) {
            if (layer.kind != 0 && (layer.corners & (1U << corner)) != 0) {
                return static_cast<kr::sim::TerrainKind>(layer.kind);
            }
        }
        return static_cast<kr::sim::TerrainKind>(
            tiles.tiles.at(look.baseTile).cornerKinds[(corner + 4U - look.rotation) % 4U]);
    };
    std::size_t sites = 0;
    std::size_t wrong = 0;
    for (const char* folder : {"Campaigns", "Maps", "MapsMP"}) {
        for (const auto& entry : fs::recursive_directory_iterator(fs::path(kamDir) / folder)) {
            if (!entry.is_regular_file() || entry.path().extension() != ".map") {
                continue;
            }
            INFO(entry.path().string());
            const auto map = kr::data::readMap(entry.path());
            REQUIRE(map.ok());
            if (map.file.vertexKinds.empty()) {
                continue;
            }
            const auto result = loadOriginalMap(map.file, transitions(), noCommands, rules);
            REQUIRE(result.ok());
            const kr::sim::Terrain& terrain = result.map->terrain;
            for (std::int32_t y = 0; y < terrain.height(); ++y) {
                for (std::int32_t x = 0; x < terrain.width(); ++x) {
                    const kr::data::TileLook& look = result.map->look.looks[terrain.tileIndex(x, y)];
                    const kr::data::TileDefinition& base = tiles.tiles.at(look.baseTile);
                    if (look.rotation % 4 == 0 && (base.ironMinable || base.goldMinable)) {
                        continue;
                    }
                    const std::uint8_t expected = kr::content::mineSiteFromCorners(
                        {drawnKind(look, 0), drawnKind(look, 1), drawnKind(look, 3), drawnKind(look, 2)},
                        kindTable(), tiles.tiles);
                    sites += terrain.mineSiteAt(x, y) != 0 ? 1U : 0U;
                    wrong += terrain.mineSiteAt(x, y) != expected ? 1U : 0U;
                }
            }
        }
    }
    CHECK(sites > 0);
    CHECK(wrong == 0);
}

TEST_CASE("Campaign houses: placed, rejected and tiles made too steep without EnsureWalkable",
          "[game][mission][house][kam][slow]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const fs::path defines = fs::path(kamDir) / "data" / "defines";
    const auto elements = kr::data::readMapElements(defines / "mapelem.dat");
    REQUIRE(elements.ok());
    const auto tiles = kr::data::readKamTiles(defines / "tiles.json", kindTable());
    REQUIRE(tiles.ok());
    const auto palette = kr::data::readPalette(fs::path(kamDir) / "data" / "gfx" / "pal0.bbm");
    REQUIRE(palette.ok());
    const kr::content::MissionTerrainRules rules{objectRules(),     kindTable(),  tiles.tiles,
                                                 elements.elements, houseTypes(), defaultColors(),
                                                 &palette.colors,   nullptr};

    std::size_t missions = 0;
    std::size_t houses = 0;
    std::size_t rejected = 0;
    std::size_t steeper = 0;
    std::size_t storedWares = 0;                // ADD_WARE stock over all storehouses
    std::map<std::string, std::size_t> reasons; // rejection reason -> count
    for (const auto& entry : fs::recursive_directory_iterator(fs::path(kamDir) / "Campaigns")) {
        if (!entry.is_regular_file() || entry.path().extension() != ".dat") {
            continue;
        }
        INFO(entry.path().string());
        const auto mission = kr::data::readMission(entry.path());
        REQUIRE(mission.ok());
        fs::path mapPath = entry.path();
        const auto map = kr::data::readMap(mapPath.replace_extension(".map"));
        REQUIRE(map.ok());
        if (map.file.vertexKinds.empty()) {
            continue;
        }
        const auto result = loadOriginalMap(map.file, transitions(), mission.script, rules);
        REQUIRE(result.ok());
        ++missions;
        houses += result.mission.houses;
        rejected += result.mission.housesRejected;
        CHECK(result.map->houses.size() == result.mission.houses);
        for (const std::string& warning : result.mission.warnings) {
            const std::size_t start = warning.find("): ");
            ++reasons[start == std::string::npos ? warning : warning.substr(start + 3)];
        }

        const kr::sim::Terrain& terrain = result.map->terrain;
        std::vector<std::uint8_t> before;
        std::vector<std::uint8_t> after;
        for (const kr::data::MapTile& tile : map.file.tiles) {
            before.push_back(tile.height);
        }
        for (const std::uint8_t height : terrain.heights()) {
            after.push_back(remakeHeight(height));
        }
        for (std::int32_t y = 0; y < terrain.height(); ++y) {
            for (std::int32_t x = 0; x < terrain.width(); ++x) {
                const bool lost = walkingHeightPass(before, terrain.vertexWidth(), x, y) &&
                                  !walkingHeightPass(after, terrain.vertexWidth(), x, y);
                steeper += lost ? 1U : 0U;
            }
        }

        // Every placed house goes into the world, with the wares ADD_WARE gave it.
        kr::sim::World world(terrain, kSeed, houseTypes());
        for (const MissionHouse& house : result.map->houses) {
            const auto id = world.insertBuiltHouse(house.type, house.owner, house.x, house.y);
            CHECK_FALSE(id.empty());
            for (std::size_t ware = 0; ware < house.stock.size(); ++ware) {
                storedWares += house.stock[ware];
                if (house.stock[ware] != 0) {
                    CHECK(world.addStoreWares(id, ware, house.stock[ware]));
                }
            }
        }
    }
    CHECK(houses > 0);
    CHECK(storedWares > 0);
    WARN(std::to_string(missions) + " missions: " + std::to_string(houses) + " houses placed, " +
         std::to_string(rejected) + " rejected; " + std::to_string(steeper) +
         " tiles lost hpWalking (EnsureWalkable is not modelled)");
    for (const auto& [reason, count] : reasons) {
        WARN(std::to_string(count) + " x " + reason);
    }
}
