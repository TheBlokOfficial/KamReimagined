// GPU tests of the tile composition (ADR-0006, points 5-8): masked transition layers, corner alpha, layer
// rotation, Gradient masks, animations and water light, checked pixel by pixel on a synthetic tileset of
// solid colours; plus a check of the real KaM tileset's mask and animation sprites.

#include "gpu_test_support.hpp"

#include <kr/data/kam_tiles.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/terrain_transitions.hpp>
#include <kr/data/tile_look.hpp>
#include <kr/data/tile_overlays.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/render/terrain_atlas.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_generator.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <numeric>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

using gpu_test::createRenderer;
using gpu_test::createWindowOrSkip;
using gpu_test::OffscreenTarget;
using kr::data::TileLook;
using kr::render::SavedTerrainLook;
using kr::render::TerrainCamera;
using kr::render::TerrainRenderer;
using kr::render::TerrainStyle;
using kr::render::Viewport;
using kr::sim::Terrain;

namespace {

    using Rgb = std::array<int, 3>;

    constexpr Viewport kViewport{400, 300};
    constexpr std::int32_t kMapSize = 6;
    // Centre (3, 3) at 32 px per tile (one pixel per texel) puts map texel (0, 0) at pixel (104, 54), so
    // tile (2, 2) starts at (168, 118).
    constexpr TerrainCamera kCamera{3.0F, 3.0F, 32.0F};
    constexpr int kTileLeft = 168;
    constexpr int kTileTop = 118;

    constexpr Rgb kGrey{100, 100, 100}; // tile 0
    constexpr Rgb kRed{200, 40, 40};    // tile 1, kind 1
    constexpr Rgb kBlue{40, 40, 200};   // tiles 2 (water) and 4 (land), kinds 2 and 4
    constexpr Rgb kGreen{40, 200, 40};  // tile 3, kind 3
    constexpr Rgb kDark{60, 60, 60};    // tile 5, kind 5, animated
    constexpr Rgb kYellow{250, 250, 0}; // tile 40, animation frame
    constexpr Rgb kCyan{0, 250, 250};   // tile 41, animation frame
    constexpr std::uint16_t kFirstMaskTile = 10;
    constexpr std::size_t kTilesetSize = 50;
    constexpr std::uint16_t kOverlayTile = 45; // past the base tiles, so it gets an extra layer

    kr::data::RxxSprite solidSprite(Rgb colour) {
        kr::data::RxxSprite sprite;
        sprite.present = true;
        sprite.width = 32;
        sprite.height = 32;
        sprite.rgba.resize(32 * 32 * 4);
        for (std::size_t texel = 0; texel < 32 * 32; ++texel) {
            sprite.rgba[texel * 4 + 0] = static_cast<std::uint8_t>(colour[0]);
            sprite.rgba[texel * 4 + 1] = static_cast<std::uint8_t>(colour[1]);
            sprite.rgba[texel * 4 + 2] = static_cast<std::uint8_t>(colour[2]);
            sprite.rgba[texel * 4 + 3] = 255;
        }
        return sprite;
    }

    // 1-texel checkerboard like KaM's water dithers: `even` where x + y is even, `odd` elsewhere.
    kr::data::RxxSprite checkerSprite(Rgb even, Rgb odd) {
        kr::data::RxxSprite sprite = solidSprite(even);
        for (std::size_t texel = 0; texel < 32 * 32; ++texel) {
            if ((texel % 32 + texel / 32) % 2 != 0) {
                for (std::size_t channel = 0; channel < 3; ++channel) {
                    sprite.rgba[texel * 4 + channel] = static_cast<std::uint8_t>(odd[channel]);
                }
            }
        }
        return sprite;
    }

    // Mask with `channel` 255 on the left half (x < 16) and 0 on the right, other channels 255.
    kr::data::RxxSprite leftHalfMask(std::size_t channel) {
        kr::data::RxxSprite sprite = solidSprite({255, 255, 255});
        for (std::size_t texel = 0; texel < 32 * 32; ++texel) {
            if (texel % 32 >= 16) {
                sprite.rgba[texel * 4 + channel] = 0;
            }
        }
        return sprite;
    }

