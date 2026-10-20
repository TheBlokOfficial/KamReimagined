#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace kr::data {

    // KaM Remake's TKMAnimLoop as stored in houses.dat and unit.dat: 70 bytes, little-endian, packed.
    // Step values are 0-based sprite indices into the matching .rxx (sprite number = value + 1); -1 means
    // "no sprite".

    inline constexpr std::size_t kAnimLoopMaxSteps = 30;
    inline constexpr std::size_t kAnimLoopBytes = 70;

    struct AnimLoop {
        std::array<std::int16_t, kAnimLoopMaxSteps> steps{}; // as stored, including entries past `count`
        std::uint16_t count = 0;                             // 0..kAnimLoopMaxSteps; 0 = no animation
        std::int32_t moveX = 0;                              // pixels; meaning depends on the owner
        std::int32_t moveY = 0;

        friend bool operator==(const AnimLoop&, const AnimLoop&) = default;
    };

}
