#include <kr/game/camera.hpp>
#include <kr/platform/input.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/sim/terrain.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

using Catch::Approx;
using kr::game::Camera;
using kr::game::cameraArea;
using kr::game::CameraMap;
using kr::game::cameraMap;
using kr::game::cameraTopPad;
using kr::game::clampCamera;
using kr::game::kMaxZoom;
using kr::game::kMinZoomFloor;
using kr::game::minZoom;
using kr::game::scrollTilesPerSecond;
using kr::game::updateCamera;
using kr::game::visibleTiles;
using kr::game::VisibleTiles;
using kr::game::wheelZoomFactor;
using kr::platform::Input;
using kr::platform::Key;
using kr::platform::MouseButton;
using kr::platform::PointerPosition;
using kr::render::Viewport;
using kr::sim::Terrain;

namespace {

    constexpr Viewport kSmallView{640, 480};
    constexpr Viewport kFullHd{1920, 1080};
    constexpr CameraMap kMap64{64, 64, 0.75F};
    constexpr CameraMap kMap128{128, 128, 0.75F};

    // Map point (tile units) shown at a screen pixel, ignoring the renderer's pixel snapping.
    float mapXAt(const Camera& camera, float pixelX) {
        return camera.centreX +
               (pixelX - static_cast<float>(kSmallView.width) * 0.5F) / camera.pixelsPerTile();
    }
    float mapYAt(const Camera& camera, float pixelY) {
        return camera.centreY +
               (pixelY - static_cast<float>(kSmallView.height) * 0.5F) / camera.pixelsPerTile();
    }

    // Where the renderer draws map point (mapX, mapY) at height 0, pixel snapping included.
    PointerPosition drawnAt(const Camera& camera, float mapX, float mapY, Viewport view = kSmallView) {
        const kr::render::ScreenPoint origin = kr::render::terrainOrigin(camera.terrainCamera(), view);
        return {origin.x + mapX * camera.pixelsPerTile(), origin.y + mapY * camera.pixelsPerTile()};
    }

    void scroll(Camera& camera, Input& input, float notches) {
        input.beginFrame();
        input.onScroll({0.0F, notches});
        updateCamera(camera, input, 0.0F, kMap128, kSmallView);
    }

    // A jump to (centreX, centreY) from the map's centre at the same zoom, then the edge rule.
    Camera clamped(float centreX, float centreY, float zoom, const CameraMap& map, Viewport view) {
        const Camera before{static_cast<float>(map.width) * 0.5F, static_cast<float>(map.height) * 0.5F,
                            zoom};
        Camera camera{centreX, centreY, zoom};
        clampCamera(camera, before, map, view);
        return camera;
    }

}

TEST_CASE("cameraArea is the explored tiles plus the margin, at least the view at zoom 1, and only grows",
          "[game][camera]") {
    using kr::game::CameraFrame;
    const CameraMap map{200, 120, 0.75F};
    // Nothing explored: the view at zoom 1 (48 x 27 tiles in 1920 x 1080) centred on the map.
    CHECK(cameraArea(std::nullopt, {}, 8, map, kFullHd) == CameraFrame{76, 46, 48, 27});
    // A small explored box: the minimum, centred on the box and its margin.
    CHECK(cameraArea(std::nullopt, {100, 60, 4, 4}, 8, map, kFullHd) == CameraFrame{78, 48, 48, 27});
    // Near the map's corner the minimum is shifted into the map, keeping its size.
    CHECK(cameraArea(std::nullopt, {0, 0, 3, 3}, 8, map, kFullHd) == CameraFrame{0, 0, 48, 27});
    // A box larger than the minimum: the box and its margin.
    const CameraFrame large = cameraArea(std::nullopt, {10, 10, 100, 50}, 8, map, kFullHd);
    CHECK(large == CameraFrame{2, 2, 116, 66});
    // Only grows: a box elsewhere joins the previous area.
    CHECK(cameraArea(large, {0, 0, 3, 3}, 8, map, kFullHd) == CameraFrame{0, 0, 118, 68});
    // Never larger than the map, whatever the window.
    CHECK(cameraArea(std::nullopt, {}, 8, map, {12000, 9000}) == CameraFrame{0, 0, 200, 120});
}

