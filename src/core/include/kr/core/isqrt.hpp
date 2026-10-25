#pragma once

#include <cstdint>

namespace kr::core {

    // floor(sqrt(value)), exact for every uint64, without floating point (combat.md E8): the
    // digit-by-digit method, two bits of `value` per round, so the result is the same on every platform.
    [[nodiscard]] constexpr std::uint32_t isqrt(std::uint64_t value) noexcept {
        std::uint64_t remainder = value;
        std::uint64_t root = 0;
        std::uint64_t bit = std::uint64_t{1} << 62U;
        while (bit > remainder) {
            bit >>= 2U;
        }
        while (bit != 0) {
            if (remainder >= root + bit) {
                remainder -= root + bit;
                root = (root >> 1U) + bit;
            } else {
                root >>= 1U;
            }
            bit >>= 2U;
        }
        return static_cast<std::uint32_t>(root);
    }

}
