// GPU tests of the sprite path: synthetic sprites land on exactly the expected pixels with straight alpha
// blending, and the real trees archive draws map objects over the real terrain. Same GL rules as
// terrain_gpu_test.cpp; KR_RENDER_DUMP_DIR also gets BMP screenshots of the real-data test.

#include "gpu_test_support.hpp"

#include <kr/data/color.hpp>
#include <kr/data/house_dat.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/render/world_sprite_layer.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_generator.hpp>
#include <kr/sim/terrain_kind.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <span>
#include <string>
#include <utility>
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

    // A sprite layer with map objects only: the houses archive is empty, as when its files are missing.
    kr::render::WorldSpriteLayer objectLayer(std::span<const kr::data::RxxSprite> trees,
                                             const kr::render::MapElementTable& elements) {
        const std::array<std::span<const kr::data::RxxSprite>, kr::render::kWorldArchiveCount> archives{
            trees, {}, {}};
        auto created = SpriteRenderer::create(archives);
        INFO(created.error);
        REQUIRE(created.ok());
        return {std::move(*created.renderer), {kr::render::spriteGeometry(trees), {}, {}}, elements, {}, {}};
    }

    // Topmost (or bottommost) row in `column` that is not the magenta clear colour, -1 when none.
    int edgeRow(const std::vector<std::uint8_t>& pixels, Viewport size, int column, bool fromTop) {
        for (int i = 0; i < size.height; ++i) {
            const int y = fromTop ? i : size.height - 1 - i;
            if (!isMagenta(pixelAt(pixels, size, column, y))) {
                return y;
            }
        }
        return -1;
    }

}

