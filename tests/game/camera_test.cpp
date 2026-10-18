#include <kr/game/camera.hpp>
#include <kr/platform/input.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::game::Camera;
using kr::game::kPanTilesPerSecond;
using kr::game::updateCamera;
using kr::platform::Input;
using kr::platform::Key;

TEST_CASE("updateCamera pans with arrows and WASD, slower when zoomed in", "[game][camera]") {
    Camera camera{40.0F, 40.0F, 1.0F};
    Input input;
    input.onKey(Key::Right, true);
    input.onKey(Key::W, true);
    updateCamera(camera, input, 0.5F, 128, 128);
    CHECK(camera.centreX == 40.0F + kPanTilesPerSecond * 0.5F);
    CHECK(camera.centreY == 40.0F - kPanTilesPerSecond * 0.5F);

    Camera zoomed{10.0F, 10.0F, 2.0F};
    input.onKey(Key::W, false);
    updateCamera(zoomed, input, 0.5F, 128, 128);
    CHECK(zoomed.centreX == 10.0F + kPanTilesPerSecond * 0.25F);
    CHECK(zoomed.centreY == 10.0F);
}

TEST_CASE("updateCamera keeps the centre on the map", "[game][camera]") {
    Camera camera{1.0F, 127.0F, 1.0F};
    Input input;
    input.onKey(Key::A, true);
    input.onKey(Key::Down, true);
    updateCamera(camera, input, 1.0F, 128, 128);
    CHECK(camera.centreX == 0.0F);
    CHECK(camera.centreY == 128.0F);
}

TEST_CASE("updateCamera selects zoom 1, 2 and 3", "[game][camera]") {
    Camera camera;
    Input input;
    input.onKey(Key::Num3, true);
    updateCamera(camera, input, 0.0F, 128, 128);
    CHECK(camera.zoom == 3.0F);
    input.beginFrame();
    input.onKey(Key::Num2, true);
    updateCamera(camera, input, 0.0F, 128, 128);
    CHECK(camera.zoom == 2.0F);
    input.beginFrame();
    input.onKey(Key::Num1, true);
    updateCamera(camera, input, 0.0F, 128, 128);
    CHECK(camera.zoom == 1.0F);
}