TEST_CASE("minZoom lets a 64 x 64 map shrink until it fits the view in one axis", "[game][camera]") {
    CHECK(cameraMap(Terrain(64, 64).view()).topPad == 0.75F);
    // Height decides: 1080 / (40 * 64.75) and 480 / (40 * 64.75).
    CHECK(minZoom(kMap64, kFullHd) == Approx(0.4169884));
    CHECK(minZoom(kMap64, kSmallView) == Approx(0.1853282));
    // Width decides in a tall window: 400 / (40 * 64).
    CHECK(minZoom(kMap64, {400, 1080}) == Approx(0.15625));
    CHECK(minZoom({4096, 4096, 0.75F}, {100, 100}) == kMinZoomFloor);
    CHECK(minZoom({1, 1, 0.75F}, kFullHd) == kMaxZoom);

    // The floor stops only the player's zoom-out; clampCamera keeps the zoom range alone, so a larger
    // window never zooms the view.
    Camera camera{32.0F, 32.0F, 0.1F};
    clampCamera(camera, camera, kMap64, kFullHd);
    CHECK(camera.zoom == 0.1F);
    camera.zoom = 20.0F;
    clampCamera(camera, camera, kMap64, kFullHd);
    CHECK(camera.zoom == kMaxZoom);
}

TEST_CASE("cameraTopPad adds the hills lifted over the top edge to 0.75 tiles", "[game][camera]") {
    Terrain terrain(16, 16);
    CHECK(cameraTopPad(terrain.view()) == 0.75F);
    terrain.setVertexHeight(10, 5, Terrain::kMaxHeight); // 4.5 tiles up from row 5: stays below the edge
    CHECK(cameraTopPad(terrain.view()) == 0.75F);
    terrain.setVertexHeight(3, 1, 170); // 3 tiles up from row 1
    CHECK(cameraTopPad(terrain.view()) == Approx(2.75F));
    terrain.setVertexHeight(16, 0, Terrain::kMaxHeight); // top row, last vertex: 4.5 tiles over the edge
    CHECK(cameraTopPad(terrain.view()) == Approx(5.25F));
}

TEST_CASE("clampCamera keeps the view's edges on the map and its top pad", "[game][camera]") {
    // zbFull: 640 x 480 at zoom 1 shows 16 x 12 tiles, so the centre stays 8 and 6 tiles from the edges,
    // and the top may show the 0.75 tile pad above row 0.
    const Camera topLeft = clamped(-100.0F, -100.0F, 1.0F, kMap64, kSmallView);
    CHECK(topLeft.centreX == 8.0F);
    CHECK(topLeft.centreY == 5.25F);
    const Camera bottomRight = clamped(1000.0F, 1000.0F, 1.0F, kMap64, kSmallView);
    CHECK(bottomRight.centreX == 56.0F);
    CHECK(bottomRight.centreY == 58.0F);
}

namespace {

    // One axis of the edge rule's property: each edge ends within the bounds or where it was, whichever is
    // further out; a view longer than that span covers it, both edges on or past their limits.
    void checkAxis(float low, float high, float wasLow, float wasHigh, float boundLow, float boundHigh) {
        const float tolerance = 1e-3F;
        const float lowLimit = std::min(boundLow, wasLow);
        const float highLimit = std::max(boundHigh, wasHigh);
        if (high - low <= highLimit - lowLimit + tolerance) {
            CHECK(low >= lowLimit - tolerance);
            CHECK(high <= highLimit + tolerance);
        } else {
            CHECK(low <= lowLimit + tolerance);
            CHECK(high >= highLimit - tolerance);
        }
    }

}

