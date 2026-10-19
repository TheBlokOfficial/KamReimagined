#include <kr/render/terrain_renderer.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::render::TerrainCamera;
using kr::render::terrainOrigin;
using kr::render::TileRect;
using kr::render::Viewport;
using kr::render::visibleTiles;

TEST_CASE("terrainOrigin centres the camera point", "[render][camera]") {
    const auto origin = terrainOrigin({10.0F, 5.0F, 32.0F}, {640, 480});
    CHECK(origin.x == 320.0F - 320.0F);
    CHECK(origin.y == 240.0F - 160.0F);
    const auto zoomed = terrainOrigin({1.0F, 1.0F, 64.0F}, {100, 100});
    CHECK(zoomed.x == 50.0F - 64.0F);
    CHECK(zoomed.y == 50.0F - 64.0F);
}

TEST_CASE("terrainOrigin snaps to whole pixels at every scale", "[render][camera]") {
    // 0.3 tiles = 9.6 texels.
    const auto snapped = terrainOrigin({0.3F, 0.3F, 32.0F}, {100, 100});
    CHECK(snapped.x == 40.0F);
    CHECK(snapped.y == 40.0F);
    const auto zoomed = terrainOrigin({0.3F, 0.0F, 64.0F}, {100, 100}); // 50 - 19.2
    CHECK(zoomed.x == 31.0F);
    CHECK(zoomed.y == 50.0F);
    const auto fractional = terrainOrigin({0.25F, 0.3F, 50.0F}, {100, 100}); // 50 - 12.5, 50 - 15
    CHECK(fractional.x == 38.0F);
    CHECK(fractional.y == 35.0F);
}

TEST_CASE("TerrainCamera::texelScale is screen pixels per tileset texel", "[render][camera]") {
    STATIC_CHECK(TerrainCamera{0.0F, 0.0F, 64.0F}.texelScale() == 2.0F);
    STATIC_CHECK(TerrainCamera{0.0F, 0.0F, 40.0F}.texelScale() == 1.25F);
}

TEST_CASE("visibleTiles covers the viewport plus the height lift", "[render][camera]") {
    // 320 x 320 px at 32 px per tile = 10 x 10 tiles, centred on (20, 20).
    const TileRect rect = visibleTiles({20.0F, 20.0F, 32.0F}, {320, 320}, 128, 128);
    CHECK(rect == TileRect{15, 15, 25, 30}); // 5 extra rows: height 255 lifts a vertex 4.5 tiles
    // At 40 px per tile the same viewport is 8 x 8 tiles.
    CHECK(visibleTiles({20.0F, 20.0F, 40.0F}, {320, 320}, 128, 128) == TileRect{16, 16, 24, 29});
}

TEST_CASE("visibleTiles clips to the map", "[render][camera]") {
    CHECK(visibleTiles({0.0F, 0.0F, 32.0F}, {320, 320}, 8, 8) == TileRect{0, 0, 5, 8});
    CHECK(visibleTiles({-100.0F, 0.0F, 32.0F}, {320, 320}, 8, 8).empty());
    CHECK(visibleTiles({4.0F, 4.0F, 0.0F}, {320, 320}, 8, 8).empty());
    CHECK(visibleTiles({4.0F, 4.0F, 32.0F}, {0, 320}, 8, 8).empty());
}
