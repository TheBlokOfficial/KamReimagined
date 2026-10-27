#include <kr/core/isqrt.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>

using kr::core::isqrt;

static_assert(isqrt(0) == 0 && isqrt(1) == 1 && isqrt(3) == 1 && isqrt(4) == 2);

TEST_CASE("isqrt is floor(sqrt) at zero, one and every square and the value below it", "[core][isqrt]") {
    CHECK(isqrt(0) == 0);
    CHECK(isqrt(1) == 1);
    CHECK(isqrt(2) == 1);
    for (std::uint64_t root = 2; root <= 70000; ++root) {
        const std::uint64_t square = root * root;
        INFO("root " << root);
        REQUIRE(isqrt(square) == root);
        REQUIRE(isqrt(square - 1) == root - 1);
        REQUIRE(isqrt(square + 1) == root);
    }
}

TEST_CASE("isqrt is exact up to the largest uint64", "[core][isqrt]") {
    constexpr std::uint64_t kMaxRoot = 0xFFFF'FFFFULL;
    CHECK(isqrt(kMaxRoot * kMaxRoot) == kMaxRoot);
    CHECK(isqrt(kMaxRoot * kMaxRoot - 1) == kMaxRoot - 1);
    CHECK(isqrt(UINT64_MAX) == kMaxRoot); // (2^32)^2 = 2^64 is past the type
    CHECK(isqrt(std::uint64_t{1} << 62U) == std::uint32_t{1} << 31U);
    CHECK(isqrt((std::uint64_t{1} << 62U) - 1) == (std::uint32_t{1} << 31U) - 1);
    CHECK(isqrt(std::uint64_t{1} << 63U) == 3'037'000'499U); // floor(sqrt(2) * 2^31)
}
