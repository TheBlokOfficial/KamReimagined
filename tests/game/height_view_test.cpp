#include <kr/game/height_view.hpp>
#include <kr/render/terrain_picking.hpp>

#include <catch2/catch_test_macros.hpp>

TEST_CASE("A flat height view picks the tile that lies under the point at height zero") {
    kr::sim::Terrain terrain(8, 8);
    for (std::int32_t y = 0; y <= 8; ++y) {
        for (std::int32_t x = 0; x <= 8; ++x) {
            terrain.setVertexHeight(x, y, static_cast<std::uint8_t>(y >= 4 ? 200 : 0));
        }
    }
    const kr::sim::TerrainView real = terrain.view();
    // The middle of tile (3, 5) as drawn at height 0, in the picker's map texels.
    constexpr std::int64_t kTile = std::int64_t{kr::render::kTileTexels} * kr::render::kPickUnitsPerTexel;
    const kr::render::PickPoint point{3 * kTile + kTile / 2, 5 * kTile + kTile / 2};

    kr::game::HeightView heights;
    const auto lifted = kr::render::pickTerrain(heights.shown(real), point);
    heights.setFlat(true);
    const auto flat = kr::render::pickTerrain(heights.shown(real), point);

    REQUIRE(flat);
    CHECK(flat->tileX == 3);
    CHECK(flat->tileY == 5);
    CHECK((!lifted || lifted->tileY != flat->tileY));
    CHECK(real.heights[real.vertexIndex(3, 5)] == 200);
}
