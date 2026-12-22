#include "populate_failures_string.hpp"
#include "scenario_support.hpp"

#include <kr/content/original_map.hpp>
#include <kr/data/deposit_table.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/kam_tiles.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/map_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/terrain_transitions.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/sim/terrain_kind.hpp>
#include <kr/sim/walk_connect.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

using kr::content::loadOriginalMap;
using kr::content::scaleMapHeight;

namespace {

    const kr::data::TerrainTransitions& transitions() {
        static const kr::data::TerrainTransitions loaded = [] {
            const auto kinds = kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
            INFO(kinds.error.toString());
            REQUIRE(kinds.ok());
            auto read = kr::data::readTerrainTransitions(KR_TERRAIN_TRANSITIONS_PATH, kinds.table);
            INFO(read.error.toString());
            REQUIRE(read.ok());
            return std::move(read.transitions);
        }();
        return loaded;
    }

    // 3 x 4 vertices = 2 x 3 tiles; record i has height i * 10 (the last one 150), base tile i, kind i % 30.
    kr::data::MapFile syntheticMap() {
        kr::data::MapFile map;
        map.format = kr::data::MapFormat::Remake;
        map.revision = 16000;
        map.verticesX = 3;
        map.verticesY = 4;
        for (std::size_t i = 0; i < 12; ++i) {
            kr::data::MapTile tile;
            tile.terrain = static_cast<std::uint16_t>(i);
            tile.rotation = static_cast<std::uint8_t>(i % 4);
            tile.height = static_cast<std::uint8_t>(std::min<std::size_t>(i * 10, 150));
            map.tiles.push_back(tile);
            map.vertexKinds.push_back(static_cast<std::uint8_t>(i % kr::data::kMapTerrainKindCount));
        }
        map.tiles.back().height = 150;
        return map;
    }

    struct ObjectCounts {
        std::size_t onTiles = 0;      // tiles of converted maps holding an object
        std::size_t onEdge = 0;       // last column / row records (no tile) with an object, all maps
        std::size_t mapsWithEdge = 0; // maps with at least one such record
        std::size_t aboveByte = 0;    // records with an id above 255, all maps
    };

    void countEdgeObjects(const kr::data::MapFile& map, ObjectCounts& counts) {
        std::size_t onEdge = 0;
        for (std::int32_t y = 0; y < map.verticesY; ++y) {
            for (std::int32_t x = 0; x < map.verticesX; ++x) {
                const std::uint16_t object = map.tileAt(x, y).object;
                counts.aboveByte += object > kr::data::kMapObjectNone ? 1 : 0;
                const bool edge = x == map.verticesX - 1 || y == map.verticesY - 1;
                onEdge += edge && object != kr::data::kMapObjectNone ? 1 : 0;
            }
        }
        counts.onEdge += onEdge;
        counts.mapsWithEdge += onEdge > 0 ? 1 : 0;
    }

    // Every tile holds the object of its record; returns how many tiles hold one.
    std::size_t checkObjects(const kr::data::MapFile& map, const kr::sim::Terrain& terrain) {
        std::size_t withObject = 0;
        for (std::int32_t y = 0; y < terrain.height(); ++y) {
            for (std::int32_t x = 0; x < terrain.width(); ++x) {
                const std::uint8_t object = terrain.objectAt(x, y);
                if (object != map.tileAt(x, y).object) {
                    FAIL_CHECK("tile " << x << "," << y << " object " << int{object});
                }
                withObject += object != kr::sim::Terrain::kNoObject ? 1 : 0;
            }
        }
        return withObject;
    }

}

TEST_CASE("scaleMapHeight rounds h * 17 / 10 half up and clamps to 255", "[game][map]") {
    CHECK(scaleMapHeight(0) == 0);
    CHECK(scaleMapHeight(1) == 2);   // 1.7
    CHECK(scaleMapHeight(5) == 9);   // 8.5 rounds up
    CHECK(scaleMapHeight(10) == 17); // exact
    CHECK(scaleMapHeight(13) == 22); // 22.1
    CHECK(scaleMapHeight(100) == 170);
    CHECK(scaleMapHeight(150) == 255);
    CHECK(scaleMapHeight(151) == 255); // 256.7 clamped
    CHECK(scaleMapHeight(255) == 255);
}

TEST_CASE("loadOriginalMap turns X x Y vertices into (X - 1) x (Y - 1) tiles", "[game][map]") {
    const kr::data::MapFile map = syntheticMap();
    auto result = loadOriginalMap(map, transitions());
    INFO(result.error);
    REQUIRE(result.ok());
    const kr::sim::Terrain& terrain = result.map->terrain;
    CHECK(terrain.width() == 2);
    CHECK(terrain.height() == 3);

    for (std::int32_t y = 0; y < 4; ++y) {
        for (std::int32_t x = 0; x < 3; ++x) {
            const auto index = static_cast<std::size_t>(y * 3 + x);
            INFO("vertex " << x << "," << y);
            CHECK(terrain.heightAt(x, y) == scaleMapHeight(map.tiles[index].height));
            CHECK(static_cast<std::uint8_t>(terrain.kindAt(x, y)) == map.vertexKinds[index]);
        }
    }
    CHECK(terrain.heightAt(2, 3) == 255); // 150 -> 255
    CHECK(terrain.heightAt(1, 0) == 17);  // 10 -> 17

    const kr::data::SavedTerrainLook& look = result.map->look;
    REQUIRE(look.looks.size() == 6);
    CHECK(look.kindSnapshot == std::vector<std::uint8_t>(terrain.kinds().begin(), terrain.kinds().end()));
    CHECK(kr::render::terrainLookFits(look, terrain.view()));
    // Tile (1, 2) comes from vertex record (1, 2) = record 7.
    CHECK(look.looks[2 * 2 + 1].baseTile == 7);
    CHECK(look.looks[2 * 2 + 1].rotation == 3);

    // No object on any record of the synthetic map.
    CHECK(std::ranges::all_of(terrain.objects(),
                              [](std::uint8_t id) { return id == kr::sim::Terrain::kNoObject; }));

    // The simulation runs on it.
    constexpr std::uint64_t kSeed = 1; // a fixed match seed
    kr::sim::World world(std::move(result.map->terrain), kSeed);
    world.tick();
    CHECK(world.terrainView().width == 2);
}

namespace {

    constexpr auto kGrass = static_cast<std::uint8_t>(kr::sim::TerrainKind::Grass);
    constexpr auto kGoldRock = static_cast<std::uint8_t>(kr::sim::TerrainKind::GoldMount);
    constexpr auto kIronRock = static_cast<std::uint8_t>(kr::sim::TerrainKind::IronMount);

    enum : std::uint16_t { kGrassPicture, kGoldPicture, kIronPicture, kIronBelowPicture };

    // Picture ids above. The last one has grass on top and iron rock below, unrotated.
    std::vector<kr::data::TileDefinition> pictures() {
        std::vector<kr::data::TileDefinition> tiles(4);
        tiles[kGrassPicture].cornerKinds = {kGrass, kGrass, kGrass, kGrass};
        tiles[kGoldPicture].cornerKinds = {kGoldRock, kGoldRock, kGoldRock, kGoldRock};
        tiles[kIronPicture].cornerKinds = {kIronRock, kIronRock, kIronRock, kIronRock};
        tiles[kIronBelowPicture].cornerKinds = {kGrass, kGrass, kIronRock, kIronRock};
        return tiles;
    }

