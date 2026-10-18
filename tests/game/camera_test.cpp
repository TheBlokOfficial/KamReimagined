#include <kr/game/camera.hpp>
#include <kr/platform/input.hpp>
#include <kr/render/terrain_renderer.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <utility>

using Catch::Approx;
using kr::game::Camera;
using kr::game::kMaxZoom;
using kr::game::kMinZoom;
using kr::game::kPanTilesPerSecond;
using kr::game::updateCamera;
using kr::platform::Input;
using kr::platform::Key;
using kr::platform::MouseButton;
using kr::platform::PointerPosition;
using kr::render::Viewport;

namespace {

    constexpr Viewport kViewport{640, 480};

    // Map point (tile units) shown at a screen pixel, ignoring the renderer's pixel snapping.
    float mapXAt(const Camera& camera, float pixelX) {
        return camera.centreX + (pixelX - static_cast<float>(kViewport.width) * 0.5F) /
                                    (32.0F * static_cast<float>(camera.zoom));
    }
    float mapYAt(const Camera& camera, float pixelY) {
        return camera.centreY + (pixelY - static_cast<float>(kViewport.height) * 0.5F) /
                                    (32.0F * static_cast<float>(camera.zoom));
    }

    // Where the renderer draws map point (mapX, mapY) at height 0, pixel snapping included.
    PointerPosition drawnAt(const Camera& camera, float mapX, float mapY) {
        const kr::render::ScreenPoint origin = kr::render::terrainOrigin(camera.terrainCamera(), kViewport);
        const float pixelsPerTile = 32.0F * static_cast<float>(camera.zoom);
        return {origin.x + mapX * pixelsPerTile, origin.y + mapY * pixelsPerTile};
    }

    void scroll(Camera& camera, Input& input, float notches) {
        input.beginFrame();
        input.onScroll({0.0F, notches});
        updateCamera(camera, input, 0.016F, 128, 128, kViewport);
    }

}

TEST_CASE("updateCamera pans with arrows and WASD, slower when zoomed in", "[game][camera]") {
    Camera camera{40.0F, 40.0F, 1};
    Input input;
    input.onKey(Key::Right, true);
    input.onKey(Key::W, true);
    updateCamera(camera, input, 0.5F, 128, 128, kViewport);
    CHECK(camera.centreX == 40.0F + kPanTilesPerSecond * 0.5F);
    CHECK(camera.centreY == 40.0F - kPanTilesPerSecond * 0.5F);

    Camera zoomed{10.0F, 10.0F, 2};
    input.onKey(Key::W, false);
    updateCamera(zoomed, input, 0.5F, 128, 128, kViewport);
    CHECK(zoomed.centreX == 10.0F + kPanTilesPerSecond * 0.25F);
    CHECK(zoomed.centreY == 10.0F);
}

TEST_CASE("updateCamera keeps the centre on the map", "[game][camera]") {
    Camera camera{1.0F, 127.0F, 1};
    Input input;
    input.onKey(Key::A, true);
    input.onKey(Key::Down, true);
    updateCamera(camera, input, 1.0F, 128, 128, kViewport);
    CHECK(camera.centreX == 0.0F);
    CHECK(camera.centreY == 128.0F);
}

TEST_CASE("updateCamera selects zoom 1, 2, 3 and 4 with the number keys", "[game][camera]") {
    Camera camera{64.0F, 64.0F, 1};
    Input input;
    for (const auto& [key, zoom] : {std::pair{Key::Num3, 3}, std::pair{Key::Num4, 4}, std::pair{Key::Num2, 2},
                                    std::pair{Key::Num1, 1}}) {
        input.beginFrame();
        input.onKey(key, true);
        updateCamera(camera, input, 0.0F, 128, 128, kViewport);
        CHECK(camera.zoom == zoom);
        CHECK(camera.centreX == 64.0F); // keys zoom around the screen centre
        input.onKey(key, false);
    }
}

TEST_CASE("updateCamera steps the zoom one level per wheel notch around the pointer", "[game][camera]") {
    Camera camera{64.3F, 63.7F, 1};
    Input input;
    input.onPointerMoved({500.0F, 100.0F});
    const float anchorX = mapXAt(camera, 500.0F);
    const float anchorY = mapYAt(camera, 100.0F);

    for (const std::int32_t expected : {2, 3, 4}) {
        scroll(camera, input, 1.0F);
        CHECK(camera.zoom == expected); // at once, no animation
        CHECK(mapXAt(camera, 500.0F) == Approx(anchorX).epsilon(1e-5));
        CHECK(mapYAt(camera, 100.0F) == Approx(anchorY).epsilon(1e-5));
        // The drawn picture is snapped to whole pixels, so the point stays within half a pixel.
        const PointerPosition drawn = drawnAt(camera, anchorX, anchorY);
        CHECK(std::abs(drawn.x - 500.0F) <= 0.5F + 1e-3F);
        CHECK(std::abs(drawn.y - 100.0F) <= 0.5F + 1e-3F);
    }
    scroll(camera, input, -1.0F);
    CHECK(camera.zoom == 3);
    CHECK(mapXAt(camera, 500.0F) == Approx(anchorX).epsilon(1e-5));
}

TEST_CASE("updateCamera clamps the wheel zoom to 1..4", "[game][camera]") {
    Camera camera{64.0F, 64.0F, 1};
    Input input;
    input.onPointerMoved({500.0F, 100.0F});
    scroll(camera, input, -3.0F);
    CHECK(camera.zoom == kMinZoom);
    CHECK(camera.centreX == 64.0F); // no zoom change, no move
    scroll(camera, input, 40.0F);
    CHECK(camera.zoom == kMaxZoom);
    scroll(camera, input, 1.0F);
    CHECK(camera.zoom == kMaxZoom);
    scroll(camera, input, -2.0F);
    CHECK(camera.zoom == 2);
}

TEST_CASE("updateCamera adds up fractional wheel movement into whole steps", "[game][camera]") {
    Camera camera{64.0F, 64.0F, 1};
    Input input;
    scroll(camera, input, 0.5F);
    CHECK(camera.zoom == 1);
    scroll(camera, input, 0.5F);
    CHECK(camera.zoom == 2);
    scroll(camera, input, -0.75F);
    CHECK(camera.zoom == 2);
    scroll(camera, input, -0.25F);
    CHECK(camera.zoom == 1);
}

TEST_CASE("updateCamera drags the map with the middle mouse button", "[game][camera]") {
    Camera camera{64.0F, 64.0F, 2};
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