    // Road picture: grey and opaque on the top half, grey at alpha 128 on the bottom right quarter,
    // transparent on the bottom left one.
    kr::data::RxxSprite overlaySprite() {
        kr::data::RxxSprite sprite = solidSprite(kGrey);
        for (std::size_t texel = 32 * 16; texel < 32 * 32; ++texel) {
            sprite.rgba[texel * 4 + 3] = texel % 32 < 16 ? 0 : 128;
        }
        return sprite;
    }

    // Mask images: 0 = red on the left half, 16 (Gradient) = alpha on the left half with white colour and
    // full red (so reading red instead of alpha would show), every other image full.
    std::vector<kr::data::RxxSprite> layerTileset() {
        std::vector<kr::data::RxxSprite> sprites(kTilesetSize, solidSprite(kGrey));
        sprites[1] = solidSprite(kRed);
        sprites[2] = solidSprite(kBlue);
        sprites[3] = solidSprite(kGreen);
        sprites[4] = solidSprite(kBlue);
        sprites[5] = solidSprite(kDark);
        sprites[6] = checkerSprite(kRed, kBlue);
        for (std::uint16_t image = 0; image < kr::data::kMaskImageCount; ++image) {
            sprites[kFirstMaskTile + image] = solidSprite({255, 255, 255});
        }
        sprites[kFirstMaskTile + 0] = leftHalfMask(0);
        sprites[kFirstMaskTile + kr::render::kFirstGradientMaskImage] = leftHalfMask(3);
        sprites[kOverlayTile] = overlaySprite();
        sprites[40] = solidSprite(kYellow);
        sprites[41] = solidSprite(kCyan);
        for (std::size_t i = 0; i < sprites.size(); ++i) {
            sprites[i].index = static_cast<std::int32_t>(i + 1);
        }
        return sprites;
    }

    // Kind k shows tile k for k < 6, the rest tile 0.
    TerrainStyle layerStyle() {
        std::vector<kr::data::TerrainBaseTile> kinds;
        for (std::int16_t kind = 0; kind < kr::sim::kTerrainKindCount; ++kind) {
            kinds.push_back({static_cast<std::uint16_t>(kind < 6 ? kind : 0), kind});
        }
        return TerrainStyle(std::move(kinds));
    }

    // Tiles 2 and 6 (a red and blue checkerboard) are water; tile 5 animates through tiles 40 and 41, two
    // ticks each.
    std::vector<kr::data::TileDefinition> layerDefinitions() {
        std::vector<kr::data::TileDefinition> tiles(8);
        for (std::size_t id = 0; id < tiles.size(); ++id) {
            tiles[id].id = static_cast<std::uint16_t>(id);
        }
        tiles[2].water = true;
        tiles[6].water = true;
        tiles[5].animLayers.push_back({2, {41, 42}});
        return tiles;
    }

    std::vector<std::uint16_t> maskTiles() {
        std::vector<std::uint16_t> tiles(kr::data::kMaskImageCount);
        std::iota(tiles.begin(), tiles.end(), kFirstMaskTile);
        return tiles;
    }

    // Flat map whose saved look is `background` everywhere except tile (2, 2), which is `look`.
    struct LayerScene {
        Terrain terrain{kMapSize, kMapSize};
        SavedTerrainLook saved;

        LayerScene(const TileLook& look, const TileLook& background = TileLook{}) {
            const auto kinds = terrain.view().kinds;
            saved.kindSnapshot.assign(kinds.begin(), kinds.end());
            saved.looks.assign(static_cast<std::size_t>(kMapSize * kMapSize), background);
            saved.looks[2 * kMapSize + 2] = look;
        }
    };

    class LayerFixture {
    public:
        explicit LayerFixture(const kr::data::TileOverlayRules* overlays = nullptr)
            : m_window(createWindowOrSkip()), m_target(kViewport), m_tileset(layerTileset()),
              m_definitions(layerDefinitions()), m_masks(maskTiles()),
              m_renderer(createRenderer(m_tileset, layerStyle(), {m_masks, m_definitions, overlays})) {
            REQUIRE(m_target.complete());
        }

        // Pixels of tile (2, 2) are read at tile texel (x, y); texel scale 1 maps texels onto pixels.
        std::vector<std::uint8_t> render(const LayerScene& scene, std::uint32_t tick = 0) {
            m_renderer.setTerrain(scene.terrain.view(), 1, scene.saved);
            return m_target.render(m_renderer, kCamera, std::nullopt, tick);
        }

