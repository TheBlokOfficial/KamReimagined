#include "minimap.hpp"

#include <kr/game/camera.hpp>
#include <kr/platform/input.hpp>
#include <kr/render/terrain_shading.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstdlib>

using namespace kr::game;
using Catch::Approx;
using kr::data::MinimapSettings;
using kr::platform::Input;

namespace {

    constexpr std::int64_t kOne = std::int64_t{1} << kMinimapFractionBits;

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

    // The tests' own tuning, independent of the shipped file and the struct's defaults.
    const MinimapSettings kSettings = [] {
        MinimapSettings settings;
        settings.margin = 4;
        return settings;
    }();

    // The frame of a camera area; the two rectangles have the same shape.
    MinimapFrame frameOf(const CameraFrame& area, std::int32_t mapWidth, std::int32_t mapHeight,
                         const std::optional<MinimapFrame>& previous = std::nullopt) {
        return minimapFrameOfArea({area.x, area.y, area.width, area.height}, previous, mapWidth, mapHeight);
    }

    MinimapFit wholeFit(std::int32_t imageSize, std::int32_t mapWidth, std::int32_t mapHeight) {
        return fitFrame({0, 0, mapWidth, mapHeight}, imageSize, mapWidth, mapHeight);
    }

    MinimapPoint tile(double x, double y) {
        return {toMinimapFixed(static_cast<float>(x)), toMinimapFixed(static_cast<float>(y))};
    }

    MinimapPoint pixel(std::int64_t x, std::int64_t y) {
        return {x << kMinimapFractionBits, y << kMinimapFractionBits};
    }

    MinimapViewEdges edgesOf(const MinimapFit& fit, const VisibleTiles& view) {
        return minimapViewEdges(fit, tile(view.x0, view.y0), tile(view.x1, view.y1));
    }

    // Every edge present, each inside the drawn area, and together a closed rectangle.
    void checkClosedInside(const MinimapFit& fit, const MinimapViewEdges& edges) {
        for (const auto& edge : edges) {
            REQUIRE(edge.has_value());
            CHECK(edge->x0 >= fit.offsetX);
            CHECK(edge->y0 >= fit.offsetY);
            CHECK(edge->x1 <= fit.offsetX + fit.drawWidth - 1);
            CHECK(edge->y1 <= fit.offsetY + fit.drawHeight - 1);
            CHECK(edge->x0 <= edge->x1);
            CHECK(edge->y0 <= edge->y1);
        }
        CHECK(edges[1]->x0 == edges[0]->x0);
        CHECK(edges[1]->x1 == edges[2]->x0);
        CHECK(edges[3]->y0 == edges[0]->y1);
        CHECK(edges[3]->y0 == edges[2]->y1);
    }

