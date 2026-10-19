// GPU seam tests for the terrain renderer: render into an offscreen framebuffer cleared to magenta and check
// that no magenta survives inside the map's projected area (a crack between tiles or a missing tile would
// show it). They need a GL 4.6 driver; when no window or context can be created the tests are skipped, not
// failed. Set KR_RENDER_DUMP_DIR to a directory to also get BMP screenshots of the real-tileset test.

#include "gpu_test_support.hpp"

#include <kr/data/kam_tiles.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/terrain_transitions.hpp>
#include <kr/data/tile_look_conversion.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/render/terrain_picking.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_generator.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <vector>

namespace fs = std::filesystem;

using gpu_test::createRenderer;
using gpu_test::createWindowOrSkip;
using gpu_test::OffscreenTarget;
using kr::render::TerrainCamera;
using kr::render::TerrainPick;
using kr::render::TerrainRenderer;
using kr::render::TerrainStyle;
using kr::render::Viewport;
using kr::sim::Terrain;
using kr::sim::TerrainKind;

namespace {

    constexpr Viewport kViewport{400, 300};
    // Screen pixels per texel; the fractional ones are KaM Remake's zoom 1 and 2 (40 and 80 px per tile) and
    // a zoomed-out view.
    constexpr std::array<float, 7> kTexelScales{0.5F, 1.0F, 1.25F, 2.0F, 2.5F, 3.0F, 4.0F};

    constexpr TerrainCamera cameraAt(float centreX, float centreY, float texelScale) {
        return {centreX, centreY, 32.0F * texelScale};
    }

    // Four opaque 32 x 32 tiles with texel detail; green never reaches 0, so no lighting can turn them
    // magenta.
    std::vector<kr::data::RxxSprite> syntheticTileset() {
        std::vector<kr::data::RxxSprite> sprites(4);
        for (std::size_t tile = 0; tile < sprites.size(); ++tile) {
            auto& sprite = sprites[tile];
            sprite.index = static_cast<std::int32_t>(tile + 1);
            sprite.present = true;
            sprite.width = 32;
            sprite.height = 32;
            sprite.rgba.resize(32 * 32 * 4);
            for (std::size_t texel = 0; texel < 32 * 32; ++texel) {
                const bool checker = ((texel % 32) / 4 + (texel / 32) / 4) % 2 == 0;
                sprite.rgba[texel * 4 + 0] = static_cast<std::uint8_t>(40 + 50 * tile);
                sprite.rgba[texel * 4 + 1] = static_cast<std::uint8_t>(checker ? 120 : 90);
                sprite.rgba[texel * 4 + 2] = static_cast<std::uint8_t>(checker ? 60 : 30);
                sprite.rgba[texel * 4 + 3] = 255;
            }
        }
        return sprites;
    }

    TerrainStyle syntheticStyle() {
        std::vector<kr::data::TerrainBaseTile> kinds;
        for (std::int16_t kind = 0; kind < kr::sim::kTerrainKindCount; ++kind) {
            kinds.push_back({static_cast<std::uint16_t>(kind % 4), kind});
        }
        return TerrainStyle(std::move(kinds));
    }

    std::uint8_t spikyHeight(std::int32_t x, std::int32_t y) {
        return static_cast<std::uint8_t>((x * 37 + y * 91 + x * y * 13) % (Terrain::kMaxHeight + 1));
    }

    // Steep, irregular heights (neighbours differ by up to the full range) and mixed kinds.
    Terrain spikyTerrain(std::int32_t width, std::int32_t height) {
        Terrain terrain(width, height);
        for (std::int32_t y = 0; y <= height; ++y) {
            for (std::int32_t x = 0; x <= width; ++x) {
                terrain.setVertexHeight(x, y, spikyHeight(x, y));
                terrain.setVertexKind(x, y, static_cast<TerrainKind>((x + 2 * y) % 3 + 1));
            }
        }
        return terrain;
    }

    bool isMagenta(const std::vector<std::uint8_t>& pixels, int x, int y) {
        const std::size_t i = (static_cast<std::size_t>(y) * static_cast<std::size_t>(kViewport.width) +
                               static_cast<std::size_t>(x)) *
                              4;
        return pixels[i] == 255 && pixels[i + 1] == 0 && pixels[i + 2] == 255;
    }

    // Screen pixels certainly covered by the map: every screen column is covered from the (lifted) top edge
    // to the (lifted) bottom edge, so the band between origin.y and the bottom edge at maximum lift is
    // inside, minus a one-tile margin at the map border.
    struct PixelRect {
        int x0 = 0;
        int y0 = 0;
        int x1 = 0;
        int y1 = 0;
    };

    PixelRect coveredPixels(const TerrainCamera& camera, std::int32_t mapWidth, std::int32_t mapHeight) {
        const auto origin = kr::render::terrainOrigin(camera, kViewport);
        const float tile = camera.pixelsPerTile;
        const float maxLift = static_cast<float>(Terrain::kMaxHeight * kr::render::kLiftTexelsPerHeightNum) /
                              static_cast<float>(kr::render::kLiftTexelsPerHeightDen) * camera.texelScale();
        const float margin = tile + 2.0F;
        const auto clampX = [](float v) {
            return std::clamp(static_cast<int>(std::floor(v)), 0, kViewport.width);
        };
        const auto clampY = [](float v) {
            return std::clamp(static_cast<int>(std::floor(v)), 0, kViewport.height);
        };
        return {clampX(origin.x + margin), clampY(origin.y + margin),
                clampX(origin.x + static_cast<float>(mapWidth) * tile - margin),
                clampY(origin.y + static_cast<float>(mapHeight) * tile - maxLift - margin)};
    }