TEST_CASE("clampCamera never moves an edge outward past the bounds and leaves an unmoved camera alone",
          "[game][camera]") {
    for (const CameraMap& map :
         {CameraMap{64, 64, 0.75F}, CameraMap{160, 96, 3.0F}, CameraMap{100, 250, 0.75F, {20, 30, 40, 50}}}) {
        const kr::game::CameraFrame bound =
            map.area.width > 0 ? map.area : kr::game::CameraFrame{0, 0, map.width, map.height};
        const float top = static_cast<float>(bound.y) - (bound.y == 0 ? map.topPad : 0.0F);
        for (const Viewport view : {kSmallView, kFullHd, Viewport{3840, 2160}, Viewport{300, 1400}}) {
            for (const float zoom : {0.005F, 0.2F, 1.0F, 3.0F, 20.0F}) {
                for (const float start : {-1000.0F, 37.5F, 1000.0F}) {
                    for (const float centre : {-1000.0F, 0.0F, 37.5F, 1000.0F}) {
                        const Camera before{start, start * 0.5F, 1.0F};
                        Camera camera{centre, centre * 0.5F, zoom};
                        clampCamera(camera, before, map, view);
                        CHECK(camera.zoom >= kMinZoomFloor);
                        CHECK(camera.zoom <= kMaxZoom);
                        const VisibleTiles was = visibleTiles(before, view);
                        const VisibleTiles seen = visibleTiles(camera, view);
                        checkAxis(seen.x0, seen.x1, was.x0, was.x1, static_cast<float>(bound.x),
                                  static_cast<float>(bound.x + bound.width));
                        checkAxis(seen.y0, seen.y1, was.y0, was.y1, top,
                                  static_cast<float>(bound.y + bound.height));
                        const Camera once = camera;
                        clampCamera(camera, camera, map, view);
                        CHECK(camera.centreX == once.centreX);
                        CHECK(camera.centreY == once.centreY);
                        CHECK(camera.zoom == once.zoom);
                    }
                }
            }
        }
    }
}

TEST_CASE("an edge is blocked at the bounds moving outward; an edge outside them moves only inward",
          "[game][camera]") {
    Input input;
    input.onKey(Key::Left, true);
    Camera resting{8.0F, 64.0F, 1.0F}; // the left edge on the map's edge
    updateCamera(resting, input, 0.5F, kMap128, kSmallView);
    CHECK(resting.centreX == Approx(8.0F));
    Camera outside{-3.0F, 64.0F, 1.0F}; // a start camera 11 tiles out
    updateCamera(outside, input, 0.5F, kMap128, kSmallView);
    CHECK(outside.centreX == Approx(-3.0F));
    input.onKey(Key::Left, false);
    input.onKey(Key::Right, true);
    updateCamera(outside, input, 0.1F, kMap128, kSmallView);
    CHECK(outside.centreX == Approx(-1.5F)); // 15 tiles per second
}

TEST_CASE("a zoom-out at a corner keeps the resting edges and grows toward the free sides",
          "[game][camera]") {
    // 640 x 480 at zoom 1 shows 16 x 12 tiles; the view rests on the left edge and the top pad.
    Camera camera{8.0F, 5.25F, 1.0F};
    Input input;
    input.onPointerMoved({500.0F, 400.0F});
    for (int notch = 0; notch < 5; ++notch) {
        scroll(camera, input, -1.0F);
        const VisibleTiles seen = visibleTiles(camera, kSmallView);
        CHECK(seen.x0 == Approx(0.0F).margin(1e-4));
        CHECK(seen.y0 == Approx(-0.75F).margin(1e-4));
    }
    CHECK(camera.zoom < 0.8F);
    CHECK(visibleTiles(camera, kSmallView).x1 > 20.0F);
}

TEST_CASE("clampCamera leaves the camera unchanged for an empty view", "[game][camera]") {
    for (const Viewport view : {Viewport{0, 480}, Viewport{640, 0}, Viewport{0, 0}}) {
        const Camera camera = clamped(-30.0F, 900.0F, 0.02F, kMap64, view);
        CHECK(camera.centreX == -30.0F);
        CHECK(camera.centreY == 900.0F);
        CHECK(camera.zoom == 0.02F);
    }
}

TEST_CASE("a window resized either way neither moves the camera nor zooms it", "[game][camera]") {
    Camera camera = clamped(40.0F, 50.0F, 1.0F, kMap128, kFullHd);
    REQUIRE(camera.centreX == 40.0F);
    REQUIRE(camera.centreY == 50.0F);
    camera.zoom = minZoom(kMap128, kSmallView);
    // Each larger window shows more of the map or past it; the edges outside stay where they are.
    for (const Viewport view : {kSmallView, Viewport{3840, 2160}, Viewport{12000, 9000}, kSmallView}) {
        const Camera before = camera;
        clampCamera(camera, camera, kMap128, view);
        CHECK(camera.zoom == before.zoom);
        CHECK(camera.centreX == before.centreX);
        CHECK(camera.centreY == before.centreY);
    }
}

