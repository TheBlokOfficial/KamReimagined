#pragma once

#include <kr/data/settings.hpp>

#include <algorithm>

namespace kr::ui {

    // The UI scale (deviation #16) in percent, 100 to 200 in steps of 25: the whole interface is laid out in
    // logical pixels, `framebuffer * 100 / percent` of them. The menu page and the results screen assume the
    // smallest window (1024x768) in logical pixels, so a scale that would leave less is not applied.

    // What Auto picks for a framebuffer height: height / 1440 rounded to a step of 0.25, at least 1 and at
    // most 2.
    [[nodiscard]] constexpr int autoUiScale(int framebufferHeight) noexcept {
        const int quarters = (std::max(framebufferHeight, 0) + data::kUiScaleStepHeight / 2) /
                             data::kUiScaleStepHeight; // 1440 / 4 = 360 pixels per 0.25
        return std::clamp(quarters * data::kUiScaleStep, data::kUiScale100, data::kUiScaleMax);
    }

    // The scale in force: the chosen one (Auto asks the framebuffer height, an unknown value counts as 100),
    // lowered in steps while the logical size would be under the smallest window.
    [[nodiscard]] constexpr int effectiveUiScale(int chosen, int framebufferWidth,
                                                 int framebufferHeight) noexcept {
        const bool known =
            chosen >= data::kUiScale100 && chosen <= data::kUiScaleMax && chosen % data::kUiScaleStep == 0;
        int scale = chosen == data::kUiScaleAuto ? autoUiScale(framebufferHeight)
                    : known                      ? chosen
                                                 : data::kUiScale100;
        while (scale > data::kUiScale100 && (framebufferWidth * 100 / scale < data::kMinWindowWidth ||
                                             framebufferHeight * 100 / scale < data::kMinWindowHeight)) {
            scale -= data::kUiScaleStep;
        }
        return scale;
    }

}