    // Returns the number of checked pixels; fails on the first magenta one.
    int checkNoMagenta(const std::vector<std::uint8_t>& pixels, const TerrainCamera& camera,
                       std::int32_t mapWidth, std::int32_t mapHeight) {
        const PixelRect rect = coveredPixels(camera, mapWidth, mapHeight);
        int checked = 0;
        for (int y = rect.y0; y < rect.y1; ++y) {
            for (int x = rect.x0; x < rect.x1; ++x) {
                if (isMagenta(pixels, x, y)) {
                    FAIL_CHECK("magenta at (" << x << ", " << y << "), camera (" << camera.centreX << ", "
                                              << camera.centreY << "), " << camera.pixelsPerTile
                                              << " px per tile");
                    return checked;
                }
                ++checked;
            }
        }
        return checked;
    }

    void sweepCameras(OffscreenTarget& target, const TerrainRenderer& renderer, std::int32_t mapWidth,
                      std::int32_t mapHeight) {
        for (const float texelScale : kTexelScales) {
            // Sub-pixel steps at every scale: 1 / 32 tile is one texel.
            for (int step = 0; step < 12; ++step) {
                const TerrainCamera camera = cameraAt(
                    static_cast<float>(mapWidth) * 0.5F + static_cast<float>(step) * 0.0173F,
                    static_cast<float>(mapHeight) * 0.5F + static_cast<float>(step) * 0.0119F, texelScale);
                const auto pixels = target.render(renderer, camera);
                CHECK(checkNoMagenta(pixels, camera, mapWidth, mapHeight) > 0);
            }
        }
    }

    // ---- Dither tile: KaM's water tile 192 is a 1-texel checkerboard of two colours ----

    using Rgb = std::array<int, 3>;
    constexpr Rgb kDitherA{220, 60, 60};
    constexpr Rgb kDitherB{60, 60, 220};
    // Centre (3, 3) of a 6 x 6 map puts map texel (0, 0) at pixel (104, 54) at texel scale 1 and (8, -42)
    // at 2.
    constexpr std::int32_t kDitherMap = 6;

    // Tile 0 grey, tile 1 the checkerboard, tile 2 a shore: the checkerboard on its left half, grey on the
    // right.
    std::vector<kr::data::RxxSprite> ditherTileset() {
        std::vector<kr::data::RxxSprite> sprites(3);
        for (std::size_t tile = 0; tile < sprites.size(); ++tile) {
            auto& sprite = sprites[tile];
            sprite.index = static_cast<std::int32_t>(tile + 1);
            sprite.present = true;
            sprite.width = 32;
            sprite.height = 32;
            sprite.rgba.resize(32 * 32 * 4);
            for (std::size_t texel = 0; texel < 32 * 32; ++texel) {
                const bool grey = tile == 0 || (tile == 2 && texel % 32 >= 16);
                const Rgb colour = grey ? Rgb{100, 100, 100}
                                        : (((texel % 32) + (texel / 32)) % 2 == 0 ? kDitherA : kDitherB);
                for (std::size_t channel = 0; channel < 3; ++channel) {
                    sprite.rgba[texel * 4 + channel] = static_cast<std::uint8_t>(colour[channel]);
                }
                sprite.rgba[texel * 4 + 3] = 255;
            }
        }
        return sprites;
    }

    // Every kind but 0 has the dither tile 1 as its base, kind 0 the grey land tile 0; the tile definitions
    // decide whether tile 1 is water. Tile 2 (the shore) is marked HasWater, and its default corner kinds
    // (all 0) are land, so the shore is found through HasWater alone. Every map tile shows `lookTile`.
    std::vector<std::uint8_t> renderDither(OffscreenTarget& target, const Terrain& terrain, bool water,
                                           const TerrainCamera& camera, std::uint16_t lookTile = 1,
                                           bool sharpBilinear = false) {
        std::vector<kr::data::TerrainBaseTile> kinds;
        for (std::int16_t kind = 0; kind < kr::sim::kTerrainKindCount; ++kind) {
            kinds.push_back({static_cast<std::uint16_t>(kind == 0 ? 0 : 1), kind});
        }
        std::vector<kr::data::TileDefinition> definitions(3);
        definitions[0].id = 0;
        definitions[1].id = 1;
        definitions[2].id = 2;
        definitions[1].water = water;
        definitions[2].hasWater = true;
        const auto tileset = ditherTileset();
        TerrainRenderer renderer = createRenderer(tileset, TerrainStyle(std::move(kinds)), {{}, definitions});
        renderer.setSharpBilinear(sharpBilinear);

        // Saved looks keep every tile on the dither tile whatever the corner kinds are.
        kr::render::SavedTerrainLook saved;
        saved.kindSnapshot.assign(terrain.view().kinds.begin(), terrain.view().kinds.end());
        kr::data::TileLook look;
        look.baseTile = lookTile;
        saved.looks.assign(static_cast<std::size_t>(terrain.width() * terrain.height()), look);
        renderer.setTerrain(terrain.view(), 1, saved);
        return target.render(renderer, camera);
    }

    Rgb pixelAt(const std::vector<std::uint8_t>& pixels, int x, int y) {
        const std::size_t i = (static_cast<std::size_t>(y) * static_cast<std::size_t>(kViewport.width) +
                               static_cast<std::size_t>(x)) *
                              4;
        return {pixels[i], pixels[i + 1], pixels[i + 2]};
    }

