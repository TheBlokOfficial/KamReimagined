#pragma once

#include <kr/platform/window.hpp>
#include <kr/render/terrain_renderer.hpp>

namespace kr::game {

    // Where on the framebuffer the world is drawn and picked: the whole window while there is no side bar;
    // once there is one, its width comes off here. The single definition that drawing (glViewport and the
    // renderers' Viewport), picking and the camera's view all take, so they cannot drift apart.
    struct MapRect {
        int x = 0; // framebuffer pixels from the left edge; the pointer shifts by it before picking
        render::Viewport size;
    };

    [[nodiscard]] inline MapRect mapRect(platform::FramebufferSize framebuffer) noexcept {
        return {0, {framebuffer.width, framebuffer.height}};
    }

}
