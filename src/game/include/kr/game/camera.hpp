#pragma once

#include <kr/platform/input.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/sim/terrain.hpp>

#include <cstdint>
#include <optional>

namespace kr::game {

    // KaM Remake's camera in its default zbFull mode (docs/research/kam-remake/camera.md): the zoom is a
    // continuous factor in Remake units, kCellPixels * zoom screen pixels per tile.
    inline constexpr float kCellPixels = 40.0F;
    inline constexpr float kDefaultZoom = 1.0F; // start and Backspace reset
    inline constexpr float kMinZoomFloor = 0.01F;
    inline constexpr float kMaxZoom = 8.0F;
    // KaM Remake adds 0.75 tiles above the highest hill, so the top rows can be scrolled clear of the edge.
    inline constexpr float kTopPadExtra = 0.75F;
    // KaM Remake's ScrollSpeed setting at its default; scales panning, wheel and key zoom. The player's
    // slider position times kScrollSpeedPerPosition replaces it.
    inline constexpr float kScrollSpeed = 5.0F;
    inline constexpr float kScrollSpeedPerPosition = 2.5F; // Remake: position 2 = speed 5
    [[nodiscard]] constexpr float scrollSpeedOfPosition(int position) noexcept {
        return static_cast<float>(position) * kScrollSpeedPerPosition;
    }
    inline constexpr float kEdgeScrollBand = 4.0F; // pixels at the screen edge that pan the view

    // Where the player looks. Presentation state only, so floats are fine here; nothing of it reaches the
    // simulation except through picked integer coordinates.
    struct Camera {
        float centreX = 0.0F; // map point in tile units at the view centre
        float centreY = 0.0F;
        float zoom = kDefaultZoom;
        // Wheel movement not yet worth a whole notch: high-resolution wheels and touchpads report fractions,
        // and they must add up to notches instead of being lost or each zooming a full notch.
        float wheelCarry = 0.0F;
        bool dragging = false;                   // middle-mouse drag in progress
        platform::PointerPosition dragPointer{}; // pointer position of the last drag step

        [[nodiscard]] float pixelsPerTile() const noexcept { return kCellPixels * zoom; }

        [[nodiscard]] render::TerrainCamera terrainCamera() const noexcept {
            return {centreX, centreY, pixelsPerTile()};
        }
    };

    // A rectangle of tiles: x..x+width, y..y+height.
    struct CameraFrame {
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::int32_t width = 0;
        std::int32_t height = 0;
        friend bool operator==(const CameraFrame&, const CameraFrame&) = default;
    };

    // The camera's bounds: `area` (with dynamic view on, the minimap frame of cameraArea, so the camera
    // reaches every tile the minimap draws) or, with a zero-size area, the whole map [0, width] in tiles; the
    // top may show the pad above row 0 where the area reaches it. The area is set by the input each update
    // from the fog, never read back from a drawn image, so the bounds exist without a UI.
    struct CameraMap {
        std::int32_t width = 0; // tiles
        std::int32_t height = 0;
        float topPad = kTopPadExtra; // tiles above row 0 that may be shown (cameraTopPad)
        CameraFrame area = {};       // zero size: the whole map
    };

    // How far the highest vertex is lifted above the map's top edge, in tiles (0 when nothing is), plus
    // kTopPadExtra. Only rows within the top height's lift can reach above the edge.
    [[nodiscard]] float cameraTopPad(const sim::TerrainView& terrain) noexcept;

    [[nodiscard]] CameraMap cameraMap(const sim::TerrainView& terrain) noexcept;

    // The camera area with dynamic view on (ADR-0037): the map cut to `explored` (the explored tiles; zero
    // size when nothing is) plus `margin` tiles on each side, at least the view at kDefaultZoom on each axis
    // (whole tiles, centred on the explored tiles, or on the map with none, shifted into the map, never
    // larger than the map), joined with `previous` so it only grows. Not deterministic state: derived each
    // update from the fog and the window. An empty map gives a zero-size area.
    [[nodiscard]] CameraFrame cameraArea(const std::optional<CameraFrame>& previous,
                                         const CameraFrame& explored, std::int32_t margin,
                                         const CameraMap& map, render::Viewport view) noexcept;

    // zbFull: the zoom at which the bounds (the area, or the whole map) with the top pad where they reach
    // row 0 just fit the view in both axes, min(view.width / (40 width), view.height / (40 (height + pad))),
    // within kMinZoomFloor..kMaxZoom. The floor the player's zoom-out stops at while the view lies inside
    // the bounds; a view partly outside them may zoom out further. `view` is the map view, i.e.
    // the window without side bars; kMinZoomFloor for an empty view or map.
    [[nodiscard]] float minZoom(const CameraMap& map, render::Viewport view) noexcept;

