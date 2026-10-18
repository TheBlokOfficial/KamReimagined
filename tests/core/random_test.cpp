#include <kr/core/random.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <vector>

using kr::core::Fixed;
using kr::core::philox4x32_10;
using kr::core::PhiloxCounter;
using kr::core::PhiloxKey;
using kr::core::RandomStream;
using kr::core::RngKey;

namespace {

    constexpr RngKey kBaseKey{
        .seed = 0x0123456789ABCDEFULL, .domain = 3, .salt = 7, .subject = 42, .nonce = 1000};

    std::vector<std::uint32_t> drawSequence(const RngKey& key, int count) {
        RandomStream stream(key);
        std::vector<std::uint32_t> values;
        values.reserve(static_cast<std::size_t>(count));
        for (int i = 0; i < count; ++i) {
            values.push_back(stream.nextU32());
        }
        return values;
    }

    // Pearson chi-square statistic of the counts against a uniform expectation (test-only floating point).
    long double chiSquare(const std::vector<std::int64_t>& counts, std::int64_t samples) {
        const long double expected =
            static_cast<long double>(samples) / static_cast<long double>(counts.size());
        long double sum = 0.0L;
        for (const std::int64_t observed : counts) {
            const long double diff = static_cast<long double>(observed) - expected;
            sum += diff * diff / expected;
        }
        return sum;
    }

    // Critical value of chi-square with 100 degrees of freedom at p = 0.001.
    constexpr long double kChiSquare100At001 = 149.449L;

}

// Known-answer vectors from Random123 kat_vectors (philox4x32 10 rounds).
TEST_CASE("philox4x32_10 matches the Random123 known-answer vectors", "[core][random]") {
    static_assert(philox4x32_10({0, 0, 0, 0}, {0, 0}) ==
                  PhiloxCounter{0x6627e8d5U, 0xe169c58dU, 0xbc57ac4cU, 0x9b00dbd8U});

    REQUIRE(philox4x32_10({0, 0, 0, 0}, {0, 0}) ==
            PhiloxCounter{0x6627e8d5U, 0xe169c58dU, 0xbc57ac4cU, 0x9b00dbd8U});
    REQUIRE(philox4x32_10({0xffffffffU, 0xffffffffU, 0xffffffffU, 0xffffffffU}, {0xffffffffU, 0xffffffffU}) ==
            PhiloxCounter{0x408f276dU, 0x41c83b0eU, 0xa20bc7c6U, 0x6d5451fdU});
    REQUIRE(philox4x32_10({0x243f6a88U, 0x85a308d3U, 0x13198a2eU, 0x03707344U}, {0xa4093822U, 0x299f31d0U}) ==
            PhiloxCounter{0xd16cfe09U, 0x94fdccebU, 0x5001e420U, 0x24126ea1U});
}

// C++26 std::philox4x32 ([rand.eng.philox]) built on the same block function: key = {default_seed, 0}, the
// counter is a 128-bit integer with word 0 least significant, starting at 0, and each block yields its words
// in order.
TEST_CASE("philox4x32_10 reproduces the std::philox4x32 engine check value", "[core][random]") {
    constexpr std::uint32_t kDefaultSeed = 20111115U;
    const PhiloxKey key{kDefaultSeed, 0};
    PhiloxCounter counter{};
    PhiloxCounter block{};
    std::uint32_t value = 0;
    for (int i = 0; i < 10000; ++i) {
        if (i % 4 == 0) {
            block = philox4x32_10(counter, key);
            for (std::uint32_t& word : counter) {
                if (++word != 0) {
                    break;
                }
            }
        }
        value = block[static_cast<std::size_t>(i % 4)];
    }
    REQUIRE(value == 1955073260U);
}

TEST_CASE("RandomStream lays out the key and counter as specified", "[core][random]") {
    RandomStream stream(kBaseKey);
    const PhiloxKey key{0x89ABCDEFU, 0x01234567U};
    const PhiloxCounter block0 = philox4x32_10({0, 1000, 42, (3U << 16) | 7U}, key);
    const PhiloxCounter block1 = philox4x32_10({1, 1000, 42, (3U << 16) | 7U}, key);
    for (const std::uint32_t expected : block0) {
        REQUIRE(stream.nextU32() == expected);
    }
    for (const std::uint32_t expected : block1) {
        REQUIRE(stream.nextU32() == expected);
    }
    REQUIRE(stream.drawCount() == 8);
}

TEST_CASE("RandomStream below(max) stays in [0, max)", "[core][random]") {
    RandomStream stream(kBaseKey);
    for (int i = 0; i < 2000; ++i) {
        REQUIRE(stream.below(1) == 0);

        const auto two = stream.below(2);
        REQUIRE(two >= 0);
        REQUIRE(two < 2);

        const auto hundred = stream.below(101);
        REQUIRE(hundred >= 0);
        REQUIRE(hundred < 101);

        const auto huge = stream.below(INT32_MAX);
        REQUIRE(huge >= 0);
        REQUIRE(huge < INT32_MAX);
    }
}

