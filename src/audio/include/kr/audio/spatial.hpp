#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace kr::audio {

    // The listener geometry of world sounds (docs/design/sound.md "Listener geometry"). Remake sets only the
    // reference and max distance and the listener height; falloff and pan follow OpenAL's defaults, so these
    // are assumed and tuned by ear. Nothing else holds these numbers. Lengths are in tiles.
    inline constexpr float kListenerHeight = 24.0F;
    inline constexpr float kReferenceDistance = 4.0F;
    inline constexpr float kMaxDistance = 32.0F;
    inline constexpr float kRolloff = 1.0F;
    // Sanity cap on a requested per-sound gain; Remake asks for up to 4 (unit voices) and the data files
    // allow more than 1. Only the final level is clamped to 1, as OpenAL's AL_MAX_GAIN does.
    inline constexpr float kMaxGain = 8.0F;
    // miniaudio's stereo pan gives a centred mono sound 0.5 per channel (-6 dB); OpenAL plays it at full
    // level.
    inline constexpr float kPanCompensation = 2.0F;
    // A world sound this far or farther from the listener (2D) is never started.
    inline constexpr float kCutDistance = 32.0F;

    // Remake's 32 sound slots in total, with no stealing: the count the original plays under.
    inline constexpr std::size_t kSlotCount = 32;

    [[nodiscard]] inline float distance2d(float ax, float ay, float bx, float by) noexcept {
        return std::hypot(ax - bx, ay - by);
    }

    // The inverse-distance gain (OpenAL's AL_INVERSE_DISTANCE_CLAMPED) at a 3D distance in tiles.
    [[nodiscard]] inline float distanceAttenuation(float distance) noexcept {
        const float d = std::fmin(std::fmax(distance, kReferenceDistance), kMaxDistance);
        return kReferenceDistance / (kReferenceDistance + kRolloff * (d - kReferenceDistance));
    }

    // The per-sound gain to set so that volume x attenuation x gain never exceeds 1 (the final clamp).
    [[nodiscard]] inline float clampedGain(float requested, float volume, float attenuation) noexcept {
        const float gain = std::fmin(std::fmax(requested, 0.0F), kMaxGain);
        const float scale = volume * attenuation;
        return scale > 0.0F ? std::fmin(gain, 1.0F / scale) : gain;
    }

    // Remake keeps the last slots for menu and own-unit sounds: an attenuated sound is dropped at 3/4 of the
    // slots in use, and one at least half the radius away at 1/2 (docs/research/kam-remake/sound.md section
    // 2).
    inline constexpr std::size_t kAttenuatedLimit = kSlotCount * 3 / 4;
    inline constexpr std::size_t kFarLimit = kSlotCount / 2;
    inline constexpr float kFarDistance = kCutDistance / 2.0F;
    // `sfxMessageNotice` again within this many milliseconds is dropped.
    inline constexpr std::int64_t kNoticeDebounceMs = 100;

    // Whether a new sound may start: a slot is free, and an attenuated (world) sound lies inside the cut and
    // passes the 3/4 and 1/2 rules. Pure, so it is tested without a device.
    [[nodiscard]] inline bool admit(std::size_t activeCount, bool attenuated, float distance) noexcept {
        if (activeCount >= kSlotCount) {
            return false;
        }
        if (!attenuated) {
            return true;
        }
        if (activeCount >= kAttenuatedLimit || distance >= kCutDistance) {
            return false;
        }
        return distance < kFarDistance || activeCount < kFarLimit;
    }

    // Whether a message notice at `nowMs` may play after the last one played at `lastMs` (none: pass a
    // negative `lastMs` far in the past, e.g. INT64_MIN / 2).
    [[nodiscard]] inline bool admitNotice(std::int64_t lastMs, std::int64_t nowMs) noexcept {
        return nowMs - lastMs >= kNoticeDebounceMs;
    }

}