        [[nodiscard]] std::size_t layerCount() const { return m_renderer.tileLayerCount(); }

    private:
        std::optional<kr::platform::Window> m_window;
        OffscreenTarget m_target;
        std::vector<kr::data::RxxSprite> m_tileset;
        std::vector<kr::data::TileDefinition> m_definitions;
        std::vector<std::uint16_t> m_masks;
        TerrainRenderer m_renderer;
    };

    Rgb pixelAt(const std::vector<std::uint8_t>& pixels, int x, int y) {
        const auto offset = (static_cast<std::size_t>(y) * static_cast<std::size_t>(kViewport.width) +
                             static_cast<std::size_t>(x)) *
                            4;
        return {pixels[offset], pixels[offset + 1], pixels[offset + 2]};
    }

    Rgb texelAt(const std::vector<std::uint8_t>& pixels, int texelX, int texelY) {
        return pixelAt(pixels, kTileLeft + texelX, kTileTop + texelY);
    }

    bool near(Rgb actual, Rgb expected, int tolerance = 1) {
        for (std::size_t i = 0; i < 3; ++i) {
            if (std::abs(actual[i] - expected[i]) > tolerance) {
                return false;
            }
        }
        return true;
    }

    // Colour of a layer of `top` over `bottom` with the given alpha, as 8-bit values.
    Rgb blend(Rgb bottom, Rgb top, double alpha) {
        Rgb out{};
        for (std::size_t i = 0; i < 3; ++i) {
            out[i] = static_cast<int>(bottom[i] + (top[i] - bottom[i]) * alpha + 0.5);
        }
        return out;
    }

    TileLook layered(std::uint16_t base, kr::data::TileLayerLook layer, std::uint8_t blending = 0) {
        TileLook look;
        look.baseTile = base;
        look.blendingLvl = blending;
        look.layers[0] = layer;
        return look;
    }

}

TEST_CASE("a mask layer without corner alpha covers the base where its mask is red", "[render][gpu]") {
    LayerFixture fixture;
    // Base tiles 0..7 plus the 20 masks (tiles 10..29) and the frames 40, 41 compacted after them.
    CHECK(fixture.layerCount() == 8 + 20 + 2);
    const auto pixels = fixture.render(LayerScene(layered(1, {3, 0, 0, 0})));
    CHECK(texelAt(pixels, 4, 16) == kGreen);
    CHECK(texelAt(pixels, 15, 0) == kGreen);
    CHECK(texelAt(pixels, 16, 31) == kRed);
    CHECK(texelAt(pixels, 28, 16) == kRed);
}

TEST_CASE("corner alpha with blendingLvl 15 keeps the layer only towards its owned corners",
          "[render][gpu]") {
    LayerFixture fixture;
    // Texel (0, 0) centre is 1/64 of a tile from NW: alpha 1 - 1/64 there; NE texel (31, 0) gets 1/64 from NW
    // plus the NE corner's alpha times 31/32.
    const double nearCorner = 63.0 / 64.0;
    const double farCorner = 1.0 / 64.0;
    SECTION("only NW owned") {
        const auto pixels = fixture.render(LayerScene(layered(1, {3, 1, 0, 0b0001}, 15)));
        CHECK(near(texelAt(pixels, 0, 0), blend(kRed, kGreen, nearCorner)));
        CHECK(near(texelAt(pixels, 31, 0), blend(kRed, kGreen, farCorner)));
        CHECK(near(texelAt(pixels, 31, 31), blend(kRed, kGreen, farCorner)));
        CHECK(near(texelAt(pixels, 0, 31), blend(kRed, kGreen, farCorner)));
    }
    SECTION("NW and NE owned") {
        const auto pixels = fixture.render(LayerScene(layered(1, {3, 1, 0, 0b0011}, 15)));
        CHECK(near(texelAt(pixels, 31, 0), blend(kRed, kGreen, nearCorner)));
        CHECK(near(texelAt(pixels, 31, 31), blend(kRed, kGreen, farCorner)));
    }
    SECTION("blendingLvl 8 leaves 7/15 on unowned corners") {
        const auto pixels = fixture.render(LayerScene(layered(1, {3, 1, 0, 0b0001}, 8)));
        // SE texel (31, 31): 1/64 of NW's 1 plus 63/64 of SE's 7/15 (SW contributes 0 on the diagonal).
        CHECK(near(texelAt(pixels, 31, 31), blend(kRed, kGreen, farCorner + nearCorner * 7.0 / 15.0)));
    }
}

