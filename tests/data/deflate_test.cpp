#include "kr/data/deflate.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <vector>

namespace {

    using kr::data::InflateStatus;

    std::vector<std::byte> sampleBytes(std::size_t count) {
        std::vector<std::byte> bytes(count);
        std::uint32_t state = 12345;
        for (std::size_t i = 0; i < count; ++i) {
            state = state * 1664525u + 1013904223u;
            // Mostly zeros with some noise, like a snapshot.
            bytes[i] = (state >> 24) < 40 ? static_cast<std::byte>(state >> 16) : std::byte{0};
        }
        return bytes;
    }

}

TEST_CASE("deflate then inflate returns the input", "[data][deflate]") {
    for (const std::size_t size : {std::size_t{0}, std::size_t{1}, std::size_t{200000}}) {
        const auto raw = sampleBytes(size);
        const auto packed = kr::data::deflate(raw);
        const auto result = kr::data::inflate(packed, size);
        REQUIRE(result.ok());
        CHECK(result.bytes == raw);
    }
}

TEST_CASE("inflate refuses output above the cap and accepts exactly the cap", "[data][deflate]") {
    const auto raw = sampleBytes(200000);
    const auto packed = kr::data::deflate(raw);
    CHECK(kr::data::inflate(packed, raw.size()).ok());
    const auto over = kr::data::inflate(packed, raw.size() - 1);
    CHECK(over.status == InflateStatus::OutputLimit);
    CHECK(over.bytes.empty());
}

TEST_CASE("inflate tells how much of the input the stream took", "[data][deflate]") {
    const auto raw = sampleBytes(200000);
    auto packed = kr::data::deflate(raw);
    const std::size_t length = packed.size();
    CHECK(kr::data::inflate(packed, raw.size()).inputUsed == length);
    packed.resize(length + 3);
    const auto result = kr::data::inflate(packed, raw.size());
    REQUIRE(result.ok());
    CHECK(result.inputUsed == length);
}

TEST_CASE("inflate refuses truncated and corrupt input", "[data][deflate]") {
    const auto raw = sampleBytes(50000);
    const auto packed = kr::data::deflate(raw);

    CHECK(kr::data::inflate({}, 1 << 20).status == InflateStatus::Truncated);
    const std::span<const std::byte> cut(packed.data(), packed.size() / 2);
    CHECK(kr::data::inflate(cut, 1 << 20).status == InflateStatus::Truncated);

    auto garbage = packed;
    garbage[0] = std::byte{0xFF}; // not a valid zlib header
    CHECK(kr::data::inflate(garbage, 1 << 20).status == InflateStatus::Corrupt);
}