TEST_CASE("the camera area bounds the edges; without one the whole map does", "[game][camera]") {
    CameraMap map{200, 120, 0.75F, {40, 30, 100, 60}};
    // Zoom 2 in 1920 x 1080 shows 24 x 13.5 tiles; the area does not reach row 0, so no pad.
    const Camera framed = clamped(-500.0F, -500.0F, 2.0F, map, kFullHd);
    CHECK(framed.centreX == Approx(52.0));
    CHECK(framed.centreY == Approx(36.75));
    CHECK(minZoom(map, kFullHd) == Approx(1080.0 / (40.0 * 60.0)));
    map.area = {}; // dynamic view off: the whole map with its top pad
    const Camera whole = clamped(-500.0F, -500.0F, 2.0F, map, kFullHd);
    CHECK(whole.centreX == Approx(12.0));
    CHECK(whole.centreY == Approx(6.0));
}

TEST_CASE("a growing area never moves or zooms the camera", "[game][camera]") {
    // Started outside an area smaller than the view (48 x 27 tiles), and inside one on x but larger than it
    // on y; the area then grows off-centre, past the view, to the whole map.
    for (Camera camera : {Camera{10.0F, 10.0F, 1.0F}, Camera{100.0F, 60.0F, 1.0F}}) {
        CameraMap map{200, 120, 0.75F, {60, 40, 100, 24}};
        Input input;
        for (const kr::game::CameraFrame grown :
             {kr::game::CameraFrame{60, 40, 100, 24}, kr::game::CameraFrame{57, 38, 106, 28},
              kr::game::CameraFrame{40, 30, 120, 60}, kr::game::CameraFrame{0, 0, 200, 120}}) {
            const Camera before = camera;
            map.area = grown;
            input.beginFrame();
            updateCamera(camera, input, 0.1F, map, kFullHd);
            CHECK(camera.zoom == before.zoom);
            CHECK(camera.centreX == before.centreX);
            CHECK(camera.centreY == before.centreY);
        }
    }
}

TEST_CASE("an area smaller than the view keeps the camera; the player's zoom-out is not raised to its floor",
          "[game][camera]") {
    CameraMap map{200, 120, 0.75F};
    Camera camera = clamped(100.0F, 60.0F, 0.4F, map, kFullHd);
    map.area = {90, 50, 32, 20}; // its floor, 1080 / (40 * 20) = 1.35, lies above the zoom
    clampCamera(camera, camera, map, kFullHd);
    CHECK(camera.zoom == 0.4F);
    CHECK(camera.centreX == 100.0F);
    CHECK(camera.centreY == 60.0F);
    Input input;
    input.onPointerMoved({100.0F, 100.0F});
    input.beginFrame();
    input.onScroll({0.0F, -1.0F});
    updateCamera(camera, input, 0.0F, map, kFullHd);
    CHECK(camera.zoom == 0.4F); // zooming out stops where it is, below the floor
    input.beginFrame();
    input.onScroll({0.0F, 1.0F});
    updateCamera(camera, input, 0.0F, map, kFullHd);
    CHECK(camera.zoom == Approx(0.4 * 1.0615457));
}
TEST_CASE("zooming out goes on past one axis covering the area and stops when both do", "[game][camera]") {
    // A wide, short area: the view is higher than it from zoom 0.675 on, but not yet as wide as it until
    // 0.24.
    const CameraMap map{200, 120, 0.75F, {0, 40, 200, 40}};
    const float coversHeight = 1080.0F / (40.0F * 40.0F);
    const float coversWidth = 1920.0F / (40.0F * 200.0F);
    Camera camera{100.0F, 60.0F, 1.0F};
    Input input;
    input.onPointerMoved({960.0F, 540.0F});
    for (int notch = 0; notch < 60; ++notch) {
        input.beginFrame();
        input.onScroll({0.0F, -1.0F});
        updateCamera(camera, input, 0.0F, map, kFullHd);
    }
    CHECK(camera.zoom < coversHeight);
    CHECK(camera.zoom == Approx(coversWidth));
    CHECK(camera.zoom == Approx(minZoom(map, kFullHd)));
}
TEST_CASE("each wheel notch multiplies the zoom, zooming out is not the inverse", "[game][camera]") {
    CHECK(wheelZoomFactor(1.0F) == Approx(1.0615457)); // 1 + sqrt(6 / 11) / 12
    CHECK(wheelZoomFactor(-1.0F) == Approx(0.9384543));
    CHECK(wheelZoomFactor(2.0F) == Approx(1.1230914));

    Camera camera{64.0F, 64.0F, 1.0F};
    Input input;
    input.onPointerMoved({100.0F, 100.0F});
    scroll(camera, input, 1.0F);
    CHECK(camera.zoom == Approx(1.0615457)); // at once, no animation
    scroll(camera, input, -1.0F);
    CHECK(camera.zoom == Approx(1.0615457 * 0.9384543));
    CHECK(camera.zoom < 1.0F);
}

