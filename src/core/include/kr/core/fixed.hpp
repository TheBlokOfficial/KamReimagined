#pragma once

#include <cassert>
#include <compare>
#include <cstdint>

namespace kr::core {

    // Signed Q16.16 fixed-point number stored in an int32: range [-32768, 32768), resolution 1/65536.
    // This is the only non-integer number type allowed in simulation state.
    //
    // Arithmetic rules (identical on every platform and build type):
    // - Overflow WRAPS modulo 2^32 (two's complement). Intermediates are computed in int64 and narrowed, so
    //   there is never signed-overflow UB; keeping values in range is the caller's responsibility.
    // - Every inexact operation (Fixed * Fixed, Fixed / Fixed, Fixed / int, fromRatio) rounds toward NEGATIVE
    //   INFINITY (floor). Note that this makes (-a) * b differ from -(a * b) by up to one raw unit.
    // - Division by zero is a precondition violation: it asserts in debug builds and saturates to highest() /
    //   lowest() (by the dividend's sign) in release builds.
    class Fixed {
    public:
        static constexpr int kFractionBits = 16;
        static constexpr std::int32_t kOneRaw = std::int32_t{1} << kFractionBits;

        constexpr Fixed() noexcept = default;

        [[nodiscard]] static constexpr Fixed fromRaw(std::int32_t rawValue) noexcept {
            Fixed result;
            result.m_raw = rawValue;
            return result;
        }

        [[nodiscard]] static constexpr Fixed fromInt(std::int32_t value) noexcept {
            return fromRaw(narrow(std::int64_t{value} * kOneRaw));
        }

        // num / den, rounded toward negative infinity.
        [[nodiscard]] static constexpr Fixed fromRatio(std::int32_t num, std::int32_t den) noexcept {
            return fromRaw(divideRaw(std::int64_t{num} * kOneRaw, den));
        }

        [[nodiscard]] static constexpr Fixed highest() noexcept { return fromRaw(INT32_MAX); }
        [[nodiscard]] static constexpr Fixed lowest() noexcept { return fromRaw(INT32_MIN); }

        [[nodiscard]] constexpr std::int32_t raw() const noexcept { return m_raw; }

        // Largest integer <= value.
        [[nodiscard]] constexpr std::int32_t toInt() const noexcept { return m_raw >> kFractionBits; }

        // Toward zero, like Delphi's Trunc (eases porting Remake formulas).
        [[nodiscard]] constexpr std::int32_t truncToInt() const noexcept { return m_raw / kOneRaw; }

        // Nearest integer, ties to even, like Delphi's Round (banker's rounding).
        [[nodiscard]] constexpr std::int32_t roundToInt() const noexcept {
            const std::int32_t whole = toInt();
            const std::int32_t fraction = m_raw & (kOneRaw - 1);
            constexpr std::int32_t kHalf = kOneRaw / 2;
            if (fraction > kHalf || (fraction == kHalf && (whole & 1) != 0)) {
                return whole + 1;
            }
            return whole;
        }

        [[nodiscard]] constexpr Fixed floor() const noexcept { return fromRaw(m_raw & ~(kOneRaw - 1)); }

        // abs(lowest()) wraps back to lowest().
        [[nodiscard]] constexpr Fixed abs() const noexcept { return m_raw < 0 ? -*this : *this; }

        constexpr Fixed operator-() const noexcept { return fromRaw(narrow(-std::int64_t{m_raw})); }

        friend constexpr Fixed operator+(Fixed a, Fixed b) noexcept {
            return fromRaw(narrow(std::int64_t{a.m_raw} + b.m_raw));
        }
        friend constexpr Fixed operator-(Fixed a, Fixed b) noexcept {
            return fromRaw(narrow(std::int64_t{a.m_raw} - b.m_raw));
        }
        friend constexpr Fixed operator*(Fixed a, Fixed b) noexcept {
            // C++20 defines >> on negative values as arithmetic shift, i.e. floor division by 2^16.
            return fromRaw(narrow((std::int64_t{a.m_raw} * b.m_raw) >> kFractionBits));
        }
        friend constexpr Fixed operator/(Fixed a, Fixed b) noexcept {
            return fromRaw(divideRaw(std::int64_t{a.m_raw} * kOneRaw, b.m_raw));
        }

        // Mixed integer forms: multiplication is exact (up to wrap), division floors.
        friend constexpr Fixed operator*(Fixed a, std::int32_t b) noexcept {
            return fromRaw(narrow(std::int64_t{a.m_raw} * b));
        }
        friend constexpr Fixed operator*(std::int32_t a, Fixed b) noexcept { return b * a; }
        friend constexpr Fixed operator/(Fixed a, std::int32_t b) noexcept {
            return fromRaw(divideRaw(std::int64_t{a.m_raw}, b));
        }

        // a * b / c with one rounding (floor): the product is kept whole in int64.
        friend constexpr Fixed mulDiv(Fixed a, Fixed b, Fixed c) noexcept {
            return fromRaw(divideRaw(std::int64_t{a.m_raw} * b.m_raw, c.m_raw));
        }

        constexpr Fixed& operator+=(Fixed other) noexcept { return *this = *this + other; }
        constexpr Fixed& operator-=(Fixed other) noexcept { return *this = *this - other; }
        constexpr Fixed& operator*=(Fixed other) noexcept { return *this = *this * other; }
        constexpr Fixed& operator/=(Fixed other) noexcept { return *this = *this / other; }
        constexpr Fixed& operator*=(std::int32_t other) noexcept { return *this = *this * other; }
        constexpr Fixed& operator/=(std::int32_t other) noexcept { return *this = *this / other; }

        friend constexpr bool operator==(Fixed, Fixed) noexcept = default;
        friend constexpr std::strong_ordering operator<=>(Fixed, Fixed) noexcept = default;

    private:
        // int64 -> int32 conversion is modular since C++20, which gives the documented wrap.
        static constexpr std::int32_t narrow(std::int64_t value) noexcept {
            return static_cast<std::int32_t>(value);
        }

        // floor(num / den) narrowed to raw; |num| <= 2^62 at every call site, so the quotient never traps.
        static constexpr std::int32_t divideRaw(std::int64_t num, std::int64_t den) noexcept {
            assert(den != 0 && "Fixed: division by zero");
            if (den == 0) {
                return num >= 0 ? INT32_MAX : INT32_MIN;
            }
            std::int64_t quotient = num / den;
            if (num % den != 0 && (num < 0) != (den < 0)) {
                --quotient;
            }
            return narrow(quotient);
        }

        std::int32_t m_raw = 0;
    };

    [[nodiscard]] constexpr Fixed min(Fixed a, Fixed b) noexcept {
        return b < a ? b : a;
    }

    [[nodiscard]] constexpr Fixed max(Fixed a, Fixed b) noexcept {
        return a < b ? b : a;
    }

}