    // The slope is the only thing that changes between the water-average test's sections; heights rise by
    // `perRow` per tile row and 2 per column.
    Terrain slopedTerrain(int perRow) {
        Terrain terrain(kDitherMap, kDitherMap);
        for (std::int32_t y = 0; y <= kDitherMap; ++y) {
            for (std::int32_t x = 0; x <= kDitherMap; ++x) {
                terrain.setVertexHeight(x, y, static_cast<std::uint8_t>(2 * x + perRow * y));
            }
        }
        return terrain;
    }

    // Mixed kinds around the centre of a generated map, in jagged 3-vertex cells, so that tiles with two,
    // three and four kinds (and diagonals) all occur.
    Terrain mixedKindTerrain() {
        Terrain terrain = kr::sim::generateTerrain({128, 128, 1});
        constexpr std::array kPalette{TerrainKind::Grass, TerrainKind::Sand,  TerrainKind::Water,
                                      TerrainKind::Moss,  TerrainKind::Stone, TerrainKind::Dirt,
                                      TerrainKind::Swamp, TerrainKind::Snow,  TerrainKind::Gravel};
        for (std::int32_t y = 54; y <= 78; ++y) {
            for (std::int32_t x = 52; x <= 76; ++x) {
                const std::int32_t cellX = (x + (y / 2) % 2) / 3;
                const std::int32_t cellY = y / 3;
                const std::size_t pick =
                    static_cast<std::size_t>(cellX * 5 + cellY * 3 + cellX * cellY) % kPalette.size();
                terrain.setVertexKind(x, y, kPalette[pick]);
            }
        }
        return terrain;
    }

}

TEST_CASE("terrain has no cracks on flat and hilly maps over a camera sweep", "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());
    const auto tileset = syntheticTileset();

    SECTION("flat") {
        const Terrain terrain(12, 10);
        TerrainRenderer renderer = createRenderer(tileset, syntheticStyle());
        renderer.setTerrain(terrain.view(), 5);
        sweepCameras(target, renderer, terrain.width(), terrain.height());
    }
    SECTION("generated hills") {
        const Terrain terrain = kr::sim::generateTerrain({24, 20, 3});
        TerrainRenderer renderer = createRenderer(tileset, syntheticStyle());
        renderer.setTerrain(terrain.view(), 5);
        sweepCameras(target, renderer, terrain.width(), terrain.height());
    }
    SECTION("spiky heights") {
        const Terrain terrain = spikyTerrain(12, 10);
        TerrainRenderer renderer = createRenderer(tileset, syntheticStyle());
        renderer.setTerrain(terrain.view(), 5);
        sweepCameras(target, renderer, terrain.width(), terrain.height());
    }
}

TEST_CASE("update() with dirty rectangles gives the same picture as a full upload", "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());
    const auto tileset = syntheticTileset();

    kr::sim::World world(Terrain(12, 10));
    TerrainRenderer incremental = createRenderer(tileset, syntheticStyle());
    incremental.setTerrain(world.terrainView(), 9);

    for (std::int32_t y = 3; y <= 6; ++y) {
        for (std::int32_t x = 4; x <= 7; ++x) {
            world.enqueue(kr::sim::SetVertexHeight{x, y, spikyHeight(x, y)});
        }
    }
    world.tick();
    incremental.update(world.terrainView(), world.lastTerrainDirty());
    world.enqueue(kr::sim::SetVertexKind{2, 7, TerrainKind::Moss});
    world.enqueue(kr::sim::SetVertexKind{9, 2, TerrainKind::PaleGrass});
    world.enqueue(kr::sim::SetVertexKind{10, 2, TerrainKind::PaleGrass});
    world.tick();
    incremental.update(world.terrainView(), world.lastTerrainDirty());

    TerrainRenderer full = createRenderer(tileset, syntheticStyle());
    full.setTerrain(world.terrainView(), 9);

    for (const float texelScale : {1.0F, 1.25F, 2.0F}) {
        const TerrainCamera camera = cameraAt(6.0F, 5.0F, texelScale);
        CHECK(target.render(incremental, camera) == target.render(full, camera));
    }
}

TEST_CASE("drawHighlight outlines the picked tile and marks the picked vertex on the heights",
          "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());
    const auto tileset = syntheticTileset();
    Terrain terrain(12, 10);
    terrain.setVertexHeight(4, 3, 85); // 85 * 48 / 85 = 48 px up at texel scale 1
    TerrainRenderer renderer = createRenderer(tileset, syntheticStyle());
    renderer.setTerrain(terrain.view(), 9);

    // Centre (6, 5) at texel scale 1 in 400 x 300: origin (8, -10); vertex (4, 3) drawn at (136, 86 - 48).
    const TerrainCamera camera = cameraAt(6.0F, 5.0F, 1.0F);
    const auto pick = kr::render::pickTerrain(terrain.view(), camera, kViewport, {136.5F, 39.5F});
    REQUIRE(pick.has_value());
    CHECK(pick->vertexX == 4);
    CHECK(pick->vertexY == 3);

    const auto pixels = target.render(renderer, camera, TerrainPick{3, 2, 4, 3});
    const auto colourAt = [&](int x, int y) {
        const auto offset = (static_cast<std::size_t>(y) * kViewport.width + static_cast<std::size_t>(x)) * 4;
        return std::array<int, 3>{pixels[offset], pixels[offset + 1], pixels[offset + 2]};
    };
    CHECK(colourAt(136, 38) == std::array<int, 3>{255, 64, 0});    // vertex marker
    CHECK(colourAt(110, 54) == std::array<int, 3>{255, 242, 153}); // flat top edge of tile (3, 2)
}

