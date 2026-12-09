#include <kr/game/camera.hpp>

#include <algorithm>
#include <cmath>

namespace kr::game {

    namespace {

        using platform::Key;
        using platform::MouseButton;

        // Vertex lift in units of 1 / (kLiftTexelsPerHeightDen * kTileTexels) tile, exact in integers.
        constexpr std::int64_t kLiftUnitsPerHeight = render::kLiftTexelsPerHeightNum;
        constexpr std::int64_t kLiftUnitsPerTile =
            std::int64_t{render::kLiftTexelsPerHeightDen} * render::kTileTexels;

        // KaM Remake: zoom per frame changes by (0.2 + S / 20) per second; panning is (0.5 + S / 5) * 10
        // tiles per second at zoom 1, divided by zoom^0.8 (Remake's empirical feel).
        constexpr float kScrollZoomExponent = 0.8F;

        // The pointer in map view pixels; the view sits viewX pixels from the window's left edge.
        platform::PointerPosition viewPointer(const platform::Input& input, int viewX) noexcept {
            return {input.pointer().x - static_cast<float>(viewX), input.pointer().y};
        }

        // Live pointer over the map view (not merely over the window).
        bool pointerOverView(const platform::Input& input, int viewX, render::Viewport view) noexcept {
            const platform::PointerPosition pointer = viewPointer(input, viewX);
            return input.focused() && input.pointerInside() && pointer.x >= 0.0F && pointer.y >= 0.0F &&
                   pointer.x < static_cast<float>(view.width) && pointer.y < static_cast<float>(view.height);
        }

        // The frame the camera works in: the explored frame, or the whole map without one.
        CameraFrame workFrame(const CameraMap& map) noexcept {
            if (map.frame.width > 0 && map.frame.height > 0) {
                return map.frame;
            }
            return {0, 0, map.width, map.height};
        }

        // The pad above row 0 counts only where the frame reaches the map's top edge.
        float framePad(const CameraFrame& frame, const CameraMap& map) noexcept {
            return frame.y == 0 ? map.topPad : 0.0F;
        }

        // The player's zoom from `current` towards `target`: zooming out stops at the floor, but a zoom
        // already below it (the frame shrank, the window grew) stays where it is rather than jumping in.
        float playerZoom(float target, float current, const CameraMap& map, render::Viewport view) noexcept {
            return std::clamp(target, std::min(minZoom(map, view), current), kMaxZoom);
        }

        // KaM Remake's zbFull: the view's edges, not its centre, stay inside the bounds. On an axis where the
        // view is larger than the bounds the camera is centred on them and cannot move.
        void clampAxis(float& centre, float half, float low, float high) noexcept {
            centre =
                low + half > high - half ? (low + high) * 0.5F : std::clamp(centre, low + half, high - half);
        }

        // The frame the view's edges are clamped to: the reachable frame, else the work frame.
        CameraFrame boundFrame(const CameraMap& map) noexcept {
            if (map.bound.width > 0 && map.bound.height > 0) {
                return map.bound;
            }
            return workFrame(map);
        }

        // Widens [low, high] in whole tiles within [0, size] until clampAxis no longer centres a view of
        // `half` around `centre` on it, preferring the side the view sticks out of. The test is clampAxis's
        // own float comparison, so a widened axis is one clampAxis clamps by the edges.
        void widenAxis(std::int32_t& low, std::int32_t& high, float centre, float half, float pad,
                       std::int32_t size) noexcept {
            const auto fits = [&] {
                const float lowEdge = static_cast<float>(low) - (low == 0 ? pad : 0.0F);
                return lowEdge + half <= static_cast<float>(high) - half;
            };
            if (fits()) {
                return;
            }
            low = std::max(0, std::min(low, static_cast<std::int32_t>(std::floor(centre - half))));
            high = std::min(size, std::max(high, static_cast<std::int32_t>(std::ceil(centre + half))));
            while (!fits() && (low > 0 || high < size)) {
                if (low > 0 && (high == size || centre - half < static_cast<float>(low))) {
                    --low;
                } else {
                    ++high;
                }
            }
        }

