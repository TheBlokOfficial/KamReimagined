#pragma once

#include <kr/data/settings.hpp>

#include <algorithm>

namespace kr::ui {

    // The UI scale (deviation #16) in percent, 100 or 150: the whole interface is laid out in logical pixels,
    // `framebuffer * 100 / percent` of them. The menu page and the results screen assume the smallest window
    // (1024x768) in logical pixels, so a scale that would leave less is not applied.

    // What Auto picks for the system's display scale: 150 from 1.5 up (Windows' 150%), else 100.
    [[nodiscard]] constexpr int autoUiScale(float contentScale) noexcept {
        return contentScale >= 1.5F ? data::kUiScale150 : data::kUiScale100;
    }

    // The scale in force: the chosen one (Auto asks the content scale, unknown values count as 100), 100
    // when 150 would leave a logical size under the smallest window (framebuffer under 1536x1152).
    [[nodiscard]] constexpr int effectiveUiScale(int chosen, float contentScale, int framebufferWidth,
                                                 int framebufferHeight) noexcept {
        const int wanted = chosen == data::kUiScale150    ? data::kUiScale150
                           : chosen == data::kUiScaleAuto ? autoUiScale(contentScale)
                                                          : data::kUiScale100;
        const bool fits = framebufferWidth * 100 / data::kUiScale150 >= data::kMinWindowWidth &&
                          framebufferHeight * 100 / data::kUiScale150 >= data::kMinWindowHeight;
        return wanted == data::kUiScale150 && fits ? data::kUiScale150 : data::kUiScale100;
    }

}
