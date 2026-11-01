#pragma once

#include <kr/platform/input.hpp>

#include <cstdint>
#include <string>

namespace kr::game {

    // Game speed as a whole multiplier of simulation time per real time. It only scales the time handed to
    // the fixed-step loop; the simulation never sees it, so it cannot change the state hash.
    inline constexpr int kNormalSpeed = 1;

    // The speed F5..F8 select (x1, x3, x6, x10); 0 for any other key.
    [[nodiscard]] constexpr int speedForKey(platform::Key key) noexcept {
        switch (key) {
        case platform::Key::F5:
            return 1;
        case platform::Key::F6:
            return 3;
        case platform::Key::F7:
            return 6;
        case platform::Key::F8:
            return 10;
        default:
            return 0;
        }
    }

    // The speed after `key` is pressed at speed `current`: the key's own speed, or back to x1 when it is the
    // current one (as in KaM Remake). Keys other than F5..F8 leave the speed alone.
    [[nodiscard]] constexpr int nextSpeed(int current, platform::Key key) noexcept {
        const int selected = speedForKey(key);
        if (selected == 0) {
            return current;
        }
        return selected == current ? kNormalSpeed : selected;
    }

    // The speed indicator's clock turns one of its kSpeedClockFrames sprites every kSpeedClockStepNs of real
    // time, whatever the game speed (game-speed.md 2); the game-time label refreshes at the same pace.
    inline constexpr int kSpeedClockFrames = 16;
    inline constexpr std::int64_t kSpeedClockStepNs = 100'000'000;

    // The clock's frame at `realNs` on a monotonic real-time clock.
    [[nodiscard]] constexpr int speedClockFrame(std::int64_t realNs) noexcept {
        return static_cast<int>((realNs / kSpeedClockStepNs) % kSpeedClockFrames);
    }

    // "x3": the speed label (whole multipliers only, Remake's `##0.##` format without the fraction).
    [[nodiscard]] inline std::string speedLabel(int speed) {
        return "x" + std::to_string(speed);
    }

    // Game time as HH:mm:ss from the tick count (10 ticks a second); hours have at least two digits and no
    // upper limit.
    [[nodiscard]] inline std::string formatGameTime(std::int64_t ticks) {
        const std::int64_t seconds = ticks / 10;
        const auto two = [](std::int64_t value) { return (value < 10 ? "0" : "") + std::to_string(value); };
        return two(seconds / 3600) + ":" + two(seconds / 60 % 60) + ":" + two(seconds % 60);
    }

}