TEST_CASE("the wheel zooms around the map point under the pointer", "[game][camera]") {
    Camera camera{64.3F, 63.7F, 1.0F};
    Input input;
    input.onPointerMoved({500.0F, 100.0F});
    const float anchorX = mapXAt(camera, 500.0F);
    const float anchorY = mapYAt(camera, 100.0F);
    for (const float notches : {1.0F, 1.0F, 3.0F, -2.0F, -4.0F}) {
        scroll(camera, input, notches);
        CHECK(mapXAt(camera, 500.0F) == Approx(anchorX).epsilon(1e-5));
        CHECK(mapYAt(camera, 100.0F) == Approx(anchorY).epsilon(1e-5));
        // The drawn picture is snapped to whole pixels, so the point stays within half a pixel.
        const PointerPosition drawn = drawnAt(camera, anchorX, anchorY);
        CHECK(std::abs(drawn.x - 500.0F) <= 0.5F + 1e-3F);
        CHECK(std::abs(drawn.y - 100.0F) <= 0.5F + 1e-3F);
    }
}

TEST_CASE("the wheel zoom stays within the minimum and 8", "[game][camera]") {
    Camera camera{64.0F, 64.0F, 1.0F};
    Input input;
    input.onPointerMoved({320.0F, 240.0F});
    scroll(camera, input, -40.0F);
    CHECK(camera.zoom == Approx(minZoom(kMap128, kSmallView)));
    for (int i = 0; i < 100; ++i) { // about 75 notches from the minimum reach 8
        scroll(camera, input, 1.0F);
    }
    CHECK(camera.zoom == kMaxZoom);
}

TEST_CASE("fractional wheel movement adds up into whole notches", "[game][camera]") {
    Camera camera{64.0F, 64.0F, 1.0F};
    Input input;
    input.onPointerMoved({100.0F, 100.0F});
    scroll(camera, input, 0.5F);
    CHECK(camera.zoom == 1.0F);
    scroll(camera, input, 0.5F);
    CHECK(camera.zoom == Approx(1.0615457));
    scroll(camera, input, -0.75F);
    CHECK(camera.zoom == Approx(1.0615457));
}

TEST_CASE("the wheel zooms only with the pointer over a focused view", "[game][camera]") {
    Camera camera{64.0F, 64.0F, 1.0F};
    Input input;
    scroll(camera, input, 1.0F); // the pointer has not entered the window yet
    CHECK(camera.zoom == 1.0F);
    input.onPointerMoved({100.0F, 100.0F});
    input.onFocusChanged(false);
    scroll(camera, input, 1.0F);
    CHECK(camera.zoom == 1.0F);
    input.onFocusChanged(true);
    scroll(camera, input, 1.0F);
    CHECK(camera.zoom == Approx(1.0615457));
}