    // One row of tiles showing `tiles`, with both vertices of column x of the kind columns[x].
    kr::data::MapFile strip(const std::vector<std::uint16_t>& tiles,
                            const std::vector<std::uint8_t>& columns) {
        kr::data::MapFile map;
        map.format = kr::data::MapFormat::Remake;
        map.verticesX = static_cast<std::int32_t>(columns.size());
        map.verticesY = 2;
        map.tiles.resize(columns.size() * 2);
        for (std::size_t x = 0; x < tiles.size(); ++x) {
            map.tiles[x].terrain = tiles[x];
        }
        map.vertexKinds = columns;
        map.vertexKinds.insert(map.vertexKinds.end(), columns.begin(), columns.end());
        return map;
    }

    // The kinds of the loaded map, row by row.
    std::vector<std::uint8_t> loadedKinds(const kr::data::MapFile& map,
                                          const std::vector<kr::data::TileDefinition>& tiles) {
        const auto result = loadOriginalMap(map, transitions(), tiles);
        INFO(result.error);
        REQUIRE(result.ok());
        const auto kinds = result.map->terrain.kinds();
        return {kinds.begin(), kinds.end()};
    }

}

TEST_CASE("loadOriginalMap raises vertex kinds the pictures show to be one too low", "[game][map]") {
    const auto tiles = pictures();
    const std::uint8_t g = kGoldRock;
    const std::uint8_t i = kIronRock;

    // A shifted iron mountain, its last vertices under other pictures.
    CHECK(loadedKinds(strip({kIronPicture, kGrassPicture}, {g, g, g}), tiles) ==
          strip({kIronPicture, kGrassPicture}, {i, i, i}).vertexKinds);
    // A correct map, with a vertex that one picture agrees with and the next one does not.
    const auto correct = strip({kGoldPicture, kIronPicture}, {g, g, i});
    CHECK(loadedKinds(correct, tiles) == correct.vertexKinds);
    // Both numberings in one map.
    const std::vector<std::uint16_t> both{kIronPicture, kGrassPicture, kGoldPicture};
    CHECK(loadedKinds(strip(both, {g, g, g, g}), tiles) == strip(both, {i, i, g, g}).vertexKinds);
    // No picture speaks for any vertex.
    const auto unknown = strip({kGrassPicture, kGrassPicture}, {g, g, g});
    CHECK(loadedKinds(unknown, tiles) == unknown.vertexKinds);
    // As many neighbours raised as kept: the middle column stays as stored.
    const std::vector<std::uint16_t> tie{kIronPicture, kGrassPicture, kGrassPicture, kGoldPicture};
    CHECK(loadedKinds(strip(tie, {g, g, g, g, g}), tiles) == strip(tie, {i, i, g, g, g}).vertexKinds);

    // A transition picture speaks through its turned corners.
    auto turned = strip({kIronBelowPicture}, {g, g});
    turned.tiles[0].rotation = 2;
    turned.vertexKinds = {g, g, kGrass, kGrass};
    CHECK(loadedKinds(turned, tiles) == std::vector<std::uint8_t>{i, i, kGrass, kGrass});

    // The original game's format has its own numbering, which the reader converts.
    auto original = strip({kIronPicture}, {g, g});
    original.format = kr::data::MapFormat::KaM;
    CHECK(loadedKinds(original, tiles) == original.vertexKinds);
}

TEST_CASE("loadOriginalMap names the vertices a map stores no kind for", "[game][map]") {
    const auto tiles = pictures();
    const auto c = static_cast<std::uint8_t>(kr::sim::TerrainKind::Custom);
    const std::uint8_t g = kGrass;
    const std::uint8_t i = kIronRock;

    // The pictures speak; a tie takes the lower kind number.
    CHECK(loadedKinds(strip({kGrassPicture, kIronPicture}, {c, c, c}), tiles) ==
          strip({kGrassPicture, kIronPicture}, {g, g, i}).vertexKinds);
    // A stored kind is kept, whatever the picture shows.
    const auto stored = strip({kIronPicture}, {g, g});
    CHECK(loadedKinds(stored, tiles) == stored.vertexKinds);
    // A picture that names no kind gives none.
    std::vector<kr::data::TileDefinition> blank(1);
    const auto unnamed = strip({0}, {c, c});
    CHECK(loadedKinds(unnamed, blank) == unnamed.vertexKinds);
}

TEST_CASE("loadOriginalMap copies the object of record (x, y) to tile (x, y)", "[game][map]") {
    kr::data::MapFile map = syntheticMap(); // 3 x 4 vertices, 2 x 3 tiles
    map.tiles[0].object = 0;                // tile (0, 0)
    map.tiles[4].object = 88;               // tile (1, 1)
    map.tiles[7].object = 254;              // tile (1, 2)
    map.tiles[6].object = 300;              // tile (0, 2): undefined id
    map.tiles[2].object = 61;               // last column: no tile
    map.tiles[10].object = 61;              // last row: no tile
    const auto result = loadOriginalMap(map, transitions());
    REQUIRE(result.ok());
    const kr::sim::Terrain& terrain = result.map->terrain;
    CHECK(terrain.objectAt(0, 0) == 0);
    CHECK(terrain.objectAt(1, 1) == 88);
    CHECK(terrain.objectAt(1, 2) == 254);
    CHECK(terrain.objectAt(0, 2) == kr::sim::Terrain::kNoObject);
    CHECK(terrain.objectAt(1, 0) == kr::sim::Terrain::kNoObject);
    CHECK(std::ranges::count(terrain.objects(), std::uint8_t{61}) == 0);
}

TEST_CASE("loadOriginalMap rejects a map without ADDN vertex kinds", "[game][map]") {
    kr::data::MapFile map = syntheticMap();
    map.vertexKinds.clear();
    const auto result = loadOriginalMap(map, transitions());
    CHECK_FALSE(result.ok());
    CHECK(result.error == "map has no vertex kinds (ADDN); generating them is not implemented yet");
}

TEST_CASE("loadOriginalMap rejects maps without tiles or with mismatched arrays", "[game][map]") {
    kr::data::MapFile oneColumn = syntheticMap();
    oneColumn.verticesX = 1;
    oneColumn.verticesY = 12;
    CHECK_FALSE(loadOriginalMap(oneColumn, transitions()).ok());

    kr::data::MapFile fewKinds = syntheticMap();
    fewKinds.vertexKinds.pop_back();
    CHECK_FALSE(loadOriginalMap(fewKinds, transitions()).ok());

    kr::data::MapFile fewTiles = syntheticMap();
    fewTiles.tiles.pop_back();
    CHECK_FALSE(loadOriginalMap(fewTiles, transitions()).ok());
}

TEST_CASE("loadOriginalMap rejects maps larger than the simulation supports", "[game][map]") {
    kr::data::MapFile huge;
    huge.verticesX = kr::sim::Terrain::kMaxEdge + 2;
    huge.verticesY = 2;
    huge.tiles.resize(static_cast<std::size_t>(huge.verticesX) * 2);
    huge.vertexKinds.resize(huge.tiles.size(), 1);
    const auto result = loadOriginalMap(huge, transitions());
    CHECK_FALSE(result.ok());
    CHECK(result.error.find("larger than the supported") != std::string::npos);
}