TEST_CASE("generated world with the real KaM tileset has no cracks", "[render][gpu][kam]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());

    const auto terrainKinds = kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
    INFO(terrainKinds.error.toString());
    REQUIRE(terrainKinds.ok());
    const auto tileset = kr::data::readRxx(fs::path(kamDir) / "data" / "Sprites" / "Tileset.rxx",
                                           kr::data::RxxLayout::Standard);
    REQUIRE(tileset.ok());

    const Terrain terrain = kr::sim::generateTerrain({128, 128, 1});
    TerrainRenderer renderer =
        createRenderer(tileset.file.sprites, TerrainStyle(terrainKinds.table.baseTiles()));
    renderer.setTerrain(terrain.view(), 1);
    sweepCameras(target, renderer, terrain.width(), terrain.height());

    if (const char* dumpDir = std::getenv("KR_RENDER_DUMP_DIR"); dumpDir != nullptr) {
        const std::array<TerrainCamera, 4> shots{cameraAt(64.0F, 64.0F, 1.0F), cameraAt(64.0F, 64.0F, 2.0F),
                                                 cameraAt(64.3F, 64.2F, 3.0F), cameraAt(4.0F, 3.0F, 1.25F)};
        for (std::size_t i = 0; i < shots.size(); ++i) {
            gpu_test::writeBmp(fs::path(dumpDir) / ("terrain_" + std::to_string(i) + ".bmp"),
                               target.render(renderer, shots[i]), kViewport);
        }
    }
}

TEST_CASE("dithered water averages where it is sampled below one texel a pixel and stays nearest otherwise",
          "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());

    // Flat, non-water, texel scale 1: every pixel is exactly its texel's colour.
    SECTION("flat land at texel scale 1 stays nearest") {
        const Terrain terrain(kDitherMap, kDitherMap);
        const auto pixels = renderDither(target, terrain, false, cameraAt(3.0F, 3.0F, 1.0F));
        for (int y = 118; y < 182; ++y) {
            for (int x = 168; x < 232; ++x) {
                const bool a = ((x - 104) + (y - 54)) % 2 == 0;
                if (pixelAt(pixels, x, y) != (a ? kDitherA : kDitherB)) {
                    const Rgb got = pixelAt(pixels, x, y);
                    FAIL("pixel (" << x << ", " << y << ") is " << got[0] << "," << got[1] << "," << got[2]
                                   << ", not the texel colour");
                }
            }
        }
    }

    // Water on a slope at texel scale 1: the dither is averaged, so both colours stay out and R equals B
    // (lighting scales channels together; the 2 x 2 block holds both colours twice).
    SECTION("water on slopes at texel scale 1 averages the checkerboard") {
        const auto [perRow, top, bottom] = GENERATE(std::tuple{11, 100, 190}, std::tuple{25, 90, 150});
        INFO("height step per tile row " << perRow);
        const Terrain terrain = slopedTerrain(perRow);
        const auto pixels = renderDither(target, terrain, true, cameraAt(3.0F, 3.0F, 1.0F));
        int longestRun = 0;
        for (int y = top; y < bottom; ++y) {
            int run = 0;
            for (int x = 168; x < 232; ++x) {
                const Rgb pixel = pixelAt(pixels, x, y);
                REQUIRE(!(pixel[0] == 255 && pixel[1] == 0 && pixel[2] == 255));
                CHECK(std::abs(pixel[0] - pixel[2]) <= 8);
                const bool pure = std::abs(pixel[0] - pixel[2]) > 100;
                run = pure ? run + 1 : 0;
                longestRun = std::max(longestRun, run);
            }
        }
        CHECK(longestRun == 0);
    }

    SECTION("flat water at texel scale 1 is averaged too") {
        const Terrain terrain(kDitherMap, kDitherMap);
        const auto pixels = renderDither(target, terrain, true, cameraAt(3.0F, 3.0F, 1.0F));
        for (int y = 118; y < 182; ++y) {
            for (int x = 168; x < 232; ++x) {
                CHECK(std::abs(pixelAt(pixels, x, y)[0] - pixelAt(pixels, x, y)[2]) <= 8);
            }
        }
    }

    // Flat water at texel scale 2: nearest, so each texel is a 2 x 2 block of its pure colour (lit a little).
    SECTION("flat water at texel scale 2 keeps the checkerboard") {
        const Terrain terrain(kDitherMap, kDitherMap);
        const auto pixels = renderDither(target, terrain, true, cameraAt(3.0F, 3.0F, 2.0F));
        int seenA = 0;
        int seenB = 0;
        for (int y = 90; y < 210; ++y) {
            for (int x = 140; x < 260; ++x) {
                const bool a = ((x - 8) / 2 + (y + 42) / 2) % 2 == 0;
                const Rgb pixel = pixelAt(pixels, x, y);
                const int difference = pixel[0] - pixel[2];
                if (a ? difference < 100 : difference > -100) {
                    FAIL("pixel (" << x << ", " << y << ") is not the texel's pure colour");
                }
                (a ? seenA : seenB) += 1;
            }
        }
        CHECK(seenA > 0);
        CHECK(seenB > 0);
    }

    // KaM Remake's zoom 1 (40 px per tile, texel scale 1.25) still averages: some texels cover two pixel
    // columns, and nearest sampling would show them as stripes. Origin (80, 30): tile (2, 2) is 160..199.
    SECTION("flat water at texel scale 1.25 is averaged") {
        const Terrain terrain(kDitherMap, kDitherMap);
        const auto pixels = renderDither(target, terrain, true, cameraAt(3.0F, 3.0F, 1.25F));
        for (int y = 112; y < 148; ++y) {
            for (int x = 162; x < 198; ++x) {
                CHECK(std::abs(pixelAt(pixels, x, y)[0] - pixelAt(pixels, x, y)[2]) <= 8);
            }
        }
    }

    // KaM Remake's zoom 2 (80 px per tile, texel scale 2.5) keeps every pixel a pure texel colour.
    SECTION("flat water at texel scale 2.5 keeps the checkerboard") {
        const Terrain terrain(kDitherMap, kDitherMap);
        const auto pixels = renderDither(target, terrain, true, cameraAt(3.0F, 3.0F, 2.5F));
        int seenA = 0;
        int seenB = 0;
        for (int y = 90; y < 210; ++y) {
            for (int x = 140; x < 260; ++x) {
                const int difference = pixelAt(pixels, x, y)[0] - pixelAt(pixels, x, y)[2];
                if (std::abs(difference) < 100) {
                    FAIL("pixel (" << x << ", " << y << ") is not a pure texel colour");
                }
                (difference > 0 ? seenA : seenB) += 1;
            }
        }
        CHECK(seenA > 0);
        CHECK(seenB > 0);
    }
}

