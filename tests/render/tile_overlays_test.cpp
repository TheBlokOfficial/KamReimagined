#include <kr/data/tile_overlays.hpp>
#include <kr/render/terrain_atlas.hpp>
#include <kr/render/tile_overlays.hpp>
#include <kr/sim/terrain.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

using kr::data::OverlayTile;
using kr::render::overlayEntryAt;
using kr::render::overlayTileAt;
using kr::render::roadNeighbours;
using kr::sim::Terrain;
using kr::sim::TileOverlay;

namespace {

    kr::data::TileOverlayRules shippedRules() {
        const auto result = kr::data::readTileOverlayRules(KR_TERRAIN_ASSETS_DIR "/overlays.json");
        REQUIRE(result.ok());
        return result.rules;
    }

    // KaM Remake RoadsConnectivity (tile-overlays.md §1.1), indexed by mask N 1, E 2, S 4, W 8.
    constexpr std::array<OverlayTile, 16> kRemakeRoads{{{248, 0},
                                                        {248, 0},
                                                        {248, 1},
                                                        {250, 3},
                                                        {248, 0},
                                                        {248, 0},
                                                        {250, 0},
                                                        {252, 0},
                                                        {248, 1},
                                                        {250, 2},
                                                        {248, 1},
                                                        {252, 3},
                                                        {250, 1},
                                                        {252, 2},
                                                        {252, 1},
                                                        {254, 0}}};

}

TEST_CASE("a road's picture comes from its 4 road neighbours, for every mask", "[render][overlay]") {
    const kr::data::TileOverlayRules rules = shippedRules();
    for (std::uint8_t mask = 0; mask < 16; ++mask) {
        INFO("mask " << int{mask});
        // 3 x 3 map, road in the middle. Diagonal tiles are roads and the other side tiles a dig stage:
        // neither may connect.
        Terrain terrain(3, 3);
        terrain.setTileOverlay(1, 1, TileOverlay::Road);
        for (const auto& [x, y] : {std::array{0, 0}, std::array{2, 0}, std::array{0, 2}, std::array{2, 2}}) {
            terrain.setTileOverlay(x, y, TileOverlay::Road);
        }
        const std::array<std::array<int, 3>, 4> sides{{{1, 0, kr::data::kRoadNorth},
                                                       {2, 1, kr::data::kRoadEast},
                                                       {1, 2, kr::data::kRoadSouth},
                                                       {0, 1, kr::data::kRoadWest}}};
        for (const auto& [x, y, bit] : sides) {
            terrain.setTileOverlay(x, y, (mask & bit) != 0 ? TileOverlay::Road : TileOverlay::Dig4);
        }
        const kr::sim::TerrainView view = terrain.view();
        CHECK(roadNeighbours(view, 1, 1) == mask);
        CHECK(overlayEntryAt(view, 1, 1) == kr::data::kDigStageCount + mask);
        CHECK(overlayTileAt(view, rules, 1, 1) == kRemakeRoads[mask]);
    }
}

TEST_CASE("a neighbour outside the map is no road", "[render][overlay]") {
    Terrain single(1, 1);
    single.setTileOverlay(0, 0, TileOverlay::Road);
    CHECK(roadNeighbours(single.view(), 0, 0) == 0);

    // Every tile of a 2 x 2 map is a road: each corner sees only its 2 neighbours on the map.
    Terrain square(2, 2);
    for (int y = 0; y < 2; ++y) {
        for (int x = 0; x < 2; ++x) {
            square.setTileOverlay(x, y, TileOverlay::Road);
        }
    }
    const kr::sim::TerrainView view = square.view();
    CHECK(roadNeighbours(view, 0, 0) == (kr::data::kRoadEast | kr::data::kRoadSouth));
    CHECK(roadNeighbours(view, 1, 0) == (kr::data::kRoadWest | kr::data::kRoadSouth));
    CHECK(roadNeighbours(view, 0, 1) == (kr::data::kRoadNorth | kr::data::kRoadEast));
    CHECK(roadNeighbours(view, 1, 1) == (kr::data::kRoadNorth | kr::data::kRoadWest));
}

TEST_CASE("dig stages show their fixed picture, no overlay shows nothing", "[render][overlay]") {
    const kr::data::TileOverlayRules rules = shippedRules();
    Terrain terrain(5, 1);
    terrain.setTileOverlay(1, 0, TileOverlay::Dig1);
    terrain.setTileOverlay(2, 0, TileOverlay::Dig2);
    terrain.setTileOverlay(3, 0, TileOverlay::Dig3);
    terrain.setTileOverlay(4, 0, TileOverlay::Dig4);
    const kr::sim::TerrainView view = terrain.view();
    CHECK_FALSE(overlayEntryAt(view, 0, 0));
    CHECK(overlayTileAt(view, rules, 1, 0) == OverlayTile{249, 0});
    CHECK(overlayTileAt(view, rules, 2, 0) == OverlayTile{251, 0});
    CHECK(overlayTileAt(view, rules, 3, 0) == OverlayTile{253, 0});
    CHECK(overlayTileAt(view, rules, 4, 0) == OverlayTile{255, 0});
}

TEST_CASE("the atlas gives overlay pictures past the base tiles a layer of their own", "[render][overlay]") {
    kr::data::TileOverlayRules rules;
    rules.digStages.fill({3, 0});
    rules.roads.fill({300, 0});
    rules.roads[15] = {301, 0};
    const kr::render::TerrainStyle style(std::vector<kr::data::TerrainBaseTile>{{0, 0}});
    const kr::render::TileAtlas atlas = kr::render::buildTileAtlas(
        10, style, kr::render::TerrainTileInputs{.maskTiles = {}, .tiles = {}, .overlays = &rules});
    REQUIRE(atlas.overlaysPresent);
    CHECK(atlas.layerTiles == std::vector<std::uint16_t>{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 300, 301});
    CHECK(atlas.overlayLayers[0] == 3);
    CHECK(atlas.overlayLayers[kr::data::kDigStageCount] == 10);
    CHECK(atlas.overlayLayers[kr::data::kDigStageCount + 15] == 11);
    CHECK_FALSE(kr::render::buildTileAtlas(10, style, {}).overlaysPresent);
}
