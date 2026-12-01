#pragma once

#include <kr/data/settings.hpp>

#include <algorithm>

namespace kr::ui {

    // The integer UI scale (deviation #16): the whole interface is laid out in logical pixels and drawn
    // `scale` times larger, nearest neighbour. The menu page and the results screen assume the smallest
    // window (1024x768) in logical pixels, so a scale that would leave less is not applied.

    // The scale in force: the chosen one (out-of-range values count as 1), lowered until the logical size
    // `framebuffer / scale` is still at least the smallest window; never below 1.
    [[nodiscard]] constexpr int effectiveUiScale(int chosen, int framebufferWidth,
                                                 int framebufferHeight) noexcept {
        const int wanted =
            chosen >= data::kMinUiScale && chosen <= data::kMaxUiScale ? chosen : data::kMinUiScale;
        return std::max(data::kMinUiScale, std::min({wanted, framebufferWidth / data::kMinWindowWidth,
                                                     framebufferHeight / data::kMinWindowHeight}));
    }

}
