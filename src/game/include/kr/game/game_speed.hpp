#pragma once

#include <kr/platform/input.hpp>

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

}