TEST_CASE("every KaM Remake campaign map converts or lacks ADDN", "[game][map][kam]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    std::vector<fs::path> maps;
    for (const auto& entry : fs::recursive_directory_iterator(fs::path(kamDir) / "Campaigns")) {
        if (entry.is_regular_file() && entry.path().extension() == ".map") {
            maps.push_back(entry.path());
        }
    }
    std::sort(maps.begin(), maps.end());
    REQUIRE_FALSE(maps.empty());

    std::size_t converted = 0;
    ObjectCounts objects;
    std::string withoutAddn;
    std::int32_t smallest = kr::sim::Terrain::kMaxEdge;
    std::int32_t largest = 0;
    for (const fs::path& path : maps) {
        INFO(path.string());
        const auto file = kr::data::readMap(path);
        INFO(file.message);
        REQUIRE(file.ok());
        countEdgeObjects(file.file, objects);
        const auto result = loadOriginalMap(file.file, transitions());
        if (file.file.vertexKinds.empty()) {
            CHECK_FALSE(result.ok());
            withoutAddn += " " + path.stem().string();
            continue;
        }
        INFO(result.error);
        REQUIRE(result.ok());
        const kr::sim::Terrain& terrain = result.map->terrain;
        CHECK(terrain.width() == file.file.verticesX - 1);
        CHECK(terrain.height() == file.file.verticesY - 1);
        CHECK(kr::render::terrainLookFits(result.map->look, terrain.view()));
        objects.onTiles += checkObjects(file.file, terrain);
        smallest = std::min({smallest, terrain.width(), terrain.height()});
        largest = std::max({largest, terrain.width(), terrain.height()});
        ++converted;
    }
    WARN(std::to_string(maps.size()) + " campaign maps: " + std::to_string(converted) +
         " converted (tile edges " + std::to_string(smallest) + ".." + std::to_string(largest) +
         "), without ADDN:" + (withoutAddn.empty() ? std::string(" none") : withoutAddn));
    // Objects reach the terrain; the edge records (no tile) are reported for the research notes.
    CHECK(objects.onTiles > 0);
    CHECK(objects.aboveByte == 0);
    WARN("tiles with objects: " + std::to_string(objects.onTiles) + ", objects in the last column / row " +
         "(dropped): " + std::to_string(objects.onEdge) + " in " + std::to_string(objects.mapsWithEdge) +
         " maps");
}

namespace {

    // 6 x 6 vertices = 5 x 5 grass tiles, all heights 0, base tile 0 with a layer-free look, no objects.
    kr::data::MapFile flatMap() {
        kr::data::MapFile map;
        map.format = kr::data::MapFormat::Remake;
        map.revision = 16000;
        map.verticesX = 6;
        map.verticesY = 6;
        map.tiles.resize(36);
        map.vertexKinds.assign(36, static_cast<std::uint8_t>(kr::sim::TerrainKind::Grass));
        return map;
    }

    kr::data::MissionScript script(std::string_view text) {
        return {.encoded = false, .commands = kr::data::tokenizeMission(text)};
    }

    const kr::data::TerrainKindTable& kindTable() {
        static const kr::data::TerrainKindTable table = [] {
            auto read = kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
            REQUIRE(read.ok());
            return std::move(read.table);
        }();
        return table;
    }

    const kr::data::DepositTable& depositTable() {
        static const kr::data::DepositTable table = [] {
            auto read = kr::data::readDeposits(KR_ASSETS_DIR "/terrain/deposits.json", kindTable());
            REQUIRE(read.ok());
            return std::move(read.table);
        }();
        return table;
    }