        void clampCentre(Camera& camera, const CameraMap& map, render::Viewport view) noexcept {
            const CameraFrame frame = boundFrame(map);
            const float pixels = camera.pixelsPerTile();
            clampAxis(camera.centreX, static_cast<float>(view.width) * 0.5F / pixels,
                      static_cast<float>(frame.x), static_cast<float>(frame.x + frame.width));
            clampAxis(camera.centreY, static_cast<float>(view.height) * 0.5F / pixels,
                      static_cast<float>(frame.y) - framePad(frame, map),
                      static_cast<float>(frame.y + frame.height));
        }
        // Changes the zoom while the map point under `anchor` stays under it (on flat ground and up to the
        // renderer's snapping of the origin to whole pixels).
        void zoomAround(Camera& camera, float zoom, platform::PointerPosition anchor,
                        render::Viewport view) noexcept {
            const float offsetX = anchor.x - static_cast<float>(view.width) * 0.5F;
            const float offsetY = anchor.y - static_cast<float>(view.height) * 0.5F;
            const float mapX = camera.centreX + offsetX / camera.pixelsPerTile();
            const float mapY = camera.centreY + offsetY / camera.pixelsPerTile();
            camera.zoom = zoom;
            camera.centreX = mapX - offsetX / camera.pixelsPerTile();
            camera.centreY = mapY - offsetY / camera.pixelsPerTile();
        }

        void applyWheelZoom(Camera& camera, const platform::Input& input, const CameraMap& map,
                            render::Viewport view, const CameraPlacement& placement,
                            float scrollSpeed) noexcept {
            camera.wheelCarry += input.scroll().y;
            const float notches = std::trunc(camera.wheelCarry);
            if (notches == 0.0F) {
                return;
            }
            camera.wheelCarry -= notches;
            const float zoom =
                playerZoom(camera.zoom * wheelZoomFactor(notches, scrollSpeed), camera.zoom, map, view);
            if (placement.wheelAtCentre) {
                zoomAround(camera, zoom,
                           {static_cast<float>(view.width) * 0.5F, static_cast<float>(view.height) * 0.5F},
                           view);
                return;
            }
            if (placement.mouseCaptured || !pointerOverView(input, placement.viewX, view)) {
                return; // KaM Remake zooms only with the pointer over the map
            }
            zoomAround(camera, zoom, viewPointer(input, placement.viewX), view);
        }

        void applyKeyZoom(Camera& camera, const platform::Input& input, float seconds, const CameraMap& map,
                          render::Viewport view, float scrollSpeed) noexcept {
            const float step = (0.2F + scrollSpeed / 20.0F) * seconds;
            if (input.isDown(Key::PageDown)) {
                camera.zoom = playerZoom(camera.zoom * (1.0F + step), camera.zoom, map, view);
            }
            if (input.isDown(Key::PageUp)) {
                camera.zoom = playerZoom(camera.zoom * (1.0F - step), camera.zoom, map, view);
            }
        }

        // A drag starts from a middle press over the map view and without the UI holding the mouse (so a
        // button held down while the pointer moves in from the panel does not start one); once started it
        // goes on until the button is released, wherever the pointer is.
        void applyDrag(Camera& camera, const platform::Input& input, render::Viewport view,
                       const CameraPlacement& placement) noexcept {
            if (!input.isDown(MouseButton::Middle)) {
                camera.dragging = false;
                return;
            }
            if (!camera.dragging && (!input.wasPressed(MouseButton::Middle) || placement.mouseCaptured ||
                                     !pointerOverView(input, placement.viewX, view))) {
                return;
            }
            const platform::PointerPosition pointer = input.pointer();
            if (camera.dragging) {
                // The grabbed map point follows the pointer.
                camera.centreX -= (pointer.x - camera.dragPointer.x) / camera.pixelsPerTile();
                camera.centreY -= (pointer.y - camera.dragPointer.y) / camera.pixelsPerTile();
            }
            camera.dragging = true;
            camera.dragPointer = pointer;
        }

