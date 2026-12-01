#pragma once

#include <cmath>
#include <cstddef>

namespace kr::audio {

    // The listener geometry of world sounds (docs/design/sound.md "Listener geometry"). Remake sets only the
    // reference and max distance and the listener height; falloff and pan follow OpenAL's defaults, so these
    // are assumed and tuned by ear. Nothing else holds these numbers. Lengths are in tiles.
    inline constexpr float kListenerHeight = 24.0F;
    inline constexpr float kReferenceDistance = 4.0F;
    inline constexpr float kMaxDistance = 32.0F;
    inline constexpr float kRolloff = 1.0F;
    inline constexpr float kMaxGain = 1.0F;
    // A world sound this far or farther from the listener (2D) is never started.
    inline constexpr float kCutDistance = 32.0F;

    // Remake's sound slots (docs/research/kam-remake/sound.md section 2).
    inline constexpr std::size_t kSlotCount = 32;

    [[nodiscard]] inline float distance2d(float ax, float ay, float bx, float by) noexcept {
        return std::hypot(ax - bx, ay - by);
    }

    // Whether a new sound may start: a slot is free, and an attenuated (world) sound lies inside the cut.
    // Pure, so it is tested without a device; the 3/4 and 1/2 thresholds and the notice debounce join it
    // later.
    [[nodiscard]] inline bool admit(std::size_t activeCount, bool attenuated, float distance) noexcept {
        if (activeCount >= kSlotCount) {
            return false;
        }
        return !attenuated || distance < kCutDistance;
    }

}