TEST_CASE("RandomStream between and signedRange are inclusive on both ends", "[core][random]") {
    RandomStream stream(kBaseKey);
    bool sawLo = false;
    bool sawHi = false;
    bool sawNegRange = false;
    bool sawPosRange = false;
    for (int i = 0; i < 2000; ++i) {
        const auto b = stream.between(-3, 4);
        REQUIRE(b >= -3);
        REQUIRE(b <= 4);
        sawLo = sawLo || b == -3;
        sawHi = sawHi || b == 4;

        const auto s = stream.signedRange(5);
        REQUIRE(s >= -5);
        REQUIRE(s <= 5);
        sawNegRange = sawNegRange || s == -5;
        sawPosRange = sawPosRange || s == 5;

        REQUIRE(stream.between(9, 9) == 9);
        REQUIRE(stream.signedRange(0) == 0);
        // The full int32 span must neither overflow nor wrap.
        (void)stream.between(INT32_MIN, INT32_MAX);
        const auto wide = stream.signedRange(INT32_MAX);
        REQUIRE(wide >= -INT32_MAX);
    }
    REQUIRE(sawLo);
    REQUIRE(sawHi);
    REQUIRE(sawNegRange);
    REQUIRE(sawPosRange);
}

TEST_CASE("RandomStream chance handles the certain and impossible cases", "[core][random]") {
    RandomStream stream(kBaseKey);
    int hits = 0;
    for (int i = 0; i < 1000; ++i) {
        REQUIRE_FALSE(stream.chance(0, 1));
        REQUIRE_FALSE(stream.chance(0, 100));
        REQUIRE(stream.chance(1, 1));
        REQUIRE(stream.chance(100, 100));
        REQUIRE(stream.chance(INT32_MAX, INT32_MAX));
        hits += stream.chance(1, 2) ? 1 : 0;
    }
    // Binomial(1000, 1/2): +-150 is far beyond 9 standard deviations.
    REQUIRE(hits > 350);
    REQUIRE(hits < 650);
}

TEST_CASE("RandomStream Fixed variants respect their ranges", "[core][random]") {
    RandomStream stream(kBaseKey);
    for (int i = 0; i < 2000; ++i) {
        const Fixed u = stream.unit();
        REQUIRE(u >= Fixed{});
        REQUIRE(u < Fixed::fromInt(1));

        const Fixed f = stream.belowFixed(Fixed::fromInt(3));
        REQUIRE(f >= Fixed{});
        REQUIRE(f < Fixed::fromInt(3));

        const Fixed fs = stream.signedFixed(Fixed::fromInt(2));
        REQUIRE(fs >= Fixed::fromInt(-2));
        REQUIRE(fs <= Fixed::fromInt(2));
    }
}

TEST_CASE("RandomStream every call consumes exactly one u32", "[core][random]") {
    RandomStream stream(kBaseKey);
    REQUIRE(stream.drawCount() == 0);
    (void)stream.nextU32();
    (void)stream.below(1);
    (void)stream.between(5, 5);
    (void)stream.signedRange(0);
    (void)stream.chance(0, 1);
    (void)stream.chance(1, 1);
    (void)stream.unit();
    (void)stream.belowFixed(Fixed::fromRaw(1));
    (void)stream.signedFixed(Fixed{});
    REQUIRE(stream.drawCount() == 9);

    // Degenerate results must not shift the rest of the stream.
    const auto reference = drawSequence(kBaseKey, 10);
    REQUIRE(stream.nextU32() == reference[9]);
}

TEST_CASE("RandomStream below(101) is uniform", "[core][random]") {
    constexpr std::int64_t kSamples = 101 * 1000;

    SECTION("within one long stream") {
        std::vector<std::int64_t> counts(101, 0);
        RandomStream stream(kBaseKey);
        for (std::int64_t i = 0; i < kSamples; ++i) {
            ++counts[static_cast<std::size_t>(stream.below(101))];
        }
        REQUIRE(chiSquare(counts, kSamples) < kChiSquare100At001);
    }

    SECTION("across one-draw streams of consecutive subjects") {
        std::vector<std::int64_t> counts(101, 0);
        for (std::int64_t i = 0; i < kSamples; ++i) {
            RngKey key = kBaseKey;
            key.subject = static_cast<std::uint32_t>(i);
            RandomStream stream(key);
            ++counts[static_cast<std::size_t>(stream.below(101))];
        }
        REQUIRE(chiSquare(counts, kSamples) < kChiSquare100At001);
    }
}

TEST_CASE("RandomStream is a pure function of its key", "[core][random]") {
    const auto reference = drawSequence(kBaseKey, 64);
    REQUIRE(drawSequence(kBaseKey, 64) == reference);

    RngKey otherSeed = kBaseKey;
    otherSeed.seed ^= std::uint64_t{1} << 40; // high half of the seed must matter too
    RngKey otherDomain = kBaseKey;
    otherDomain.domain = 4;
    RngKey otherSalt = kBaseKey;
    otherSalt.salt = 8;
    RngKey otherSubject = kBaseKey;
    otherSubject.subject = 43;
    RngKey otherNonce = kBaseKey;
    otherNonce.nonce = 1001;

    for (const RngKey& key : {otherSeed, otherDomain, otherSalt, otherSubject, otherNonce}) {
        REQUIRE(drawSequence(key, 64) != reference);
    }

    // domain and salt share one counter word; swapping them must not alias.
    RngKey swapped = kBaseKey;
    swapped.domain = kBaseKey.salt;
    swapped.salt = kBaseKey.domain;
    REQUIRE(drawSequence(swapped, 64) != reference);
}