TEST_CASE("PageDown and PageUp zoom continuously around the view centre", "[game][camera]") {
    Camera camera{50.0F, 60.0F, 1.0F};
    Input input;
    input.onKey(Key::PageDown, true);
    updateCamera(camera, input, 0.1F, kMap128, kSmallView);
    CHECK(camera.zoom == Approx(1.0F + 0.45F * 0.1F)); // (0.2 + 5 / 20) per second
    CHECK(camera.centreX == 50.0F);
    CHECK(camera.centreY == 60.0F);

    input.onKey(Key::PageDown, false);
    input.onKey(Key::PageUp, true);
    camera.zoom = 2.0F;
    updateCamera(camera, input, 0.1F, kMap128, kSmallView);
    CHECK(camera.zoom == Approx(2.0F * (1.0F - 0.045F)));
}

TEST_CASE("Backspace resets the zoom to 1 and only clamps the position", "[game][camera]") {
    Input input;
    input.onKey(Key::Backspace, true);
    Camera camera{64.0F, 64.0F, 3.0F};
    updateCamera(camera, input, 0.0F, kMap128, kSmallView);
    CHECK(camera.zoom == 1.0F);
    CHECK(camera.centreX == 64.0F);
    CHECK(camera.centreY == 64.0F);

    // A left edge already outside the map stays where it was; the view grows to the right.
    Camera outside{-3.0F, 64.0F, 3.0F};
    const float leftEdge = visibleTiles(outside, kSmallView).x0;
    updateCamera(outside, input, 0.0F, kMap128, kSmallView);
    CHECK(outside.zoom == 1.0F);
    CHECK(visibleTiles(outside, kSmallView).x0 == Approx(leftEdge));
}

TEST_CASE("arrows pan 15 tiles per second at zoom 1, slower when zoomed in", "[game][camera]") {
    CHECK(scrollTilesPerSecond(1.0F) == Approx(15.0F)); // (0.5 + 5 / 5) * 10
    CHECK(scrollTilesPerSecond(2.0F) == Approx(15.0F / std::pow(2.0F, 0.8F)));

    Input input;
    input.onKey(Key::Right, true);
    input.onKey(Key::Up, true);
    Camera camera{40.0F, 40.0F, 1.0F};
    updateCamera(camera, input, 0.1F, kMap128, kSmallView);
    CHECK(camera.centreX == Approx(41.5F));
    CHECK(camera.centreY == Approx(38.5F)); // diagonals are not normalised

    Camera zoomed{40.0F, 40.0F, 2.0F};
    input.onKey(Key::Up, false);
    updateCamera(zoomed, input, 0.1F, kMap128, kSmallView);
    CHECK(zoomed.centreX == Approx(40.0F + 1.5F / std::pow(2.0F, 0.8F)));
    CHECK(zoomed.centreY == 40.0F);
}

namespace {

    using kr::game::CameraPlacement;
    using kr::game::edgeScroll;
    using kr::game::ScreenPointer;
    using kr::platform::ScreenBounds;

    // A 640 x 480 window that fills its screen, as a maximised one does.
    constexpr ScreenBounds kWindowIsScreen{0.0F, 0.0F, 640.0F, 480.0F};
    // The same window inside a larger screen: it starts 100 px right of and 50 px below the screen's corner.
    constexpr ScreenBounds kWindowOnScreen{-100.0F, -50.0F, 1820.0F, 1030.0F};

    // How far one 0.1 s frame pans from (40, 40) with the OS pointer at `pointer` on a screen of `bounds`.
    PointerPosition panAt(PointerPosition pointer, const ScreenBounds& bounds = kWindowIsScreen,
                          bool focused = true, bool drag = false) {
        Input input;
        input.onPointerMoved(pointer);
        input.onFocusChanged(focused);
        Camera camera{40.0F, 40.0F, 1.0F, 0.0F, drag, pointer};
        if (drag) {
            input.onMouseButton(MouseButton::Middle, true);
        }
        const CameraPlacement placement{0, false, ScreenPointer{pointer, bounds}};
        updateCamera(camera, input, 0.1F, kMap128, kSmallView, placement);
        return PointerPosition{camera.centreX - 40.0F, camera.centreY - 40.0F};
    }

}