    // The resource tiles.json gives a tile an amount of, if any.
    std::optional<kr::data::DepositResource> resourceOf(const kr::data::TileDefinition& tile) {
        if (tile.stone > 0) {
            return kr::data::DepositResource::Stone;
        }
        if (tile.coal > 0) {
            return kr::data::DepositResource::Coal;
        }
        if (tile.iron > 0) {
            return kr::data::DepositResource::Iron;
        }
        if (tile.gold > 0) {
            return kr::data::DepositResource::Gold;
        }
        return std::nullopt;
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

    constexpr std::uint16_t kIronTile = 100; // synthetic tile with Iron on all corners

    // Synthetic tiles.json: every tile grass, 59..63 corn, 55 wine, kIronTile iron.
    const std::vector<kr::data::TileDefinition>& tileDefinitions() {
        static const std::vector<kr::data::TileDefinition> tiles = [] {
            std::vector<kr::data::TileDefinition> list(256);
            for (std::size_t id = 0; id < list.size(); ++id) {
                list[id].id = static_cast<std::uint16_t>(id);
                list[id].cornerKinds.fill(static_cast<std::uint8_t>(kr::sim::TerrainKind::Grass));
                list[id].corn = id >= 59 && id <= 63;
                list[id].wine = id == 55;
            }
            list[kIronTile].cornerKinds.fill(static_cast<std::uint8_t>(kr::sim::TerrainKind::Iron));
            return list;
        }();
        return tiles;
    }

    // Synthetic mapelem.dat: objects 54..60 are WineOrCorn, as in KaM Remake.
    const std::array<kr::data::MapElement, kr::data::kMapElementCount>& mapElements() {
        static const auto elements = [] {
            std::array<kr::data::MapElement, kr::data::kMapElementCount> list{};
            for (std::size_t id = 54; id <= 60; ++id) {
                list[id].wineOrCorn = true;
            }
            return list;
        }();
        return elements;
    }

    kr::content::OriginalMapResult loadMission(const kr::data::MapFile& map, std::string_view text) {
        const kr::content::MissionTerrainRules rules{
            objectRules(), kindTable(), tileDefinitions(), mapElements(), houseTypes(), {}, nullptr, nullptr};
        auto result = loadOriginalMap(map, transitions(), script(text), rules);
        INFO(result.error);
        REQUIRE(result.ok());
        return result;
    }

    const kr::data::TileLook& lookAt(const kr::content::OriginalMapResult& result, std::int32_t x,
                                     std::int32_t y) {
        return result.map->look.looks[static_cast<std::size_t>(y * result.map->terrain.width() + x)];
    }

}

TEST_CASE("Mission roads become Road overlays for the current player only, inside the map",
          "[game][mission]") {
    kr::data::MapFile map = flatMap();
    map.tiles[4 * 6 + 0].overlay = 5; // a neutral road from the .map at tile (0, 4)
    map.tiles[0].overlay = 2;         // a dig stage at tile (0, 0)
    const auto result = loadMission(map, "!SET_STREET 3 3 !SET_CURR_PLAYER 1 !SET_STREET 1 1 !SET_STREET 2 1 "
                                         "!SET_STREET 5 0 !SET_STREET -1 0 !SET_STOCK 3 2");
    const kr::sim::Terrain& terrain = result.map->terrain;
    using kr::sim::TileOverlay;
    CHECK(terrain.overlayAt(0, 4) == TileOverlay::Road);
    CHECK(terrain.overlayAt(0, 0) == TileOverlay::Dig2);
    CHECK(terrain.overlayAt(3, 3) == TileOverlay::Road); // SET_STOCK 3 2: row 3, x 3, 2, 1
    CHECK(terrain.overlayAt(2, 2) == TileOverlay::Road); // and the storehouse entrance
    CHECK(terrain.overlayAt(2, 3) == TileOverlay::Road);
    CHECK(terrain.overlayAt(1, 3) == TileOverlay::Road);
    CHECK(terrain.overlayAt(1, 1) == TileOverlay::Road);
    CHECK(terrain.overlayAt(2, 1) == TileOverlay::Road);
    CHECK(std::ranges::count(terrain.overlays(), std::uint8_t{5}) == 7);
    CHECK(result.mission.roads == 5); // before SET_CURR_PLAYER and outside the tiles: ignored
}

TEST_CASE("Mission roads remove field objects and the objects KillByRoad marks", "[game][mission]") {
    kr::data::MapFile map = flatMap();
    const auto setObject = [&map](std::int32_t x, std::int32_t y, std::uint16_t id) {
        map.tiles[static_cast<std::size_t>(y * 6 + x)].object = id;
    };
    setObject(1, 1, 58); // field object on a road: removed
    setObject(2, 1, 8);  // Never: stays under the road
    setObject(3, 2, 10); // West, on a road with a road on the west: removed
    setObject(3, 1, 10); // West, road on the west but none on its own tile: stays
    setObject(2, 2, 0);  // NwCorner with roads on all 4 tiles around its NW vertex: removed
    setObject(3, 3, 0);  // NwCorner with 3 of 4: stays
    // map_objects.json: 0 is NwCorner, 8 Never, 10 West; 58 is WineOrCorn.
    const auto result = loadMission(map, "!SET_CURR_PLAYER 0 !SET_STREET 1 1 !SET_STREET 2 1 !SET_STREET 1 2 "
                                         "!SET_STREET 2 2 !SET_STREET 2 3 !SET_STREET 3 2 !SET_STREET 2 3");
    const kr::sim::Terrain& terrain = result.map->terrain;
    constexpr std::uint8_t kNone = kr::sim::Terrain::kNoObject;
    CHECK(terrain.objectAt(1, 1) == kNone);
    CHECK(terrain.objectAt(2, 1) == 8);
    CHECK(terrain.objectAt(3, 2) == kNone);
    CHECK(terrain.objectAt(3, 1) == 10);
    CHECK(terrain.objectAt(2, 2) == kNone);
    CHECK(terrain.objectAt(3, 3) == 0);
}

TEST_CASE("Mission roads flatten the terrain like KaM Remake, in its height units", "[game][mission]") {
    kr::data::MapFile map = flatMap();
    map.tiles[2 * 6 + 2].height = 101; // vertex (2, 2), a corner of tile (1, 1)
    const auto result = loadMission(map, "!SET_CURR_PLAYER 0 !SET_STREET 1 1");
    const kr::sim::Terrain& terrain = result.map->terrain;
    // 4 corners + 4 factorable neighbours (edge vertices are not): avg = round(101 / 8) = 13; each corner
    // moves halfway: (13 + 101) / 2 = 57, (13 + 0) / 2 = 6.5 -> 6 (KaM Remake rounds halves to even).
    CHECK(terrain.heightAt(2, 2) == scaleMapHeight(57));
    CHECK(terrain.heightAt(1, 1) == scaleMapHeight(6));
    CHECK(terrain.heightAt(2, 1) == scaleMapHeight(6));
    CHECK(terrain.heightAt(1, 2) == scaleMapHeight(6));
    CHECK(terrain.heightAt(3, 2) == 0);
}

TEST_CASE("Flattening ignores neighbours where a tile corner has a kind that is not factorable",
          "[game][mission]") {
    kr::data::MapFile map = flatMap();
    map.tiles[2 * 6 + 2].height = 101;
    map.tiles[1 * 6 + 3].terrain = kIronTile; // tile (3, 1): its corners (3, 1) and (3, 2) are Iron
    const auto result = loadMission(map, "!SET_CURR_PLAYER 0 !SET_STREET 1 1");
    const kr::sim::Terrain& terrain = result.map->terrain;
    // 4 corners + (1, 3), (2, 3): avg = round(101 / 6) = 17; (17 + 101) / 2 = 59, (17 + 0) / 2 = 8.5 -> 8.
    CHECK(terrain.heightAt(2, 2) == scaleMapHeight(59));
    CHECK(terrain.heightAt(1, 1) == scaleMapHeight(8));
}

TEST_CASE("SET_CURR_PLAYER out of range keeps the previous player", "[game][mission]") {
    const auto result = loadMission(flatMap(), "!SET_CURR_PLAYER 27 !SET_STREET 1 1 !SET_CURR_PLAYER -1 "
                                               "!SET_STREET 1 2 !SET_CURR_PLAYER 26 !SET_CURR_PLAYER 30 "
                                               "!SET_STREET 2 2");
    const kr::sim::Terrain& terrain = result.map->terrain;
    CHECK(terrain.overlayAt(1, 1) == kr::sim::TileOverlay::None);
    CHECK(terrain.overlayAt(1, 2) == kr::sim::TileOverlay::None);
    CHECK(terrain.overlayAt(2, 2) == kr::sim::TileOverlay::Road); // player 26
    CHECK(result.mission.roads == 1);
}

// combat-alliances.md §1, §3: SET_ALLIANCE sets the current player's view only; 1 is an ally, anything
// else an enemy; the player itself, a player out of range and a command before SET_CURR_PLAYER are skipped.
TEST_CASE("SET_ALLIANCE sets one side of the current player's relation", "[game][mission]") {
    const auto result = loadMission(flatMap(), "!SET_ALLIANCE 1 1 !SET_CURR_PLAYER 0 !SET_ALLIANCE 1 0 "
                                               "!SET_ALLIANCE 0 0 !SET_ALLIANCE 27 1 !SET_ALLIANCE 2 1 "
                                               "!SET_CURR_PLAYER 1 !SET_ALLIANCE 0 1 !SET_ALLIANCE 2 1 "
                                               "!SET_ALLIANCE 2 5 !SET_ALLIANCE 3");
    using kr::content::MissionAlliance;
    using kr::sim::Alliance;
    CHECK(result.map->alliances ==
          std::vector<MissionAlliance>{{.hand = 0, .other = 1, .alliance = Alliance::Enemy},
                                       {.hand = 0, .other = 2, .alliance = Alliance::Ally},
                                       {.hand = 1, .other = 0, .alliance = Alliance::Ally},
                                       {.hand = 1, .other = 2, .alliance = Alliance::Ally},
                                       {.hand = 1, .other = 2, .alliance = Alliance::Enemy},
                                       {.hand = 1, .other = 3, .alliance = Alliance::Enemy}});

    kr::sim::World world(result.map->terrain, 1);
    CHECK(kr::content::populateWorld(world, *result.map) == kr::content::PopulateFailures{});
    CHECK(world.alliance(0, 1) == Alliance::Enemy); // TCK20: 0 -> 1 enemy, 1 -> 0 ally
    CHECK(world.alliance(1, 0) == Alliance::Ally);
    CHECK(world.alliance(0, 2) == Alliance::Ally);
    CHECK(world.alliance(2, 0) == Alliance::Enemy);
    CHECK(world.alliance(1, 2) == Alliance::Enemy); // the later command wins
}

// KaM Remake CENTER_SCREEN: the current player's camera start, the script point as a 0-based tile; the last
// command of a hand wins, a point off the map or a command before SET_CURR_PLAYER is skipped, and a hand
// without the command has none (the game opens on the map centre).
TEST_CASE("CENTER_SCREEN sets the hand's start tile", "[game][mission]") {
    const auto result = loadMission(flatMap(), "!CENTER_SCREEN 1 1 !SET_CURR_PLAYER 0 !CENTER_SCREEN 2 3 "
                                               "!CENTER_SCREEN 4 2 !SET_CURR_PLAYER 1 !CENTER_SCREEN 40 1 "
                                               "!SET_CURR_PLAYER 2 !CENTER_SCREEN 5 5");
    using kr::sim::TilePos;
    REQUIRE(result.ok());
    CHECK(result.map->centerScreens[0] == TilePos{4, 2});
    CHECK_FALSE(result.map->centerScreens[1].has_value());
    CHECK(result.map->centerScreens[2] == TilePos{5, 5}); // the vertex row past the last tile is on the map
    CHECK_FALSE(result.map->centerScreens[3].has_value());
}

// fog-of-war.md "Mission data": CLEAR_UP x y r explores for the current player a disc around vertex
// (x + 1, y + 1), or the whole map for x = 255 (not a point on the map); a centre off the map and a command
// before SET_CURR_PLAYER are skipped. The explored tiles reach the hands the player sees as Ally.
TEST_CASE("CLEAR_UP explores a disc or the whole map for the current player", "[game][mission][fog]") {
    const auto result = loadMission(flatMap(), "!CLEAR_UP 1 1 1 !SET_CURR_PLAYER 0 !SET_ALLIANCE 3 1 "
                                               "!CLEAR_UP 1 1 1 !CLEAR_UP 40 1 3 !SET_CURR_PLAYER 2 "
                                               "!CLEAR_UP 255 40 0");
    using kr::content::MissionClearUp;
    CHECK(result.map->clearUps ==
          std::vector<MissionClearUp>{{.hand = 0, .all = false, .at = {1, 1}, .radius = 1},
                                      {.hand = 2, .all = true, .at = {}, .radius = 0}});

    kr::sim::World world(result.map->terrain, 1);
    CHECK(kr::content::populateWorld(world, *result.map) == kr::content::PopulateFailures{});
    world.startFog(kr::sim::FogMode::Dynamic);
    world.exploreFog(0, {2, 2}, 1);
    world.exploreFogAll(2);
    const kr::sim::FogState& fog = world.fog();
    for (const std::uint8_t hand : std::array<std::uint8_t, 2>{0, 3}) {
        CHECK(fog.isExplored(hand, {1, 1}));
        CHECK(fog.isExplored(hand, {0, 2})); // one tile from the vertex
        CHECK(fog.isExplored(hand, {3, 2}));
        CHECK_FALSE(fog.isExplored(hand, {4, 2}));
        CHECK_FALSE(fog.isExplored(hand, {0, 0})); // the corner is sqrt(2) away
        CHECK_FALSE(fog.isVisible(hand, {1, 1}));  // explored only
    }
    CHECK_FALSE(fog.isExplored(1, {1, 1}));
    const kr::sim::Terrain& terrain = world.terrain();
    for (std::int32_t y = 0; y < terrain.height(); ++y) {
        for (std::int32_t x = 0; x < terrain.width(); ++x) {
            CHECK(fog.isExplored(2, {x, y}));
        }
    }
}

// A malformed CLEAR_UP never reaches the fog: a centre off the map is dropped, a negative radius explores
// nothing.
TEST_CASE("CLEAR_UP with a centre off the map or a negative radius explores nothing",
          "[game][mission][fog]") {
    const auto result = loadMission(flatMap(), "!SET_CURR_PLAYER 0 !CLEAR_UP 4000 1 3 !CLEAR_UP 1 4000 3 "
                                               "!CLEAR_UP -1 1 3 !CLEAR_UP 2 2 -1");
    for (const kr::content::MissionClearUp& clearUp : result.map->clearUps) {
        CHECK_FALSE(clearUp.all);
        CHECK(clearUp.radius < 0); // only the centre-on-the-map command with the negative radius is kept
    }

    kr::sim::World world(result.map->terrain, 1);
    CHECK(kr::content::populateWorld(world, *result.map) == kr::content::PopulateFailures{});
    world.startFog(kr::sim::FogMode::Dynamic);
    for (const kr::content::MissionClearUp& clearUp : result.map->clearUps) {
        world.exploreFog(clearUp.hand, {clearUp.at.x, clearUp.at.y}, clearUp.radius);
    }
    const kr::sim::Terrain& terrain = world.terrain();
    for (std::int32_t y = 0; y < terrain.height(); ++y) {
        for (std::int32_t x = 0; x < terrain.width(); ++x) {
            CHECK_FALSE(world.fog().isExplored(0, {x, y}));
        }
    }
}
// mission-goals.md P0..P3: ADD_GOAL is a victory goal and ADD_LOST_GOAL a survive goal; the status is
// ignored; a message id drops an ADD_GOAL but keeps an ADD_LOST_GOAL; conditions outside 3, 4, 6, 7, 8 and
// targets outside the hands are dropped; a command before SET_CURR_PLAYER belongs to no hand.
TEST_CASE("ADD_GOAL and ADD_LOST_GOAL keep the goals Remake keeps", "[game][mission]") {
    const auto result = loadMission(flatMap(), "!ADD_GOAL 3 1 0 1 !SET_CURR_PLAYER 2 !ADD_GOAL 3 1 0 1 "
                                               "!ADD_GOAL 4 0 7 1 !ADD_LOST_GOAL 6 1 7 2 !ADD_GOAL 1 1 0 1 "
                                               "!ADD_GOAL 5 1 0 1 !ADD_GOAL 9 1 0 1 !ADD_GOAL 7 1 0 27 "
                                               "!ADD_GOAL 8 1 0 -1 !ADD_LOST_GOAL 7 1 0 2 !ADD_GOAL 8");
    using kr::content::MissionGoal;
    using kr::content::MissionGoalKind;
    REQUIRE(result.map.has_value());
    CHECK(
        result.map->goals ==
        std::vector<MissionGoal>{{.hand = 2, .kind = MissionGoalKind::Victory, .condition = 3, .target = 1},
                                 {.hand = 2, .kind = MissionGoalKind::Survive, .condition = 6, .target = 2},
                                 {.hand = 2, .kind = MissionGoalKind::Survive, .condition = 7, .target = 2}});
}
// BLOCK_UNIT takes a SET_GROUP unit id and BLOCK_TRADE a ware id. Flag 1 on the militia locks its town
// hall hire on top of the unit; animals, ids out of range and commands without a player are ignored.
TEST_CASE("Unit and trade lock commands set the current player's locks", "[game][mission]") {
    // The script ids are resolved through the unit data.
    const auto* data = kr::content::testing::scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    const kr::content::MissionTerrainRules rules{
        objectRules(), kindTable(), tileDefinitions(), mapElements(),
        houseTypes(),  {},          nullptr,           &data->sim.unitDefinitions};
    const auto result = loadOriginalMap(flatMap(), transitions(),
                                        script("!BLOCK_TRADE 7 !SET_CURR_PLAYER 1 !BLOCK_UNIT 14 1 "
                                               "!BLOCK_UNIT 24 !BLOCK_UNIT 30 !BLOCK_UNIT 99 "
                                               "!BLOCK_TRADE 27 !BLOCK_TRADE 28"),
                                        rules);
    INFO(result.error);
    REQUIRE(result.ok());
    using kr::content::MissionTradeLock;
    using kr::content::MissionUnitLock;
    REQUIRE(result.map.has_value());
    CHECK(result.map->unitLocks == std::vector<MissionUnitLock>{{.hand = 1, .type = 14},
                                                                {.hand = 1, .type = 14, .townHall = true},
                                                                {.hand = 1, .type = 24}});
    CHECK(result.map->tradeLocks == std::vector<MissionTradeLock>{{.hand = 1, .ware = 27}});
}

// BLOCK_HOUSE / RELEASE_HOUSE / RELEASE_ALL_HOUSES take the house script id of SET_HOUSE; only the Store is
// unlocked at the start (house_types.hpp releasedBy). An id out of range, 26 (no type) and a command before
// SET_CURR_PLAYER are ignored.
TEST_CASE("House lock commands set the current player's lock modes", "[game][mission]") {
    const auto result = loadMission(flatMap(), "!BLOCK_HOUSE 11 !RELEASE_HOUSE 13 !SET_CURR_PLAYER 0 "
                                               "!BLOCK_HOUSE 11 !RELEASE_HOUSE 13 !RELEASE_HOUSE 0 "
                                               "!SET_CURR_PLAYER 1 !RELEASE_ALL_HOUSES !BLOCK_HOUSE 13 "
                                               "!SET_CURR_PLAYER 2 !RELEASE_HOUSE 26 !RELEASE_HOUSE 30 "
                                               "!RELEASE_HOUSE 27 !RELEASE_HOUSE");
    using kr::content::MissionHouseLock;
    using kr::sim::HouseLock;
    CHECK(result.map->houseLocks.size() == 6);
    CHECK(result.map->houseLocks[0] == MissionHouseLock{.hand = 0, .type = 11, .mode = HouseLock::Blocked});
    CHECK(result.map->houseLocks[3] == MissionHouseLock{.hand = 1, .mode = HouseLock::Granted, .all = true});

    kr::sim::World world(result.map->terrain, 1, houseTypes());
    CHECK(kr::content::populateWorld(world, *result.map) == kr::content::PopulateFailures{});
    constexpr std::uint8_t kSawmill = 0;
    constexpr std::uint8_t kStore = 11;
    constexpr std::uint8_t kSchool = 13;
    constexpr std::uint8_t kInn = 26; // script id 27
    CHECK_FALSE(world.houseUnlocked(0, kStore));
    CHECK(world.houseUnlocked(0, kSchool));
    CHECK(world.houseUnlocked(0, kSawmill));
    CHECK(world.houseUnlocked(1, kStore));
    CHECK(world.houseUnlocked(1, kInn));
    CHECK_FALSE(world.houseUnlocked(1, kSchool)); // the later BLOCK_HOUSE beats RELEASE_ALL_HOUSES
    CHECK(world.houseUnlocked(2, kInn));
    CHECK_FALSE(world.houseUnlocked(2, kSchool));
    CHECK_FALSE(world.houseUnlocked(2, kSawmill));
    CHECK(world.houseUnlocked(3, kStore)); // untouched
    CHECK_FALSE(world.houseUnlocked(3, kSchool));
}

TEST_CASE("Mission fields set the base tile, the crop object and drop layers and rotation",
          "[game][mission]") {
    kr::data::MapFile map = flatMap();
    map.tiles[0].object = 59;  // tile (0, 0): ripe corn object -> stage 5 whatever the script says
    map.tiles[0].rotation = 2; // dropped by the field
    map.tiles[1].object = 5;   // tile (1, 0): kept by SET_FIELD (stage 0)
    map.tiles[2].object = 58;  // tile (2, 0): STAGED on a corn object still takes the object's stage (4)
    map.tiles[3].object = 56;  // tile (3, 0): wine object -> wine stage 2
    const auto result = loadMission(map, "!SET_CURR_PLAYER 0 !SET_FIELD 0 0 !SET_FIELD 1 0 "
                                         "!SET_FIELD_STAGED 2 0 1 !SET_WINEFIELD_STAGED 3 0 0 "
                                         "!SET_FIELD_STAGED 0 1 2 !SET_WINEFIELD_STAGED 1 1 3 "
                                         "!SET_FIELD_STAGED 2 1 9 !SET_FIELD 5 5");
    const kr::sim::Terrain& terrain = result.map->terrain;
    CHECK(lookAt(result, 0, 0).baseTile == 60);
    CHECK(lookAt(result, 0, 0).rotation == 0);
    CHECK(terrain.objectAt(0, 0) == 59);
    CHECK(lookAt(result, 1, 0).baseTile == 62);
    CHECK(terrain.objectAt(1, 0) == 5);
    CHECK(lookAt(result, 2, 0).baseTile == 60);
    CHECK(terrain.objectAt(2, 0) == 58);
    CHECK(lookAt(result, 3, 0).baseTile == 55);
    CHECK(terrain.objectAt(3, 0) == 56);
    CHECK(lookAt(result, 0, 1).baseTile == 59);
    CHECK(terrain.objectAt(0, 1) == kr::sim::Terrain::kNoObject);
    CHECK(lookAt(result, 1, 1).baseTile == 55);
    CHECK(terrain.objectAt(1, 1) == 57);
    CHECK(lookAt(result, 2, 1).baseTile == 0); // stage 9 does not exist: nothing visible changes
    CHECK(lookAt(result, 0, 0).layers == std::array<kr::data::TileLayerLook, 3>{});
    CHECK(result.mission.fields == 7); // (5, 5) is a vertex record without a tile
    // The synthetic tiles have no passability flags, so every tile gets an empty, layer-free override.
    CHECK(
        std::ranges::all_of(terrain.tileBases(), [](std::uint8_t b) { return b == kr::sim::kTileBaseSet; }));
    CHECK(loadOriginalMap(map, transitions()).map->terrain.tileBaseAt(0, 0) == kr::sim::kTileBaseNone);
}

TEST_CASE("Mission fields become field registry entries; a later command wins, a road removes one",
          "[game][mission]") {
    using kr::content::MissionField;
    using kr::sim::FieldKind;
    const auto result = loadMission(flatMap(), "!SET_CURR_PLAYER 0 !SET_FIELD_STAGED 4 0 2 "
                                               "!SET_WINEFIELD_STAGED 3 0 1 !SET_FIELD 1 0 "
                                               "!SET_FIELD_STAGED 1 0 2 !SET_FIELD 6 0 !SET_STREET 6 0");
    const std::vector<MissionField> expected{{.tile = {1, 0}, .kind = FieldKind::Corn, .stage = 2},
                                             {.tile = {3, 0}, .kind = FieldKind::Wine, .stage = 1},
                                             {.tile = {4, 0}, .kind = FieldKind::Corn, .stage = 2}};
    CHECK(result.map->fields == expected);

    kr::sim::World world(result.map->terrain, 1, {}, {}, {}, {}, {}, objectRules().fields);
    CHECK(kr::content::populateWorld(world, *result.map) == kr::content::PopulateFailures{});
    REQUIRE(world.fields().size() == expected.size());
    for (const MissionField& field : expected) {
        const auto entry = world.fieldAt(field.tile);
        REQUIRE(entry.has_value());
        CHECK(entry->kind == field.kind);
        const auto& stages =
            field.kind == FieldKind::Corn ? objectRules().fields.corn : objectRules().fields.wine;
        CHECK(kr::data::fieldStageIndex(stages, entry->age, entry->stubble) == std::size_t{field.stage});
    }
}

TEST_CASE("A mission field's age is drawn within its stage from the seed and the tile (economy-g3 F5)",
          "[game][mission]") {
    using kr::sim::FieldEntry;
    using kr::sim::FieldKind;
    struct Range {
        FieldKind kind;
        std::uint8_t stage;
        std::uint8_t low; // both ends inclusive
        std::uint8_t high;
    };
    // economy-g3-production.md F5; corn stage 6 is stubble at age 0.
    constexpr std::array ranges{Range{FieldKind::Corn, 0, 0, 0},    Range{FieldKind::Corn, 1, 1, 3},
                                Range{FieldKind::Corn, 2, 7, 8},    Range{FieldKind::Corn, 3, 11, 15},
                                Range{FieldKind::Corn, 4, 22, 26},  Range{FieldKind::Corn, 5, 255, 255},
                                Range{FieldKind::Corn, 6, 0, 0},    Range{FieldKind::Wine, 0, 1, 3},
                                Range{FieldKind::Wine, 1, 8, 8},    Range{FieldKind::Wine, 2, 17, 20},
                                Range{FieldKind::Wine, 3, 255, 255}};
    constexpr std::int32_t kSide = 16; // 256 tiles: every value of a draw below 5 shows up
    const auto fields = [](std::uint64_t seed, FieldKind kind, std::uint8_t stage) {
        kr::sim::Terrain terrain(kSide, kSide);
        for (std::int32_t y = 0; kind == FieldKind::Wine && y < kSide; ++y) {
            for (std::int32_t x = 0; x < kSide; ++x) {
                terrain.setTileObject(x, y, 54); // a wine field needs a crop object already
            }
        }
        kr::sim::World world(std::move(terrain), seed, {}, {}, {}, {}, {}, objectRules().fields);
        for (std::int32_t y = 0; y < kSide; ++y) {
            for (std::int32_t x = 0; x < kSide; ++x) {
                REQUIRE(world.insertMissionField({x, y}, kind, stage));
            }
        }
        return std::vector<FieldEntry>(world.fields().begin(), world.fields().end());
    };
    for (const Range& range : ranges) {
        INFO("kind " << static_cast<int>(range.kind) << " stage " << int{range.stage});
        const std::vector<FieldEntry> entries = fields(1, range.kind, range.stage);
        const auto [low, high] = std::ranges::minmax(entries, {}, &FieldEntry::age);
        CHECK(low.age == range.low);
        CHECK(high.age == range.high);
        const bool stubble = range.kind == FieldKind::Corn && range.stage == 6;
        CHECK(std::ranges::all_of(entries, [stubble](const FieldEntry& e) { return e.stubble == stubble; }));
    }
    CHECK(fields(1, FieldKind::Corn, 3) == fields(1, FieldKind::Corn, 3));
    CHECK(fields(1, FieldKind::Corn, 3) != fields(2, FieldKind::Corn, 3));
}

namespace {