    // The edge rule after the camera moved from `before` (same view): the zoom is clamped to
    // kMinZoomFloor..kMaxZoom, then each axis is shifted once so no view edge lies further out than both
    // the area boundary and where that edge was in `before`. An edge already outside the area therefore
    // stays and may only move inward; the boundary blocks a move outward but never pushes or centres the
    // view, so a camera that did not move is left as it is whatever the area. After a zoom that took both
    // edges of an axis out, the axis is shifted as far toward the boundary as one shift allows. An empty
    // view or map leaves the camera unchanged. `before` may be `camera` itself.
    void clampCamera(Camera& camera, const Camera& before, const CameraMap& map,
                     render::Viewport view) noexcept;

    // The tiles the camera shows in a map view, as a flat rectangle in tile units: hills lifting tiles into
    // view are not counted.
    struct VisibleTiles {
        float x0 = 0.0F;
        float y0 = 0.0F;
        float x1 = 0.0F;
        float y1 = 0.0F;
    };
    [[nodiscard]] VisibleTiles visibleTiles(const Camera& camera, render::Viewport view) noexcept;
    // Zoom factor of one wheel notch towards the user (negative notches zoom out): 1 + notches * step,
    // so zooming out is not the inverse of zooming in, as in KaM Remake.
    [[nodiscard]] float wheelZoomFactor(float notches, float scrollSpeed = kScrollSpeed) noexcept;

    // Panning speed in tiles per second at `zoom`, before the edge band's falloff.
    [[nodiscard]] float scrollTilesPerSecond(float zoom, float scrollSpeed = kScrollSpeed) noexcept;

    // How far into each edge band the pointer is, -1..1 per axis (negative = left / up), 0 outside the band.
    // As in KaM Remake the band is kEdgeScrollBand pixels at the edges of the SCREEN, not of the window, and
    // the pointer is clamped to it: a pointer past an edge (above the window's title bar, on another monitor)
    // counts as at the edge. Window edges inside the screen do not pan. Also over a side panel (ADR-0010
    // point 5). `pointer` and `bounds` are in the same pixels.
    struct EdgeScroll {
        float x = 0.0F;
        float y = 0.0F;
    };

    [[nodiscard]] EdgeScroll edgeScroll(platform::PointerPosition pointer,
                                        const platform::ScreenBounds& bounds) noexcept;

    // The OS pointer polled this frame and the screen it pans against, from platform::Window; both may lie
    // outside the window's framebuffer.
    struct ScreenPointer {
        platform::PointerPosition position;
        platform::ScreenBounds bounds;
    };

    // Where the map view sits in the window. The pointer of Input is in window pixels.
    struct CameraPlacement {
        int viewX = 0;              // window pixels left of the map view; the pointer shifts by it
        bool mouseCaptured = false; // the UI holds the mouse: the wheel and a new middle drag are ignored
        // Edge panning: off while the window is unfocused or without a polled pointer (nullopt).
        std::optional<ScreenPointer> screen;
        // The pointer is over the minimap: the wheel zooms around the centre of the map view, whether or not
        // the pointer is inside it or the UI holds the mouse.
        bool wheelAtCentre = false;
    };

    // One frame of input without clampCamera. The input is that of updateCamera.
    void moveCamera(Camera& camera, const platform::Input& input, float seconds, const CameraMap& map,
                    render::Viewport view, const CameraPlacement& placement,
                    float scrollSpeed = kScrollSpeed) noexcept;

    // One frame of input, then clampCamera from the camera before it. Wheel notches zoom around the map
    // point under the pointer (flat projection); PageDown / PageUp zoom in / out continuously around the
    // view centre; Backspace resets the zoom. A zoom-out the player makes stops once the view covers the
    // bounds together with any part of the view already outside them (minZoom for a view inside), but a zoom
    // already below that (the window grew) is not raised; arrows and the screen edge pan; the middle
    // mouse button drags (and stops edge panning). The wheel and a drag start only with the pointer over the
    // map view and not captured.
    void updateCamera(Camera& camera, const platform::Input& input, float seconds, const CameraMap& map,
                      render::Viewport view, const CameraPlacement& placement,
                      float scrollSpeed = kScrollSpeed) noexcept;

    // The map view is the whole window, without edge panning.
    void updateCamera(Camera& camera, const platform::Input& input, float seconds, const CameraMap& map,
                      render::Viewport view, float scrollSpeed = kScrollSpeed) noexcept;

}
