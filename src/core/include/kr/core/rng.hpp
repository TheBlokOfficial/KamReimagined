#pragma once

#include <kr/core/fixed.hpp>

#include <cstdint>

namespace kr::core {

// Park-Miller "minimal standard" generator (A = 16807, M = 2^31 - 1, Schrage's method), the same stream as
// KaM Remake's KaMRandom family (utils/KM_CommonUtils.pas), so numbers from the original can be reproduced.
// Every draw first advances the state, then derives the result from the new state, exactly like Remake.
// Each call consumes exactly one state step, even when the result is trivially 0 (max == 0).
//
// The whole state is the seed: getSeed()/setSeed() are enough to save, restore and compare it.
class Rng {
public:
    static constexpr std::int32_t kModulus = 2147483647; // M = 2^31 - 1, prime
    static constexpr std::int32_t kMultiplier = 16807;   // A

    // Precondition: isValidSeed(seed) (asserts in debug builds; see setSeed for release behaviour).
    explicit Rng(std::int32_t seed) noexcept;

    [[nodiscard]] static constexpr bool isValidSeed(std::int32_t seed) noexcept {
        return seed >= 1 && seed <= kModulus - 1;
    }

    [[nodiscard]] std::int32_t getSeed() const noexcept { return m_seed; }

    // Valid seeds are [1, M - 1], as in Remake's SetKaMSeed. An invalid seed asserts in debug builds; in
    // release it is mapped deterministically into the valid range (0 would freeze the generator forever).
    void setSeed(std::int32_t seed) noexcept;

    // Advances the state and returns the new seed, in [1, M - 1].
    std::int32_t advance() noexcept;

    // KaMRandom(aMax) = Trunc(seed / M * aMax). Computed exactly as seed * max / M in int64 with truncation
    // toward zero, so: max > 0 -> [0, max), max < 0 -> (max, 0], max == 0 -> 0.
    //
    // Remake evaluates this in 80-bit Extended (x87 control word $133F: 64-bit mantissa, round to nearest).
    // The accumulated float error is below |max| * 2^-63 < 2^-32, while the exact quotient is never closer
    // than 1/M ~ 2^-31 to an integer (M is prime and seed < M), so Trunc gives the same integer for every
    // 32-bit max except max == M (= INT32_MAX), where the quotient is exactly the seed and Remake's float may
    // land just below it. Remake's Int64 overload is intentionally absent.
    std::int32_t next(std::int32_t max) noexcept;

    // KaMRandomI2(range): uniform integer in [-range, range]. Precondition: 0 <= range < 2^30.
    std::int32_t nextSigned(std::int32_t range) noexcept;

    // KaMRandom() (no argument) as Fixed in [0, 1): floor(seed / M * 2^16). Remake keeps the full Extended
    // value, so comparisons such as `KaMRandom < p` may differ from `nextUnit() < p` when p falls inside the
    // same 1/65536 step as the drawn value.
    Fixed nextUnit() noexcept;

    // KaMRandomS1(max): KaMRandom(Round(max * 10000)) / 10000, in [0, max). Precondition: max >= 0.
    // Round is banker's rounding (as in Delphi) and is exact on the Fixed value; the final division floors to
    // Fixed resolution. Remake's max is a Single, so a max that is not exactly representable in both formats
    // (e.g. 0.3) can round to a different integer in rare cases, and Remake's Single result can differ from
    // ours by less than 1/65536.
    Fixed nextFixed(Fixed max) noexcept;

    // KaMRandomS2(range): KaMRandom(Round(range * 20000) + 1) / 10000 - range, roughly in [-range, range].
    // The upper end can exceed range by a few raw units (1/10000 quantisation), exactly like Remake.
    // Precondition: range >= 0. Same rounding notes as nextFixed.
    Fixed nextFixedSigned(Fixed range) noexcept;

private:
    std::int32_t m_seed = 1;
};

} // namespace kr::core
