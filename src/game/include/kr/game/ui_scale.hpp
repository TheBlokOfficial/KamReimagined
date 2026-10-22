#pragma once

#include <optional>

namespace kr::game {

    // The side panel's width in logical UI pixels (ADR-0010 point 4); on screen it is kPanelWidth * S.
    inline constexpr int kPanelWidth = 224;

    // The UI is laid out for 1024 x 768 and never below 1024 x 720 logical pixels (ADR-0010 point 3).
    inline constexpr int kUiDesignWidth = 1024;
    inline constexpr int kUiDesignHeight = 768;
    inline constexpr int kUiMinLogicalWidth = 1024;
    inline constexpr int kUiMinLogicalHeight = 720;

    struct UiScaleResult {
        int scale = 1;        // S, one logical pixel = S x S screen pixels
        bool clamped = false; // `requested` was cut to keep the logical window at least 1024 x 720
    };

    // S for a framebuffer of width x height pixels: max(1, min(floor(H / 768), floor(W / 1024))). A
    // `requested` scale (--ui-scale) replaces it, cut to the largest S that leaves floor(W / S) x floor(H /
    // S) at least 1024 x 720, but never below 1.
    [[nodiscard]] UiScaleResult uiScale(int width, int height, std::optional<int> requested) noexcept;

}