    kr::sim::KindFlags tileFlags(const kr::data::TileDefinition& tile) {
        return static_cast<kr::sim::KindFlags>(
            (tile.walkable ? kr::sim::kKindWalkable : 0U) | (tile.water ? kr::sim::kKindWater : 0U) |
            (tile.sand ? kr::sim::kKindSand : 0U) | (tile.soil ? kr::sim::kKindSoil : 0U) |
            (tile.roadable ? kr::sim::kKindRoadable : 0U));
    }

    struct ScaleComparison {
        std::array<std::size_t, kr::sim::kPassabilityCount> flags{}; // tiles whose flag differs
        std::array<std::size_t, kr::sim::kPassabilityCount> areas{}; // tiles whose WalkConnect id differs
        std::size_t unmapped = 0; // vertex heights scaleMapHeight never produces
    };

    // Passability of `terrain` in Terrain units against the same tiles in the Remake units its heights came
    // from (scaleMapHeight is one-to-one on 0..150).
    void compareScales(const kr::sim::Terrain& terrain, const kr::sim::PassabilityRules& rules,
                       ScaleComparison& comparison) {
        std::array<std::int32_t, 256> remakeOf{};
        remakeOf.fill(-1);
        for (std::int32_t h = 0; h <= 150; ++h) {
            remakeOf[scaleMapHeight(static_cast<std::uint8_t>(h))] = h;
        }
        kr::sim::Terrain remake = terrain;
        for (std::int32_t y = 0; y < terrain.vertexHeight(); ++y) {
            for (std::int32_t x = 0; x < terrain.vertexWidth(); ++x) {
                const std::int32_t h = remakeOf[terrain.heightAt(x, y)];
                if (h < 0) {
                    ++comparison.unmapped;
                }
                remake.setVertexHeight(x, y, static_cast<std::uint8_t>(std::max(h, 0)));
            }
        }
        kr::sim::PassabilityCache inTerrain;
        inTerrain.rebuild(terrain, rules, kr::sim::HeightScale::Terrain);
        kr::sim::PassabilityCache inRemake;
        inRemake.rebuild(remake, rules, kr::sim::HeightScale::Remake);
        for (std::int32_t y = 0; y < terrain.height(); ++y) {
            for (std::int32_t x = 0; x < terrain.width(); ++x) {
                for (std::size_t p = 0; p < kr::sim::kPassabilityCount; ++p) {
                    const auto passability = static_cast<kr::sim::Passability>(p);
                    if (inTerrain.passable(x, y, passability) != inRemake.passable(x, y, passability)) {
                        ++comparison.flags[p];
                    }
                    if (inTerrain.walkConnectAt(x, y, passability) !=
                        inRemake.walkConnectAt(x, y, passability)) {
                        ++comparison.areas[p];
                    }
                }
            }
        }
    }

}

TEST_CASE("every KaM Remake campaign mission loads with its map", "[game][mission][kam][slow]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const fs::path defines = fs::path(kamDir) / "data" / "defines";
    const auto elements = kr::data::readMapElements(defines / "mapelem.dat");
    REQUIRE(elements.ok());
    const auto tiles = kr::data::readKamTiles(defines / "tiles.json", kindTable());
    INFO(tiles.error.toString());
    REQUIRE(tiles.ok());
    // Our field stages agree with KaM Remake's tile and object flags.
    for (const auto& stage : objectRules().fields.corn) {
        CHECK(tiles.tiles.at(stage.tile).corn);
        CHECK((stage.keepObject || stage.object == 255 || elements.elements[stage.object].wineOrCorn));
    }
    for (const auto& stage : objectRules().fields.wine) {
        CHECK(tiles.tiles.at(stage.tile).wine);
        CHECK(elements.elements[stage.object].wineOrCorn);
    }
    const kr::content::MissionTerrainRules rules{objectRules(),     kindTable(),  tiles.tiles,
                                                 elements.elements, houseTypes(), {},
                                                 nullptr,           nullptr,      &depositTable()};

    const kr::sim::PassabilityRules passabilityRules(kindTable(), elements.elements);
    std::size_t baseMismatches = 0;
    std::size_t depositMismatches = 0; // economy-g3-production.md D1: deposits only on unlayered tiles
    std::ptrdiff_t depositTiles = 0;
    ScaleComparison scales;
    std::size_t loaded = 0;
    std::size_t roads = 0;
    std::size_t fields = 0;
    std::ptrdiff_t oreTiles = 0;
    bool openedTypes = false; // some hand has a type besides the Store unlocked: the lock commands parse
    std::string tsk01;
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
            continue; // no ADDN: the map itself does not load yet
        }
        const auto result = loadOriginalMap(map.file, transitions(), mission.script, rules);
        INFO(result.error);
        REQUIRE(result.ok());
        CHECK(kr::render::terrainLookFits(result.map->look, result.map->terrain.view()));
        const kr::sim::Terrain& terrain = result.map->terrain;
        for (std::int32_t y = 0; y < terrain.height(); ++y) {
            for (std::int32_t x = 0; x < terrain.width(); ++x) {
                const auto& look = result.map->look.looks[terrain.tileIndex(x, y)];
                const kr::sim::TileBase expected{look.layers[0].kind != 0,
                                                 tileFlags(tiles.tiles.at(look.baseTile))};
                if (kr::sim::decodeTileBase(terrain.tileBaseAt(x, y)) != expected) {
                    ++baseMismatches;
                }
                // A resource amount on an unlayered tile is a deposit of that resource; any deposit is
                // its tile's table entry.
                const bool layered = look.layers[0].kind != 0;
                const auto deposit = kr::sim::decodeDeposit(terrain.depositAt(x, y));
                const auto resource = resourceOf(tiles.tiles.at(look.baseTile));
                if ((!layered && resource && (!deposit || deposit->resource != *resource)) ||
                    (deposit && (layered || depositTable().fromTile(look.baseTile) != deposit))) {
                    ++depositMismatches;
                }
            }
        }
        compareScales(terrain, passabilityRules, scales);
        oreTiles += std::ranges::count_if(terrain.mineSites(), [](std::uint8_t site) { return site != 0; });
        const std::ptrdiff_t mapDeposits =
            std::ranges::count_if(terrain.deposits(), [](std::uint8_t raw) { return raw != 0; });
        depositTiles += mapDeposits;
        kr::sim::World lockWorld(terrain, 1, houseTypes());
        for (const auto& lock : result.map->houseLocks) { // populateWorld's lock step, without its houses
            if (lock.all) {
                lockWorld.releaseAllHouses(lock.hand);
            } else {
                lockWorld.setHouseLock(lock.hand, lock.type, lock.mode);
            }
        }
        for (std::uint8_t hand = 0; hand < kr::sim::kMaxPlayers && !openedTypes; ++hand) {
            for (std::uint8_t type = 0; type < houseTypes().types.size(); ++type) {
                openedTypes = openedTypes || (type != 11 && lockWorld.houseUnlocked(hand, type));
            }
        }
        ++loaded;
        roads += result.mission.roads;
        fields += result.mission.fields;
        if (entry.path().stem() == "TSK01") {
            const auto& overlays = result.map->terrain.overlays();
            tsk01 = "TSK01: " + std::to_string(result.mission.roads) + " road commands, " +
                    std::to_string(std::ranges::count(overlays, std::uint8_t{5})) + " road tiles, " +
                    std::to_string(result.mission.fields) + " fields, " + std::to_string(mapDeposits) +
                    " deposit tiles";
        }
    }
    CHECK(loaded > 0);
    CHECK(roads > 0);
    CHECK(fields > 0);
    CHECK(oreTiles > 0);
    CHECK(depositTiles > 0);
    CHECK(openedTypes);
    WARN(std::to_string(loaded) + " missions loaded: " + std::to_string(roads) + " road tiles, " +
         std::to_string(fields) + " fields, " + std::to_string(depositTiles) + " deposit tiles. " + tsk01);
    // Every tile's base override is its tile id's; Terrain heights judge every tile as the Remake's do.
    CHECK(baseMismatches == 0);
    CHECK(depositMismatches == 0);
    CHECK(scales.unmapped == 0);
    CHECK(scales.flags == std::array<std::size_t, kr::sim::kPassabilityCount>{});
    CHECK(scales.areas == std::array<std::size_t, kr::sim::kPassabilityCount>{});
}

