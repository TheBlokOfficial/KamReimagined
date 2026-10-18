#include <kr/game/camera.hpp>
#include <kr/platform/input.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using Catch::Approx;
using kr::game::Camera;
using kr::game::kMaxZoom;
using kr::game::kPanTilesPerSecond;
using kr::game::kZoomPerNotch;
using kr::game::updateCamera;
using kr::platform::Input;
using kr::platform::Key;
using kr::platform::MouseButton;
using kr::render::Viewport;

namespace {

    constexpr Viewport kViewport{640, 480};

    // Map point (tile units) shown at a screen pixel, as the renderer places it (ignoring pixel snapping).
    float mapXAt(const Camera& camera, float pixelX) {
        return camera.centreX + (pixelX - static_cast<float>(kViewport.width) * 0.5F) / (32.0F * camera.zoom);
    }
    float mapYAt(const Camera& camera, float pixelY) {
        return camera.centreY +
               (pixelY - static_cast<float>(kViewport.height) * 0.5F) / (32.0F * camera.zoom);
    }

}

TEST_CASE("updateCamera pans with arrows and WASD, slower when zoomed in", "[game][camera]") {
    Camera camera{40.0F, 40.0F, 1.0F, 1.0F};
    Input input;
    input.onKey(Key::Right, true);
    input.onKey(Key::W, true);
    updateCamera(camera, input, 0.5F, 128, 128, kViewport);
    CHECK(camera.centreX == 40.0F + kPanTilesPerSecond * 0.5F);
    CHECK(camera.centreY == 40.0F - kPanTilesPerSecond * 0.5F);

    Camera zoomed{10.0F, 10.0F, 2.0F, 2.0F};
    input.onKey(Key::W, false);
    updateCamera(zoomed, input, 0.5F, 128, 128, kViewport);
    CHECK(zoomed.centreX == 10.0F + kPanTilesPerSecond * 0.25F);
    CHECK(zoomed.centreY == 10.0F);
}

TEST_CASE("updateCamera keeps the centre on the map", "[game][camera]") {
    Camera camera{1.0F, 127.0F, 1.0F, 1.0F};
    Input input;
    input.onKey(Key::A, true);
    input.onKey(Key::Down, true);
    updateCamera(camera, input, 1.0F, 128, 128, kViewport);
    CHECK(camera.centreX == 0.0F);
    CHECK(camera.centreY == 128.0F);
}

TEST_CASE("updateCamera selects zoom 1, 2 and 3", "[game][camera]") {
    Camera camera;
    Input input;
    input.onKey(Key::Num3, true);
    updateCamera(camera, input, 0.0F, 128, 128, kViewport);
    CHECK(camera.zoom == 3.0F);
    CHECK(camera.targetZoom == 3.0F);
    input.beginFrame();
    input.onKey(Key::Num2, true);
    updateCamera(camera, input, 0.0F, 128, 128, kViewport);
    CHECK(camera.zoom == 2.0F);
    input.beginFrame();
    input.onKey(Key::Num1, true);
    updateCamera(camera, input, 0.0F, 128, 128, kViewport);
    CHECK(camera.zoom == 1.0F);
}

TEST_CASE("updateCamera zooms smoothly around the pointer and lands on the target", "[game][camera]") {
    Camera camera{64.0F, 64.0F, 1.0F, 1.0F};
    Input input;
    input.onPointerMoved({500.0F, 100.0F});
    const float anchorX = mapXAt(camera, 500.0F);
    const float anchorY = mapYAt(camera, 100.0F);
    input.onScroll({0.0F, 4.0F});
    updateCamera(camera, input, 0.05F, 128, 128, kViewport);
    CHECK(camera.targetZoom == 1.0F + 4.0F * kZoomPerNotch);
    CHECK(camera.zoom > 1.0F);
    CHECK(camera.zoom < camera.targetZoom);
    CHECK(mapXAt(camera, 500.0F) == Approx(anchorX).epsilon(1e-5));
    CHECK(mapYAt(camera, 100.0F) == Approx(anchorY).epsilon(1e-5));

    input.beginFrame();
    for (int frame = 0; frame < 60; ++frame) {
        updateCamera(camera, input, 0.016F, 128, 128, kViewport);
    }
    CHECK(camera.zoom == 2.0F); // exactly integral, so the renderer snaps to whole pixels again
    CHECK(mapXAt(camera, 500.0F) == Approx(anchorX).epsilon(1e-5));
    CHECK(mapYAt(camera, 100.0F) == Approx(anchorY).epsilon(1e-5));
}

TEST_CASE("updateCamera clamps the wheel zoom to 1..4", "[game][camera]") {
    Camera camera{64.0F, 64.0F, 1.0F, 1.0F};
    Input input;
    input.onScroll({0.0F, -3.0F});
    updateCamera(camera, input, 0.016F, 128, 128, kViewport);
    CHECK(camera.targetZoom == 1.0F);
    CHECK(camera.zoom == 1.0F);
    input.beginFrame();
    input.onScroll({0.0F, 40.0F});
    updateCamera(camera, input, 0.016F, 128, 128, kViewport);
    CHECK(camera.targetZoom == kMaxZoom);
}

TEST_CASE("updateCamera drags the map with the middle mouse button", "[game][camera]") {
    Camera camera{64.0F, 64.0F, 2.0F, 2.0F};
    Input input;
    input.onPointerMoved({300.0F, 200.0F});
    input.onMouseButton(MouseButton::Middle, true);
    updateCamera(camera, input, 0.0F, 128, 128, kViewport);
    CHECK(camera.centreX == 64.0F);

    input.beginFrame();
    input.onPointerMoved({364.0F, 136.0F}); // 64 px right, 64 px up = 1 tile each at zoom 2
    updateCamera(camera, input, 0.0F, 128, 128, kViewport);
    CHECK(camera.centreX == 63.0F);
    CHECK(camera.centreY == 65.0F);

    input.beginFrame();
    input.onMouseButton(MouseButton::Middle, false);
    input.onPointerMoved({0.0F, 0.0F});
    updateCamera(camera, input, 0.0F, 128, 128, kViewport);
    CHECK(camera.centreX == 63.0F);
    CHECK_FALSE(camera.dragging);
}
