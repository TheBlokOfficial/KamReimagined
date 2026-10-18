#include <kr/game/camera.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace kr::game {

    namespace {

        using platform::Key;
        using platform::MouseButton;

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

        float pixelsPerTile(std::int32_t zoom) noexcept {
            return static_cast<float>(render::kTileTexels * zoom);
        }

        // Changes the zoom while the map point under `anchor` stays under it (up to the renderer's snapping
        // of the origin to whole pixels).
        void zoomAround(Camera& camera, std::int32_t zoom, platform::PointerPosition anchor,
                        render::Viewport viewport) noexcept {
            const float offsetX = anchor.x - static_cast<float>(viewport.width) * 0.5F;
            const float offsetY = anchor.y - static_cast<float>(viewport.height) * 0.5F;
            const float mapX = camera.centreX + offsetX / pixelsPerTile(camera.zoom);
            const float mapY = camera.centreY + offsetY / pixelsPerTile(camera.zoom);
            camera.zoom = zoom;
            camera.centreX = mapX - offsetX / pixelsPerTile(zoom);
            camera.centreY = mapY - offsetY / pixelsPerTile(zoom);
        }

        void applyZoomKeys(Camera& camera, const platform::Input& input) noexcept {
            constexpr std::array<Key, 4> kZoomKeys{Key::Num1, Key::Num2, Key::Num3, Key::Num4};
            for (std::size_t i = 0; i < kZoomKeys.size(); ++i) {
                if (input.wasPressed(kZoomKeys[i])) {
                    camera.zoom = static_cast<std::int32_t>(i) + 1;
                    return;
                }
            }
        }

        void applyWheelZoom(Camera& camera, const platform::Input& input,
                            render::Viewport viewport) noexcept {
            camera.wheelCarry += input.scroll().y;
            const auto notches = static_cast<std::int32_t>(std::trunc(camera.wheelCarry));
            if (notches == 0) {
                return;
            }
            camera.wheelCarry -= static_cast<float>(notches);
            const std::int32_t zoom = std::clamp(camera.zoom + notches, kMinZoom, kMaxZoom);
            if (zoom != camera.zoom) {
                zoomAround(camera, zoom, input.pointer(), viewport);
            }
        }

        void applyDrag(Camera& camera, const platform::Input& input) noexcept {
            if (!input.isDown(MouseButton::Middle)) {
                camera.dragging = false;
                return;
            }
            const platform::PointerPosition pointer = input.pointer();
            if (camera.dragging) {
                // The grabbed map point follows the pointer.
                camera.centreX -= (pointer.x - camera.dragPointer.x) / pixelsPerTile(camera.zoom);
                camera.centreY -= (pointer.y - camera.dragPointer.y) / pixelsPerTile(camera.zoom);
            }
            camera.dragging = true;
            camera.dragPointer = pointer;
        }

    }

    void updateCamera(Camera& camera, const platform::Input& input, float seconds, std::int32_t mapWidth,
                      std::int32_t mapHeight, render::Viewport viewport) noexcept {
        applyZoomKeys(camera, input);
        applyWheelZoom(camera, input, viewport);
        applyDrag(camera, input);
        const float step = kPanTilesPerSecond * seconds / static_cast<float>(camera.zoom);
        camera.centreX += axis(input, Key::Left, Key::A, Key::Right, Key::D) * step;
        camera.centreY += axis(input, Key::Up, Key::W, Key::Down, Key::S) * step;
        camera.centreX = std::clamp(camera.centreX, 0.0F, static_cast<float>(mapWidth));
        camera.centreY = std::clamp(camera.centreY, 0.0F, static_cast<float>(mapHeight));
    }

}
