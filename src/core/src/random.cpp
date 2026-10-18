#include <kr/core/random.hpp>

#include <cassert>

namespace kr::core {

    namespace {

        // floor(x * span / 2^32): maps one draw onto [0, span) without rejection. span <= 2^32, so the
        // product fits.
        std::uint64_t scaleDraw(std::uint32_t draw, std::uint64_t span) noexcept {
            return (std::uint64_t{draw} * span) >> 32;
        }

    }

    RandomStream::RandomStream(const RngKey& key) noexcept
        : m_key{static_cast<std::uint32_t>(key.seed), static_cast<std::uint32_t>(key.seed >> 32)},
          m_counter{0, key.nonce, key.subject, (std::uint32_t{key.domain} << 16) | key.salt} {
    }

    std::uint32_t RandomStream::nextU32() noexcept {
        const std::uint32_t index = m_drawCount % 4;
        if (index == 0) {
            m_counter[0] = m_drawCount / 4;
            m_block = philox4x32_10(m_counter, m_key);
        }
        ++m_drawCount;
        return m_block[index];
    }

    std::int32_t RandomStream::below(std::int32_t max) noexcept {
        assert(max > 0 && "RandomStream::below: max must be positive");
        const std::uint32_t draw = nextU32(); // consumed even when the precondition fails
        if (max <= 0) {
            return 0;
        }
        return static_cast<std::int32_t>(scaleDraw(draw, static_cast<std::uint64_t>(max)));
    }

    std::int32_t RandomStream::between(std::int32_t lo, std::int32_t hi) noexcept {
        assert(lo <= hi && "RandomStream::between: lo must not exceed hi");
        const std::uint32_t draw = nextU32();
        if (hi < lo) {
            return lo;
        }
        // Computed in 64 bits so the full [INT32_MIN, INT32_MAX] span (2^32 values) neither overflows nor
        // wraps.
        const auto span = static_cast<std::uint64_t>(std::int64_t{hi} - lo) + 1;
        return static_cast<std::int32_t>(std::int64_t{lo} + static_cast<std::int64_t>(scaleDraw(draw, span)));
    }

    std::int32_t RandomStream::signedRange(std::int32_t range) noexcept {
        assert(range >= 0 && "RandomStream::signedRange: range must be non-negative");
        if (range < 0) {
            (void)nextU32();
            return 0;
        }
        return between(-range, range);
    }

    bool RandomStream::chance(std::int32_t num, std::int32_t den) noexcept {
        assert(den > 0 && "RandomStream::chance: den must be positive");
        const std::uint32_t draw = nextU32();
        if (den <= 0) {
            return false;
        }
        return static_cast<std::int64_t>(scaleDraw(draw, static_cast<std::uint64_t>(den))) < num;
    }

    Fixed RandomStream::unit() noexcept {
        return Fixed::fromRaw(static_cast<std::int32_t>(nextU32() >> (32 - Fixed::kFractionBits)));
    }

    Fixed RandomStream::belowFixed(Fixed max) noexcept {
        return Fixed::fromRaw(below(max.raw()));
    }

    Fixed RandomStream::signedFixed(Fixed range) noexcept {
        return Fixed::fromRaw(signedRange(range.raw()));
    }

}
