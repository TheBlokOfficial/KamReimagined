#include <kr/game/shown_terrain.hpp>
#include <kr/render/terrain_picking.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

namespace {

    bool sameView(const kr::sim::TerrainView& a, const kr::sim::TerrainView& b) {
        return std::ranges::equal(a.heights, b.heights) && std::ranges::equal(a.kinds, b.kinds) &&
               std::ranges::equal(a.deposits, b.deposits) && std::ranges::equal(a.objects, b.objects);
    }

}

TEST_CASE("A flat view picks the tile that lies under the point at height zero") {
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

    kr::game::ShownTerrain view;
    const auto lifted = kr::render::pickTerrain(view.shown(real), point);
    view.set({.flat = true});
    const auto flat = kr::render::pickTerrain(view.shown(real), point);

    REQUIRE(flat);
    CHECK(flat->tileX == 3);
    CHECK(flat->tileY == 5);
    CHECK((!lifted || lifted->tileY != flat->tileY));
    CHECK(real.heights[real.vertexIndex(3, 5)] == 200);
}

TEST_CASE("Hidden mountains show the ground under them and follow the terrain's changes") {
    using Kind = kr::sim::TerrainKind;
    kr::sim::Terrain terrain(8, 8);
    const auto mountain = [&terrain](std::int32_t x, std::int32_t y) {
        terrain.setVertexKind(x, y, Kind::Stone);
        terrain.setVertexHeight(x, y, 90);
        terrain.setVertexGround(x, y, Kind::Dirt);
        terrain.setVertexTarget(x, y, 30);
    };
    mountain(2, 2);
    terrain.setTileObject(5, 5, 7);
    const kr::game::ViewOptions options{.hideMountains = true, .hideObjects = true};
    kr::game::ShownTerrain view;
    view.set(options);
    view.rebuild(terrain, {});

    const kr::sim::TerrainView shown = view.shown(terrain.view());
    CHECK(shown.heights[shown.vertexIndex(2, 2)] == 30);
    CHECK(shown.kinds[shown.vertexIndex(2, 2)] == static_cast<std::uint8_t>(Kind::Dirt));
    CHECK(shown.kinds[shown.vertexIndex(3, 3)] == static_cast<std::uint8_t>(Kind::Grass));
    CHECK(shown.objects[shown.tileIndex(5, 5)] == kr::sim::Terrain::kNoObject);
    CHECK(terrain.kindAt(2, 2) == Kind::Stone);
    CHECK(terrain.heightAt(2, 2) == 90);
    CHECK(terrain.objectAt(5, 5) == 7);

    mountain(4, 4);
    view.follow(terrain, {}, {4, 4, 5, 5});
    kr::game::ShownTerrain anew;
    anew.set(options);
    anew.rebuild(terrain, {});
    CHECK(sameView(view.shown(terrain.view()), anew.shown(terrain.view())));
}