        float keyAxis(const platform::Input& input, Key negative, Key positive) noexcept {
            return (input.isDown(positive) ? 1.0F : 0.0F) - (input.isDown(negative) ? 1.0F : 0.0F);
        }

        // KaM Remake's edge falloff: full speed on the outermost pixel, none kEdgeScrollBand pixels in.
        // `pointer` counts from the first pixel of the `size` pixels it lies in.
        float edgeAxis(float pointer, float size) noexcept {
            const float last = size - 1.0F;
            float value = 0.0F;
            if (pointer <= kEdgeScrollBand) {
                value -= std::clamp(1.0F - pointer / kEdgeScrollBand, 0.0F, 1.0F);
            }
            if (pointer >= last - kEdgeScrollBand) {
                value += std::clamp(1.0F - (last - pointer) / kEdgeScrollBand, 0.0F, 1.0F);
            }
            return value;
        }

        // Keys and edge add up, and diagonals are not normalised, as in KaM Remake.
        void applyScroll(Camera& camera, const platform::Input& input, float seconds,
                         const CameraPlacement& placement, float scrollSpeed) noexcept {
            float x = keyAxis(input, Key::Left, Key::Right);
            float y = keyAxis(input, Key::Up, Key::Down);
            if (!camera.dragging && input.focused() && placement.screen) {
                const EdgeScroll edge = edgeScroll(placement.screen->position, placement.screen->bounds);
                x += edge.x;
                y += edge.y;
            }
            const float step = scrollTilesPerSecond(camera.zoom, scrollSpeed) * seconds;
            camera.centreX += x * step;
            camera.centreY += y * step;
        }

    }

    float cameraTopPad(const sim::TerrainView& terrain) noexcept {
        constexpr std::int64_t kMaxLift = std::int64_t{sim::Terrain::kMaxHeight} * kLiftUnitsPerHeight;
        if (terrain.heights.empty()) {
            return kTopPadExtra;
        }
        const std::int32_t lastRow =
            std::min<std::int32_t>(terrain.height, static_cast<std::int32_t>(kMaxLift / kLiftUnitsPerTile));
        std::int64_t topHill = 0;
        for (std::int32_t y = 0; y <= lastRow; ++y) {
            for (std::int32_t x = 0; x <= terrain.width; ++x) {
                const std::int64_t lift = terrain.heights[terrain.vertexIndex(x, y)] * kLiftUnitsPerHeight;
                topHill = std::max(topHill, lift - y * kLiftUnitsPerTile);
            }
        }
        return static_cast<float>(topHill) / static_cast<float>(kLiftUnitsPerTile) + kTopPadExtra;
    }

    CameraMap cameraMap(const sim::TerrainView& terrain) noexcept {
        return {terrain.width, terrain.height, cameraTopPad(terrain)};
    }

    float minZoom(const CameraMap& map, render::Viewport view) noexcept {
        if (map.width <= 0 || map.height <= 0 || view.width <= 0 || view.height <= 0) {
            return kMinZoomFloor;
        }
        const CameraFrame frame = workFrame(map);
        const float fitX = static_cast<float>(view.width) / (kCellPixels * static_cast<float>(frame.width));
        const float fitY = static_cast<float>(view.height) /
                           (kCellPixels * (static_cast<float>(frame.height) + framePad(frame, map)));
        return std::clamp(std::min(fitX, fitY), kMinZoomFloor, kMaxZoom);
    }

    VisibleTiles visibleTiles(const Camera& camera, render::Viewport view) noexcept {
        const float halfWidth = static_cast<float>(view.width) * 0.5F / camera.pixelsPerTile();
        const float halfHeight = static_cast<float>(view.height) * 0.5F / camera.pixelsPerTile();
        return {camera.centreX - halfWidth, camera.centreY - halfHeight, camera.centreX + halfWidth,
                camera.centreY + halfHeight};
    }
    void clampCamera(Camera& camera, const CameraMap& map, render::Viewport view) noexcept {
        if (map.width <= 0 || map.height <= 0 || view.width <= 0 || view.height <= 0) {
            return;
        }
        // The whole map's floor, not the frame's: a frame that changes with the fog must never zoom the view.
        const CameraMap wholeMap{map.width, map.height, map.topPad};
        camera.zoom = std::clamp(camera.zoom, minZoom(wholeMap, view), kMaxZoom);
        clampCentre(camera, map, view);
    }

