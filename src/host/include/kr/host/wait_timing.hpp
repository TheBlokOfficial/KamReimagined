#pragma once

#include <cstdint>

namespace kr::host {

    // Seconds a host waits for a peer that holds the match back before it may drop that peer: the in-game
    // host's countdown runs from it and the dedicated server drops the peer when it has passed. Wall-clock
    // time, never simulation state.
    inline constexpr std::int32_t kWaitDropSeconds = 15;

}
