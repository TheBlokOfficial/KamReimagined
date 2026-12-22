#pragma once

#include <kr/game/camera.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/platform/input.hpp>
#include <kr/platform/window.hpp>
#include <kr/render/terrain_picking.hpp>
#include <kr/render/terrain_renderer.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

namespace kr::game {

    // Longest frame a camera integrates, in seconds, so a stall (window drag, breakpoint) does not fling the
    // view away.
    inline constexpr float kMaxCameraStepSeconds = 0.1F;
    // While the map is dragged the pointer stays this many pixels inside the window, so the view does not
    // jump when the drag crosses the window border.
    inline constexpr int kDragConfineInset = 1;

    // How far inside the window the map view holds the pointer: empty unless the map is being dragged.
    [[nodiscard]] inline std::optional<int> dragConfinement(const Camera& camera) noexcept {
        return camera.dragging ? std::optional<int>(kDragConfineInset) : std::nullopt;
    }

    // The cursor the map view itself asks for: Drag while the map is dragged, else with `scrolls` (the
    // window is focused and the view scrolls) the arrow of the screen edge the pointer is at, else Default.
    [[nodiscard]] inline CursorKind mapViewCursor(const Camera& camera, bool scrolls,
                                                  const ScreenPointer& screen) noexcept {
        if (camera.dragging) {
            return CursorKind::Drag;
        }
        return scrolls ? edgeScrollCursor(edgeScroll(screen.position, screen.bounds)) : CursorKind::Default;
    }

    // The cursor over the map where the view asks for none of its own: the magnifier while the pointer is
    // on something a click would select, else Default.
    [[nodiscard]] constexpr CursorKind selectCursor(bool selectable) noexcept {
        return selectable ? CursorKind::Info : CursorKind::Default;
    }

    // Where on the framebuffer the world is drawn and picked: the window right of the side panel (the whole
    // window when there is no UI). The single definition that drawing (glViewport and the renderers'
    // Viewport) and picking take, so they cannot drift apart. The pointer is in window pixels: picking and
    // the camera's wheel and drag shift it by x, while edge panning measures against the whole window
    // (ADR-0010 point 5), which is x + size.width wide.
    struct MapRect {
        int x = 0; // framebuffer pixels from the left edge, 224 with the panel
        render::Viewport size;
    };

    // `panelWidth`: framebuffer pixels the side panel takes at the left, cut to the window.
    [[nodiscard]] inline MapRect mapRect(platform::FramebufferSize framebuffer, int panelWidth = 0) noexcept {
        const int x = std::clamp(panelWidth, 0, std::max(framebuffer.width, 0));
        return {x, {framebuffer.width - x, framebuffer.height}};
    }

    // Where the world goes in a framebuffer: the map view right of the 224 px panel. Without UI the world
    // has the whole window. The panel is `scale` percent wide on screen; the world stays unscaled.
    [[nodiscard]] inline MapRect makeMapRect(platform::FramebufferSize framebuffer, bool hasUi,
                                             int scale) noexcept {
        return hasUi ? mapRect(framebuffer, kPanelWidth * scale / 100) : mapRect(framebuffer);
    }

    // The centre of the pixel under the pointer, in map-rect coordinates; nothing outside the map rect.
    [[nodiscard]] inline std::optional<render::ScreenPoint> mapPoint(platform::PointerPosition pointer,
                                                                     const MapRect& map) noexcept {
        const float x = pointer.x - static_cast<float>(map.x);
        if (x < 0.0F || pointer.y < 0.0F || x >= static_cast<float>(map.size.width) ||
            pointer.y >= static_cast<float>(map.size.height)) {
            return std::nullopt;
        }
        // The drawn colour of a pixel is sampled at its centre.
        return render::ScreenPoint{std::floor(x) + 0.5F, std::floor(pointer.y) + 0.5F};
    }

}
