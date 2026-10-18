#include <kr/game/camera.hpp>

#include <algorithm>

namespace kr::game {

    namespace {

        using platform::Key;

        float axis(const platform::Input& input, Key negative, Key negativeAlt, Key positive,
                   Key positiveAlt) noexcept {
            float value = 0.0F;
            if (input.isDown(negative) || input.isDown(negativeAlt)) {
                value -= 1.0F;
            }
            if (input.isDown(positive) || input.isDown(positiveAlt)) {
                value += 1.0F;
            }
            return value;
        }

    }

    void updateCamera(Camera& camera, const platform::Input& input, float seconds, std::int32_t mapWidth,
                      std::int32_t mapHeight) noexcept {
        if (input.wasPressed(Key::Num1)) {
            camera.zoom = 1.0F;
        } else if (input.wasPressed(Key::Num2)) {
            camera.zoom = 2.0F;
        } else if (input.wasPressed(Key::Num3)) {
            camera.zoom = 3.0F;
        }
        const float step = kPanTilesPerSecond * seconds / camera.zoom;
        camera.centreX += axis(input, Key::Left, Key::A, Key::Right, Key::D) * step;
        camera.centreY += axis(input, Key::Up, Key::W, Key::Down, Key::S) * step;
        camera.centreX = std::clamp(camera.centreX, 0.0F, static_cast<float>(mapWidth));
        camera.centreY = std::clamp(camera.centreY, 0.0F, static_cast<float>(mapHeight));
    }

}
