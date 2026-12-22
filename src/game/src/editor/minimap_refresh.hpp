#pragma once

#include <cstdint>

namespace kr::game {

    // When the editor's minimap image is drawn anew. A drawing covers the whole map, so a map that changes
    // every frame under a brush is drawn at most ten times a second, and an unchanged one not at all.
    class MinimapRefresh {
    public:
        static constexpr std::int64_t kIntervalNs = 100'000'000;

        // Asked once a frame; true means the caller draws the image now. `changes` rises whenever the shown
        // map changes; a change held back by the interval is drawn when it has passed. Another `imageSize`,
        // in pixels, does not wait.
        [[nodiscard]] bool due(std::uint64_t changes, std::int32_t imageSize, std::int64_t nowNs) noexcept {
            if (imageSize == m_imageSize && (changes == m_changes || nowNs - m_drawnNs < kIntervalNs)) {
                return false;
            }
            m_changes = changes;
            m_imageSize = imageSize;
            m_drawnNs = nowNs;
            return true;
        }

    private:
        std::uint64_t m_changes = 0;
        std::int32_t m_imageSize = 0; // 0: nothing drawn yet
        std::int64_t m_drawnNs = 0;
    };

}
