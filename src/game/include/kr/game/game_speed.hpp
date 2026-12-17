#pragma once

#include <kr/game/fixed_step_loop.hpp>
#include <kr/platform/input.hpp>

#include <cstdint>
#include <string>

namespace kr::game {

    // Game speed in tenths of a multiplier of simulation time per real time (FixedStepLoop::kSpeedScale):
    // 15 is x1.5. It only scales the time handed to the fixed-step loop, which runs whole ticks; the
    // simulation never sees it, so it cannot change the state hash.
    inline constexpr int kNormalSpeed = FixedStepLoop::kSpeedScale;

    // The speed F5..F8 select (x1, x1.5, x3, x10, the owner's set rather than KaM Remake's x1, x3, x6,
    // x10); 0 for any other key.
    [[nodiscard]] constexpr int speedForKey(platform::Key key) noexcept {
        switch (key) {
        case platform::Key::F5:
            return 10;
        case platform::Key::F6:
            return 15;
        case platform::Key::F7:
            return 30;
        case platform::Key::F8:
            return 100;
        default:
            return 0;
        }
    }

    // The speed after `key` is pressed at speed `current` in a match that started at `startSpeed` (the
    // lobby's speed in a network match, kNormalSpeed in single player): F5 returns to `startSpeed`; F6..F8
    // select their own speed, or return to `startSpeed` when it is the current one (as in KaM Remake). Other
    // keys leave the speed alone.
    [[nodiscard]] constexpr int nextSpeed(int current, platform::Key key,
                                          int startSpeed = kNormalSpeed) noexcept {
        const int selected = speedForKey(key);
        if (selected == 0) {
            return current;
        }
        if (key == platform::Key::F5) {
            return startSpeed;
        }
        return selected == current ? startSpeed : selected;
    }

    // The speed indicator's clock turns one of its kSpeedClockFrames sprites every kSpeedClockStepNs of real
    // time, whatever the game speed (game-speed.md 2); the game-time label refreshes at the same pace.
    inline constexpr int kSpeedClockFrames = 16;
    inline constexpr std::int64_t kSpeedClockStepNs = 100'000'000;

    // The clock's frame at `realNs` on a monotonic real-time clock.
    [[nodiscard]] constexpr int speedClockFrame(std::int64_t realNs) noexcept {
        return static_cast<int>((realNs / kSpeedClockStepNs) % kSpeedClockFrames);
    }

    // "x3", "x1.5": the speed label from tenths, as Remake's `##0.##` format (no trailing zero).
    [[nodiscard]] inline std::string speedLabel(int speedTenths) {
        const int tenths = speedTenths % FixedStepLoop::kSpeedScale;
        return "x" + std::to_string(speedTenths / FixedStepLoop::kSpeedScale) +
               (tenths != 0 ? "." + std::to_string(tenths) : "");
    }

    // Game time as HH:mm:ss from the tick count (10 ticks a second); hours have at least two digits and no
    // upper limit.
    [[nodiscard]] inline std::string formatGameTime(std::int64_t ticks) {
        const std::int64_t seconds = ticks / 10;
        const auto two = [](std::int64_t value) { return (value < 10 ? "0" : "") + std::to_string(value); };
        return two(seconds / 3600) + ":" + two(seconds / 60 % 60) + ":" + two(seconds % 60);
    }

}
