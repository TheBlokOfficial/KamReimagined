#include <kr/platform/clock.hpp>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstdint>
#include <thread>

using kr::platform::Clock;

TEST_CASE("Clock starts near zero and never goes backwards", "[platform][clock]") {
    const Clock clock;
    std::int64_t previous = clock.nowNs();
    CHECK(previous >= 0);
    for (int i = 0; i < 10'000; ++i) {
        const std::int64_t now = clock.nowNs();
        REQUIRE(now >= previous);
        previous = now;
    }
}

// Bracketed by steady_clock readings rather than a sleep, whose length the OS does not guarantee.
TEST_CASE("Clock measures elapsed time in nanoseconds", "[platform][clock]") {
    using std::chrono::steady_clock;
    const auto toNs = [](steady_clock::duration duration) {
        return static_cast<std::int64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count());
    };
    const Clock clock;
    const auto outerStart = steady_clock::now();
    const std::int64_t start = clock.nowNs();
    const auto innerStart = steady_clock::now();
    while (steady_clock::now() - innerStart < std::chrono::milliseconds(20)) {
        std::this_thread::yield();
    }
    const auto innerEnd = steady_clock::now();
    const std::int64_t elapsed = clock.nowNs() - start;
    const auto outerEnd = steady_clock::now();
    CHECK(elapsed >= toNs(innerEnd - innerStart));
    CHECK(elapsed >= 20'000'000);
    CHECK(elapsed <= toNs(outerEnd - outerStart));
}
