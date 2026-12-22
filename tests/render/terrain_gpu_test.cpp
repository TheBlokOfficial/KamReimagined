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
#include <kr/data/tile_overlays.hpp>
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
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <optional>
#include <set>
#include <span>
#include <string>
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

    // ---- Checkerboard tile: KaM's water tile 192 is a 1-texel checkerboard of two colours ----

    using Rgb = std::array<int, 3>;
    constexpr Rgb kCheckerA{220, 60, 60};
    constexpr Rgb kCheckerB{60, 60, 220};
    // Centre (3, 3) of a 6 x 6 map puts map texel (0, 0) at pixel (104, 54) at texel scale 1 and (8, -42)
    // at 2.
    constexpr std::int32_t kCheckerMap = 6;

    // Tile 0 grey, tile 1 the checkerboard.
    std::vector<kr::data::RxxSprite> checkerTileset() {
        std::vector<kr::data::RxxSprite> sprites(2);
        for (std::size_t tile = 0; tile < sprites.size(); ++tile) {
            auto& sprite = sprites[tile];
            sprite.index = static_cast<std::int32_t>(tile + 1);
            sprite.present = true;
            sprite.width = 32;
            sprite.height = 32;
            sprite.rgba.resize(32 * 32 * 4);
            for (std::size_t texel = 0; texel < 32 * 32; ++texel) {
                const Rgb colour = tile == 0
                                       ? Rgb{100, 100, 100}
                                       : (((texel % 32) + (texel / 32)) % 2 == 0 ? kCheckerA : kCheckerB);
                for (std::size_t channel = 0; channel < 3; ++channel) {
                    sprite.rgba[texel * 4 + channel] = static_cast<std::uint8_t>(colour[channel]);
                }
                sprite.rgba[texel * 4 + 3] = 255;
            }
        }
        return sprites;
    }

    // A flat 6 x 6 map whose every tile shows the checkerboard tile 1; `water` decides whether tile 1 is
    // water. Every kind but 0 has tile 1 as its base, kind 0 the grey land tile 0.
    std::vector<std::uint8_t> renderChecker(OffscreenTarget& target, bool water,
                                            const TerrainCamera& camera) {
        const Terrain terrain(kCheckerMap, kCheckerMap);
        std::vector<kr::data::TerrainBaseTile> kinds;
        for (std::int16_t kind = 0; kind < kr::sim::kTerrainKindCount; ++kind) {
            kinds.push_back({static_cast<std::uint16_t>(kind == 0 ? 0 : 1), kind});
        }
        std::vector<kr::data::TileDefinition> definitions(2);
        definitions[0].id = 0;
        definitions[1].id = 1;
        definitions[1].water = water;
        const auto tileset = checkerTileset();
        TerrainRenderer renderer = createRenderer(tileset, TerrainStyle(std::move(kinds)), {{}, definitions});

        // Saved looks keep every tile on the checkerboard tile whatever the corner kinds are.
        kr::data::SavedTerrainLook saved;
        saved.kindSnapshot.assign(terrain.view().kinds.begin(), terrain.view().kinds.end());
        kr::data::TileLook look;
        look.baseTile = 1;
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

    bool nearRgb(const Rgb& got, const Rgb& want, int tolerance) {
        return std::abs(got[0] - want[0]) <= tolerance && std::abs(got[1] - want[1]) <= tolerance &&
               std::abs(got[2] - want[2]) <= tolerance;
    }

    // Tile (2, 2) of the flat checkerboard map: the camera centre (3, 3) is viewport pixel (200, 150), the
    // tile's bottom-right corner.
    PixelRect checkerTileRect(float texelScale) {
        const int size = static_cast<int>(32.0F * texelScale);
        return {200 - size, 150 - size, 200, 150};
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

    // Precondition: an even, non-zero number of samples.
    double median(std::vector<double> samples) {
        std::sort(samples.begin(), samples.end());
        return (samples[samples.size() / 2 - 1] + samples[samples.size() / 2]) / 2.0;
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

    constexpr std::uint64_t kSeed = 1; // a fixed match seed
    kr::sim::World world(Terrain(12, 10), kSeed);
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

TEST_CASE("update() with an Overlay rectangle gives the same picture as a full upload", "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());
    const auto tileset = syntheticTileset();
    // Tile 3 for every overlay; a road with a west road neighbour turns, so a change shows in the ring.
    kr::data::TileOverlayRules rules;
    rules.digStages.fill({3, 1});
    rules.roads.fill({3, 0});
    rules.roads[kr::data::kRoadWest] = {3, 2};
    const kr::render::TerrainTileInputs inputs{{}, {}, &rules};

    Terrain terrain(12, 10);
    terrain.setTileOverlay(5, 6, kr::sim::TileOverlay::Road);
    TerrainRenderer incremental = createRenderer(tileset, syntheticStyle(), inputs);
    incremental.setTerrain(terrain.view(), 9);

    // As World marks a tile: its top-left vertex.
    const auto change = [&](std::int32_t x, std::int32_t y, kr::sim::TileOverlay overlay) {
        terrain.setTileOverlay(x, y, overlay);
        kr::sim::TerrainDirty dirty;
        dirty.include(x, y, kr::sim::TerrainDirtyMask::Overlay);
        incremental.update(terrain.view(), dirty);
    };
    change(3, 3, kr::sim::TileOverlay::Dig2);
    change(4, 6, kr::sim::TileOverlay::Road); // the road east of it gets a west neighbour
    change(3, 3, kr::sim::TileOverlay::None);
    change(7, 4, kr::sim::TileOverlay::Dig1);

    TerrainRenderer full = createRenderer(tileset, syntheticStyle(), inputs);
    full.setTerrain(terrain.view(), 9);

    for (const float texelScale : {1.0F, 1.25F, 2.0F}) {
        const TerrainCamera camera = cameraAt(6.0F, 5.0F, texelScale);
        CHECK(target.render(incremental, camera) == target.render(full, camera));
    }
}

// Prints median times and has no threshold, since they depend on the machine. The time of the call alone is
// what the caller's thread pays; with glFinish() it also covers the driver's and GPU's share of the uploads.
TEST_CASE("TerrainRenderer update time on a full map", "[render][gpu][benchmark]") {
    using Clock = std::chrono::steady_clock;
    constexpr int kSamples = 20;
    auto window = createWindowOrSkip();
    const auto tileset = syntheticTileset();

    for (const std::int32_t size : {256, 1024}) {
        CAPTURE(size);
        const std::int32_t mid = size / 2;
        Terrain terrain(size, size);
        TerrainRenderer renderer = createRenderer(tileset, syntheticStyle());
        renderer.setTerrain(terrain.view(), 9);
        const kr::sim::TerrainDirty dirty{.rect = {0, 0, size + 1, size + 1},
                                          .mask = kr::sim::TerrainDirtyMask::Height |
                                                  kr::sim::TerrainDirtyMask::Kind |
                                                  kr::sim::TerrainDirtyMask::Overlay};

        std::vector<double> callMs;
        std::vector<double> finishedMs;
        for (int i = 0; i < kSamples; ++i) {
            terrain.setVertexHeight(mid, mid, static_cast<std::uint8_t>(i + 1));
            terrain.setVertexKind(mid, mid, static_cast<TerrainKind>(i % 3 + 1));
            terrain.setTileOverlay(mid, mid,
                                   i % 2 == 0 ? kr::sim::TileOverlay::Road : kr::sim::TileOverlay::None);
            glFinish();
            const auto start = Clock::now();
            renderer.update(terrain.view(), dirty);
            const auto returned = Clock::now();
            glFinish();
            const auto finished = Clock::now();
            callMs.push_back(std::chrono::duration<double, std::milli>(returned - start).count());
            finishedMs.push_back(std::chrono::duration<double, std::milli>(finished - start).count());
        }

        std::cout << "TerrainRenderer::update full map, size " << size << ": call median " << median(callMs)
                  << " ms, call with glFinish median " << median(finishedMs) << " ms\n";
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

TEST_CASE("water is sampled nearest like land at every texel scale", "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());

    // Flat land is unlit; flat water gets the water light, colour * (1 + 11 / 255), as one GPU rounding of
    // it.
    const bool water = GENERATE(false, true);
    const float scale = GENERATE(1.0F, 1.5F, 2.0F, 4.0F);
    INFO((water ? "water" : "land") << ", texel scale " << scale);
    const auto lit = [&](const Rgb& colour) {
        Rgb result = colour;
        if (water) {
            for (int& channel : result) {
                channel = (channel * 266 + 127) / 255;
            }
        }
        return result;
    };
    const Rgb wantA = lit(kCheckerA);
    const Rgb wantB = lit(kCheckerB);

    // Every pixel is one texel's exact colour, never a mix. At whole scales the texels are aligned to pixels,
    // so each pixel is exactly the texel under it (map texel (0, 0) at pixel 200 - 96 s).
    const auto pixels = renderChecker(target, water, cameraAt(3.0F, 3.0F, scale));
    const PixelRect tile = checkerTileRect(scale);
    const int whole = static_cast<int>(scale);
    const bool aligned = static_cast<float>(whole) == scale;
    const int originX = 200 - 96 * whole;
    const int originY = 150 - 96 * whole;
    int seenA = 0;
    for (int y = tile.y0; y < tile.y1; ++y) {
        for (int x = tile.x0; x < tile.x1; ++x) {
            const Rgb got = pixelAt(pixels, x, y);
            const bool a = nearRgb(got, wantA, 1);
            if (!a && !nearRgb(got, wantB, 1)) {
                FAIL("pixel (" << x << ", " << y << ") is " << got[0] << "," << got[1] << "," << got[2]
                               << ", not a texel colour");
            }
            const bool underA = ((x - originX) / whole + (y - originY) / whole) % 2 == 0;
            if (aligned && a != underA) {
                FAIL("pixel (" << x << ", " << y << ") is not the colour of the texel under it");
            }
            seenA += a ? 1 : 0;
        }
    }
    CHECK(seenA > 0);
    CHECK(seenA < (tile.x1 - tile.x0) * (tile.y1 - tile.y0));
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
            for (const auto& [dx, dy] :
                 {std::pair{0, 0}, std::pair{1, 0}, std::pair{1, 1}, std::pair{0, 1}}) {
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
