#include <kr/game/camera.hpp>
#include <kr/platform/input.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/sim/terrain.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

using Catch::Approx;
using kr::game::Camera;
using kr::game::CameraMap;
using kr::game::cameraMap;
using kr::game::cameraTopPad;
using kr::game::clampCamera;
using kr::game::kMaxZoom;
using kr::game::kMinZoomFloor;
using kr::game::minZoom;
using kr::game::scrollTilesPerSecond;
using kr::game::updateCamera;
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

    Camera clamped(float centreX, float centreY, float zoom, const CameraMap& map, Viewport view) {
        Camera camera{centreX, centreY, zoom};
        clampCamera(camera, map, view);
        return camera;
    }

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

    Camera camera{32.0F, 32.0F, 0.1F};
    clampCamera(camera, kMap64, kFullHd);
    CHECK(camera.zoom == Approx(0.4169884));
    camera.zoom = 20.0F;
    clampCamera(camera, kMap64, kFullHd);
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

TEST_CASE("clampCamera stops the view exactly at the map edges", "[game][camera]") {
    // Zoom 1 in 640 x 480: 16 x 12 tiles.
    const Camera topLeft = clamped(-100.0F, -100.0F, 1.0F, kMap64, kSmallView);
    CHECK(topLeft.centreX == 8.0F);
    CHECK(topLeft.centreY == 6.0F - 0.75F); // the top pad shows above row 0
    CHECK(drawnAt(topLeft, 0.0F, -0.75F).x == 0.0F);
    CHECK(drawnAt(topLeft, 0.0F, -0.75F).y == 0.0F);

    const Camera bottomRight = clamped(1000.0F, 1000.0F, 1.0F, kMap64, kSmallView);
    CHECK(bottomRight.centreX == 64.0F - 8.0F);
    CHECK(bottomRight.centreY == 64.0F - 6.0F);
    CHECK(drawnAt(bottomRight, 64.0F, 64.0F).x == 640.0F);
    CHECK(drawnAt(bottomRight, 64.0F, 64.0F).y == 480.0F);

    // A hill in the top row lets the view go higher.
    const Camera hill = clamped(0.0F, -100.0F, 1.0F, {64, 64, 5.25F}, kSmallView);
    CHECK(hill.centreY == 6.0F - 5.25F);
}

TEST_CASE("clampCamera centres a map narrower than the view", "[game][camera]") {
    // At the minimum zoom the 64 x 64 map fills the height of 1920 x 1080 and leaves space at the sides.
    for (const float x : {-50.0F, 10.0F, 100.0F}) {
        const Camera camera = clamped(x, x, 0.0F, kMap64, kFullHd);
        CHECK(camera.centreX == 32.0F);
        CHECK(camera.centreY == Approx((64.0F - 0.75F) * 0.5F));
        CHECK(drawnAt(camera, 0.0F, 0.0F, kFullHd).x == std::round(960.0F - 32.0F * camera.pixelsPerTile()));
    }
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

    Camera nearEdge{3.0F, 64.0F, 3.0F}; // on the map at zoom 3, too close to the edge at zoom 1
    updateCamera(nearEdge, input, 0.0F, kMap128, kSmallView);
    CHECK(nearEdge.zoom == 1.0F);
    CHECK(nearEdge.centreX == 8.0F);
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

TEST_CASE("the pointer at the window edge pans, fading over 4 pixels", "[game][camera]") {
    const auto panAt = [](PointerPosition pointer, bool inside = true, bool drag = false) {
        Input input;
        input.onPointerMoved(pointer);
        if (!inside) {
            input.onPointerLeft();
        }
        Camera camera{40.0F, 40.0F, 1.0F, 0.0F, drag, pointer};
        if (drag) {
            input.onMouseButton(MouseButton::Middle, true);
        }
        updateCamera(camera, input, 0.1F, kMap128, kSmallView);
        return PointerPosition{camera.centreX - 40.0F, camera.centreY - 40.0F};
    };
    CHECK(panAt({639.0F, 240.0F}).x == Approx(1.5F));
    CHECK(panAt({637.0F, 240.0F}).x == Approx(0.75F));
    CHECK(panAt({0.0F, 240.0F}).x == Approx(-1.5F));
    CHECK(panAt({4.0F, 240.0F}).x == 0.0F);
    CHECK(panAt({320.0F, 479.0F}).y == Approx(1.5F));
    CHECK(panAt({0.0F, 0.0F}).x == Approx(-1.5F));
    CHECK(panAt({0.0F, 0.0F}).y == Approx(-1.5F));
    CHECK(panAt({320.0F, 240.0F}).x == 0.0F);
    CHECK(panAt({639.0F, 240.0F}, false).x == 0.0F);      // the pointer left the window there
    CHECK(panAt({639.0F, 240.0F}, true, true).x == 0.0F); // dragging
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

// ADR-0010 point 5: with a side panel the edge band belongs to the window, the wheel and a drag start to the
// map view, and the UI can take the mouse from both.
TEST_CASE("a side panel shifts the pointer for the wheel and the drag but not the edge band",
          "[game][camera]") {
    constexpr kr::game::CameraPlacement kPanel{224, {864, 480}, false}; // 640 px of map right of the panel
    Input input;
    input.onPointerMoved({0.0F, 240.0F}); // the window's left edge, over the panel
    Camera edge{40.0F, 40.0F, 1.0F};
    updateCamera(edge, input, 0.1F, kMap128, kSmallView, kPanel);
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
    updateCamera(captured, input, 0.0F, kMap128, kSmallView, {224, {864, 480}, true});
    CHECK(captured.zoom == 1.0F);
}