TEST_CASE("loadMapFile starts TSK01 with the mission next to it", "[game][mission][kam]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const fs::path defines = fs::path(kamDir) / "data" / "defines";
    const auto elements = kr::data::readMapElements(defines / "mapelem.dat");
    REQUIRE(elements.ok());
    const auto tiles = kr::data::readKamTiles(defines / "tiles.json", kindTable());
    REQUIRE(tiles.ok());
    const kr::content::MissionTerrainRules rules{objectRules(), kindTable(), tiles.tiles, elements.elements,
                                                 houseTypes(),  {},          nullptr,     nullptr};
    const fs::path mapPath = fs::path(kamDir) / "Campaigns" / "The Shattered Kingdom" / "TSK01" / "TSK01.map";
    const auto roadTiles = [](const kr::content::OriginalMapResult& result) {
        return std::ranges::count(result.map->terrain.overlays(),
                                  static_cast<std::uint8_t>(kr::sim::TileOverlay::Road));
    };

    std::string note;
    const auto withMission = kr::content::loadMapFile(mapPath, transitions(), &rules, note);
    INFO(withMission.error);
    REQUIRE(withMission.ok());
    CHECK(note.empty());
    CHECK(withMission.mission.roads > 0);
    CHECK(roadTiles(withMission) > 0);

    const auto withoutRules = kr::content::loadMapFile(mapPath, transitions(), nullptr, note);
    REQUIRE(withoutRules.ok());
    CHECK_FALSE(note.empty());
    CHECK(roadTiles(withoutRules) < roadTiles(withMission));

    // The same map alone, without its .dat.
    const fs::path alone = fs::temp_directory_path() / "kr_original_map_test" / "TSK01.map";
    fs::create_directories(alone.parent_path());
    fs::copy_file(mapPath, alone, fs::copy_options::overwrite_existing);
    const auto withoutMission = kr::content::loadMapFile(alone, transitions(), &rules, note);
    fs::remove_all(alone.parent_path());
    REQUIRE(withoutMission.ok());
    CHECK(note.find("no mission script") != std::string::npos);
    CHECK(roadTiles(withoutMission) < roadTiles(withMission));
}

