#pragma once

#include <kr/platform/window.hpp>
#include <kr/render/terrain_renderer.hpp>

namespace kr::game {

    // Where on the framebuffer the world is drawn and picked: the whole window while there is no side bar;
    // once there is one, its width comes off here. The single definition that drawing (glViewport and the
    // renderers' Viewport) and picking take, so they cannot drift apart. The camera takes only size: its
    // pointer is in window coordinates, so the pointer shift for the wheel and the drag, and the window edge
    // for panning, are still to be handled once there is a side bar (ADR-0010 point 5).
    struct MapRect {
        int x = 0; // framebuffer pixels from the left edge; the pointer shifts by it before picking
        render::Viewport size;
    };

    [[nodiscard]] inline MapRect mapRect(platform::FramebufferSize framebuffer) noexcept {
        return {0, {framebuffer.width, framebuffer.height}};
    }

}