TEST_CASE("layer rotation turns tile and mask together", "[render][gpu]") {
    LayerFixture fixture;
    // One quarter turn clockwise: the mask's left half becomes the top half.
    const auto pixels = fixture.render(LayerScene(layered(1, {3, 0, 1, 0})));
    CHECK(texelAt(pixels, 16, 4) == kGreen);
    CHECK(texelAt(pixels, 2, 15) == kGreen);
    CHECK(texelAt(pixels, 16, 28) == kRed);
    CHECK(texelAt(pixels, 30, 16) == kRed);
}

TEST_CASE("Gradient masks take the layer alpha from the mask's alpha channel", "[render][gpu]") {
    LayerFixture fixture;
    const auto pixels =
        fixture.render(LayerScene(layered(1, {3, kr::render::kFirstGradientMaskImage, 0, 0})));
    CHECK(texelAt(pixels, 4, 16) == kGreen);
    CHECK(texelAt(pixels, 28, 16) == kRed); // the mask's red is 255 here, its alpha 0
}

TEST_CASE("a Custom layer is skipped", "[render][gpu]") {
    LayerFixture fixture;
    TileLook look = layered(1, {0, 1, 0, 0});
    look.layers[1] = {3, 0, 0, 0}; // a layer after the Custom one still draws
    const auto pixels = fixture.render(LayerScene(look));
    CHECK(texelAt(pixels, 28, 16) == kRed);
    CHECK(texelAt(pixels, 4, 16) == kGreen);
}

TEST_CASE("animation frames follow the tick and lie between base and layers", "[render][gpu]") {
    LayerFixture fixture;
    SECTION("base tile animation") {
        const LayerScene scene(layered(5, {3, 0, 0, 0}));
        for (const auto& [tick, frame] :
             {std::pair{0U, kYellow}, std::pair{1U, kYellow}, std::pair{2U, kCyan}, std::pair{3U, kCyan},
              std::pair{4U, kYellow}}) {
            INFO("tick " << tick);
            const auto pixels = fixture.render(scene, tick);
            CHECK(texelAt(pixels, 28, 16) == frame);
            CHECK(texelAt(pixels, 4, 16) == kGreen); // the layer covers the animation
        }
    }
    SECTION("animation of the first layer kind that has one") {
        // Base tile 1 has none, the layer's kind 5 (tile 5) has: its frames cover the whole base, under the
        // layer, which shows tile 5 itself on the left half.
        const LayerScene scene(layered(1, {5, 0, 0, 0}));
        const auto pixels = fixture.render(scene, 2);
        CHECK(texelAt(pixels, 28, 16) == kCyan);
        CHECK(texelAt(pixels, 4, 16) == kDark);
    }
}

TEST_CASE("flat water is lit brighter than flat land", "[render][gpu]") {
    LayerFixture fixture;
    TileLook water;
    water.baseTile = 2;
    TileLook land;
    land.baseTile = 4;
    const auto waterPixels = fixture.render(LayerScene(water, water));
    const auto landPixels = fixture.render(LayerScene(land, land));
    CHECK(texelAt(landPixels, 16, 16) == kBlue);
    // Light 0.1 is gradient index 25, G = round(25 * 1.0625 - 16) = 11, so colour * (1 + 11 / 255).
    CHECK(near(texelAt(waterPixels, 16, 16), {42, 42, 209}));
}

TEST_CASE("at texel scale 1 a water base is averaged but its transition layers stay nearest",
          "[render][gpu]") {
    LayerFixture fixture;
    TileLook water;
    water.baseTile = 6;
    // Green layer through mask 0 (left half), no corner alpha, over the red and blue water checkerboard.
    const auto pixels = fixture.render(LayerScene(layered(6, {3, 0, 0, 0}), water));
    // Every pixel gets the water light of the flat water vertices, colour * (1 + 11 / 255).
    const Rgb litGreen{42, 209, 42};
    const Rgb litDither{125, 42, 125}; // (red + blue) / 2, lit
    for (const int y : {0, 1, 16, 30, 31}) {
        INFO("texel row " << y);
        CHECK(near(texelAt(pixels, 0, y), litGreen));
        CHECK(near(texelAt(pixels, 14, y), litGreen));
        CHECK(near(texelAt(pixels, 15, y), litGreen)); // the 2 x 2 block here would reach the base
        CHECK(near(texelAt(pixels, 16, y), litDither));
        CHECK(near(texelAt(pixels, 17, y), litDither));
        CHECK(near(texelAt(pixels, 31, y), litDither));
    }
}

