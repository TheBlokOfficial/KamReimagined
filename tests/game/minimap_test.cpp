#include "minimap.hpp"

#include <kr/render/terrain_shading.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstdlib>

using namespace kr::game;
using kr::data::MinimapSettings;

namespace {

    ExploredBox box(int x0, int y0, int x1, int y1) {
        return {false, x0, y0, x1, y1};
    }

    // Plane of a w x h map with the listed tiles set.
    std::vector<std::uint8_t> plane(int w, int h, std::initializer_list<std::pair<int, int>> tiles) {
        std::vector<std::uint8_t> bits(static_cast<std::size_t>((w * h + 7) / 8), 0);
        for (const auto& [x, y] : tiles) {
            const std::size_t i = static_cast<std::size_t>(y) * w + x;
            bits[i >> 3] = static_cast<std::uint8_t>(bits[i >> 3] | (1U << (i & 7U)));
        }
        return bits;
    }

    const MinimapSettings kSettings; // margin 4, minimum 32

}

TEST_CASE("exploredBox is the bounding box of the set bits, rows crossing byte borders included",
          "[game][minimap]") {
    CHECK(exploredBox({}, 50, 50).empty);
    CHECK(exploredBox(plane(50, 50, {}), 50, 50).empty);

    const ExploredBox found = exploredBox(plane(50, 50, {{7, 3}, {44, 3}, {20, 30}}), 50, 50);
    REQUIRE_FALSE(found.empty);
    CHECK(found.x0 == 7);
    CHECK(found.x1 == 44);
    CHECK(found.y0 == 3);
    CHECK(found.y1 == 30);
}

TEST_CASE("nextFrame adds the margin, keeps the minimum and clamps to the map", "[game][minimap]") {
    // 40 wide + 2 * 4 margin.
    const MinimapFrame big = nextFrame(std::nullopt, box(50, 50, 89, 89), 200, 200, kSettings, false);
    CHECK(big == MinimapFrame{46, 46, 48, 48});

    // A single tile gives the 32 x 32 minimum, centred on it.
    const MinimapFrame small = nextFrame(std::nullopt, box(100, 100, 100, 100), 200, 200, kSettings, false);
    CHECK(small.width == 32);
    CHECK(small.height == 32);
    CHECK(small.x <= 100);
    CHECK(small.x + small.width > 100);

    // At the map corner the frame stays inside the map.
    const MinimapFrame corner = nextFrame(std::nullopt, box(0, 0, 2, 2), 200, 200, kSettings, false);
    CHECK(corner == MinimapFrame{0, 0, 32, 32});

    // A map smaller than the minimum is the whole map.
    CHECK(nextFrame(std::nullopt, box(1, 1, 2, 2), 20, 24, kSettings, false) == MinimapFrame{0, 0, 20, 24});
}

TEST_CASE("nextFrame grows only when the box leaves the frame and never shrinks", "[game][minimap]") {
    const MinimapFrame first = nextFrame(std::nullopt, box(100, 100, 110, 110), 200, 200, kSettings, false);
    // Inside the frame, even though the box grew: unchanged.
    CHECK(nextFrame(first, box(95, 95, 115, 115), 200, 200, kSettings, false) == first);
    // An empty plane keeps the frame too.
    CHECK(nextFrame(first, ExploredBox{}, 200, 200, kSettings, false) == first);

    const MinimapFrame grown = nextFrame(first, box(100, 100, 150, 110), 200, 200, kSettings, false);
    CHECK(grown != first);
    CHECK(grown.x <= first.x);
    CHECK(grown.y <= first.y);
    CHECK(grown.x + grown.width >= first.x + first.width);
    CHECK(grown.y + grown.height >= first.y + first.height);
    CHECK(grown.x + grown.width > 150);
}

TEST_CASE("nextFrame is the whole map when everything is explored or the flag is set", "[game][minimap]") {
    const MinimapFrame all{0, 0, 96, 80};
    CHECK(nextFrame(std::nullopt, box(0, 0, 95, 79), 96, 80, kSettings, false) == all);
    CHECK(nextFrame(MinimapFrame{10, 10, 32, 32}, box(20, 20, 21, 21), 96, 80, kSettings, true) == all);
}

TEST_CASE("nextFrame without any explored tile gives the minimum frame in the map's aspect, centred",
          "[game][minimap]") {
    CHECK(nextFrame(std::nullopt, ExploredBox{}, 128, 96, kSettings, false) == MinimapFrame{42, 32, 43, 32});
}

