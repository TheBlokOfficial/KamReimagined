#pragma once

#include <cstdint>

namespace kr::sim {

    // What a plan becomes (ADR-0018 point 3); its own header so commands, events and the placement query
    // name it without including World. The values are part of the save and command formats.
    enum class PlanKind : std::uint8_t { House, Road, Corn, Wine };

}
