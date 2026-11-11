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

TEST_CASE("A new corner kind clears the base override of the 4 tiles sharing the vertex", "[sim][terrain]") {
    Terrain terrain(4, 3);
    constexpr std::uint8_t kBase = kr::sim::kTileBaseSet | 0x01U;
    for (std::int32_t y = 0; y < 3; ++y) {
        for (std::int32_t x = 0; x < 4; ++x) {
            terrain.setTileBase(x, y, kBase);
            terrain.setMineSite(x, y, kr::sim::kMineSiteGold);
        }
    }
    const std::uint8_t coal = kr::sim::encodeDeposit({kr::data::DepositResource::Coal, 2, false});
    terrain.setDeposit(1, 1, coal);
    CHECK(terrain.view().tileBases.size() == std::size_t{12});
    terrain.setVertexKind(2, 1, kr::sim::TerrainKind::Grass); // same kind: nothing changes
    CHECK(std::ranges::all_of(terrain.tileBases(), [](std::uint8_t b) { return b == kBase; }));

    terrain.setVertexKind(2, 1, kr::sim::TerrainKind::Water);
    for (std::int32_t y = 0; y < 3; ++y) {
        for (std::int32_t x = 0; x < 4; ++x) {
            const bool shares = (x == 1 || x == 2) && (y == 0 || y == 1);
            CHECK(terrain.tileBaseAt(x, y) == (shares ? kr::sim::kTileBaseNone : kBase));
            CHECK(terrain.mineSiteAt(x, y) == (shares ? 0 : kr::sim::kMineSiteGold));
        }
    }
    CHECK(terrain.depositAt(1, 1) == coal); // the deposit stays (economy-g3-production.md D1)
    terrain.setVertexKind(0, 0, kr::sim::TerrainKind::Water); // map corner: one tile
    CHECK(terrain.tileBaseAt(0, 0) == kr::sim::kTileBaseNone);
    CHECK(terrain.tileBaseAt(0, 1) == kBase);
}