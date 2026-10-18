#include <kr/core/rng.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>

using kr::core::Fixed;
using kr::core::Rng;

TEST_CASE("Rng reproduces the Park-Miller minimal standard sequence", "[core][rng]") {
    Rng rng(1);
    REQUIRE(rng.advance() == 16807);
    REQUIRE(rng.advance() == 282475249);
    REQUIRE(rng.advance() == 1622650073);

    // Classic check value: the 10000th number from seed 1 is 1043618065.
    Rng rng2(1);
    std::int32_t value = 0;
    for (int i = 0; i < 10000; ++i) {
        value = rng2.advance();
    }
    REQUIRE(value == 1043618065);
    REQUIRE(rng2.getSeed() == 1043618065);
}

TEST_CASE("Rng same seed gives the same sequence, different seeds differ", "[core][rng]") {
    Rng a(12345);
    Rng b(12345);
    Rng c(12346);
    bool differsFromC = false;
    for (int i = 0; i < 100; ++i) {
        const auto va = a.next(1000);
        REQUIRE(va == b.next(1000));
        differsFromC = differsFromC || (va != c.next(1000));
    }
    REQUIRE(differsFromC);
    REQUIRE(a.getSeed() == b.getSeed());
}

TEST_CASE("Rng next(max) stays within its documented range", "[core][rng]") {
    Rng rng(777);
    for (int i = 0; i < 5000; ++i) {
        const auto pos = rng.next(10);
        REQUIRE(pos >= 0);
        REQUIRE(pos < 10);
        const auto neg = rng.next(-10);
        REQUIRE(neg <= 0);
        REQUIRE(neg > -10);
        const auto huge = rng.next(INT32_MAX - 1);
        REQUIRE(huge >= 0);
        REQUIRE(huge < INT32_MAX - 1);
    }
}

TEST_CASE("Rng next(0) returns 0 but still consumes one step", "[core][rng]") {
    Rng a(42);
    Rng b(42);
    REQUIRE(a.next(0) == 0);
    b.advance();
    REQUIRE(a.getSeed() == b.getSeed());
    REQUIRE(a.next(1) == 0); // max == 1 -> always [0,1)
}

TEST_CASE("Rng next(max) equals seed * max / M after advancing", "[core][rng]") {
    Rng rng(1);
    // After one step the seed is 16807; 16807 * 1000000 / (2^31 - 1) = 7.826... -> 7.
    REQUIRE(rng.next(1000000) == 7);
    REQUIRE(rng.getSeed() == 16807);
}

TEST_CASE("Rng nextSigned, nextUnit and fixed variants respect their ranges", "[core][rng]") {
    Rng rng(2024);
    for (int i = 0; i < 2000; ++i) {
        const auto s = rng.nextSigned(5);
        REQUIRE(s >= -5);
        REQUIRE(s <= 5);

        const Fixed u = rng.nextUnit();
        REQUIRE(u >= Fixed{});
        REQUIRE(u < Fixed::fromInt(1));

        const Fixed f = rng.nextFixed(Fixed::fromInt(3));
        REQUIRE(f >= Fixed{});
        REQUIRE(f < Fixed::fromInt(3));

        const Fixed fs = rng.nextFixedSigned(Fixed::fromInt(2));
        REQUIRE(fs >= Fixed::fromInt(-2));
        REQUIRE(fs <= Fixed::fromInt(2));
    }
}

TEST_CASE("Rng getSeed/setSeed resumes identically", "[core][rng]") {
    Rng original(99);
    for (int i = 0; i < 37; ++i) {
        (void)original.next(100);
    }
    const std::int32_t saved = original.getSeed();

    Rng restored(1);
    restored.setSeed(saved);
    REQUIRE(restored.getSeed() == saved);
    for (int i = 0; i < 100; ++i) {
        REQUIRE(original.next(1000) == restored.next(1000));
    }
}

TEST_CASE("Rng seed validity", "[core][rng]") {
    REQUIRE_FALSE(Rng::isValidSeed(0));
    REQUIRE_FALSE(Rng::isValidSeed(-1));
    REQUIRE_FALSE(Rng::isValidSeed(Rng::kModulus));
    REQUIRE(Rng::isValidSeed(1));
    REQUIRE(Rng::isValidSeed(Rng::kModulus - 1));

    // Boundary seeds are accepted as-is.
    REQUIRE(Rng(1).getSeed() == 1);
    REQUIRE(Rng(Rng::kModulus - 1).getSeed() == Rng::kModulus - 1);

#ifdef NDEBUG
    // Release builds map invalid seeds deterministically into the valid range (debug builds assert instead).
    for (const std::int32_t bad : {0, -5, Rng::kModulus, INT32_MIN}) {
        Rng r(bad);
        REQUIRE(Rng::isValidSeed(r.getSeed()));
        Rng r2(bad);
        REQUIRE(r.getSeed() == r2.getSeed());
    }
#endif
}
