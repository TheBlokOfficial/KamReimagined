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

        // The area the camera works in: the camera area, or the whole map without one.
        CameraFrame workFrame(const CameraMap& map) noexcept {
            if (map.area.width > 0 && map.area.height > 0) {
                return map.area;
            }
            return {0, 0, map.width, map.height};
        }

        // The pad above row 0 counts only where the area reaches the map's top edge.
        float framePad(const CameraFrame& frame, const CameraMap& map) noexcept {
            return frame.y == 0 ? map.topPad : 0.0F;
        }

        // The zoom at which the view covers the bounds and whatever of it already lies outside them. An edge
        // outside the bounds (a start camera) stays where it is through a zoom-out, so a floor from the
        // bounds alone would stop the view before its other edge reaches the far boundary.
        float zoomFloor(const Camera& camera, const CameraMap& map, render::Viewport view) noexcept {
            if (map.width <= 0 || map.height <= 0 || view.width <= 0 || view.height <= 0) {
                return kMinZoomFloor;
            }
            const CameraFrame frame = workFrame(map);
            const VisibleTiles seen = visibleTiles(camera, view);
            const float spanX = std::max(static_cast<float>(frame.x + frame.width), seen.x1) -
                                std::min(static_cast<float>(frame.x), seen.x0);
            const float spanY = std::max(static_cast<float>(frame.y + frame.height), seen.y1) -
                                std::min(static_cast<float>(frame.y) - framePad(frame, map), seen.y0);
            const float fitX = static_cast<float>(view.width) / (kCellPixels * spanX);
            const float fitY = static_cast<float>(view.height) / (kCellPixels * spanY);
            return std::clamp(std::min(fitX, fitY), kMinZoomFloor, kMaxZoom);
        }

        // The player's zoom from the camera's towards `target`: zooming out stops at the floor, but a zoom
        // already below it (the window grew) stays where it is rather than jumping in.
        float playerZoom(float target, const Camera& camera, const CameraMap& map,
                         render::Viewport view) noexcept {
            return std::clamp(target, std::min(zoomFloor(camera, map, view), camera.zoom), kMaxZoom);
        }

        // One axis of the edge rule. Each edge may go out to the boundary or to where it was before,
        // whichever is further out, and one shift per axis meets that. When the view is longer than the
        // allowed span no shift can meet both limits; the shift closest to none that leaves both edges on or
        // past their limits is taken, which never moves an edge inward past where it was. A view that did
        // not move gets a zero shift exactly: min(low, x) - x is 0 or negative, so the result is 0.
        struct Span {
            float low = 0.0F;
            float high = 0.0F;
        };
        void clampAxis(float& centre, Span before, Span view, float low, float high) noexcept {
            const float lowShift = std::min(low, before.low) - view.low;
            const float highShift = std::max(high, before.high) - view.high;
            centre += std::clamp(0.0F, std::min(lowShift, highShift), std::max(lowShift, highShift));
        }

        // One axis of the minimum area: [low, high) grown to `length` tiles around its middle and shifted
        // into [0, size]; `length` is at most `size`.
        void growAxis(std::int32_t& low, std::int32_t& high, std::int32_t length,
                      std::int32_t size) noexcept {
            if (high - low >= length) {
                return;
            }
            low = std::clamp((low + high - length) / 2, 0, size - length);
            high = low + length;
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
                playerZoom(camera.zoom * wheelZoomFactor(notches, scrollSpeed), camera, map, view);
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
                camera.zoom = playerZoom(camera.zoom * (1.0F + step), camera, map, view);
            }
            if (input.isDown(Key::PageUp)) {
                camera.zoom = playerZoom(camera.zoom * (1.0F - step), camera, map, view);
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
    CameraFrame cameraArea(const std::optional<CameraFrame>& previous, const CameraFrame& explored,
                           std::int32_t margin, const CameraMap& map, render::Viewport view) noexcept {
        if (map.width <= 0 || map.height <= 0) {
            return {};
        }
        std::int32_t x0 = map.width / 2;
        std::int32_t y0 = map.height / 2;
        std::int32_t x1 = x0;
        std::int32_t y1 = y0;
        if (explored.width > 0 && explored.height > 0) {
            x0 = std::max(0, explored.x - margin);
            y0 = std::max(0, explored.y - margin);
            x1 = std::min(map.width, explored.x + explored.width + margin);
            y1 = std::min(map.height, explored.y + explored.height + margin);
        }
        const auto tiles = [](int pixels, std::int32_t size) {
            const auto cell = static_cast<std::int32_t>(kCellPixels / kDefaultZoom);
            return std::clamp((std::max(pixels, 0) + cell - 1) / cell, 0, size);
        };
        growAxis(x0, x1, tiles(view.width, map.width), map.width);
        growAxis(y0, y1, tiles(view.height, map.height), map.height);
        if (previous && previous->width > 0 && previous->height > 0) {
            x0 = std::min(x0, previous->x);
            y0 = std::min(y0, previous->y);
            x1 = std::max(x1, previous->x + previous->width);
            y1 = std::max(y1, previous->y + previous->height);
        }
        return {x0, y0, x1 - x0, y1 - y0};
    }

    void clampCamera(Camera& camera, const Camera& before, const CameraMap& map,
                     render::Viewport view) noexcept {
        if (map.width <= 0 || map.height <= 0 || view.width <= 0 || view.height <= 0) {
            return;
        }
        // Read before the zoom changes: `before` may be `camera` itself.
        const VisibleTiles was = visibleTiles(before, view);
        // No floor from the map or the area: a larger window or a growing area must never zoom the view.
        camera.zoom = std::clamp(camera.zoom, kMinZoomFloor, kMaxZoom);
        const CameraFrame frame = workFrame(map);
        const VisibleTiles now = visibleTiles(camera, view);
        clampAxis(camera.centreX, {was.x0, was.x1}, {now.x0, now.x1}, static_cast<float>(frame.x),
                  static_cast<float>(frame.x + frame.width));
        clampAxis(camera.centreY, {was.y0, was.y1}, {now.y0, now.y1},
                  static_cast<float>(frame.y) - framePad(frame, map),
                  static_cast<float>(frame.y + frame.height));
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

    void moveCamera(Camera& camera, const platform::Input& input, float seconds, const CameraMap& map,
                    render::Viewport view, const CameraPlacement& placement, float scrollSpeed) noexcept {
        if (input.wasPressed(Key::Backspace)) {
            camera.zoom = playerZoom(kDefaultZoom, camera, map, view);
        }
        applyWheelZoom(camera, input, map, view, placement, scrollSpeed);
        applyKeyZoom(camera, input, seconds, map, view, scrollSpeed);
        applyDrag(camera, input, view, placement);
        applyScroll(camera, input, seconds, placement, scrollSpeed);
    }

    void updateCamera(Camera& camera, const platform::Input& input, float seconds, const CameraMap& map,
                      render::Viewport view, const CameraPlacement& placement, float scrollSpeed) noexcept {
        const Camera before = camera;
        moveCamera(camera, input, seconds, map, view, placement, scrollSpeed);
        clampCamera(camera, before, map, view);
    }

    void updateCamera(Camera& camera, const platform::Input& input, float seconds, const CameraMap& map,
                      render::Viewport view, float scrollSpeed) noexcept {
        updateCamera(camera, input, seconds, map, view, CameraPlacement{0, false, {}}, scrollSpeed);
    }

}