namespace {

    struct PixelMix {
        int pure = 0;     // one texel colour, R and B far apart
        int balanced = 0; // both checkerboard colours equally, R close to B
    };

    // Pixels of the rectangle [x0, x1) x [y0, y1) by how they mix kDitherA and kDitherB.
    PixelMix countMix(const std::vector<std::uint8_t>& pixels, int x0, int y0, int x1, int y1) {
        PixelMix mix;
        for (int y = y0; y < y1; ++y) {
            for (int x = x0; x < x1; ++x) {
                const Rgb pixel = pixelAt(pixels, x, y);
                const int difference = std::abs(pixel[0] - pixel[2]);
                mix.pure += difference > 100 ? 1 : 0;
                mix.balanced += difference <= 8 ? 1 : 0;
            }
        }
        return mix;
    }

}

TEST_CASE("the water average follows the screen's texel scale and covers shore dithers", "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());

    // A gentle slope squeezes the footprint past 0.75 texels a pixel at texel scale 1.5, but the scale is
    // above 1 / 0.75, so the slope stays nearest like flat water.
    SECTION("water on a gentle slope at texel scale 1.5 stays nearest") {
        const auto pixels = renderDither(target, slopedTerrain(11), true, cameraAt(3.0F, 3.0F, 1.5F));
        const PixelMix mix = countMix(pixels, 100, 40, 300, 200);
        CHECK(mix.pure > 10000);
        CHECK(mix.balanced < mix.pure / 10);
    }

    // Tile 2's checkerboard half (pixels 168..183 at texel scale 1) is found by waterDitherMasks() and
    // averaged like the water tile; its grey half (184..199) keeps the exact texel colour.
    SECTION("a shore's dither half is averaged at texel scale 1, its land half stays nearest") {
        const Terrain terrain(kDitherMap, kDitherMap);
        const auto pixels = renderDither(target, terrain, true, cameraAt(3.0F, 3.0F, 1.0F), 2);
        for (int y = 118; y < 150; ++y) {
            for (int x = 168; x < 184; ++x) {
                INFO("pixel (" << x << ", " << y << ")");
                CHECK(std::abs(pixelAt(pixels, x, y)[0] - pixelAt(pixels, x, y)[2]) <= 8);
            }
            for (int x = 184; x < 200; ++x) {
                INFO("pixel (" << x << ", " << y << ")");
                CHECK(pixelAt(pixels, x, y) == Rgb{100, 100, 100});
            }
        }
    }

    SECTION("a shore keeps its checkerboard at texel scale 2") {
        const Terrain terrain(kDitherMap, kDitherMap);
        const auto pixels = renderDither(target, terrain, true, cameraAt(3.0F, 3.0F, 2.0F), 2);
        // Origin (8, -42): the checkerboard half of tile (2, 2) is pixels 136..167 x 86..149.
        CHECK(countMix(pixels, 136, 86, 168, 150).pure == 32 * 64);
    }
}

namespace {

    // ---- Shore scene: shores with animations, rotation and layers ----

    using Texel = std::array<std::uint8_t, 4>;
    constexpr Rgb kGrey{100, 100, 100};
    constexpr Rgb kDitherMean{140, 60, 140}; // mean of kDitherA and kDitherB
    constexpr Texel kGreen{0, 200, 0, 255};
    constexpr Texel kLandA{200, 200, 0, 255};
    constexpr Texel kLandB{0, 200, 200, 255};

    // Tile ids of shoreScene(). Tiles 2 and 3 are shores: the dither checkerboard on their left half, grey
    // land on the right.
    constexpr std::uint16_t kShoreTile = 2;
    constexpr std::uint16_t kAnimatedShoreTile = 3;
    constexpr std::uint16_t kLandCheckerTile = 5;
    constexpr std::uint8_t kWaterKind = 1;
    constexpr std::uint8_t kShoreKind = 2;
    constexpr std::uint8_t kHalfMaskImage = 0;
    constexpr std::uint8_t kFullMaskImage = 1;