    float wheelZoomFactor(float notches, float scrollSpeed) noexcept {
        // KaM Remake: sqrt((S + 1) / 11) / 12 per notch, about 6 % at the default speed.
        const float step = std::sqrt((scrollSpeed + 1.0F) / 11.0F) / 12.0F;
        return 1.0F + notches * step;
    }

    float scrollTilesPerSecond(float zoom, float scrollSpeed) noexcept {
        return (0.5F + scrollSpeed / 5.0F) * 10.0F / std::pow(zoom, kScrollZoomExponent);
    }

    EdgeScroll edgeScroll(platform::PointerPosition pointer, const platform::ScreenBounds& bounds) noexcept {
        const float width = bounds.right - bounds.left;
        const float height = bounds.bottom - bounds.top;
        if (width < 1.0F || height < 1.0F) {
            return {};
        }
        // Clamped like KaM Remake does, so a pointer beyond the screen (another monitor) is at its edge.
        const float x = std::clamp(pointer.x, bounds.left, bounds.right - 1.0F) - bounds.left;
        const float y = std::clamp(pointer.y, bounds.top, bounds.bottom - 1.0F) - bounds.top;
        return {edgeAxis(x, width), edgeAxis(y, height)};
    }

    CameraFrame reachFrame(const std::optional<CameraFrame>& previous, const Camera& camera,
                           const CameraMap& map, render::Viewport view) noexcept {
        const CameraFrame shown = workFrame(map);
        std::int32_t x0 = shown.x;
        std::int32_t y0 = shown.y;
        std::int32_t x1 = shown.x + shown.width;
        std::int32_t y1 = shown.y + shown.height;
        if (previous) {
            x0 = std::min(x0, previous->x);
            y0 = std::min(y0, previous->y);
            x1 = std::max(x1, previous->x + previous->width);
            y1 = std::max(y1, previous->y + previous->height);
        }
        if (map.width > 0 && map.height > 0 && view.width > 0 && view.height > 0) {
            const float pixels = camera.pixelsPerTile();
            widenAxis(x0, x1, camera.centreX, static_cast<float>(view.width) * 0.5F / pixels, 0.0F,
                      map.width);
            widenAxis(y0, y1, camera.centreY, static_cast<float>(view.height) * 0.5F / pixels, map.topPad,
                      map.height);
        }
        return {x0, y0, x1 - x0, y1 - y0};
    }

    void moveCamera(Camera& camera, const platform::Input& input, float seconds, const CameraMap& map,
                    render::Viewport view, const CameraPlacement& placement, float scrollSpeed) noexcept {
        if (input.wasPressed(Key::Backspace)) {
            camera.zoom = playerZoom(kDefaultZoom, camera.zoom, map, view);
        }
        applyWheelZoom(camera, input, map, view, placement, scrollSpeed);
        applyKeyZoom(camera, input, seconds, map, view, scrollSpeed);
        applyDrag(camera, input, view, placement);
        applyScroll(camera, input, seconds, placement, scrollSpeed);
    }

    void updateCamera(Camera& camera, const platform::Input& input, float seconds, const CameraMap& map,
                      render::Viewport view, const CameraPlacement& placement, float scrollSpeed) noexcept {
        moveCamera(camera, input, seconds, map, view, placement, scrollSpeed);
        clampCamera(camera, map, view);
    }

    void updateCamera(Camera& camera, const platform::Input& input, float seconds, const CameraMap& map,
                      render::Viewport view, float scrollSpeed) noexcept {
        updateCamera(camera, input, seconds, map, view, CameraPlacement{0, false, {}}, scrollSpeed);
    }

}