namespace {

    // Every overlay picture is the road sprite unturned, except a road whose only road neighbour is east.
    kr::data::TileOverlayRules overlayRules() {
        kr::data::TileOverlayRules rules;
        rules.digStages.fill({kOverlayTile, 0});
        rules.roads.fill({kOverlayTile, 0});
        rules.roads[kr::data::kRoadEast] = {kOverlayTile, 1};
        return rules;
    }

    // Pixel of texel (x, y) of tile (0, 0); map texel (0, 0) is at pixel (104, 54).
    Rgb cornerTileTexel(const std::vector<std::uint8_t>& pixels, int texelX, int texelY) {
        return pixelAt(pixels, 104 + texelX, 54 + texelY);
    }

}

TEST_CASE("a road lies over the transition layers with the tileset's alpha", "[render][gpu]") {
    const auto rules = overlayRules();
    LayerFixture fixture(&rules);
    CHECK(fixture.layerCount() == 8 + 20 + 2 + 1);
    LayerScene scene(layered(1, {3, 0, 0, 0})); // green layer on the left half, red base on the right
    scene.terrain.setTileOverlay(2, 2, kr::sim::TileOverlay::Road);
    const auto pixels = fixture.render(scene);
    CHECK(texelAt(pixels, 4, 4) == kGrey);
    CHECK(texelAt(pixels, 28, 4) == kGrey);
    CHECK(texelAt(pixels, 4, 20) == kGreen);
    CHECK(near(texelAt(pixels, 28, 20), blend(kRed, kGrey, 128.0 / 255.0)));
}

TEST_CASE("a road's picture follows its road neighbours", "[render][gpu]") {
    const auto rules = overlayRules();
    LayerFixture fixture(&rules);
    LayerScene scene(layered(1, {}));
    scene.terrain.setTileOverlay(2, 2, kr::sim::TileOverlay::Road);
    scene.terrain.setTileOverlay(3, 2, kr::sim::TileOverlay::Road);
    scene.terrain.setTileOverlay(2, 4, kr::sim::TileOverlay::Dig2); // a dig stage does not connect
    const auto pixels = fixture.render(scene);
    // Only the east neighbour is a road: a quarter turn clockwise moves the opaque top half to the right.
    CHECK(texelAt(pixels, 28, 4) == kGrey);
    CHECK(texelAt(pixels, 4, 4) == kRed);
    CHECK(near(texelAt(pixels, 4, 28), blend(kRed, kGrey, 128.0 / 255.0)));
}

TEST_CASE("an overlay is lit like the terrain under it", "[render][gpu]") {
    const auto rules = overlayRules();
    LayerFixture fixture(&rules);
    // Tile (0, 0) touches the map border, whose black light darkens its north-west texels. A road over red
    // must look exactly like a grey base tile without one.
    LayerScene road(layered(1, {}), layered(1, {}));
    road.terrain.setTileOverlay(0, 0, kr::sim::TileOverlay::Road);
    const auto withRoad = fixture.render(road);
    const auto plain = fixture.render(LayerScene(TileLook{}));
    for (const auto& [x, y] : {std::pair{1, 1}, std::pair{8, 8}, std::pair{20, 4}, std::pair{30, 14}}) {
        INFO("texel " << x << ", " << y);
        CHECK(near(cornerTileTexel(withRoad, x, y), cornerTileTexel(plain, x, y)));
    }
    CHECK(cornerTileTexel(withRoad, 1, 1)[0] < kGrey[0] - 20);
}