TEST_CASE("TSK01's ADD_WARE_TO_LAST fills the first storehouse and leaves the barracks empty",
          "[game][mission][kam]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const fs::path defines = fs::path(kamDir) / "data" / "defines";
    const auto elements = kr::data::readMapElements(defines / "mapelem.dat");
    REQUIRE(elements.ok());
    const auto tiles = kr::data::readKamTiles(defines / "tiles.json", kindTable());
    REQUIRE(tiles.ok());
    const kr::content::MissionTerrainRules rules{objectRules(), kindTable(), tiles.tiles, elements.elements,
                                                 houseTypes(),  {},          nullptr,     nullptr};
    const fs::path mapPath = fs::path(kamDir) / "Campaigns" / "The Shattered Kingdom" / "TSK01" / "TSK01.map";
    std::string note;
    const auto result = kr::content::loadMapFile(mapPath, transitions(), &rules, note);
    REQUIRE(result.ok());

    // TSK01.dat: !SET_HOUSE 11 63 70 (a storehouse) then !ADD_WARE_TO_LAST 1 500, 2 50, 7 750, 8 70, ...
    const auto store = houseTypes().typeOfScriptId(11);
    REQUIRE(store.has_value());
    const auto first = std::ranges::find_if(result.map->houses, [&](const kr::content::MissionHouse& house) {
        return house.type == *store && house.x == 63 && house.y == 70;
    });
    REQUIRE(first != result.map->houses.end());
    CHECK(first->stock[1] == 500);
    CHECK(first->stock[2] == 50);
    CHECK(first->stock[7] == 750);

    // This test's rules carry no ware table, so no ware counts as arms and the barracks stays empty.
    for (const auto& house : result.map->houses) {
        if (house.type != *store) {
            CHECK(std::ranges::all_of(house.stock, [](std::uint16_t n) { return n == 0; }));
        }
    }
}