TEST_CASE("nextFrame keeps the map's aspect, stays in the map and never shrinks while it grows",
          "[game][minimap]") {
    // 200 x 120: 5 x 3 tiles per step; the frame is within one tile of the aspect on every step.
    const auto aspectKept = [](const MinimapFrame& f) {
        return std::abs(f.height * 200 - f.width * 120) < 200;
    };
    std::optional<MinimapFrame> frame;
    const ExploredBox boxes[] = {box(100, 60, 104, 62), box(90, 55, 110, 70), box(60, 40, 110, 70),
                                 box(60, 40, 170, 75),  box(0, 0, 170, 75),   box(0, 0, 199, 119)};
    for (const ExploredBox& next : boxes) {
        const MinimapFrame grown = nextFrame(frame, next, 200, 120, kSettings, false);
        CHECK(grown.x >= 0);
        CHECK(grown.y >= 0);
        CHECK(grown.x + grown.width <= 200);
        CHECK(grown.y + grown.height <= 120);
        CHECK((aspectKept(grown) || grown == MinimapFrame{0, 0, 200, 120}));
        CHECK(grown.x <= next.x0);
        CHECK(grown.y <= next.y0);
        CHECK(grown.x + grown.width > next.x1);
        CHECK(grown.y + grown.height > next.y1);
        if (frame) {
            CHECK(grown.x <= frame->x);
            CHECK(grown.y <= frame->y);
            CHECK(grown.x + grown.width >= frame->x + frame->width);
            CHECK(grown.y + grown.height >= frame->y + frame->height);
        }
        frame = grown;
    }
    CHECK(*frame == MinimapFrame{0, 0, 200, 120});
}

TEST_CASE("fitFrame draws the whole map's aspect, fills the longer side and centres the shorter",
          "[game][minimap]") {
    const MinimapFit wide = fitFrame({10, 20, 64, 32}, 176, 128, 64);
    CHECK(wide.drawWidth == 176);
    CHECK(wide.drawHeight == 88);
    CHECK(wide.offsetX == 0);
    CHECK(wide.offsetY == 44);

    const MinimapFit tall = fitFrame({0, 0, 40, 100}, 352, 100, 250);
    CHECK(tall.drawHeight == 352);
    CHECK(tall.drawWidth == 140);
    CHECK(tall.offsetX == 106);
    CHECK(tall.offsetY == 0);
}

TEST_CASE("pixelToTile and tileToPixel are inverse and map the draw area onto the frame", "[game][minimap]") {
    const MinimapFit fit = fitFrame({10, 20, 64, 32}, 176, 128, 64);
    const std::int64_t one = std::int64_t{1} << kMinimapFractionBits;

    // The top-left corner of the drawn area is the frame's top-left tile corner, the bottom-right the far
    // one.
    const MinimapPoint topLeft = pixelToTile(fit, {0, 44 * one});
    CHECK(topLeft.x == 10 * one);
    CHECK(topLeft.y == 20 * one);
    const MinimapPoint bottomRight = pixelToTile(fit, {176 * one, (44 + 88) * one});
    CHECK(bottomRight.x == 74 * one);
    CHECK(bottomRight.y == 52 * one);

    for (const std::int32_t px : {0, 1, 87, 175}) {
        for (const std::int32_t py : {44, 70, 131}) {
            const MinimapPoint pixel{minimapPixelCentre(px), minimapPixelCentre(py)};
            const MinimapPoint back = tileToPixel(fit, pixelToTile(fit, pixel));
            CHECK(std::llabs(back.x - pixel.x) <= 4);
            CHECK(std::llabs(back.y - pixel.y) <= 4);
        }
    }
}

TEST_CASE("minimapAimTile clamps a band press to the frame, then the tile to the map", "[game][minimap]") {
    const MinimapFit fit = fitFrame({10, 20, 64, 32}, 176, 128, 64); // 176 x 88 drawn, bands above and below
    const auto pixel = [](std::int64_t x, std::int64_t y) {
        return MinimapPoint{x << kMinimapFractionBits, y << kMinimapFractionBits};
    };
    const std::int64_t one = std::int64_t{1} << kMinimapFractionBits;
    const MinimapPoint top = minimapAimTile(fit, pixel(0, 5), 256, 256);
    CHECK(top.y >= 20 * one);
    CHECK(top.y < 21 * one);
    const MinimapPoint bottom = minimapAimTile(fit, pixel(175, 1000), 256, 256);
    CHECK(bottom.y < 52 * one);
    CHECK(bottom.y >= 51 * one);
    CHECK(bottom.x >= 73 * one);
    // The frame reaches past a small map: the map wins.
    CHECK(minimapAimTile(fit, pixel(175, 88), 40, 30).x == 40 * one);
    CHECK(minimapAimTile(fit, pixel(175, 88), 40, 30).y == 30 * one);
}

