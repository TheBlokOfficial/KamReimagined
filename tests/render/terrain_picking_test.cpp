#include <kr/render/terrain_picking.hpp>
#include <kr/sim/terrain.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>

using kr::render::kPickUnitsPerTile;
using kr::render::PickPoint;
using kr::render::pickTerrain;
using kr::render::projectVertex;
using kr::render::screenToPickPoint;
using kr::render::TerrainPick;
using kr::sim::Terrain;

namespace {

    constexpr std::int64_t kTile = kPickUnitsPerTile;

    // Centre of tile (x, y) as drawn on flat ground.
    constexpr PickPoint flatTileCentre(std::int64_t x, std::int64_t y) {
        return {x * kTile + kTile / 2, y * kTile + kTile / 2};
    }

}

TEST_CASE("projectVertex lifts a vertex by 0.96 texels per height step", "[render][picking]") {
    CHECK(projectVertex(2, 3, 0) == PickPoint{6400, 9600});
    CHECK(projectVertex(2, 3, 100) == PickPoint{6400, 9600 - 9600}); // height 100 = 3 tiles up
}

TEST_CASE("screenToPickPoint inverts the shader's origin + texel * zoom", "[render][picking]") {
    // Centre (10, 5) at zoom 2 in 640 x 480: origin (-320, -80).
    const PickPoint point = screenToPickPoint({10.0F, 5.0F, 2.0F}, {640, 480}, {0.5F, 0.5F});
    CHECK(point == PickPoint{16025, 4025});
}

TEST_CASE("pickTerrain on flat ground finds the tile and the nearest corner", "[render][picking]") {
    const Terrain terrain(8, 8);
    CHECK(pickTerrain(terrain.view(), flatTileCentre(3, 2)) == TerrainPick{3, 2, 3, 2});
    CHECK(pickTerrain(terrain.view(), {3 * kTile + 2000, 2 * kTile + 300}) == TerrainPick{3, 2, 4, 2});
    CHECK(pickTerrain(terrain.view(), {3 * kTile + 2000, 2 * kTile + 2900}) == TerrainPick{3, 2, 4, 3});
    CHECK(pickTerrain(terrain.view(), {3 * kTile + 100, 2 * kTile + 3000}) == TerrainPick{3, 2, 3, 3});
    // Shared corner: the tile drawn last (lower row, then right column) wins.
    CHECK(pickTerrain(terrain.view(), {3 * kTile, 2 * kTile}) == TerrainPick{3, 2, 3, 2});
    CHECK(pickTerrain(terrain.view(), {kTile, 1}) == TerrainPick{1, 0, 1, 0});
}

TEST_CASE("pickTerrain finds nothing off the map", "[render][picking]") {
    const Terrain terrain(8, 8);
    CHECK_FALSE(pickTerrain(terrain.view(), {-1, 100}).has_value());
    CHECK_FALSE(pickTerrain(terrain.view(), {8 * kTile + 1, 100}).has_value());
    CHECK_FALSE(pickTerrain(terrain.view(), {100, 8 * kTile + 10}).has_value());
    CHECK_FALSE(pickTerrain(terrain.view(), {100, -1}).has_value());
}

TEST_CASE("pickTerrain follows a raised vertex", "[render][picking]") {
    Terrain terrain(8, 8);
    terrain.setVertexHeight(4, 4, 50); // drawn 4800 units (1.5 tiles) higher, at (12800, 8000)
    // Above the vertex's flat position: on the column border the peak's right flank (tile 4, 4) is drawn
    // last, just left of it the left flank (tile 3, 4).
    CHECK(pickTerrain(terrain.view(), {12800, 8800}) == TerrainPick{4, 4, 4, 4});
    CHECK(pickTerrain(terrain.view(), {12799, 8800}) == TerrainPick{3, 4, 4, 4});
    // Above the drawn peak only the flat row 2 remains.
    CHECK(pickTerrain(terrain.view(), {12800, 7900}) == TerrainPick{4, 2, 4, 2});
}

TEST_CASE("pickTerrain lets a tall ridge hide the tiles behind it", "[render][picking]") {
    Terrain terrain(8, 10);
    for (std::int32_t x = 0; x <= 8; ++x) {
        terrain.setVertexHeight(x, 6, 100); // vertex row 6 drawn where flat row 3 is
    }
    // Flat rows 3 and 4 lie behind the ridge's front face (tile row 6).
    CHECK(pickTerrain(terrain.view(), {2 * kTile + 1500, 3 * kTile + 1600}) == TerrainPick{2, 6, 2, 6});
    for (std::int64_t y = 3 * kTile; y < 5 * kTile; y += 400) {
        const auto pick = pickTerrain(terrain.view(), {2 * kTile + 1500, y});
        REQUIRE(pick.has_value());
        CHECK(pick->tileY == 6);
    }
    // In front of the ridge and above its crest the flat tiles show.
    CHECK(pickTerrain(terrain.view(), flatTileCentre(2, 7)) == TerrainPick{2, 7, 2, 7});
    CHECK(pickTerrain(terrain.view(), {2 * kTile + 1500, 3 * kTile - 100}) == TerrainPick{2, 2, 2, 3});
}

TEST_CASE("pickTerrain from a screen pixel", "[render][picking]") {
    const Terrain terrain(16, 16);
    // The viewport centre shows the camera point, here the corner of tile (10, 5).
    CHECK(pickTerrain(terrain.view(), {10.0F, 5.0F, 1.0F}, {640, 480}, {320.5F, 240.5F}) ==
          TerrainPick{10, 5, 10, 5});
    CHECK_FALSE(pickTerrain(terrain.view(), {10.0F, 5.0F, 0.0F}, {640, 480}, {320.5F, 240.5F}).has_value());
}