TEST_CASE("TSK20's storehouse gets its starting stone through ADD_WARE", "[game][mission][kam]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const fs::path defines = fs::path(kamDir) / "data" / "defines";
    const auto elements = kr::data::readMapElements(defines / "mapelem.dat");
    REQUIRE(elements.ok());
    const auto tiles = kr::data::readKamTiles(defines / "tiles.json", kindTable());
    REQUIRE(tiles.ok());
    const kr::content::MissionTerrainRules rules{objectRules(), kindTable(), tiles.tiles, elements.elements,
                                                 houseTypes(),  {},          nullptr,     nullptr};
    const fs::path mapPath = fs::path(kamDir) / "Campaigns" / "The Shattered Kingdom" / "TSK20" / "TSK20.map";
    std::string note;
    const auto result = kr::content::loadMapFile(mapPath, transitions(), &rules, note);
    REQUIRE(result.ok());

    // TSK20.dat: !SET_HOUSE 11 45 147 then !ADD_WARE 1 3999, 2 70, 7 100, ...
    const auto store = houseTypes().typeOfScriptId(11);
    REQUIRE(store.has_value());
    const auto first = std::ranges::find_if(result.map->houses, [&](const kr::content::MissionHouse& house) {
        return house.type == *store && house.x == 45 && house.y == 147;
    });
    REQUIRE(first != result.map->houses.end());
    CHECK(first->stock[1] == 3999);
    CHECK(first->stock[2] == 70);
}