TEST_CASE("real KaM tileset: mask and animation sprites", "[render][gpu][kam]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const auto kinds = kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
    INFO(kinds.error.toString());
    REQUIRE(kinds.ok());
    const auto transitions = kr::data::readTerrainTransitions(KR_TERRAIN_TRANSITIONS_PATH, kinds.table);
    INFO(transitions.error.toString());
    REQUIRE(transitions.ok());
    const auto definitions =
        kr::data::readKamTiles(fs::path(kamDir) / "data" / "defines" / "tiles.json", kinds.table);
    INFO(definitions.error.toString());
    REQUIRE(definitions.ok());
    const auto tileset = kr::data::readRxx(fs::path(kamDir) / "data" / "Sprites" / "Tileset.rxx",
                                           kr::data::RxxLayout::Standard);
    REQUIRE(tileset.ok());
    const std::vector<kr::data::RxxSprite>& sprites = tileset.file.sprites;

    // Mask images (data::TileLook numbering): per mask kind 1..5, its distinct tile ids ascending.
    std::vector<std::uint16_t> masks;
    for (std::uint8_t maskKind = 1; maskKind <= 5; ++maskKind) {
        std::set<std::uint16_t> ids;
        for (const kr::data::MaskImages& images : transitions.transitions.masks) {
            if (images.kind == maskKind) {
                ids.insert(images.mainTileId);
                if (images.extraTileId) {
                    ids.insert(*images.extraTileId);
                }
            }
        }
        REQUIRE(ids.size() == 4);
        masks.insert(masks.end(), ids.begin(), ids.end());
    }

    // ADR-0006 open question: KaM Remake ANDs the Gradient masks' colour into the tile; the shader skips that
    // because the masks are white, which this pins.
    std::size_t gradientTexels = 0;
    std::size_t whiteTexels = 0;
    for (std::size_t image = kr::render::kFirstGradientMaskImage; image < masks.size(); ++image) {
        REQUIRE(masks[image] < sprites.size());
        const kr::data::RxxSprite& sprite = sprites[masks[image]];
        REQUIRE(sprite.present);
        for (std::size_t texel = 0; texel * 4 < sprite.rgba.size(); ++texel) {
            const std::uint8_t* rgba = &sprite.rgba[texel * 4];
            ++gradientTexels;
            whiteTexels += rgba[0] == 255 && rgba[1] == 255 && rgba[2] == 255 ? 1 : 0;
        }
    }
    CHECK(gradientTexels == 4 * 32 * 32);
    CHECK(whiteTexels == gradientTexels);

    // Do animation frames carry transparency?
    std::set<std::uint16_t> frames;
    for (const kr::data::TileDefinition& tile : definitions.tiles) {
        for (const kr::data::TileAnimLayer& layer : tile.animLayers) {
            for (const std::uint16_t anim : layer.anims) {
                frames.insert(static_cast<std::uint16_t>(anim - 1));
            }
        }
    }
    std::array<std::size_t, 3> frameAlpha{}; // texels with alpha 0, 1..254, 255
    for (const std::uint16_t frame : frames) {
        REQUIRE(frame < sprites.size());
        const auto& rgba = sprites[frame].rgba;
        for (std::size_t i = 3; i < rgba.size(); i += 4) {
            ++frameAlpha[rgba[i] == 0 ? 0 : (rgba[i] == 255 ? 2 : 1)];
        }
    }

    auto window = createWindowOrSkip();
    TerrainRenderer renderer =
        createRenderer(sprites, TerrainStyle(kinds.table.baseTiles()), {masks, definitions.tiles});
    INFO("Tileset.rxx: " << sprites.size() << " sprites, " << definitions.tiles.size()
                         << " tile definitions, " << frames.size() << " animation frames (tile ids "
                         << *frames.begin() << ".." << *frames.rbegin() << ", texel alpha 0 / partial / 255: "
                         << frameAlpha[0] << " / " << frameAlpha[1] << " / " << frameAlpha[2]
                         << "); texture array " << renderer.tileLayerCount() << " layers");
    CHECK(renderer.tileLayerCount() == definitions.tiles.size() + masks.size() + frames.size());

    const Terrain terrain = kr::sim::generateTerrain({32, 32, 1});
    renderer.setTerrain(terrain.view(), 1);
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());
    const auto pixels = target.render(renderer, {16.0F, 16.0F, 1}, std::nullopt, 17);
    CHECK(std::count(pixels.begin(), pixels.end(), std::uint8_t{0}) <
          static_cast<std::ptrdiff_t>(pixels.size()));
}
