#pragma once

#include <kr/platform/window.hpp>
#include <kr/render/terrain_renderer.hpp>

#include <algorithm>

namespace kr::game {

    // Where on the framebuffer the world is drawn and picked: the window right of the side panel (the whole
    // window when there is no UI). The single definition that drawing (glViewport and the renderers'
    // Viewport) and picking take, so they cannot drift apart. The pointer is in window pixels: picking and
    // the camera's wheel and drag shift it by x, while edge panning measures against the whole window
    // (ADR-0010 point 5), which is x + size.width wide.
    struct MapRect {
        int x = 0; // framebuffer pixels from the left edge, 224 * S with the panel
        render::Viewport size;
    };

    // `panelWidth`: framebuffer pixels the side panel takes at the left, cut to the window.
    [[nodiscard]] inline MapRect mapRect(platform::FramebufferSize framebuffer, int panelWidth = 0) noexcept {
        const int x = std::clamp(panelWidth, 0, std::max(framebuffer.width, 0));
        return {x, {framebuffer.width - x, framebuffer.height}};
    }

}
