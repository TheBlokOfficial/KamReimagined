#include <kr/render/terrain_picking.hpp>
#include <kr/sim/terrain.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>

using kr::render::kPickUnitsPerHeight;
using kr::render::kPickUnitsPerTexel;
using kr::render::kPickUnitsPerTile;
using kr::render::PickPoint;
using kr::render::pickTerrain;
using kr::render::projectVertex;
using kr::render::screenToPickPoint;
using kr::render::TerrainPick;
using kr::sim::Terrain;

namespace {

    constexpr std::int64_t kTile = kPickUnitsPerTile; // 2720

    // Centre of tile (x, y) as drawn on flat ground.
    constexpr PickPoint flatTileCentre(std::int64_t x, std::int64_t y) {
        return {x * kTile + kTile / 2, y * kTile + kTile / 2};
    }

}

TEST_CASE("projectVertex lifts a vertex by 48 / 85 texels per height step", "[render][picking]") {
    STATIC_CHECK(kPickUnitsPerTexel == 85);
    STATIC_CHECK(kPickUnitsPerHeight == 48);
    CHECK(projectVertex(2, 3, 0) == PickPoint{5440, 8160});
    CHECK(projectVertex(2, 3, 170) == PickPoint{5440, 8160 - 8160});  // height 170 = 3 tiles up
    CHECK(projectVertex(2, 3, 255) == PickPoint{5440, 8160 - 12240}); // height 255 = 4.5 tiles up
}

TEST_CASE("screenToPickPoint inverts the shader's origin + texel * texelScale", "[render][picking]") {
    // Centre (10, 5) at 64 px per tile in 640 x 480: origin (-320, -80); (0.5, 0.5) is texel (160.25, 40.25).
    const PickPoint point = screenToPickPoint({10.0F, 5.0F, 64.0F}, {640, 480}, {0.5F, 0.5F});
    CHECK(point == PickPoint{13621, 3421});
    // 50 px per tile is 1.5625 px per texel: origin (-180, -10); (0.5, 0.5) is texel (115.52, 6.72).
    const PickPoint fractional = screenToPickPoint({10.0F, 5.0F, 50.0F}, {640, 480}, {0.5F, 0.5F});
    CHECK(fractional == PickPoint{9819, 571});
}

TEST_CASE("pickTerrain through the screen at a fractional scale", "[render][picking]") {
    // Centre (4, 4) at 50 px per tile in 640 x 480: origin (120, 40), so tile (2, 3) covers pixels
    // x 220..269 and y 190..239.
    const Terrain terrain(8, 8);
    const kr::render::TerrainCamera camera{4.0F, 4.0F, 50.0F};
    CHECK(pickTerrain(terrain.view(), camera, {640, 480}, {244.5F, 214.5F}) == TerrainPick{2, 3, 2, 3});
    CHECK(pickTerrain(terrain.view(), camera, {640, 480}, {269.5F, 191.5F}) == TerrainPick{2, 3, 3, 3});
    CHECK(pickTerrain(terrain.view(), camera, {640, 480}, {270.5F, 191.5F}) == TerrainPick{3, 3, 3, 3});
    CHECK(pickTerrain(terrain.view(), camera, {640, 480}, {220.5F, 239.5F}) == TerrainPick{2, 3, 2, 4});
}

TEST_CASE("pickTerrain on flat ground finds the tile and the nearest corner", "[render][picking]") {
    const Terrain terrain(8, 8);
    CHECK(pickTerrain(terrain.view(), flatTileCentre(3, 2)) == TerrainPick{3, 2, 3, 2});
    CHECK(pickTerrain(terrain.view(), {3 * kTile + 1700, 2 * kTile + 255}) == TerrainPick{3, 2, 4, 2});
    CHECK(pickTerrain(terrain.view(), {3 * kTile + 1700, 2 * kTile + 2465}) == TerrainPick{3, 2, 4, 3});
    CHECK(pickTerrain(terrain.view(), {3 * kTile + 85, 2 * kTile + 2550}) == TerrainPick{3, 2, 3, 3});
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
    terrain.setVertexHeight(4, 4, 85); // drawn 4080 units (1.5 tiles) higher, at (10880, 6800)
    // Above the vertex's flat position: on the column border the peak's right flank (tile 4, 4) is drawn
    // last, just left of it the left flank (tile 3, 4).
    CHECK(pickTerrain(terrain.view(), {10880, 7480}) == TerrainPick{4, 4, 4, 4});
    CHECK(pickTerrain(terrain.view(), {10879, 7480}) == TerrainPick{3, 4, 4, 4});
    // Above the drawn peak only the flat row 2 remains.
    CHECK(pickTerrain(terrain.view(), {10880, 6715}) == TerrainPick{4, 2, 4, 2});
}

