#include <kr/render/terrain_renderer.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::render::TerrainCamera;
using kr::render::terrainOrigin;
using kr::render::TileRect;
using kr::render::Viewport;
using kr::render::visibleTiles;

TEST_CASE("terrainOrigin centres the camera point", "[render][camera]") {
    const auto origin = terrainOrigin({10.0F, 5.0F, 1.0F}, {640, 480});
    CHECK(origin.x == 320.0F - 320.0F);
    CHECK(origin.y == 240.0F - 160.0F);
    const auto zoomed = terrainOrigin({1.0F, 1.0F, 2.0F}, {100, 100});
    CHECK(zoomed.x == 50.0F - 64.0F);
    CHECK(zoomed.y == 50.0F - 64.0F);
}

TEST_CASE("terrainOrigin snaps to whole pixels only at integer zoom", "[render][camera]") {
    // 0.3 tiles = 9.6 texels.
    const auto snapped = terrainOrigin({0.3F, 0.3F, 1.0F}, {100, 100});
    CHECK(snapped.x == 40.0F);
    CHECK(snapped.y == 40.0F);
    const auto free = terrainOrigin({0.3F, 0.0F, 1.5F}, {100, 100});
    CHECK(free.x != 36.0F);
    CHECK(free.x == 50.0F - 0.3F * 32.0F * 1.5F);
}

TEST_CASE("visibleTiles covers the viewport plus the height lift", "[render][camera]") {
    // 320 x 320 px at zoom 1 = 10 x 10 tiles, centred on (20, 20).
    const TileRect rect = visibleTiles({20.0F, 20.0F, 1.0F}, {320, 320}, 128, 128);
    CHECK(rect == TileRect{15, 15, 25, 29}); // 4 extra rows: height 100 lifts a vertex 3.0 tiles
}

TEST_CASE("visibleTiles clips to the map", "[render][camera]") {
    CHECK(visibleTiles({0.0F, 0.0F, 1.0F}, {320, 320}, 8, 8) == TileRect{0, 0, 5, 8});
    CHECK(visibleTiles({-100.0F, 0.0F, 1.0F}, {320, 320}, 8, 8).empty());
    CHECK(visibleTiles({4.0F, 4.0F, 0.0F}, {320, 320}, 8, 8).empty());
    CHECK(visibleTiles({4.0F, 4.0F, 1.0F}, {0, 320}, 8, 8).empty());
}
