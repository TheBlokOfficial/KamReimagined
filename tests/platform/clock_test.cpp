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

TEST_CASE("Clock measures elapsed time in nanoseconds", "[platform][clock]") {
    const Clock clock;
    const std::int64_t start = clock.nowNs();
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    const std::int64_t elapsed = clock.nowNs() - start;
    CHECK(elapsed >= 15'000'000); // sleep may wake a little early on coarse timers
    CHECK(elapsed < 5'000'000'000);
}
