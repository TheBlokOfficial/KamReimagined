#pragma once

#include <cstdint>

namespace kr::sim {

    // The rule set for group movement, fixed for a whole match (deviation #25,
    // docs/design/alt-movement-mode.md). Standard follows KaM Remake r16397; Alternative is the candidate
    // set the user evaluates in play. Flow is the group-level movement of ADR-0013 (deviation #26).
    enum class MovementMode : std::uint8_t {
        Standard,
        Alternative,
        Flow,
    };

}
