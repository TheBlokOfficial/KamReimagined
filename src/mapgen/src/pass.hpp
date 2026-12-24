#pragma once

#include <cstdint>

namespace kr::mapgen::detail {

    // The salt of each pass's random draws, so that a change of one pass leaves the others' draws alone.
    enum class Pass : std::uint16_t {
        Character = 1,
        Layout,
        Relief,
        Space,
        Barriers,
        Homes,
        Ground,
        Groves,
        Sketch,
        Scenes,
        Scenery,
        Plan,
    };

}
