#include <kr/core/state_hasher.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>

using kr::core::Fixed;
using kr::core::StateHasher;

namespace {
    enum class Color : std::uint8_t { Red = 3 };
    constexpr std::uint64_t hashOfByte() {
        StateHasher h;
        h.add(std::uint8_t{0x61});
        return h.value();
    }
    static_assert(StateHasher{}.value() == 0xcbf29ce484222325ULL);
    static_assert(hashOfByte() == 0xaf63dc4c8601ec8cULL);

    // Types without a canonical width must not silently convert to bool or an integer.
    template <class T>
    concept Hashable = requires(StateHasher h, T v) { h.add(v); };
    static_assert(Hashable<std::int32_t> && Hashable<bool> && Hashable<Fixed> && Hashable<Color>);
    static_assert(!Hashable<long> && !Hashable<char> && !Hashable<double>);
}

TEST_CASE("StateHasher matches FNV-1a-64 test vectors", "[core][hash]") {
    REQUIRE(StateHasher{}.value() == 0xcbf29ce484222325ULL); // empty input

    StateHasher a;
    a.add(std::uint8_t{'a'});
    REQUIRE(a.value() == 0xaf63dc4c8601ec8cULL);

    StateHasher foobar;
    const std::array<std::byte, 6> bytes{std::byte{'f'}, std::byte{'o'}, std::byte{'o'},
                                         std::byte{'b'}, std::byte{'a'}, std::byte{'r'}};
    foobar.addBytes(bytes);
    REQUIRE(foobar.value() == 0x85944171f73967e8ULL);
}

TEST_CASE("StateHasher is deterministic and order-sensitive", "[core][hash]") {
    StateHasher a;
    StateHasher b;
    StateHasher c;
    a.add(std::int32_t{1});
    a.add(std::int32_t{2});
    b.add(std::int32_t{1});
    b.add(std::int32_t{2});
    c.add(std::int32_t{2});
    c.add(std::int32_t{1});
    REQUIRE(a.value() == b.value());
    REQUIRE(a.value() != c.value());
}

TEST_CASE("StateHasher feeds little-endian bytes and distinguishes widths", "[core][hash]") {
    StateHasher wide;
    wide.add(std::uint32_t{0x04030201U});
    StateHasher bytewise;
    for (const std::uint8_t b : std::array<std::uint8_t, 4>{1, 2, 3, 4}) {
        bytewise.add(b);
    }
    REQUIRE(wide.value() == bytewise.value());

    StateHasher h16;
    StateHasher h32;
    h16.add(std::int16_t{1});
    h32.add(std::int32_t{1});
    REQUIRE(h16.value() != h32.value());

    // Negative values hash as two's complement.
    StateHasher neg;
    StateHasher unsignedEquivalent;
    neg.add(std::int16_t{-2});
    unsignedEquivalent.add(std::uint16_t{0xFFFE});
    REQUIRE(neg.value() == unsignedEquivalent.value());
}

TEST_CASE("StateHasher hashes bool, Fixed and enums via their underlying representation", "[core][hash]") {
    StateHasher t;
    StateHasher one;
    t.add(true);
    one.add(std::uint8_t{1});
    REQUIRE(t.value() == one.value());

    StateHasher f;
    StateHasher raw;
    f.add(Fixed::fromRatio(-3, 2));
    raw.add(Fixed::fromRatio(-3, 2).raw());
    REQUIRE(f.value() == raw.value());

    StateHasher e;
    StateHasher u;
    e.add(Color::Red);
    u.add(std::uint8_t{3});
    REQUIRE(e.value() == u.value());
}