TEST_CASE("the pointer at the screen edge pans, fading over 4 pixels", "[game][camera]") {
    CHECK(panAt({639.0F, 240.0F}).x == Approx(1.5F));
    CHECK(panAt({637.0F, 240.0F}).x == Approx(0.75F));
    CHECK(panAt({0.0F, 240.0F}).x == Approx(-1.5F));
    CHECK(panAt({4.0F, 240.0F}).x == 0.0F);
    CHECK(panAt({320.0F, 479.0F}).y == Approx(1.5F));
    CHECK(panAt({0.0F, 0.0F}).x == Approx(-1.5F));
    CHECK(panAt({0.0F, 0.0F}).y == Approx(-1.5F));
    CHECK(panAt({320.0F, 240.0F}).x == 0.0F);
    CHECK(panAt({639.0F, 240.0F}, kWindowIsScreen, true, true).x == 0.0F); // dragging

    // Without a polled pointer (the plain overload) nothing pans.
    Input input;
    input.onPointerMoved({639.0F, 240.0F});
    Camera camera{40.0F, 40.0F, 1.0F};
    updateCamera(camera, input, 0.1F, kMap128, kSmallView);
    CHECK(camera.centreX == 40.0F);
}

TEST_CASE("a pointer beyond the screen is clamped to its edge", "[game][camera]") {
    CHECK(panAt({700.0F, 240.0F}).x == Approx(1.5F)); // on another monitor to the right
    CHECK(panAt({-3000.0F, 240.0F}).x == Approx(-1.5F));
    CHECK(panAt({320.0F, 900.0F}).y == Approx(1.5F));
    CHECK(panAt({-20.0F, -20.0F}).x == Approx(-1.5F));
    CHECK(panAt({-20.0F, -20.0F}).y == Approx(-1.5F));
    CHECK(panAt({-20.0F, 240.0F}).y == 0.0F);
}

TEST_CASE("the edge of a window inside the screen does not pan", "[game][camera]") {
    // The window's own edges, and the pointer outside them (title bar, taskbar), are far from the screen's.
    CHECK(panAt({639.0F, 240.0F}, kWindowOnScreen).x == 0.0F);
    CHECK(panAt({0.0F, 240.0F}, kWindowOnScreen).x == 0.0F);
    CHECK(panAt({320.0F, 479.0F}, kWindowOnScreen).y == 0.0F);
    CHECK(panAt({320.0F, -20.0F}, kWindowOnScreen).y == 0.0F);
    // The band is at the screen's edge: the outermost pixel is full speed, 2 px in is half, 4 px in is none.
    CHECK(panAt({-100.0F, 240.0F}, kWindowOnScreen).x == Approx(-1.5F));
    CHECK(panAt({-98.0F, 240.0F}, kWindowOnScreen).x == Approx(-0.75F));
    CHECK(panAt({-96.0F, 240.0F}, kWindowOnScreen).x == 0.0F);
    CHECK(panAt({1819.0F, 240.0F}, kWindowOnScreen).x == Approx(1.5F));
    CHECK(panAt({320.0F, -50.0F}, kWindowOnScreen).y ==
          Approx(-1.5F)); // the screen's top, over the title bar
    CHECK(panAt({320.0F, 1029.0F}, kWindowOnScreen).y ==
          Approx(1.5F)); // the screen's bottom, past the window
}

TEST_CASE("an unfocused window does not pan", "[game][camera]") {
    CHECK(panAt({639.0F, 240.0F}, kWindowIsScreen, false).x == 0.0F);
}

TEST_CASE("edgeScroll gives the share of the band the clamped pointer is in", "[game][camera]") {
    const ScreenBounds screen{0.0F, 0.0F, 1920.0F, 1080.0F};
    CHECK(edgeScroll({960.0F, 540.0F}, screen).x == 0.0F);
    CHECK(edgeScroll({0.0F, 540.0F}, screen).x == -1.0F);
    CHECK(edgeScroll({1919.0F, 540.0F}, screen).x == 1.0F);
    CHECK(edgeScroll({1918.0F, 1079.0F}, screen).x == Approx(0.75F));
    CHECK(edgeScroll({1918.0F, 1079.0F}, screen).y == 1.0F);
    CHECK(edgeScroll({-500.0F, -500.0F}, screen).x == -1.0F);
    CHECK(edgeScroll({-500.0F, -500.0F}, screen).y == -1.0F);
    CHECK(edgeScroll({5000.0F, 5000.0F}, screen).x == 1.0F);
    CHECK(edgeScroll({5000.0F, 5000.0F}, screen).y == 1.0F);
    // A screen reaching into negative coordinates (a monitor left of and above the window).
    const ScreenBounds spanning{-1920.0F, -1080.0F, 1920.0F, 1080.0F};
    CHECK(edgeScroll({-1920.0F, 0.0F}, spanning).x == -1.0F);
    CHECK(edgeScroll({-1916.0F, 0.0F}, spanning).x == 0.0F);
    CHECK(edgeScroll({0.0F, 0.0F}, spanning).x == 0.0F);
    // No screen, no scrolling.
    CHECK(edgeScroll({0.0F, 0.0F}, ScreenBounds{}).x == 0.0F);
}