    template <class Fill> kr::data::RxxSprite makeSprite(std::size_t tile, Fill fill) {
        kr::data::RxxSprite sprite;
        sprite.index = static_cast<std::int32_t>(tile + 1);
        sprite.present = true;
        sprite.width = 32;
        sprite.height = 32;
        sprite.rgba.resize(32 * 32 * 4);
        for (std::size_t texel = 0; texel < 32 * 32; ++texel) {
            const Texel colour = fill(texel % 32, texel / 32);
            std::copy(colour.begin(), colour.end(),
                      sprite.rgba.begin() + static_cast<std::ptrdiff_t>(texel * 4));
        }
        return sprite;
    }

    Texel ditherTexelAt(std::size_t x, std::size_t y) {
        const Rgb colour = (x + y) % 2 == 0 ? kDitherA : kDitherB;
        return {static_cast<std::uint8_t>(colour[0]), static_cast<std::uint8_t>(colour[1]),
                static_cast<std::uint8_t>(colour[2]), 255};
    }

    struct ShoreScene {
        std::vector<kr::data::RxxSprite> tileset;
        std::vector<kr::data::TileDefinition> definitions;
        std::vector<kr::data::TerrainBaseTile> kinds;
        std::vector<std::uint16_t> maskTiles;
        kr::data::TileLook look;
    };

    // Tiles: 0 grey land, 1 water (the dither checkerboard), 2 and 3 shores, 4 an animation frame (green on
    // its right half, see-through on the left), 5 a land checkerboard, 6 a mask (opaque on the left half), 7
    // a mask (opaque everywhere). Kind 1 is water, kind 2 the shore tile 2 (a land kind showing water), kind
    // 3 the land checkerboard, every other kind grey land. Tile 3 plays tile 4 as an animation layer.
    ShoreScene shoreScene() {
        ShoreScene scene;
        const auto shore = [](std::size_t x, std::size_t y) {
            return x < 16 ? ditherTexelAt(x, y) : Texel{kGrey[0], kGrey[1], kGrey[2], 255};
        };
        scene.tileset.push_back(
            makeSprite(0, [](std::size_t, std::size_t) { return Texel{100, 100, 100, 255}; }));
        scene.tileset.push_back(makeSprite(1, ditherTexelAt));
        scene.tileset.push_back(makeSprite(2, shore));
        scene.tileset.push_back(makeSprite(3, shore));
        scene.tileset.push_back(
            makeSprite(4, [](std::size_t x, std::size_t) { return x < 16 ? Texel{0, 0, 0, 0} : kGreen; }));
        scene.tileset.push_back(
            makeSprite(5, [](std::size_t x, std::size_t y) { return (x + y) % 2 == 0 ? kLandA : kLandB; }));
        scene.tileset.push_back(makeSprite(6, [](std::size_t x, std::size_t) {
            return Texel{static_cast<std::uint8_t>(x < 16 ? 255 : 0), 0, 0, 255};
        }));
        scene.tileset.push_back(
            makeSprite(7, [](std::size_t, std::size_t) { return Texel{255, 0, 0, 255}; }));

        scene.definitions.resize(scene.tileset.size());
        for (std::size_t id = 0; id < scene.definitions.size(); ++id) {
            scene.definitions[id].id = static_cast<std::uint16_t>(id);
        }
        scene.definitions[1].water = true;
        scene.definitions[kShoreTile].hasWater = true;
        scene.definitions[kAnimatedShoreTile].hasWater = true;
        scene.definitions[kAnimatedShoreTile].animLayers.push_back({1, {5}}); // anim id 5 = tile 4

        for (std::int16_t kind = 0; kind < kr::sim::kTerrainKindCount; ++kind) {
            std::uint16_t tile = 0;
            tile = kind == kWaterKind ? 1 : tile;
            tile = kind == kShoreKind ? kShoreTile : tile;
            tile = kind == 3 ? kLandCheckerTile : tile;
            scene.kinds.push_back({tile, kind});
        }
        scene.maskTiles.assign(kr::data::kMaskImageCount, 6);
        scene.maskTiles[kFullMaskImage] = 7;
        return scene;
    }

    // Every tile of a flat 6 x 6 map shows scene.look; camera and geometry as in renderDither().
    std::vector<std::uint8_t> renderShoreScene(OffscreenTarget& target, const ShoreScene& scene,
                                               const TerrainCamera& camera) {
        const Terrain terrain(kDitherMap, kDitherMap);
        TerrainRenderer renderer =
            createRenderer(scene.tileset, TerrainStyle(scene.kinds), {scene.maskTiles, scene.definitions});
        kr::render::SavedTerrainLook saved;
        saved.kindSnapshot.assign(terrain.view().kinds.begin(), terrain.view().kinds.end());
        saved.looks.assign(static_cast<std::size_t>(terrain.width() * terrain.height()), scene.look);
        renderer.setTerrain(terrain.view(), 1, saved);
        return target.render(renderer, camera);
    }

    bool nearRgb(const Rgb& got, const Rgb& want, int tolerance = 2) {
        return std::abs(got[0] - want[0]) <= tolerance && std::abs(got[1] - want[1]) <= tolerance &&
               std::abs(got[2] - want[2]) <= tolerance;
    }

