#include <kr/game/camera.hpp>

#include <algorithm>
#include <cmath>

namespace kr::game {

    namespace {

        using platform::Key;
        using platform::MouseButton;

        // Below this distance the smooth zoom lands on its target, so integer targets end exactly integral
        // and the renderer's pixel snapping takes over.
        constexpr float kZoomSnapDistance = 0.002F;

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

        float pixelsPerTile(float zoom) noexcept {
            return static_cast<float>(render::kTileTexels) * zoom;
        }

        // Changes the zoom while the map point under `anchor` stays under it.
        void zoomAround(Camera& camera, float zoom, platform::PointerPosition anchor,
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
            float zoom = 0.0F;
            if (input.wasPressed(Key::Num1)) {
                zoom = 1.0F;
            } else if (input.wasPressed(Key::Num2)) {
                zoom = 2.0F;
            } else if (input.wasPressed(Key::Num3)) {
                zoom = 3.0F;
            }
            if (zoom > 0.0F) {
                camera.zoom = zoom;
                camera.targetZoom = zoom;
            }
        }

        void applyWheelZoom(Camera& camera, const platform::Input& input, float seconds,
                            render::Viewport viewport) noexcept {
            camera.targetZoom =
                std::clamp(camera.targetZoom + input.scroll().y * kZoomPerNotch, kMinZoom, kMaxZoom);
            if (camera.zoom == camera.targetZoom) {
                return;
            }
            float zoom = camera.targetZoom +
                         (camera.zoom - camera.targetZoom) * std::exp(-kZoomApproachPerSecond * seconds);
            if (std::abs(zoom - camera.targetZoom) < kZoomSnapDistance) {
                zoom = camera.targetZoom;
            }
            zoomAround(camera, zoom, input.pointer(), viewport);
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
        applyWheelZoom(camera, input, seconds, viewport);
        applyDrag(camera, input);
        const float step = kPanTilesPerSecond * seconds / camera.zoom;
        camera.centreX += axis(input, Key::Left, Key::A, Key::Right, Key::D) * step;
        camera.centreY += axis(input, Key::Up, Key::W, Key::Down, Key::S) * step;
        camera.centreX = std::clamp(camera.centreX, 0.0F, static_cast<float>(mapWidth));
        camera.centreY = std::clamp(camera.centreY, 0.0F, static_cast<float>(mapHeight));
    }

}
