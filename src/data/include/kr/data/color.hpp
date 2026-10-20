#pragma once

#include <cstdint>

namespace kr::data {

    // 8-bit sRGB colour as stored in KaM palettes and our data files.
    struct Rgb8 {
        std::uint8_t r = 0;
        std::uint8_t g = 0;
        std::uint8_t b = 0;

        friend bool operator==(const Rgb8&, const Rgb8&) = default;
    };

}
