#pragma once

#include <kr/sim/unit.hpp>

#include <variant>

namespace kr::sim {

    // A unit standing with its stay run out and no step in progress, free to take its next action.
    [[nodiscard]] inline bool isIdle(const Unit& unit) noexcept {
        const auto* stay = std::get_if<StayAction>(&unit.action);
        return stay != nullptr && stay->ticksLeft == 0 && !unit.isStepping();
    }

}
