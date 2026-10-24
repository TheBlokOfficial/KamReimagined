#pragma once

#include <cstdint>

namespace kr::sim {

    // The rule set for group movement, fixed for a whole match (deviation #25,
    // docs/design/alt-movement-mode.md). Standard follows KaM Remake r16397; Alternative is the candidate
    // set the user evaluates in play. Flow is the group-level movement of ADR-0013 (deviation #26); Flow2 is
    // its tuning candidate, compared with Flow in play, on the same code and the same `flow` rules. Standard2
    // is Standard with its rules, except that a member trades slots with a groupmate standing on its own
    // instead of pushing it; compared with Flow2 in play.
    enum class MovementMode : std::uint8_t {
        Standard,
        Alternative,
        Flow,
        Flow2,
        Standard2,
    };

    // Whether the mode moves groups by ADR-0013's flow; the modes differ only where they check Flow2.
    [[nodiscard]] constexpr bool isFlowMode(MovementMode mode) noexcept {
        return mode == MovementMode::Flow || mode == MovementMode::Flow2;
    }

}