TEST_CASE("minimapViewEdges skips an edge outside the drawn area and clips the others", "[game][minimap]") {
    const MinimapFit fit = fitFrame({10, 20, 64, 32}, 176, 128, 64);
    const std::int64_t one = std::int64_t{1} << kMinimapFractionBits;
    const auto tile = [&](std::int64_t x, std::int64_t y) { return MinimapPoint{x * one, y * one}; };
    const MinimapViewEdges inside = minimapViewEdges(fit, tile(20, 30), tile(40, 40));
    for (const auto& edge : inside) {
        CHECK(edge.has_value());
    }
    const MinimapViewEdges outside = minimapViewEdges(fit, tile(200, 200), tile(220, 220));
    for (const auto& edge : outside) {
        CHECK_FALSE(edge.has_value());
    }
    // Left of the frame: no left edge, the others run from the area's left side.
    const MinimapViewEdges partial = minimapViewEdges(fit, tile(0, 30), tile(30, 40));
    CHECK_FALSE(partial[0].has_value());
    REQUIRE(partial[1].has_value());
    CHECK(partial[1]->x0 == fit.offsetX);
}
TEST_CASE("meanTileColors averages the sprite pixels and leaves empty slots black", "[game][minimap]") {
    kr::data::RxxSprite lit;
    lit.index = 1;
    lit.present = true;
    lit.width = 2;
    lit.height = 1;
    lit.rgba = {10, 20, 30, 255, 30, 40, 50, 255};
    kr::data::RxxSprite empty;
    empty.index = 2;

    const auto colors = meanTileColors(std::vector<kr::data::RxxSprite>{lit, empty});
    REQUIRE(colors.size() == 2);
    CHECK(colors[0].r == 20);
    CHECK(colors[0].g == 30);
    CHECK(colors[0].b == 40);
    CHECK(colors[1].r == 0);

    const std::vector<kr::data::TerrainBaseTile> bases{{0, 0}, {5, 0}};
    const auto kinds = kindColors(bases, colors);
    CHECK(kinds[0].g == 30);
    CHECK(kinds[1].g == 0); // tile 5 has no sprite
}

TEST_CASE("tileLookColour mixes each layer's kind colour over the base by its mask coverage",
          "[game][minimap]") {
    kr::data::RxxSprite red;
    red.index = 1;
    red.present = true;
    red.width = 2;
    red.height = 1;
    red.rgba = {255, 0, 0, 7, 255, 0, 0, 7}; // red mask 255; a Gradient mask would read alpha
    kr::data::RxxSprite half;
    half.index = 2;
    half.present = true;
    half.width = 2;
    half.height = 1;
    half.rgba = {255, 0, 0, 0, 0, 0, 0, 0};
    const auto coverage =
        maskCoverage(std::vector<kr::data::RxxSprite>{red, half}, std::vector<std::uint16_t>{0, 1});
    REQUIRE(coverage.size() == 2);
    CHECK(coverage[0] == 255);
    CHECK(coverage[1] == 128);

    MinimapColours colours;
    colours.tiles = {{100, 100, 100}};
    colours.kinds = {{0, 0, 0}, {200, 0, 50}};
    colours.maskCoverage = coverage;
    kr::data::TileLook look;
    CHECK(tileLookColour(look, colours).r == 100); // no layer
    look.layers[0] = {.kind = 1, .maskImage = 0, .rotation = 0, .corners = 1};
    CHECK(tileLookColour(look, colours).r == 200);
    look.layers[0].maskImage = 1;
    const auto mixed = tileLookColour(look, colours);
    CHECK(mixed.r == 150);
    CHECK(mixed.g == 50);
    CHECK(mixed.b == 75);
}
// The numbers of the terrain shader's lightAt (terrain_shaders.hpp): divisor 22 * 17 / 10, water * 1.3 + 0.1.
TEST_CASE("vertexLight follows the terrain shader's light", "[game][minimap]") {
    using kr::render::vertexLight;
    CHECK(vertexLight(80, 50, 50, true, false) == -1.0F); // the map border, whatever the slope
    CHECK(vertexLight(80, 50, 50, true, true) == -1.0F);
    CHECK(vertexLight(50, 50, 50, false, false) == 0.0F);
    CHECK(vertexLight(80, 50, 50, false, false) == Catch::Approx(30.0F / 37.4F));
    CHECK(vertexLight(200, 50, 50, false, false) == 1.0F); // clamped
    CHECK(vertexLight(0, 20, 17.4F, false, false) == Catch::Approx(-0.5F));
    CHECK(vertexLight(50, 50, 50, false, true) == Catch::Approx(0.1F));
    CHECK(vertexLight(0, 20, 17.4F, false, true) == Catch::Approx(-0.55F));
    CHECK(vertexLight(80, 50, 50, false, true) == 1.0F); // water clamps too
}