    bool noEdges(const MinimapViewEdges& edges) {
        for (const auto& edge : edges) {
            if (edge.has_value()) {
                return false;
            }
        }
        return true;
    }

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

TEST_CASE("the minimap frame is the camera area widened to the map's aspect, inside the map",
          "[game][minimap]") {
    // A tall map (2 x taller than wide) with a small square area stays a tall rectangle.
    const MinimapFrame tall = minimapFrameOfArea({40, 100, 30, 30}, std::nullopt, 100, 200);
    CHECK(tall.width == 30);
    CHECK(tall.height == 60);
    CHECK(tall == MinimapFrame{40, 85, 30, 60});

    // A wide map with a tall area widens it sideways, shifted into the map at the border.
    CHECK(minimapFrameOfArea({0, 10, 20, 60}, std::nullopt, 200, 100) == MinimapFrame{0, 10, 120, 60});
    CHECK(minimapFrameOfArea({170, 10, 30, 60}, std::nullopt, 200, 100) == MinimapFrame{80, 10, 120, 60});

    // No area (dynamic view off, spectator) or one as large as the map: the whole map.
    CHECK(minimapFrameOfArea({}, std::nullopt, 96, 80) == MinimapFrame{0, 0, 96, 80});
    CHECK(minimapFrameOfArea({0, 0, 96, 80}, std::nullopt, 96, 80) == MinimapFrame{0, 0, 96, 80});
}

TEST_CASE("the minimap frame keeps the map's aspect, holds the area and grows with it", "[game][minimap]") {
    // 200 x 120: within one tile of the aspect on every step.
    const auto aspectKept = [](const MinimapFrame& f) {
        return std::abs(f.height * 200 - f.width * 120) < 200;
    };
    CameraMap map{200, 120, 1.75F};
    std::optional<CameraFrame> area;
    std::optional<MinimapFrame> frame;
    for (const ExploredBox& next : {box(100, 60, 104, 62), box(90, 55, 110, 70), box(60, 40, 110, 70),
                                    box(60, 40, 170, 75), box(0, 0, 170, 75), box(0, 0, 199, 119)}) {
        area = cameraArea(area, {next.x0, next.y0, next.x1 - next.x0 + 1, next.y1 - next.y0 + 1},
                          kSettings.margin, map, {640, 480});
        const MinimapFrame grown = frameOf(*area, 200, 120, frame);
        CHECK(grown.x >= 0);
        CHECK(grown.y >= 0);
        CHECK(grown.x + grown.width <= 200);
        CHECK(grown.y + grown.height <= 120);
        CHECK(aspectKept(grown));
        CHECK(grown.x <= area->x);
        CHECK(grown.y <= area->y);
        CHECK(grown.x + grown.width >= area->x + area->width);
        CHECK(grown.y + grown.height >= area->y + area->height);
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

TEST_CASE("a tall map with a little explored is a tall minimap frame, not a square one", "[game][minimap]") {
    const CameraMap map{64, 128, 1.75F};
    // The camera area is at least the view at default zoom (about 17 x 12 tiles here) around the start.
    const CameraFrame area =
        cameraArea(std::nullopt, {30, 60, 3, 3}, kSettings.margin, map, kr::render::Viewport{700, 500});
    const MinimapFrame frame = frameOf(area, map.width, map.height);
    CHECK(frame.height == 2 * frame.width);
    CHECK(frame.x <= area.x);
    CHECK(frame.y <= area.y);
    CHECK(frame.x + frame.width >= area.x + area.width);
    CHECK(frame.y + frame.height >= area.y + area.height);
}
TEST_CASE("A frame keeps the whole map's drawn area and maps its corners to the frame's", "[game][minimap]") {
    const MinimapFrame frame{50, 30, 100, 60};
    const MinimapFit fit = fitFrame(frame, 176, 200, 120);
    const MinimapFit whole = wholeFit(176, 200, 120);
    CHECK(fit.offsetX == whole.offsetX);
    CHECK(fit.offsetY == whole.offsetY);
    CHECK(fit.drawWidth == whole.drawWidth);
    CHECK(fit.drawHeight == whole.drawHeight);
    REQUIRE(fit.offsetY == 35);
    REQUIRE(fit.drawHeight == 106);

    const MinimapPoint topLeft = pixelToTile(fit, pixel(0, 35));
    CHECK(topLeft.x == 50 * kOne);
    CHECK(topLeft.y == 30 * kOne);
    const MinimapPoint bottomRight = pixelToTile(fit, pixel(176, 35 + 106));
    CHECK(bottomRight.x == 150 * kOne);
    CHECK(bottomRight.y == 90 * kOne);
    const MinimapPoint back = tileToPixel(fit, {150 * kOne, 90 * kOne});
    CHECK(back.x == 176 * kOne);
    CHECK(back.y == 141 * kOne);
}

TEST_CASE("minimapAimTile maps a press through the frame and clamps a band press to it", "[game][minimap]") {
    const MinimapFit fit = fitFrame({50, 30, 100, 60}, 176, 200, 120); // 176 x 106 drawn at y 35
    const MinimapPoint corner = minimapAimTile(fit, pixel(0, 35), 200, 120);
    CHECK(corner.x == 50 * kOne);
    CHECK(corner.y == 30 * kOne);
    const MinimapPoint far = minimapAimTile(fit, {176 * kOne - 1, 141 * kOne - 1}, 200, 120);
    CHECK(far.x < 150 * kOne);
    CHECK(far.x >= 149 * kOne);
    CHECK(far.y < 90 * kOne);
    CHECK(far.y >= 89 * kOne);
    // A press on a band clamps to the drawn area first, so it lands on the frame's border row, never on
    // the tiles outside the frame.
    const MinimapPoint above = minimapAimTile(fit, pixel(88, 0), 200, 120);
    CHECK(above.y == 30 * kOne);
    CHECK(above.x == 100 * kOne);
    const MinimapPoint below = minimapAimTile(fit, pixel(88, 1000), 200, 120);
    CHECK(below.y < 90 * kOne);
    CHECK(below.y >= 89 * kOne);
}

TEST_CASE("minimapViewEdges clips the rectangle to the frame's drawn area and keeps it closed",
          "[game][minimap]") {
    const MinimapFit fit = fitFrame({50, 30, 100, 60}, 176, 200, 120);
    // Inside the frame: the left edge at (60 - 50) * 176 / 100 = 17.6.
    const MinimapViewEdges inside = minimapViewEdges(fit, tile(60, 40), tile(80, 60));
    checkClosedInside(fit, inside);
    CHECK(inside[0]->x0 == 17);
    // Larger than the frame: on the drawn area's borders.
    const MinimapViewEdges larger = minimapViewEdges(fit, tile(0, 0), tile(200, 120));
    checkClosedInside(fit, larger);
    CHECK(larger[0]->x0 == fit.offsetX);
    CHECK(larger[1]->y0 == fit.offsetY);
    CHECK(larger[2]->x0 == fit.offsetX + fit.drawWidth - 1);
    CHECK(larger[3]->y0 == fit.offsetY + fit.drawHeight - 1);
    // Partly outside: the outside edge lies on the border.
    const MinimapViewEdges partial = minimapViewEdges(fit, tile(30, 40), tile(80, 100));
    checkClosedInside(fit, partial);
    CHECK(partial[0]->x0 == fit.offsetX);
    CHECK(partial[3]->y0 == fit.offsetY + fit.drawHeight - 1);
    // Fully outside the frame, though inside the map: nothing.
    CHECK(noEdges(minimapViewEdges(fit, tile(160, 100), tile(190, 115))));
    CHECK(noEdges(minimapViewEdges(fit, tile(0, 0), tile(40, 20))));
}

namespace {

    // A jump to the camera's centre from the map's centre at the same zoom, then the edge rule.
    void clampFromCentre(Camera& camera, const CameraMap& map, kr::render::Viewport view) {
        const Camera from{static_cast<float>(map.width) * 0.5F, static_cast<float>(map.height) * 0.5F,
                          camera.zoom};
        clampCamera(camera, from, map, view);
    }

}

TEST_CASE("minimapViewEdges stays inside the drawn area while the frame grows, for any clamped camera",
          "[game][minimap]") {
    const CameraMap bounds{200, 120, 1.75F};
    std::optional<CameraFrame> area;
    for (const ExploredBox& next : {box(100, 60, 104, 62), box(60, 40, 110, 70), box(0, 0, 170, 75)}) {
        area = cameraArea(area, {next.x0, next.y0, next.x1 - next.x0 + 1, next.y1 - next.y0 + 1},
                          kSettings.margin, bounds, {1696, 1080});
        const MinimapFit fit = fitFrame(frameOf(*area, 200, 120), 176, 200, 120);
        for (const kr::render::Viewport view :
             {kr::render::Viewport{1696, 1080}, kr::render::Viewport{640, 480}}) {
            for (const float zoom : {0.01F, 1.0F, 4.0F}) {
                for (const float centre : {-500.0F, 10.0F, 90.0F, 500.0F}) {
                    Camera camera{centre, centre * 0.7F, zoom};
                    clampFromCentre(camera, bounds, view);
                    const MinimapViewEdges edges = edgesOf(fit, visibleTiles(camera, view));
                    if (!noEdges(edges)) {
                        checkClosedInside(fit, edges);
                    }
                }
            }
        }
    }
}

TEST_CASE("fitFrame draws the whole map's aspect, rounds the shorter side to nearest and centres it",
          "[game][minimap]") {
    const MinimapFit wide = wholeFit(176, 128, 64);
    CHECK(wide.drawWidth == 176);
    CHECK(wide.drawHeight == 88);
    CHECK(wide.offsetX == 0);
    CHECK(wide.offsetY == 44);

    // KaM Remake: Round(352 * 100 / 250) = Round(140.8) = 141, offset (352 - 141) div 2.
    const MinimapFit tall = wholeFit(352, 100, 250);
    CHECK(tall.drawHeight == 352);
    CHECK(tall.drawWidth == 141);
    CHECK(tall.offsetX == 105);
    CHECK(tall.offsetY == 0);

    // Round(176 * 96 / 160) = Round(105.6) = 106.
    const MinimapFit other = wholeFit(176, 160, 96);
    CHECK(other.drawWidth == 176);
    CHECK(other.drawHeight == 106);
    CHECK(other.offsetY == 35);
}

TEST_CASE("pixelToTile and tileToPixel are inverse and map the drawn area onto the whole map",
          "[game][minimap]") {
    const MinimapFit fit = wholeFit(176, 128, 64);
    const MinimapPoint topLeft = pixelToTile(fit, pixel(0, 44));
    CHECK(topLeft.x == 0);
    CHECK(topLeft.y == 0);
    const MinimapPoint bottomRight = pixelToTile(fit, pixel(176, 44 + 88));
    CHECK(bottomRight.x == 128 * kOne);
    CHECK(bottomRight.y == 64 * kOne);

    for (const std::int32_t px : {0, 1, 87, 175}) {
        for (const std::int32_t py : {44, 70, 131}) {
            const MinimapPoint centre{minimapPixelCentre(px), minimapPixelCentre(py)};
            const MinimapPoint back = tileToPixel(fit, pixelToTile(fit, centre));
            CHECK(std::llabs(back.x - centre.x) <= 4);
            CHECK(std::llabs(back.y - centre.y) <= 4);
        }
    }
}

TEST_CASE("minimapAimTile maps the drawn corners to the map corners and clamps a band press",
          "[game][minimap]") {
    const MinimapFit fit = wholeFit(176, 128, 64); // 176 x 88 drawn, bands above and below
    CHECK(minimapAimTile(fit, pixel(0, 44), 128, 64).x == 0);
    CHECK(minimapAimTile(fit, pixel(0, 44), 128, 64).y == 0);
    const MinimapPoint far = minimapAimTile(fit, {176 * kOne - 1, 132 * kOne - 1}, 128, 64);
    CHECK(far.x > 128 * kOne - kOne);
    CHECK(far.y > 64 * kOne - kOne);
    // A press on the band above clamps to the top row, below to the bottom one.
    const MinimapPoint top = minimapAimTile(fit, pixel(0, 5), 128, 64);
    CHECK(top.y >= 0);
    CHECK(top.y < kOne);
    const MinimapPoint bottom = minimapAimTile(fit, pixel(175, 1000), 128, 64);
    CHECK(bottom.y < 64 * kOne);
    CHECK(bottom.y >= 63 * kOne);
    // The pointer goes through the same conversion as the rectangle.
    CHECK(toMinimapFixed(1.5F) == kOne + kOne / 2);
    CHECK(toMinimapFixed(-0.25F) == -kOne / 4);
}

TEST_CASE("minimapViewEdges clamps the rectangle to the drawn area and keeps it closed", "[game][minimap]") {
    const MinimapFit fit = wholeFit(176, 128, 64);
    checkClosedInside(fit, minimapViewEdges(fit, tile(20, 30), tile(40, 40)));
    for (const auto& edge : minimapViewEdges(fit, tile(200, 200), tile(220, 220))) {
        CHECK_FALSE(edge.has_value());
    }
    // Past the left border: the left edge lies on it.
    const MinimapViewEdges partial = minimapViewEdges(fit, tile(-10, 30), tile(30, 40));
    checkClosedInside(fit, partial);
    CHECK(partial[0]->x0 == fit.offsetX);
}

TEST_CASE("minimapViewEdges puts an exactly fitting axis on the borders, a few 1/65536 off included",
          "[game][minimap]") {
    const MinimapFit fit = wholeFit(176, 128, 64);
    for (const std::int64_t off : {-3, 0, 3}) {
        const MinimapViewEdges edges = minimapViewEdges(fit, {off, 10 * kOne}, {128 * kOne + off, 30 * kOne});
        checkClosedInside(fit, edges);
        CHECK(edges[0]->x0 == fit.offsetX);
        CHECK(edges[2]->x0 == fit.offsetX + fit.drawWidth - 1);
    }
}

TEST_CASE("minimapViewEdges draws the top on the drawn top border with the camera at its top bound",
          "[game][minimap]") {
    const MinimapFit fit = wholeFit(176, 128, 64);
    const CameraMap map{128, 64, 2.25F};
    Camera camera{60.0F, -100.0F, 1.0F};
    clampFromCentre(camera, map, {640, 480});
    REQUIRE(visibleTiles(camera, {640, 480}).y0 == Approx(-2.25));
    const MinimapViewEdges edges = edgesOf(fit, visibleTiles(camera, {640, 480}));
    checkClosedInside(fit, edges);
    CHECK(edges[1]->y0 == fit.offsetY);
}

TEST_CASE("minimapViewEdges stays a closed rectangle inside the drawn area for any clamped camera",
          "[game][minimap]") {
    struct Case {
        std::int32_t width;
        std::int32_t height;
    };
    for (const Case map : {Case{64, 64}, Case{128, 64}, Case{100, 250}, Case{160, 96}}) {
        const CameraMap bounds{map.width, map.height, 1.75F};
        for (const std::int32_t imageSize : {176, 264, 352}) {
            const MinimapFit fit = wholeFit(imageSize, map.width, map.height);
            for (const kr::render::Viewport view :
                 {kr::render::Viewport{1696, 1080}, kr::render::Viewport{3472, 2160},
                  kr::render::Viewport{640, 480}}) {
                for (const float zoom : {0.01F, 0.3F, 1.0F, 4.0F}) {
                    for (const float centre : {-500.0F, 10.0F, 33.3F, 500.0F}) {
                        Camera camera{centre, centre * 0.7F, zoom};
                        clampFromCentre(camera, bounds, view);
                        checkClosedInside(fit, edgesOf(fit, visibleTiles(camera, view)));
                    }
                }
            }
        }
    }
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
        R"({"margin": 6, "roadColor": "#102030", "animalColors": {"wolf": "#B0B0B0", "fish": "#0080B0"}})");
    REQUIRE(good.ok());
    CHECK(good.settings.margin == 6);
    CHECK(good.settings.roadColor == kr::data::Rgb8{0x10, 0x20, 0x30});
    REQUIRE(good.settings.animalColors.size() == 2);
    CHECK(good.settings.animalColors[1].key == "fish");
    CHECK(good.settings.animalColors[1].color == kr::data::Rgb8{0x00, 0x80, 0xB0});

    const char* const tail = R"("roadColor": "#102030", "animalColors": {})";
    CHECK_FALSE(kr::data::parseMinimapSettings(R"({"margin": 6})").ok());
    CHECK_FALSE(
        kr::data::parseMinimapSettings(std::string(R"({"margin": 6, "minimumSize": 32, )") + tail + "}")
            .ok());
    CHECK_FALSE(
        kr::data::parseMinimapSettings(std::string(R"({"margin": 6, "extra": 1, )") + tail + "}").ok());
    CHECK_FALSE(
        kr::data::parseMinimapSettings(R"({"margin": 6, "roadColor": "red", "animalColors": {}})").ok());
}

TEST_CASE("the shipped minimap.json parses", "[game][minimap]") {
    const auto shipped =
        kr::data::readMinimapSettings(std::filesystem::path(KR_ASSETS_DIR) / "ui" / "minimap.json");
    REQUIRE(shipped.ok());
    CHECK(shipped.settings.animalColors.size() == 8);
}

namespace {

    // GameInput's per-update order without input: the camera area from the explored box, its minimap frame
    // as the camera's bounds, then the camera's update.
    struct ExploreRun {
        CameraMap map;
        kr::render::Viewport view{1696, 1080};
        MinimapSettings settings = kSettings;
        bool whole = false;
        Camera camera;
        std::optional<CameraFrame> area;
        std::optional<MinimapFrame> frame;

        void explore(const ExploredBox& explored) {
            area = whole ? CameraFrame{0, 0, map.width, map.height}
                         : cameraArea(area,
                                      {explored.x0, explored.y0, explored.x1 - explored.x0 + 1,
                                       explored.y1 - explored.y0 + 1},
                                      settings.margin, map, view);
            frame = frameOf(*area, map.width, map.height, frame);
            map.area = {frame->x, frame->y, frame->width, frame->height};
            const Input none;
            updateCamera(camera, none, 0.0F, map, view);
        }
    };

    bool holds(const CameraFrame& outer, const CameraFrame& inner) {
        return inner.x >= outer.x && inner.y >= outer.y && inner.x + inner.width <= outer.x + outer.width &&
               inner.y + inner.height <= outer.y + outer.height;
    }

    ExploreRun startRun(std::int32_t width, std::int32_t height, const ExploredBox& start) {
        ExploreRun run;
        run.map = CameraMap{width, height, 1.75F};
        run.camera.centreX = static_cast<float>(start.x0 + start.x1 + 1) * 0.5F;
        run.camera.centreY = static_cast<float>(start.y0 + start.y1 + 1) * 0.5F;
        run.explore(start);
        return run;
    }

}

TEST_CASE("exploring never moves the camera or changes its zoom, smaller or larger frame than the view",
          "[game][minimap][camera]") {
    struct Case {
        std::int32_t width;
        std::int32_t height;
        ExploredBox start;
    };
    for (const Case map : {Case{128, 128, box(30, 60, 49, 79)}, Case{160, 96, box(110, 20, 129, 39)},
                           Case{128, 128, box(0, 0, 9, 9)}}) {
        ExploreRun run = startRun(map.width, map.height, map.start);
        ExploredBox explored = map.start;
        const Camera start = run.camera;
        for (int step = 0; step < 80; ++step) {
            // Asymmetric growth, mostly east, some north and south.
            switch (step % 5) {
            case 0:
            case 1:
            case 3:
                explored.x1 = std::min(explored.x1 + 1, map.width - 1);
                break;
            case 2:
                explored.y0 = std::max(explored.y0 - 1, 0);
                break;
            default:
                explored.y1 = std::min(explored.y1 + 1, map.height - 1);
                break;
            }
            const CameraFrame areaBefore = *run.area;
            run.explore(explored);
            REQUIRE(run.camera.zoom == start.zoom);
            REQUIRE(run.camera.centreX == start.centreX);
            REQUIRE(run.camera.centreY == start.centreY);
            CHECK(holds(*run.area, areaBefore));
            // The white rectangle stays closed inside the drawn area even where the view passes the frame.
            const MinimapFit fit = fitFrame(*run.frame, 176, map.width, map.height);
            const VisibleTiles seen = visibleTiles(run.camera, run.view);
            checkClosedInside(fit, edgesOf(fit, seen));
        }
    }
}

TEST_CASE("after a zoom-out to the floor and back, exploring still never moves the camera",
          "[game][minimap][camera]") {
    ExploreRun run = startRun(160, 160, box(40, 40, 99, 99));
    REQUIRE(run.frame->width > 42); // larger than the 1696-pixel view at zoom 1
    Input input;
    const CameraPlacement atCentre{0, false, std::nullopt, true};
    for (int notch = 0; notch < 60; ++notch) {
        input.beginFrame();
        input.onScroll({0.0F, -1.0F});
        updateCamera(run.camera, input, 0.0F, run.map, run.view, atCentre);
    }
    CHECK(run.camera.zoom == Approx(minZoom(run.map, run.view)));
    for (int notch = 0; notch < 60; ++notch) {
        input.beginFrame();
        input.onScroll({0.0F, 1.0F});
        updateCamera(run.camera, input, 0.0F, run.map, run.view, atCentre);
    }
    const Camera before = run.camera;
    ExploredBox explored = box(40, 40, 99, 99);
    for (int step = 0; step < 20; ++step) {
        explored.x0 -= 1;
        explored.y1 += 1;
        run.explore(explored);
        REQUIRE(run.camera.zoom == before.zoom);
        REQUIRE(run.camera.centreX == before.centreX);
        REQUIRE(run.camera.centreY == before.centreY);
    }
}

TEST_CASE("classic mode binds the camera to the whole map whatever is explored", "[game][minimap][camera]") {
    ExploreRun run;
    run.map = CameraMap{160, 96, 1.75F};
    run.whole = true;
    run.camera.centreX = 10.0F;
    run.camera.centreY = 10.0F;
    run.explore(box(5, 5, 9, 9));
    CHECK(*run.area == CameraFrame{0, 0, 160, 96});
    // The start view crosses the map's top-left corner and stays there.
    CHECK(run.camera.centreX == 10.0F);
    CHECK(run.camera.centreY == 10.0F);
    run.explore(box(5, 5, 60, 40));
    CHECK(*run.area == CameraFrame{0, 0, 160, 96});
}

TEST_CASE("the camera reaches every tile of the minimap frame by zoom-out and by panning",
          "[game][minimap][camera]") {
    // A small explored blob at the mission start makes the camera area the view at default zoom; the
    // frame widens it to the square map's aspect. Near the top the widening lies wholly below the area.
    for (const ExploredBox start : {box(60, 60, 67, 67), box(30, 0, 79, 9)}) {
        ExploreRun zoomed = startRun(128, 128, start);
        const MinimapFrame frame = *zoomed.frame;
        Input input;
        const CameraPlacement atCentre{0, false, std::nullopt, true};
        for (int notch = 0; notch < 60; ++notch) {
            input.beginFrame();
            input.onScroll({0.0F, -1.0F});
            updateCamera(zoomed.camera, input, 0.0F, zoomed.map, zoomed.view, atCentre);
        }
        CHECK(zoomed.camera.zoom < kDefaultZoom);
        const VisibleTiles all = visibleTiles(zoomed.camera, zoomed.view);
        CHECK(all.x0 <= static_cast<float>(frame.x));
        CHECK(all.y0 <= static_cast<float>(frame.y));
        CHECK(all.x1 >= static_cast<float>(frame.x + frame.width));
        CHECK(all.y1 >= static_cast<float>(frame.y + frame.height));

        ExploreRun panned = startRun(128, 128, start);
        Input down;
        down.onKey(kr::platform::Key::Down, true);
        for (int step = 0; step < 100; ++step) {
            updateCamera(panned.camera, down, 0.1F, panned.map, panned.view);
        }
        CHECK(visibleTiles(panned.camera, panned.view).y1 == Approx(frame.y + frame.height));
    }
}