    // Pixels of [x0, x1) x [y0, y1) that `matches` rejects.
    template <class Matches>
    int countMismatches(const std::vector<std::uint8_t>& pixels, int x0, int y0, int x1, int y1,
                        Matches matches) {
        int bad = 0;
        for (int y = y0; y < y1; ++y) {
            for (int x = x0; x < x1; ++x) {
                bad += matches(x, y, pixelAt(pixels, x, y)) ? 0 : 1;
            }
        }
        return bad;
    }

    // Tile (2, 2) at texel scale 1 in a 6 x 6 map centred on (3, 3) covers pixels 168..199 x 118..149.
    constexpr int kTileX = 168;
    constexpr int kTileY = 118;

    int notDitherMean(const std::vector<std::uint8_t>& pixels, int x0, int y0, int x1, int y1) {
        return countMismatches(pixels, x0, y0, x1, y1,
                               [](int, int, const Rgb& got) { return nearRgb(got, kDitherMean); });
    }

    int notColour(const std::vector<std::uint8_t>& pixels, int x0, int y0, int x1, int y1, const Rgb& want) {
        return countMismatches(pixels, x0, y0, x1, y1,
                               [&](int, int, const Rgb& got) { return nearRgb(got, want, 0); });
    }

}

TEST_CASE("a shore is a dither only through HasWater or a water corner kind", "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());
    ShoreScene scene = shoreScene();
    scene.look.baseTile = kShoreTile;
    const TerrainCamera camera = cameraAt(3.0F, 3.0F, 1.0F);

    // The shore's default corner kinds are all 0, a grey land kind here.
    SECTION("neither: the checkerboard half stays nearest") {
        scene.definitions[kShoreTile].hasWater = false;
        const auto pixels = renderShoreScene(target, scene, camera);
        CHECK(countMix(pixels, kTileX, kTileY, kTileX + 16, kTileY + 32).pure == 16 * 32);
    }

    SECTION("HasWater: the checkerboard half is averaged") {
        const auto pixels = renderShoreScene(target, scene, camera);
        CHECK(notDitherMean(pixels, kTileX, kTileY, kTileX + 16, kTileY + 32) == 0);
    }

    SECTION("a water corner kind: the checkerboard half is averaged") {
        scene.definitions[kShoreTile].hasWater = false;
        scene.definitions[kShoreTile].cornerKinds = {kWaterKind, kWaterKind, 0, 0};
        const auto pixels = renderShoreScene(target, scene, camera);
        CHECK(notDitherMean(pixels, kTileX, kTileY, kTileX + 16, kTileY + 32) == 0);
    }
}

TEST_CASE("a shore with a dither mask and animation frames reads its frames after the mask",
          "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());
    ShoreScene scene = shoreScene();
    scene.look.baseTile = kAnimatedShoreTile;

    // The animation frame (tile 4) is green on the shore's land half and see-through over its dither half.
    // Frames are found 32 words after the offset the dither mask starts at; read from the mask instead, they
    // would not show.
    const auto pixels = renderShoreScene(target, scene, cameraAt(3.0F, 3.0F, 1.0F));
    CHECK(notDitherMean(pixels, kTileX, kTileY, kTileX + 16, kTileY + 32) == 0);
    CHECK(notColour(pixels, kTileX + 16, kTileY, kTileX + 32, kTileY + 32,
                    {kGreen[0], kGreen[1], kGreen[2]}) == 0);
}

TEST_CASE("a rotated shore averages the half its mask marks after the turn", "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());
    ShoreScene scene = shoreScene();
    scene.look.baseTile = kShoreTile;
    const TerrainCamera camera = cameraAt(3.0F, 3.0F, 1.0F);

    // Rotation 1 turns the image a quarter clockwise: its left half becomes the top half.
    SECTION("rotation 1: the top half is averaged, the bottom half is land") {
        scene.look.rotation = 1;
        const auto pixels = renderShoreScene(target, scene, camera);
        CHECK(notDitherMean(pixels, kTileX, kTileY, kTileX + 32, kTileY + 16) == 0);
        CHECK(notColour(pixels, kTileX, kTileY + 16, kTileX + 32, kTileY + 32, kGrey) == 0);
    }

    SECTION("rotation 3: the bottom half is averaged, the top half is land") {
        scene.look.rotation = 3;
        const auto pixels = renderShoreScene(target, scene, camera);
        CHECK(notDitherMean(pixels, kTileX, kTileY + 16, kTileX + 32, kTileY + 32) == 0);
        CHECK(notColour(pixels, kTileX, kTileY, kTileX + 32, kTileY + 16, kGrey) == 0);
    }

    SECTION("rotation 2: the right half is averaged, the left half is land") {
        scene.look.rotation = 2;
        const auto pixels = renderShoreScene(target, scene, camera);
        CHECK(notDitherMean(pixels, kTileX + 16, kTileY, kTileX + 32, kTileY + 32) == 0);
        CHECK(notColour(pixels, kTileX, kTileY, kTileX + 16, kTileY + 32, kGrey) == 0);
    }
}