TEST_CASE("the minimap adds the light to each channel and clamps", "[game][minimap]") {
    const kr::data::Rgb8 base{100, 200, 10};
    const auto up = lightColour(base, 0.5F); // +32
    CHECK(up.r == 132);
    CHECK(up.g == 232);
    CHECK(up.b == 42);
    const auto down = lightColour(base, -1.0F); // -64
    CHECK(down.r == 36);
    CHECK(down.g == 136);
    CHECK(down.b == 0); // clamped
    CHECK(lightColour(base, 1.0F).g == 255);
    CHECK(lightColour(base, 0.0F).r == 100);
}

TEST_CASE("fogShade levels: unexplored black, remembered grey, visible plain", "[game][minimap]") {
    const kr::data::Rgb8 colour{200, 100, 50};
    const auto black = shadeVertexColour(colour, 0.0F, 0);
    CHECK(black.r == 0);
    CHECK(black.g == 0);
    CHECK(black.b == 0);
    const auto plain = shadeVertexColour(colour, 0.0F, 255);
    CHECK(plain.r == 200);
    CHECK(plain.g == 100);
    CHECK(plain.b == 50);
    // luma 0.299 * 200 + 0.587 * 100 + 0.114 * 50 = 124.2; grey = (luma + (c - luma) / 2) * 0.6
    const auto grey = shadeVertexColour(colour, 0.0F, kr::render::kFogGreyLevel);
    CHECK(grey.r == 97);
    CHECK(grey.g == 67);
    CHECK(grey.b == 52);
    // The light is applied before the fog.
    CHECK(shadeVertexColour(colour, 1.0F, 255).r == 255);
}

TEST_CASE("a tile's fog is the brightest corner, so no grey band at the edge of the seen area",
          "[game][minimap]") {
    // Remake KM_FogOfWar.pas:457 CheckTileRev takes the max of the four corners.
    CHECK(tileFogLevel(0, 0, 0, 255) == 255);
    CHECK(tileFogLevel(0, 0, 0, kr::render::kFogGreyLevel) == kr::render::kFogGreyLevel);
    CHECK(tileFogLevel(0, 0, 0, 0) == 0);
}

TEST_CASE("minimap settings parse and reject bad files", "[game][minimap]") {
    const auto good = kr::data::parseMinimapSettings(
        R"({"margin": 6, "minimumSize": 40, "roadColor": "#102030", "animalColors": {"wolf": "#B0B0B0", "fish": "#0080B0"}})");
    REQUIRE(good.ok());
    CHECK(good.settings.margin == 6);
    CHECK(good.settings.minimumSize == 40);
    CHECK(good.settings.roadColor == kr::data::Rgb8{0x10, 0x20, 0x30});
    REQUIRE(good.settings.animalColors.size() == 2);
    CHECK(good.settings.animalColors[1].key == "fish");
    CHECK(good.settings.animalColors[1].color == kr::data::Rgb8{0x00, 0x80, 0xB0});

    const char* const tail = R"("roadColor": "#102030", "animalColors": {})";
    CHECK_FALSE(kr::data::parseMinimapSettings(R"({"margin": 6})").ok());
    CHECK_FALSE(kr::data::parseMinimapSettings(R"({"margin": 6, "minimumSize": 32})").ok());
    CHECK_FALSE(
        kr::data::parseMinimapSettings(std::string(R"({"margin": 6, "minimumSize": 0, )") + tail + "}").ok());
    CHECK_FALSE(kr::data::parseMinimapSettings(
                    std::string(R"({"margin": 6, "minimumSize": 32, "extra": 1, )") + tail + "}")
                    .ok());
    CHECK_FALSE(kr::data::parseMinimapSettings(
                    R"({"margin": 6, "minimumSize": 32, "roadColor": "red", "animalColors": {}})")
                    .ok());
}

TEST_CASE("the shipped minimap.json parses", "[game][minimap]") {
    const auto shipped =
        kr::data::readMinimapSettings(std::filesystem::path(KR_ASSETS_DIR) / "ui" / "minimap.json");
    REQUIRE(shipped.ok());
    CHECK(shipped.settings.margin == 4);
    CHECK(shipped.settings.minimumSize == 32);
    CHECK(shipped.settings.animalColors.size() == 8);
}
