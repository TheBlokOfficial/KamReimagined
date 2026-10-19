// GPU tests of the sprite path: synthetic sprites land on exactly the expected pixels with straight alpha
// blending, and the real trees archive draws map objects over the real terrain. Same GL rules as
// terrain_gpu_test.cpp; KR_RENDER_DUMP_DIR also gets BMP screenshots of the real-data test.

#include "gpu_test_support.hpp"

#include <kr/data/map_elements.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/render/map_object_layer.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_generator.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

using gpu_test::createWindowOrSkip;
using gpu_test::OffscreenTarget;
using kr::render::SpriteInstance;
using kr::render::SpriteRenderer;
using kr::render::TerrainCamera;
using kr::render::Viewport;

namespace {

    constexpr Viewport kViewport{400, 300};

    struct Rgb {
        int r = 0;
        int g = 0;
        int b = 0;
    };

    Rgb pixelAt(const std::vector<std::uint8_t>& pixels, Viewport size, int x, int y) {
        const std::size_t i = (static_cast<std::size_t>(y) * static_cast<std::size_t>(size.width) +
                               static_cast<std::size_t>(x)) *
                              4;
        return {pixels[i], pixels[i + 1], pixels[i + 2]};
    }

    bool isMagenta(const Rgb& colour) {
        return colour.r == 255 && colour.g == 0 && colour.b == 255;
    }

    kr::data::RxxSprite solidSprite(std::uint16_t width, std::uint16_t height, std::uint8_t red,
                                    std::uint8_t alpha) {
        kr::data::RxxSprite sprite;
        sprite.present = true;
        sprite.width = width;
        sprite.height = height;
        for (std::size_t i = 0; i < std::size_t{width} * height; ++i) {
            sprite.rgba.insert(sprite.rgba.end(), {red, 0, 0, alpha});
        }
        return sprite;
    }

    SpriteRenderer createSprites(std::span<const kr::data::RxxSprite> sprites) {
        auto created = SpriteRenderer::create(sprites);
        INFO(created.error);
        REQUIRE(created.ok());
        return std::move(*created.renderer);
    }

}

TEST_CASE("sprites cover exactly their pixels at zoom 1 and 2 and blend with straight alpha",
          "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());

    const std::vector<kr::data::RxxSprite> sprites{solidSprite(4, 3, 255, 255), solidSprite(2, 2, 0, 128),
                                                   kr::data::RxxSprite{}};
    const SpriteRenderer renderer = createSprites(sprites);
    CHECK(renderer.pageCount() == 1);
    const std::vector<SpriteInstance> instances{
        {10, 70, 0, 0}, {12, 71, 1, 0}, {100, 100, 2, 0}, {150, 100, 99, 0}};

    // Zoom 1: one sprite pixel per screen pixel; origin (0, -50).
    const TerrainCamera zoom1{5.0F, 5.0F, 40.0F};
    const auto pixels = target.renderWith([&] { renderer.draw(instances, zoom1, kViewport); });
    std::size_t covered = 0;
    for (int y = 0; y < kViewport.height; ++y) {
        for (int x = 0; x < kViewport.width; ++x) {
            covered += isMagenta(pixelAt(pixels, kViewport, x, y)) ? 0 : 1;
        }
    }
    CHECK(covered == 12);
    const Rgb red = pixelAt(pixels, kViewport, 10, 20);
    CHECK((red.r == 255 && red.g == 0 && red.b == 0));
    CHECK(pixelAt(pixels, kViewport, 11, 22).r == 255);
    const Rgb shaded = pixelAt(pixels, kViewport, 13, 22); // half-transparent black over red
    CHECK((shaded.r >= 125 && shaded.r <= 129 && shaded.g == 0 && shaded.b == 0));

    // Zoom 2: every sprite pixel is 2 x 2 screen pixels; origin (200, 150).
    const TerrainCamera zoom2{0.0F, 0.0F, 80.0F};
    const std::vector<SpriteInstance> single{{10, 60, 0, 0}};
    const auto zoomed = target.renderWith([&] { renderer.draw(single, zoom2, kViewport); });
    CHECK(pixelAt(zoomed, kViewport, 220, 270).r == 255);
    CHECK(pixelAt(zoomed, kViewport, 227, 275).r == 255);
    CHECK(isMagenta(pixelAt(zoomed, kViewport, 228, 275)));
    CHECK(isMagenta(pixelAt(zoomed, kViewport, 227, 276)));
    CHECK(isMagenta(pixelAt(zoomed, kViewport, 219, 270)));
}

TEST_CASE("map objects of the real trees archive draw over the real terrain", "[render][gpu][kam]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    auto window = createWindowOrSkip();
    constexpr Viewport kShot{800, 600};
    OffscreenTarget target(kShot);
    REQUIRE(target.complete());

    const fs::path kam(kamDir);
    const auto kinds = kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
    REQUIRE(kinds.ok());
    const auto tileset =
        kr::data::readRxx(kam / "data" / "Sprites" / "Tileset.rxx", kr::data::RxxLayout::Standard);
    REQUIRE(tileset.ok());
    const auto trees =
        kr::data::readRxx(kam / "data" / "Sprites" / "Trees_a.rxx", kr::data::RxxLayout::Standard);
    REQUIRE(trees.ok());
    const auto elements = kr::data::readMapElements(kam / "data" / "defines" / "mapelem.dat");
    INFO(elements.message);
    REQUIRE(elements.ok());

    // A hilly generated world with every drawable object id on every other tile of a block.
    kr::sim::Terrain terrain = kr::sim::generateTerrain({48, 48, 3});
    std::int32_t tile = 0;
    for (std::size_t id = 0; id < kr::data::kMapElementCount; ++id) {
        if (elements.elements[id].frameCount == 0 || id == kr::data::kMapElementBlock) {
            continue;
        }
        terrain.setTileObject(6 + (tile % 18) * 2, 6 + (tile / 18) * 2, static_cast<std::uint8_t>(id));
        ++tile;
    }
    kr::render::TerrainRenderer ground =
        gpu_test::createRenderer(tileset.file.sprites, kr::render::TerrainStyle(kinds.table.baseTiles()));
    ground.setTerrain(terrain.view(), 3);
    kr::render::MapObjectLayer objects(createSprites(trees.file.sprites),
                                       kr::render::spriteGeometry(trees.file.sprites), elements.elements);

    const std::array<TerrainCamera, 3> shots{TerrainCamera{24.0F, 16.0F, 40.0F},
                                             TerrainCamera{24.0F, 26.0F, 40.0F},
                                             TerrainCamera{20.0F, 14.0F, 80.0F}};
    for (std::size_t i = 0; i < shots.size(); ++i) {
        const auto bare = target.renderWith([&] { ground.draw(shots[i], kShot, 7); });
        const auto withObjects = target.renderWith([&] {
            ground.draw(shots[i], kShot, 7);
            objects.draw(terrain.view(), shots[i], kShot, 7);
        });
        std::size_t changed = 0;
        for (std::size_t p = 0; p < bare.size(); p += 4) {
            changed += bare[p] != withObjects[p] || bare[p + 1] != withObjects[p + 1] ||
                               bare[p + 2] != withObjects[p + 2]
                           ? 1
                           : 0;
        }
        INFO("shot " << i);
        CHECK(changed > 5000);
        if (const char* dumpDir = std::getenv("KR_RENDER_DUMP_DIR"); dumpDir != nullptr) {
            fs::create_directories(dumpDir);
            gpu_test::writeBmp(fs::path(dumpDir) / ("objects_" + std::to_string(i) + ".bmp"), withObjects,
                               kShot);
        }
    }
}
