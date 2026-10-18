#include <kr/core/rng.hpp>

#include <algorithm>
#include <cassert>

namespace kr::core {

namespace {

constexpr std::int32_t kSchrageQ = Rng::kModulus / Rng::kMultiplier; // 127773
constexpr std::int32_t kSchrageR = Rng::kModulus % Rng::kMultiplier; // 2836

std::int32_t normalizeSeed(std::int32_t seed) noexcept {
    if (Rng::isValidSeed(seed)) {
        return seed;
    }
    constexpr std::int64_t kSpan = Rng::kModulus - 1;
    std::int64_t folded = std::int64_t{seed} % kSpan;
    if (folded < 0) {
        folded += kSpan;
    }
    return static_cast<std::int32_t>(folded + 1);
}

// Round(num / den) with ties to even (Delphi's Round), den > 0.
std::int64_t roundHalfEven(std::int64_t num, std::int64_t den) noexcept {
    std::int64_t quotient = num / den;
    std::int64_t remainder = num % den;
    if (remainder < 0) {
        --quotient;
        remainder += den;
    }
    const std::int64_t twice = remainder * 2;
    if (twice > den || (twice == den && (quotient & 1) != 0)) {
        ++quotient;
    }
    return quotient;
}

// Round(value * scale) for a Fixed value, exact.
std::int32_t roundScaled(Fixed value, std::int32_t scale) noexcept {
    return static_cast<std::int32_t>(roundHalfEven(std::int64_t{value.raw()} * scale, Fixed::kOneRaw));
}

} // namespace

Rng::Rng(std::int32_t seed) noexcept {
    setSeed(seed);
}

void Rng::setSeed(std::int32_t seed) noexcept {
    assert(isValidSeed(seed) && "Rng: seed must be in [1, 2^31 - 2]");
    m_seed = normalizeSeed(seed);
}

std::int32_t Rng::advance() noexcept {
    // Schrage: A * (seed mod Q) - R * (seed div Q) stays within int32 for every valid seed.
    const std::int32_t high = m_seed / kSchrageQ;
    const std::int32_t low = m_seed % kSchrageQ;
    const std::int32_t candidate = kMultiplier * low - kSchrageR * high;
    m_seed = candidate > 0 ? candidate : candidate + kModulus;
    return m_seed;
}

std::int32_t Rng::next(std::int32_t max) noexcept {
    const std::int64_t seed = advance();
    // Built-in division truncates toward zero, which is exactly Delphi's Trunc for both signs.
    return static_cast<std::int32_t>(seed * max / kModulus);
}

std::int32_t Rng::nextSigned(std::int32_t range) noexcept {
    constexpr std::int32_t kMaxRange = (std::int32_t{1} << 30) - 1;
    assert(range >= 0 && range <= kMaxRange && "Rng::nextSigned: range out of bounds");
    // Clamp so release builds never overflow range * 2 + 1.
    range = std::clamp(range, std::int32_t{0}, kMaxRange);
    return next(range * 2 + 1) - range;
}

Fixed Rng::nextUnit() noexcept {
    return Fixed::fromRaw(next(Fixed::kOneRaw));
}

Fixed Rng::nextFixed(Fixed max) noexcept {
    assert(max.raw() >= 0 && "Rng::nextFixed: max must be non-negative");
    return Fixed::fromRatio(next(roundScaled(max, 10000)), 10000);
}

Fixed Rng::nextFixedSigned(Fixed range) noexcept {
    assert(range.raw() >= 0 && "Rng::nextFixedSigned: range must be non-negative");
    return Fixed::fromRatio(next(roundScaled(range, 20000) + 1), 10000) - range;
}

} // namespace kr::core