TEST_CASE("a water dither used as a transition layer over land is averaged, the land stays nearest",
          "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());
    ShoreScene scene = shoreScene();
    scene.look.baseTile = kLandCheckerTile; // a land checkerboard: averaging it would be visible
    const TerrainCamera camera = cameraAt(3.0F, 3.0F, 1.0F);

    const auto landChecker = [](int x, int y, const Rgb& got) {
        const Texel want = (x + y) % 2 == 0 ? kLandA : kLandB;
        return got == Rgb{want[0], want[1], want[2]};
    };

    // The water layer shows through the mask's left half; the right half is the land base.
    SECTION("a water kind's layer") {
        scene.look.layers[0] = {kWaterKind, kHalfMaskImage, 0, 0};
        const auto pixels = renderShoreScene(target, scene, camera);
        CHECK(notDitherMean(pixels, kTileX, kTileY, kTileX + 16, kTileY + 32) == 0);
        CHECK(countMismatches(pixels, kTileX + 16, kTileY, kTileX + 32, kTileY + 32, landChecker) == 0);
    }

    // The whole mask is opaque: the layer's tile is the shore, its dither half is averaged and its land half
    // is exactly its texels.
    SECTION("a shore tile's layer") {
        scene.look.layers[0] = {kShoreKind, kFullMaskImage, 0, 0};
        const auto pixels = renderShoreScene(target, scene, camera);
        CHECK(notDitherMean(pixels, kTileX, kTileY, kTileX + 16, kTileY + 32) == 0);
        CHECK(notColour(pixels, kTileX + 16, kTileY, kTileX + 32, kTileY + 32, kGrey) == 0);
    }

    SECTION("at texel scale 2 the layer's dither stays nearest") {
        scene.look.layers[0] = {kWaterKind, kFullMaskImage, 0, 0};
        const auto pixels = renderShoreScene(target, scene, cameraAt(3.0F, 3.0F, 2.0F));
        // Origin (8, -42): tile (2, 2) is pixels 136..199 x 86..149.
        CHECK(countMix(pixels, 136, 86, 200, 150).pure == 64 * 64);
    }
}

TEST_CASE("sharp bilinear blends only the pixels straddling a texel edge", "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());
    const Terrain terrain(kDitherMap, kDitherMap);

    SECTION("at a whole texel scale it is plain nearest") {
        const TerrainCamera camera = cameraAt(3.0F, 3.0F, 2.0F);
        CHECK(renderDither(target, terrain, false, camera, 1, true) ==
              renderDither(target, terrain, false, camera));
    }

    // At 1.5 pixels a texel, tile (2, 2) covers pixels 152..199 x 102..149; every third pixel column and row
    // straddles a texel edge.
    SECTION("at texel scale 1.5 texel interiors stay pure and edge pixels blend") {
        const TerrainCamera camera = cameraAt(3.0F, 3.0F, 1.5F);
        const PixelMix nearest = countMix(renderDither(target, terrain, false, camera), 152, 102, 200, 150);
        CHECK(nearest.balanced == 0);
        const PixelMix sharp =
            countMix(renderDither(target, terrain, false, camera, 1, true), 152, 102, 200, 150);
        CHECK(sharp.pure > 48 * 48 / 4);
        CHECK(sharp.balanced > 48 * 48 / 4);
    }
}

TEST_CASE("generated world with the full KaM style: no cracks and mixed kinds", "[render][gpu][kam]") {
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
    const auto maskTiles = kr::data::maskImageTiles(transitions.transitions);
    INFO(maskTiles.message);
    REQUIRE(maskTiles.ok());
    const auto definitions =
        kr::data::readKamTiles(fs::path(kamDir) / "data" / "defines" / "tiles.json", kinds.table);
    INFO(definitions.error.toString());
    REQUIRE(definitions.ok());
    const auto tileset = kr::data::readRxx(fs::path(kamDir) / "data" / "Sprites" / "Tileset.rxx",
                                           kr::data::RxxLayout::Standard);
    REQUIRE(tileset.ok());

    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());

    const Terrain terrain = mixedKindTerrain();
    const TerrainStyle style(kinds.table.baseTiles(), transitions.transitions);

    // The scene must contain what the test is about: tiles with mask layers, including three and four kinds.
    int layered = 0;
    int threeOrMoreKinds = 0;
    const auto view = terrain.view();
    for (std::int32_t y = 54; y < 78; ++y) {
        for (std::int32_t x = 52; x < 76; ++x) {
            layered += kr::render::computedTileLook(view, style, x, y, 1).layers[0].kind != 0 ? 1 : 0;
            std::set<std::uint8_t> distinct;
            for (const auto [dx, dy] : {std::pair{0, 0}, std::pair{1, 0}, std::pair{1, 1}, std::pair{0, 1}}) {
                distinct.insert(view.kinds[static_cast<std::size_t>((y + dy) * view.vertexWidth() + x + dx)]);
            }
            threeOrMoreKinds += distinct.size() >= 3 ? 1 : 0;
        }
    }
    CHECK(layered > 50);
    CHECK(threeOrMoreKinds > 10);

    TerrainRenderer renderer =
        createRenderer(tileset.file.sprites, style, {maskTiles.tileIds, definitions.tiles});
    renderer.setTerrain(view, 1);
    sweepCameras(target, renderer, terrain.width(), terrain.height());

    if (const char* dumpDir = std::getenv("KR_RENDER_DUMP_DIR"); dumpDir != nullptr) {
        fs::create_directories(dumpDir);
        const std::array<TerrainCamera, 5> shots{cameraAt(64.0F, 66.0F, 1.0F), cameraAt(64.0F, 66.0F, 2.0F),
                                                 cameraAt(62.5F, 64.5F, 2.5F), cameraAt(70.0F, 70.0F, 2.0F),
                                                 cameraAt(58.0F, 60.0F, 1.25F)};
        for (std::size_t i = 0; i < shots.size(); ++i) {
            gpu_test::writeBmp(fs::path(dumpDir) / ("terrain_layers_" + std::to_string(i) + ".bmp"),
                               target.render(renderer, shots[i]), kViewport);
        }
    }
}