TEST_CASE("a map object's foot meets its lifted terrain vertex on screen", "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());

    // One plain green tile for every kind.
    kr::data::RxxSprite tile = solidSprite(32, 32, 40, 255);
    for (std::size_t texel = 0; texel < 32 * 32; ++texel) {
        tile.rgba[texel * 4 + 1] = 120;
    }
    const std::vector<kr::data::RxxSprite> tileset{tile};
    std::vector<kr::data::TerrainBaseTile> kinds;
    for (std::int16_t kind = 0; kind < kr::sim::kTerrainKindCount; ++kind) {
        kinds.push_back({0, kind});
    }
    kr::render::TerrainRenderer ground =
        gpu_test::createRenderer(tileset, kr::render::TerrainStyle(std::move(kinds)));

    // The top vertex row at height 100 lifts 70.6 px at zoom 1: a straight top edge above the void, so
    // the terrain's topmost pixel there is the lifted vertex. The object's foot is vertex (3, 0).
    kr::sim::Terrain terrain(8, 8);
    for (std::int32_t x = 0; x <= 8; ++x) {
        terrain.setVertexHeight(x, 0, 100);
    }
    terrain.setTileObject(3, 0, 1);
    ground.setTerrain(terrain.view(), 1);

    std::vector<kr::data::RxxSprite> trees{solidSprite(6, 10, 255, 255)};
    trees[0].pivotX = -3; // anchor at the middle of the bottom edge
    trees[0].pivotY = -10;
    kr::render::MapElementTable elements{};
    elements[1].frameCount = 1; // steps[0] = 0: sprite 1
    kr::render::WorldSpriteLayer objects = objectLayer(trees, elements);

    // Origin (40, 150): vertex (3, 0) is at screen x 160.
    const TerrainCamera camera{4.0F, 0.0F, 40.0F};
    const auto terrainOnly = target.renderWith([&] { ground.draw(camera, kViewport, 0); });
    const auto objectsOnly =
        target.renderWith([&] { objects.draw(terrain.view(), {}, camera, kViewport, 0); });
    for (const int column : {157, 160, 162}) {
        INFO("column " << column);
        const int terrainTop = edgeRow(terrainOnly, kViewport, column, true);
        REQUIRE(terrainTop == 79); // 150 - 70.6, the first pixel centre below the edge
        CHECK(edgeRow(objectsOnly, kViewport, column, false) + 1 == terrainTop);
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

TEST_CASE("sprites of several archives paint their team mask premultiplied in one pass", "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());

    const std::vector<kr::data::RxxSprite> first{solidSprite(1, 1, 255, 255)};
    kr::data::RxxSprite flag = solidSprite(3, 1, 200, 255);
    flag.rgba = {200, 0, 0, 255, 0, 0, 0, 0, 100, 0, 0, 128};
    flag.hasMask = true;
    flag.mask = {255, 128, 64};
    const std::vector<kr::data::RxxSprite> second{kr::data::RxxSprite{}, flag};
    const std::array<std::span<const kr::data::RxxSprite>, 2> archives{first, second};
    auto created = SpriteRenderer::create(archives);
    INFO(created.error);
    REQUIRE(created.ok());
    SpriteRenderer& renderer = *created.renderer;
    CHECK(renderer.archiveBase(0) == 0);
    REQUIRE(renderer.archiveBase(1) == 1);
    const std::vector<kr::data::Rgb8> colors{{0, 255, 0}};
    renderer.setTeamColors(colors);

    const std::uint32_t slot = renderer.archiveBase(1) + 1;
    const std::vector<SpriteInstance> instances{{10, 70, kr::render::spriteWithTeam(slot, 1), 0},
                                                {10, 80, slot, 0},
                                                {10, 90, kr::render::spriteWithTeam(slot, 2), 0},
                                                {20, 70, 0, 0}};
    const TerrainCamera zoom1{5.0F, 5.0F, 40.0F}; // origin (0, -50)
    const auto pixels = target.renderWith([&] { renderer.draw(instances, zoom1, kViewport); });
    const auto near = [](const Rgb& colour, int r, int g, int b) {
        return std::abs(colour.r - r) <= 2 && std::abs(colour.g - g) <= 2 && std::abs(colour.b - b) <= 2;
    };
    // Base over magenta, then the green team colour through the mask.
    CHECK(near(pixelAt(pixels, kViewport, 10, 20), 0, 255, 0));
    CHECK(near(pixelAt(pixels, kViewport, 11, 20), 127, 128, 127));
    CHECK(near(pixelAt(pixels, kViewport, 12, 20), 133, 64, 95));
    // Without a team (and with a team past the set colours) the mask does nothing: straight alpha as before.
    for (const int y : {30, 40}) {
        INFO("row " << y);
        CHECK(near(pixelAt(pixels, kViewport, 10, y), 200, 0, 0));
        CHECK(isMagenta(pixelAt(pixels, kViewport, 11, y)));
        CHECK(near(pixelAt(pixels, kViewport, 12, y), 177, 0, 127));
    }
    CHECK(near(pixelAt(pixels, kViewport, 20, 20), 255, 0, 0));
}

TEST_CASE("a real Bakery draws with its flags in the team colour", "[render][gpu][kam]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());

    const fs::path sprites = fs::path(kamDir) / "data" / "Sprites";
    const auto trees = kr::data::readRxx(sprites / "Trees_a.rxx", kr::data::RxxLayout::Standard);
    const auto houses = kr::data::readRxx(sprites / "Houses_a.rxx", kr::data::RxxLayout::Standard);
    REQUIRE((trees.ok() && houses.ok()));
    auto dat = kr::data::readHouseDat(fs::path(kamDir) / "data" / "defines" / "houses.dat");
    REQUIRE(dat.ok());
    const std::array<std::span<const kr::data::RxxSprite>, kr::render::kWorldArchiveCount> archives{
        trees.file.sprites, houses.file.sprites, {}};
    auto created = SpriteRenderer::create(archives);
    INFO(created.error);
    REQUIRE(created.ok());
    CHECK(created.renderer->archiveBase(1) == trees.file.sprites.size());
    CHECK(created.renderer->archiveBase(1) + houses.file.sprites.size() <= kr::render::kMaxSprites);

    kr::data::HouseTypeTable types;
    types.types.resize(1);
    types.types[0].scriptId = 7; // bakery
    kr::render::WorldSpriteLayer layer(
        std::move(*created.renderer),
        {kr::render::spriteGeometry(trees.file.sprites), kr::render::spriteGeometry(houses.file.sprites), {}},
        {}, std::move(dat.file), std::move(types));
    const std::vector<kr::data::Rgb8> colors{{0, 0, 0}, {0, 0, 255}};
    layer.setTeamColors(colors);
    const kr::sim::Terrain terrain(24, 24);
    const std::vector<kr::render::HouseDrawItem> bakery{{0, 1, 10, 10}};
    const auto pixels = target.renderWith(
        [&] { layer.draw(terrain.view(), bakery, TerrainCamera{9.0F, 8.0F, 40.0F}, kViewport, 3); });
    std::size_t drawn = 0;
    std::size_t blue = 0;
    for (int y = 0; y < kViewport.height; ++y) {
        for (int x = 0; x < kViewport.width; ++x) {
            const Rgb colour = pixelAt(pixels, kViewport, x, y);
            drawn += isMagenta(colour) ? 0 : 1;
            blue += colour.r < 40 && colour.g < 40 && colour.b > 200 ? 1 : 0;
        }
    }
    CHECK(drawn > 5000);
    CHECK(blue > 10);
    if (const char* dumpDir = std::getenv("KR_RENDER_DUMP_DIR"); dumpDir != nullptr) {
        fs::create_directories(dumpDir);
        gpu_test::writeBmp(fs::path(dumpDir) / "bakery.bmp", pixels, kViewport);
    }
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
    kr::render::WorldSpriteLayer objects = objectLayer(trees.file.sprites, elements.elements);

    const std::array<TerrainCamera, 3> shots{TerrainCamera{24.0F, 16.0F, 40.0F},
                                             TerrainCamera{24.0F, 26.0F, 40.0F},
                                             TerrainCamera{20.0F, 14.0F, 80.0F}};
    for (std::size_t i = 0; i < shots.size(); ++i) {
        const auto bare = target.renderWith([&] { ground.draw(shots[i], kShot, 7); });
        const auto withObjects = target.renderWith([&] {
            ground.draw(shots[i], kShot, 7);
            objects.draw(terrain.view(), {}, shots[i], kShot, 7);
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

// The atlas budget of ADR-0008 pkt 5: Trees_a, Houses_a and Units_a in one renderer, and a unit sprite
// added with a ready key draws in its team colour through the frame API.
TEST_CASE("the units archive fits the atlas next to trees and houses", "[render][gpu][kam]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());

    const fs::path sprites = fs::path(kamDir) / "data" / "Sprites";
    const auto trees = kr::data::readRxx(sprites / "Trees_a.rxx", kr::data::RxxLayout::Standard);
    const auto houses = kr::data::readRxx(sprites / "Houses_a.rxx", kr::data::RxxLayout::Standard);
    const auto units = kr::data::readRxx(sprites / "Units_a.rxx", kr::data::RxxLayout::WithBodyBounds);
    REQUIRE((trees.ok() && houses.ok() && units.ok()));
    const std::array<std::span<const kr::data::RxxSprite>, kr::render::kWorldArchiveCount> archives{
        trees.file.sprites, houses.file.sprites, units.file.sprites};
    auto created = SpriteRenderer::create(archives);
    INFO(created.error);
    REQUIRE(created.ok());
    GLint maxLayers = 0;
    glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &maxLayers);
    INFO("atlas pages " << created.renderer->pageCount() << " of at most " << maxLayers);
    CHECK(created.renderer->pageCount() <= static_cast<std::uint32_t>(maxLayers));
    CHECK(created.renderer->pageCount() <= 256U); // GL 4.6's guaranteed minimum of array layers

    kr::render::WorldSpriteLayer layer(std::move(*created.renderer),
                                       {kr::render::spriteGeometry(trees.file.sprites),
                                        kr::render::spriteGeometry(houses.file.sprites),
                                        kr::render::spriteGeometry(units.file.sprites)},
                                       {}, {}, {});
    using kr::render::WorldArchive;
    CHECK(layer.archiveBase(WorldArchive::Units) == trees.file.sprites.size() + houses.file.sprites.size());
    CHECK(layer.geometry(WorldArchive::Units).size() == units.file.sprites.size());

    // The first unit sprite that has team mask pixels, drawn in blue.
    std::size_t index = 0;
    while (index < units.file.sprites.size() && !units.file.sprites[index].hasMask) {
        ++index;
    }
    REQUIRE(index < units.file.sprites.size());
    const std::vector<kr::data::Rgb8> colors{{0, 0, 255}};
    layer.setTeamColors(colors);
    const kr::sim::Terrain terrain(24, 24);
    const std::array<SpriteInstance, 1> unit{
        SpriteInstance{400, 400,
                       kr::render::spriteWithTeam(
                           layer.archiveBase(WorldArchive::Units) + static_cast<std::uint32_t>(index), 1),
                       0}};
    const auto pixels = target.renderWith([&] {
        layer.beginFrame(terrain.view(), TerrainCamera{10.0F, 10.0F, 40.0F}, kViewport, 0);
        CHECK(layer.addSprites(unit) == 0); // no map objects or houses before it
        CHECK(layer.addSprites(unit) == 1);
        layer.finishFrame();
    });
    CHECK(layer.lastFrameOrder().size() == 2);
    std::size_t blue = 0;
    for (int y = 0; y < kViewport.height; ++y) {
        for (int x = 0; x < kViewport.width; ++x) {
            const Rgb colour = pixelAt(pixels, kViewport, x, y);
            blue += colour.r < 60 && colour.g < 60 && colour.b > 100 ? 1 : 0;
        }
    }
    CHECK(blue > 0);
}

TEST_CASE("a revealed sprite keeps only the pixels whose mask exceeds the unrevealed share",
          "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());

    kr::data::RxxSprite body = solidSprite(3, 1, 255, 255);
    body.hasMask = true;
    body.mask = {255, 128, 64};
    const std::vector<kr::data::RxxSprite> sprites{body};
    SpriteRenderer renderer = createSprites(sprites);
    const std::vector<kr::data::Rgb8> colors{{0, 255, 0}};
    renderer.setTeamColors(colors);

    // reveal 40000 / 65535 = 0.61: pixels with mask / 255 > 0.39 show, so 255 and 128 do, 64 does not.
    // The team colour is not painted through the mask in reveal mode; reveal 65535 draws as before.
    const std::vector<SpriteInstance> instances{{10, 70, 0, 0, 40000},
                                                {10, 80, kr::render::spriteWithTeam(0, 1), 0, 40000},
                                                {10, 90, kr::render::spriteWithTeam(0, 1), 0, 65535}};
    const TerrainCamera zoom1{5.0F, 5.0F, 40.0F}; // origin (0, -50)
    const auto pixels = target.renderWith([&] { renderer.draw(instances, zoom1, kViewport); });
    for (const int y : {20, 30}) {
        INFO("row " << y);
        CHECK(pixelAt(pixels, kViewport, 10, y).r == 255);
        CHECK(pixelAt(pixels, kViewport, 11, y).r == 255);
        CHECK(isMagenta(pixelAt(pixels, kViewport, 12, y)));
        CHECK(pixelAt(pixels, kViewport, 10, y).g == 0);
    }
    CHECK(pixelAt(pixels, kViewport, 10, 40).g == 255); // whole sprite with team colour: mask 255 is all team
    CHECK(!isMagenta(pixelAt(pixels, kViewport, 12, 40)));
}
