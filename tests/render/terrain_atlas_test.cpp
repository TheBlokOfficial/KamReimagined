#include <kr/data/kam_tiles.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/render/terrain_atlas.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <numeric>
#include <utility>
#include <vector>

using kr::data::TileAnimLayer;
using kr::data::TileDefinition;
using kr::data::TileLook;
using kr::render::animationSource;
using kr::render::AnimationSource;
using kr::render::animFrameTile;
using kr::render::buildTileAtlas;
using kr::render::TerrainStyle;
using kr::render::TileAtlas;

namespace {

    // Kind k has base tile k (0..4).
    TerrainStyle testStyle() {
        std::vector<kr::data::TerrainBaseTile> kinds;
        for (std::int16_t kind = 0; kind < 5; ++kind) {
            kinds.push_back({static_cast<std::uint16_t>(kind), kind});
        }
        return TerrainStyle(std::move(kinds));
    }

    std::vector<TileDefinition> definitions(std::size_t count) {
        std::vector<TileDefinition> tiles(count);
        for (std::size_t id = 0; id < count; ++id) {
            tiles[id].id = static_cast<std::uint16_t>(id);
        }
        return tiles;
    }

}

TEST_CASE("animFrameTile steps through Anims every Frames ticks", "[render][terrain]") {
    const TileAnimLayer layer{3, {5001, 5002, 5003}};
    CHECK(animFrameTile(layer, 0) == 5000);
    CHECK(animFrameTile(layer, 2) == 5000);
    CHECK(animFrameTile(layer, 3) == 5001);
    CHECK(animFrameTile(layer, 8) == 5002);
    CHECK(animFrameTile(layer, 9) == 5000); // wraps after 3 frames of 3 ticks
    CHECK(animFrameTile(layer, 0xFFFFFFFFU) == 5000 + (0xFFFFFFFFU / 3) % 3);
    CHECK(animFrameTile(TileAnimLayer{0, {7, 8}}, 1) == 7); // Frames 0 counts as 1
    CHECK(animFrameTile(TileAnimLayer{1, {}}, 4) == 0);
}

TEST_CASE("animationSource prefers the base tile, then the first animated layer kind", "[render][terrain]") {
    const TerrainStyle style = testStyle();
    auto tiles = definitions(6);
    tiles[3].animLayers.push_back({1, {5001}});
    tiles[5].animLayers.push_back({1, {5002}});

    TileLook look;
    look.baseTile = 5;
    look.rotation = 2;
    look.layers[0] = {3, 0, 1, 0};
    CHECK(animationSource(look, style, tiles) == AnimationSource{5, 2});

    look.baseTile = 1;
    CHECK(animationSource(look, style, tiles) == AnimationSource{3, 1});

    look.layers[0] = {2, 0, 1, 0}; // kind 2's tile has no animation
    look.layers[1] = {3, 0, 3, 0};
    CHECK(animationSource(look, style, tiles) == AnimationSource{3, 3});

    look.layers[1] = {};
    CHECK_FALSE(animationSource(look, style, tiles).has_value());
    CHECK_FALSE(animationSource(look, style, {}).has_value());
}

TEST_CASE("buildTileAtlas without inputs uploads the base tiles only", "[render][terrain]") {
    const TileAtlas small = buildTileAtlas(40, testStyle(), {});
    CHECK(small.baseTileCount == 40);
    CHECK(small.layerTiles.size() == 40);
    CHECK_FALSE(small.masksPresent);
    CHECK(small.tileInfo == std::vector<std::uint32_t>(40, 0));
    // Base tile ids are 10 bits, so a big tileset contributes only its first 1024 tiles.
    CHECK(buildTileAtlas(5500, testStyle(), {}).layerTiles.size() == 1024);
}

TEST_CASE("buildTileAtlas compacts masks and animation frames past the base tiles", "[render][terrain]") {
    auto tiles = definitions(6);
    tiles[2].water = true;
    tiles[3].water = true;
    tiles[3].animLayers.push_back({2, {5001, 5003}});
    tiles[3].animLayers.push_back({1, {5}}); // tile id 4, a base tile
    std::vector<std::uint16_t> masks(kr::data::kMaskImageCount);
    std::iota(masks.begin(), masks.end(), std::uint16_t{4949});
    masks[0] = 1; // a base tile id reuses the base layer

    const TileAtlas atlas = buildTileAtlas(6000, testStyle(), {masks, tiles});
    CHECK(atlas.baseTileCount == 6);
    CHECK(atlas.masksPresent);
    // Base 0..5, then masks 4950..4968 and frames 5000, 5002 in ascending id order.
    REQUIRE(atlas.layerTiles.size() == 6 + 19 + 2);
    CHECK(atlas.layerTiles[6] == 4950);
    CHECK(atlas.layerTiles[24] == 4968);
    CHECK(atlas.layerTiles[25] == 5000);
    CHECK(atlas.layerTiles[26] == 5002);
    CHECK(atlas.maskLayers[0] == 1);
    CHECK(atlas.maskLayers[1] == 6);
    CHECK(atlas.maskLayers[19] == 24);

    using kr::render::kTileInfoAnimCountShift;
    using kr::render::kTileInfoOffsetShift;
    using kr::render::kTileInfoWaterBit;
    CHECK(atlas.tileInfo[0] == 0);
    CHECK(atlas.tileInfo[2] == kTileInfoWaterBit);
    CHECK(atlas.tileInfo[3] ==
          (kTileInfoWaterBit | (2U << kTileInfoAnimCountShift) | (6U << kTileInfoOffsetShift)));
    const std::vector<std::uint32_t> animations{2U | (2U << 8U), 25, 26, 1U | (1U << 8U), 4};
    CHECK(std::vector<std::uint32_t>(atlas.tileInfo.begin() + 6, atlas.tileInfo.end()) == animations);
}

TEST_CASE("buildTileAtlas covers every kind's base tile", "[render][terrain]") {
    std::vector<kr::data::TerrainBaseTile> kinds{{0, 0}, {300, 1}};
    const TileAtlas atlas = buildTileAtlas(6000, TerrainStyle(std::move(kinds)), {{}, definitions(10)});
    CHECK(atlas.baseTileCount == 301);
}