TEST_CASE("the middle mouse button drags the map", "[game][camera]") {
    Camera camera{64.0F, 64.0F, 2.0F};
    Input input;
    input.onPointerMoved({300.0F, 200.0F});
    input.onMouseButton(MouseButton::Middle, true);
    updateCamera(camera, input, 0.0F, kMap128, kSmallView);
    CHECK(camera.centreX == 64.0F);

    input.beginFrame();
    input.onPointerMoved({380.0F, 120.0F}); // 80 px right, 80 px up = 1 tile each at zoom 2
    updateCamera(camera, input, 0.0F, kMap128, kSmallView);
    CHECK(camera.centreX == 63.0F);
    CHECK(camera.centreY == 65.0F);

    input.beginFrame();
    input.onMouseButton(MouseButton::Middle, false);
    input.onPointerMoved({320.0F, 240.0F});
    updateCamera(camera, input, 0.0F, kMap128, kSmallView);
    CHECK(camera.centreX == 63.0F);
    CHECK_FALSE(camera.dragging);
}

// ADR-0010 point 5: with a side panel the edge band belongs to the screen, the wheel and a drag start to the
// map view, and the UI can take the mouse from both.
TEST_CASE("a side panel shifts the pointer for the wheel and the drag but not the edge band",
          "[game][camera]") {
    // 640 px of map right of the panel; the 864 px wide window fills its screen, the pointer is over the
    // panel at its left edge.
    constexpr kr::game::CameraPlacement kPanel{224, false, std::nullopt};
    const kr::game::CameraPlacement atEdge{
        224, false, ScreenPointer{{0.0F, 240.0F}, ScreenBounds{0.0F, 0.0F, 864.0F, 480.0F}}};
    Input input;
    input.onPointerMoved({0.0F, 240.0F}); // the window's left edge, over the panel
    Camera edge{40.0F, 40.0F, 1.0F};
    updateCamera(edge, input, 0.1F, kMap128, kSmallView, atEdge);
    CHECK(edge.centreX == Approx(38.5F));

    input.onPointerMoved({100.0F, 240.0F}); // over the panel: no wheel, no drag
    input.onScroll({0.0F, 3.0F});
    input.onMouseButton(MouseButton::Middle, true);
    Camera overPanel{64.0F, 64.0F, 1.0F};
    updateCamera(overPanel, input, 0.0F, kMap128, kSmallView, kPanel);
    CHECK(overPanel.zoom == 1.0F);
    CHECK_FALSE(overPanel.dragging);

    input.beginFrame();
    input.onMouseButton(MouseButton::Middle, false);
    input.onPointerMoved({224.0F + 320.0F, 240.0F}); // the middle of the map view
    input.onScroll({0.0F, 3.0F});
    Camera onMap{64.0F, 64.0F, 1.0F};
    updateCamera(onMap, input, 0.0F, kMap128, kSmallView, kPanel);
    CHECK(onMap.zoom > 1.0F);
    CHECK(onMap.centreX == Approx(64.0F)); // the pointer is at the view centre, so the zoom keeps it

    input.beginFrame();
    input.onScroll({0.0F, 3.0F});
    Camera captured{64.0F, 64.0F, 1.0F};
    updateCamera(captured, input, 0.0F, kMap128, kSmallView, {224, true, std::nullopt});
    CHECK(captured.zoom == 1.0F);
}