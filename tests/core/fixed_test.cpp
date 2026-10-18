#include <kr/core/fixed.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::core::Fixed;

namespace {
    constexpr Fixed kTwoAndHalf = Fixed::fromRatio(5, 2);
    static_assert(kTwoAndHalf.raw() == 163840);
    static_assert(Fixed::fromInt(3) * Fixed::fromInt(4) == Fixed::fromInt(12));
    static_assert(Fixed::fromInt(-7).toInt() == -7);
    static_assert(Fixed{}.raw() == 0);
    static_assert(Fixed::kOneRaw == 65536);
}

TEST_CASE("Fixed construction round-trips", "[core][fixed]") {
    REQUIRE(Fixed::fromInt(5).raw() == 5 * 65536);
    REQUIRE(Fixed::fromInt(-5).toInt() == -5);
    REQUIRE(Fixed::fromRaw(12345).raw() == 12345);
    REQUIRE(Fixed::fromRatio(1, 2).raw() == 32768);
    REQUIRE(Fixed::fromRatio(-1, 2).raw() == -32768);
    REQUIRE(Fixed::highest().raw() == INT32_MAX);
    REQUIRE(Fixed::lowest().raw() == INT32_MIN);
}

TEST_CASE("Fixed fromRatio and division floor toward negative infinity", "[core][fixed]") {
    // 65536 / 3 = 21845.33 -> floor 21845; negated -> -21845.33 -> floor -21846.
    REQUIRE(Fixed::fromRatio(1, 3).raw() == 21845);
    REQUIRE(Fixed::fromRatio(-1, 3).raw() == -21846);
    REQUIRE(Fixed::fromRatio(1, -3).raw() == -21846);
    REQUIRE(Fixed::fromRatio(-1, -3).raw() == 21845);

    REQUIRE((Fixed::fromInt(1) / Fixed::fromInt(3)).raw() == 21845);
    REQUIRE((Fixed::fromInt(-1) / Fixed::fromInt(3)).raw() == -21846);
    REQUIRE((Fixed::fromInt(6) / Fixed::fromInt(4)).raw() == 98304); // exact 1.5

    // Fixed / int floors too.
    REQUIRE((Fixed::fromRaw(7) / 2).raw() == 3);
    REQUIRE((Fixed::fromRaw(-7) / 2).raw() == -4);
    REQUIRE((Fixed::fromRaw(7) / -2).raw() == -4);
}

TEST_CASE("Fixed add, subtract, multiply", "[core][fixed]") {
    const Fixed a = Fixed::fromRatio(3, 2);  // 1.5
    const Fixed b = Fixed::fromRatio(-5, 4); // -1.25
    REQUIRE((a + b) == Fixed::fromRatio(1, 4));
    REQUIRE((a - b) == Fixed::fromRatio(11, 4));
    REQUIRE((a * b) == Fixed::fromRatio(-15, 8));
    REQUIRE(-a == Fixed::fromRatio(-3, 2));
    REQUIRE((a * 4) == Fixed::fromInt(6));
    REQUIRE((4 * b) == Fixed::fromInt(-5));

    Fixed c = Fixed::fromInt(2);
    c += Fixed::fromInt(3);
    c *= Fixed::fromInt(2);
    c -= Fixed::fromInt(1);
    c /= Fixed::fromInt(3);
    REQUIRE(c == Fixed::fromInt(3));
}

TEST_CASE("Fixed multiplication floors, so (-a)*b differs from -(a*b)", "[core][fixed]") {
    const Fixed one = Fixed::fromRaw(1);
    const Fixed negOne = Fixed::fromRaw(-1);
    REQUIRE((one * one).raw() == 0);
    REQUIRE((negOne * one).raw() == -1); // floor(-1 / 65536) == -1
    REQUIRE((negOne * negOne).raw() == 0);
}

TEST_CASE("Fixed integer conversions on negative values", "[core][fixed]") {
    const Fixed minusHalf = Fixed::fromRatio(-1, 2);
    REQUIRE(minusHalf.toInt() == -1);
    REQUIRE(minusHalf.truncToInt() == 0);
    REQUIRE(minusHalf.floor() == Fixed::fromInt(-1));

    const Fixed v = Fixed::fromRatio(-5, 4); // -1.25
    REQUIRE(v.toInt() == -2);
    REQUIRE(v.truncToInt() == -1);
    REQUIRE(v.floor() == Fixed::fromInt(-2));
    REQUIRE(v.roundToInt() == -1);
    REQUIRE(v.abs() == Fixed::fromRatio(5, 4));
}

TEST_CASE("Fixed roundToInt uses banker's rounding", "[core][fixed]") {
    REQUIRE(Fixed::fromRatio(1, 2).roundToInt() == 0);
    REQUIRE(Fixed::fromRatio(3, 2).roundToInt() == 2);
    REQUIRE(Fixed::fromRatio(5, 2).roundToInt() == 2);
    REQUIRE(Fixed::fromRatio(7, 2).roundToInt() == 4);
    REQUIRE(Fixed::fromRatio(-1, 2).roundToInt() == 0);
    REQUIRE(Fixed::fromRatio(-3, 2).roundToInt() == -2);
    REQUIRE(Fixed::fromRatio(-5, 2).roundToInt() == -2);
    REQUIRE(Fixed::fromRaw(32769).roundToInt() == 1); // just above .5
    REQUIRE(Fixed::fromRaw(32767).roundToInt() == 0); // just below .5
    REQUIRE(Fixed::fromRaw(-32769).roundToInt() == -1);
}

TEST_CASE("Fixed comparisons and min/max", "[core][fixed]") {
    const Fixed a = Fixed::fromInt(-2);
    const Fixed b = Fixed::fromRatio(1, 2);
    REQUIRE(a < b);
    REQUIRE(b > a);
    REQUIRE(a <= a);
    REQUIRE(a != b);
    REQUIRE(kr::core::min(a, b) == a);
    REQUIRE(kr::core::max(a, b) == b);
    REQUIRE(Fixed::lowest() < Fixed{});
    REQUIRE(Fixed::highest() > Fixed{});
}

TEST_CASE("Fixed overflow wraps without UB", "[core][fixed]") {
    REQUIRE((Fixed::highest() + Fixed::fromRaw(1)) == Fixed::lowest());
    REQUIRE((Fixed::lowest() - Fixed::fromRaw(1)) == Fixed::highest());
    REQUIRE(Fixed::lowest().abs() == Fixed::lowest());
    REQUIRE(-Fixed::lowest() == Fixed::lowest());
}
