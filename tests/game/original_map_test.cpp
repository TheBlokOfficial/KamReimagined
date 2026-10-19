#include <kr/data/map_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/terrain_transitions.hpp>
#include <kr/game/original_map.hpp>
#include <kr/sim/terrain_kind.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

using kr::game::loadOriginalMap;
using kr::game::scaleMapHeight;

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

    const kr::render::SavedTerrainLook& look = result.map->look;
    REQUIRE(look.looks.size() == 6);
    CHECK(look.kindSnapshot == std::vector<std::uint8_t>(terrain.kinds().begin(), terrain.kinds().end()));
    CHECK(look.fits(terrain.view()));
    // Tile (1, 2) comes from vertex record (1, 2) = record 7.
    CHECK(look.looks[2 * 2 + 1].baseTile == 7);
    CHECK(look.looks[2 * 2 + 1].rotation == 3);

    // No object on any record of the synthetic map.
    CHECK(std::ranges::all_of(terrain.objects(),
                              [](std::uint8_t id) { return id == kr::sim::Terrain::kNoObject; }));

    // The simulation runs on it.
    kr::sim::World world(std::move(result.map->terrain));
    world.tick();
    CHECK(world.terrainView().width == 2);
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
        CHECK(result.map->look.fits(terrain.view()));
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
