#include <kr/game/ui_scale.hpp>

#include <algorithm>

namespace kr::game {

    UiScaleResult uiScale(int width, int height, std::optional<int> requested) noexcept {
        if (!requested) {
            return {std::max(1, std::min(height / kUiDesignHeight, width / kUiDesignWidth)), false};
        }
        const int limit = std::max(1, std::min(width / kUiMinLogicalWidth, height / kUiMinLogicalHeight));
        const int scale = std::clamp(*requested, 1, limit);
        return {scale, scale != *requested};
    }

}
