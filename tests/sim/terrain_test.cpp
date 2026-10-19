#include <kr/core/state_hasher.hpp>
#include <kr/sim/terrain.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>

using kr::core::StateHasher;
using kr::sim::Terrain;

namespace {

    std::uint64_t terrainHash(const Terrain& terrain) {
        StateHasher hasher;
        terrain.hashState(hasher);
        return hasher.value();
    }

}

TEST_CASE("New terrain has no objects on any tile", "[sim][terrain][objects]") {
    const Terrain terrain(5, 3);
    REQUIRE(terrain.objects().size() == std::size_t{5 * 3});
    CHECK(std::ranges::all_of(terrain.objects(), [](std::uint8_t id) { return id == Terrain::kNoObject; }));
    CHECK(terrain.objectAt(4, 2) == Terrain::kNoObject);
}

TEST_CASE("Tile objects are stored per tile, row-major, and shown in the view", "[sim][terrain][objects]") {
    Terrain terrain(5, 3);
    terrain.setTileObject(0, 0, 0);
    terrain.setTileObject(4, 1, 88);
    terrain.setTileObject(3, 2, 254);
    CHECK(terrain.objectAt(0, 0) == 0);
    CHECK(terrain.objectAt(4, 1) == 88);
    CHECK(terrain.objectAt(1, 0) == Terrain::kNoObject);
    CHECK(terrain.tileIndex(4, 1) == std::size_t{1 * 5 + 4});

    const kr::sim::TerrainView view = terrain.view();
    REQUIRE(view.objects.size() == std::size_t{15});
    CHECK(view.tileIndex(3, 2) == std::size_t{13});
    CHECK(view.objects[view.tileIndex(4, 1)] == 88);
    CHECK(view.objects[view.tileIndex(3, 2)] == 254);

    terrain.setTileObject(4, 1, Terrain::kNoObject);
    CHECK(terrain.objectAt(4, 1) == Terrain::kNoObject);
}

TEST_CASE("Tile objects are part of the terrain state hash", "[sim][terrain][objects]") {
    const Terrain plain(4, 4);
    Terrain withObject(4, 4);
    withObject.setTileObject(2, 3, 61);
    CHECK(terrainHash(plain) != terrainHash(withObject));
    withObject.setTileObject(2, 3, Terrain::kNoObject);
    CHECK(terrainHash(plain) == terrainHash(withObject));
}

TEST_CASE("Tile overlays start as None, are stored per tile and shown in the view",
          "[sim][terrain][overlay]") {
    Terrain terrain(5, 3);
    REQUIRE(terrain.overlays().size() == std::size_t{15});
    CHECK(terrain.overlayAt(4, 2) == kr::sim::TileOverlay::None);
    terrain.setTileOverlay(4, 1, kr::sim::TileOverlay::Road);
    terrain.setTileOverlay(0, 2, kr::sim::TileOverlay::Dig3);
    CHECK(terrain.overlayAt(4, 1) == kr::sim::TileOverlay::Road);
    CHECK(terrain.overlayAt(0, 2) == kr::sim::TileOverlay::Dig3);
    const kr::sim::TerrainView view = terrain.view();
    CHECK(view.overlays[view.tileIndex(4, 1)] == 5); // the .map overlay byte value
    CHECK(view.overlays[view.tileIndex(0, 2)] == 3);
}

TEST_CASE("Tile overlays are part of the terrain state hash", "[sim][terrain][overlay]") {
    const Terrain plain(4, 4);
    Terrain withRoad(4, 4);
    withRoad.setTileOverlay(1, 2, kr::sim::TileOverlay::Road);
    CHECK(terrainHash(plain) != terrainHash(withRoad));
    withRoad.setTileOverlay(1, 2, kr::sim::TileOverlay::None);
    CHECK(terrainHash(plain) == terrainHash(withRoad));
}
