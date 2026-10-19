#include <kr/data/kam_tiles.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/render/terrain_atlas.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <numeric>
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

namespace {

    using Rgb = std::array<std::uint8_t, 3>;
    constexpr Rgb kTeal{0, 160, 160};
    constexpr Rgb kBrown{120, 80, 40};
    constexpr Rgb kSand{220, 200, 120};

    // `colourAt(x, y)` for every texel of an opaque 32 x 32 sprite.
    template <typename ColourAt> kr::data::RxxSprite tileSprite(ColourAt colourAt) {
        kr::data::RxxSprite sprite;
        sprite.present = true;
        sprite.width = 32;
        sprite.height = 32;
        sprite.rgba.resize(32 * 32 * 4);
        for (std::size_t y = 0; y < 32; ++y) {
            for (std::size_t x = 0; x < 32; ++x) {
                const Rgb colour = colourAt(x, y);
                std::copy(colour.begin(), colour.end(),
                          sprite.rgba.begin() + static_cast<std::ptrdiff_t>((y * 32 + x) * 4));
                sprite.rgba[(y * 32 + x) * 4 + 3] = 255;
            }
        }
        return sprite;
    }

    Rgb checker(std::size_t x, std::size_t y) {
        return (x + y) % 2 == 0 ? kTeal : kBrown;
    }

    // Kind 2's base tile 2 is water, a teal and brown checkerboard. Tile 3 is a shore: that checkerboard on
    // its left half, sand on the right with one stray teal texel. Tile 4 is the same shore picture on a
    // land tile with no water corner, tile 1 a shore of a checkerboard in other colours.
    struct DitherScene {
        std::vector<kr::data::RxxSprite> tileset;
        std::vector<TileDefinition> tiles = definitions(5);

        DitherScene() {
            const auto shore = [](std::size_t x, std::size_t y) {
                if (x == 20 && y == 5) {
                    return kTeal;
                }
                return x < 16 ? checker(x, y) : kSand;
            };
            tileset.push_back(tileSprite([](std::size_t, std::size_t) { return kSand; }));
            tileset.push_back(tileSprite([](std::size_t x, std::size_t y) {
                return x < 16 && (x + y) % 2 == 0 ? Rgb{1, 2, 3} : kSand;
            }));
            tileset.push_back(tileSprite(checker));
            tileset.push_back(tileSprite(shore));
            tileset.push_back(tileSprite(shore));
            tiles[2].water = true;
            tiles[3].cornerKinds = {2, 1, 1, 2};
            tiles[1].hasWater = true;
            tiles[4].cornerKinds = {1, 1, 1, 1};
        }
    };

}

TEST_CASE("waterDitherMasks marks the water checkerboard of shore tiles only", "[render][terrain]") {
    const DitherScene scene;
    const auto masks = kr::render::waterDitherMasks(scene.tileset, testStyle(), scene.tiles);
    REQUIRE(masks.size() == 5);
    const kr::render::WaterDitherMask none{};
    CHECK(masks[0] == none);
    CHECK(masks[1] == none); // its checkerboard is not made of a water tile's colours
    CHECK(masks[2] == none); // a water tile is averaged whole
    CHECK(masks[4] == none); // no water corner, no HasWater
    kr::render::WaterDitherMask shore;
    shore.fill(0xFFFFU); // the left half; the stray teal texel in the sand is no checkerboard
    CHECK(masks[3] == shore);

    auto tiles = scene.tiles;
    tiles[4].hasWater = true;
    CHECK(kr::render::waterDitherMasks(scene.tileset, testStyle(), tiles)[4] == shore);
    CHECK(kr::render::waterDitherMasks(scene.tileset, testStyle(), {}).empty());
}

TEST_CASE("buildTileAtlas stores a dither mask ahead of the tile's animations", "[render][terrain]") {
    const DitherScene scene;
    auto tiles = scene.tiles;
    tiles[3].animLayers.push_back({1, {5}}); // tile id 4
    const auto masks = kr::render::waterDitherMasks(scene.tileset, testStyle(), tiles);
    const TileAtlas atlas = buildTileAtlas(scene.tileset.size(), testStyle(), {{}, tiles}, masks);

    using kr::render::kTileInfoAnimCountShift;
    using kr::render::kTileInfoDitherBit;
    using kr::render::kTileInfoOffsetShift;
    REQUIRE(atlas.baseTileCount == 5);
    CHECK(atlas.tileInfo[3] ==
          (kTileInfoDitherBit | (1U << kTileInfoAnimCountShift) | (5U << kTileInfoOffsetShift)));
    std::vector<std::uint32_t> extra(masks[3].begin(), masks[3].end());
    extra.push_back(1U | (1U << 8U));
    extra.push_back(4);
    CHECK(std::vector<std::uint32_t>(atlas.tileInfo.begin() + 5, atlas.tileInfo.end()) == extra);
}

TEST_CASE("buildTileAtlas covers every kind's base tile", "[render][terrain]") {
    std::vector<kr::data::TerrainBaseTile> kinds{{0, 0}, {300, 1}};
    const TileAtlas atlas = buildTileAtlas(6000, TerrainStyle(std::move(kinds)), {{}, definitions(10)});
    CHECK(atlas.baseTileCount == 301);
}

namespace {

    int maskTexels(const kr::render::WaterDitherMask& mask) {
        int count = 0;
        for (const std::uint32_t row : mask) {
            count += std::popcount(row);
        }
        return count;
    }

}

TEST_CASE("waterDitherMasks finds the shore water of KaM Remake's tileset", "[render][terrain][kam-remake]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const std::filesystem::path kam = kamDir;
    const auto kinds =
        kr::data::readTerrainKinds(std::filesystem::path(KR_TERRAIN_ASSETS_DIR) / "terrain_kinds.json");
    REQUIRE(kinds.ok());
    const auto tiles = kr::data::readKamTiles(kam / "data" / "defines" / "tiles.json", kinds.table);
    REQUIRE(tiles.ok());
    const auto tileset =
        kr::data::readRxx(kam / "data" / "Sprites" / "Tileset.rxx", kr::data::RxxLayout::Standard);
    REQUIRE(tileset.ok());

    const auto masks = kr::render::waterDitherMasks(tileset.file.sprites,
                                                    TerrainStyle(kinds.table.baseTiles()), tiles.tiles);
    REQUIRE(masks.size() == tiles.tiles.size());
    // Water tiles are averaged whole; land tiles keep every texel.
    for (const std::size_t id : {192U, 209U, 48U, 0U, 29U, 44U, 132U}) {
        INFO("tile " << id);
        CHECK(maskTexels(masks[id]) == 0);
    }
    // Shores (sand to water, about two thirds water): most of their water is found.
    CHECK(maskTexels(masks[126]) > 600);
    CHECK(maskTexels(masks[127]) > 600);
}