TEST_CASE("pickTerrain splits a tile along the NW-SE diagonal", "[render][picking]") {
    Terrain terrain(8, 8);
    terrain.setVertexHeight(4, 4, 85); // SE of tile (3, 3), drawn at (10880, 6800)
    // Triangle NW-SE-SW of tile (3, 3) reaches above its flat top edge; split NE-SW, the tile would not
    // cover this point and the flat tile (3, 2) would show.
    CHECK(pickTerrain(terrain.view(), {9500, 7800}) == TerrainPick{3, 3, 3, 3});
}

TEST_CASE("pickTerrain hits a vertex at the top height 255", "[render][picking]") {
    Terrain terrain(8, 8);
    terrain.setVertexHeight(4, 6, Terrain::kMaxHeight); // 4.5 tiles up: drawn at flat (10880, 4080)
    CHECK(pickTerrain(terrain.view(), {10880, 4080 + 85}) == TerrainPick{4, 6, 4, 6});

    // Through the screen: centre (4, 3) at 64 px per tile in 640 x 480 has its origin at (64, 48), so the
    // shader draws the vertex at (64 + 128 * 2, 48 + (192 - 144) * 2) = (320, 144).
    const kr::render::TerrainCamera camera{4.0F, 3.0F, 64.0F};
    CHECK(pickTerrain(terrain.view(), camera, {640, 480}, {320.5F, 150.5F}) == TerrainPick{4, 6, 4, 6});
    // Just above the peak the flat ground far behind it shows.
    CHECK(pickTerrain(terrain.view(), camera, {640, 480}, {320.5F, 140.5F}) == TerrainPick{4, 1, 4, 1});
}

TEST_CASE("pickTerrain lets a tall ridge hide the tiles behind it", "[render][picking]") {
    Terrain terrain(8, 10);
    for (std::int32_t x = 0; x <= 8; ++x) {
        terrain.setVertexHeight(x, 6, 170); // vertex row 6 drawn where flat row 3 is
    }
    // Flat rows 3 and 4 lie behind the ridge's front face (tile row 6).
    CHECK(pickTerrain(terrain.view(), {2 * kTile + 1275, 3 * kTile + 1360}) == TerrainPick{2, 6, 2, 6});
    for (std::int64_t y = 3 * kTile; y < 5 * kTile; y += 340) {
        const auto pick = pickTerrain(terrain.view(), {2 * kTile + 1275, y});
        REQUIRE(pick.has_value());
        CHECK(pick->tileY == 6);
    }
    // In front of the ridge and above its crest the flat tiles show.
    CHECK(pickTerrain(terrain.view(), flatTileCentre(2, 7)) == TerrainPick{2, 7, 2, 7});
    CHECK(pickTerrain(terrain.view(), {2 * kTile + 1275, 3 * kTile - 85}) == TerrainPick{2, 2, 2, 3});
}

TEST_CASE("pickTerrain from a screen pixel", "[render][picking]") {
    const Terrain terrain(16, 16);
    // The viewport centre shows the camera point, here the corner of tile (10, 5).
    CHECK(pickTerrain(terrain.view(), {10.0F, 5.0F, 1}, {640, 480}, {320.5F, 240.5F}) ==
          TerrainPick{10, 5, 10, 5});
    CHECK_FALSE(pickTerrain(terrain.view(), {10.0F, 5.0F, 0}, {640, 480}, {320.5F, 240.5F}).has_value());
}
