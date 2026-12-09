#include <kr/game/fixed_step_loop.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <limits>
#include <vector>

using kr::game::FixedStepLoop;
using kr::game::FrameSteps;

namespace {

    constexpr std::int64_t kMs = 1'000'000;
    constexpr std::int64_t kTick = FixedStepLoop::kDefaultTickNs;

    std::vector<int> ticksFor(FixedStepLoop& loop, const std::vector<std::int64_t>& frameTimes) {
        std::vector<int> ticks;
        for (const std::int64_t dt : frameTimes) {
            ticks.push_back(loop.advance(dt).ticks);
        }
        return ticks;
    }

}

TEST_CASE("FixedStepLoop defaults to 10 Hz ticks and a cap of 5", "[game][loop]") {
    const FixedStepLoop loop;
    CHECK(loop.tickNs() == 100 * kMs);
    CHECK(loop.maxTicksPerFrame() == 5);
    CHECK(loop.accumulatedNs() == 0);
}

TEST_CASE("FixedStepLoop scales time and the per-frame cap by the game speed", "[game][loop]") {
    FixedStepLoop loop;

    // x3: 100 ms of real time are 3 ticks of game time.
    CHECK(loop.advance(100 * kMs, 30).ticks == 3);
    // The limit is 5 ticks x speed = 15; the rest of a 2 s stall is dropped, not owed.
    CHECK(loop.advance(2000 * kMs, 30).ticks == 15);
    CHECK(loop.accumulatedNs() == 0);
    CHECK(loop.advance(0, 30).ticks == 0);
}

TEST_CASE("FixedStepLoop at x1.5 runs whole ticks and loses no game time", "[game][loop]") {
    FixedStepLoop loop;
    // 100 ms at x1.5 is 1.5 ticks: one now, the half carried to the next frame.
    CHECK(loop.advance(100 * kMs, 15).ticks == 1);
    CHECK(loop.accumulatedNs() == 50 * kMs);
    CHECK(loop.advance(100 * kMs, 15).ticks == 2);
    CHECK(loop.accumulatedNs() == 0);
    // Odd frame times: 60 frames of 16.666667 ms, just over 1 s, are exactly 15 ticks.
    int ticks = 0;
    for (int frame = 0; frame < 60; ++frame) {
        ticks += loop.advance(16'666'667, 15).ticks;
    }
    CHECK(ticks == 15);
    // The cap is 5 ticks x 1.5, rounded down.
    CHECK(loop.advance(2000 * kMs, 15).ticks == 7);
}

TEST_CASE("FixedStepLoop runs a tick each time a full tick length has accumulated", "[game][loop]") {
    FixedStepLoop loop;

    SECTION("frames shorter than a tick") {
        CHECK(ticksFor(loop, {40 * kMs, 40 * kMs, 40 * kMs, 40 * kMs, 40 * kMs}) ==
              std::vector<int>{0, 0, 1, 0, 1});
        CHECK(loop.accumulatedNs() == 0);
    }
    SECTION("exact tick lengths") {
        CHECK(ticksFor(loop, {kTick, kTick, 0, kTick}) == std::vector<int>{1, 1, 0, 1});
    }
    SECTION("frames longer than a tick, below the cap") {
        CHECK(ticksFor(loop, {250 * kMs, 250 * kMs}) == std::vector<int>{2, 3});
        CHECK(loop.accumulatedNs() == 0);
    }
    SECTION("one nanosecond short of a tick") {
        CHECK(loop.advance(kTick - 1).ticks == 0);
        CHECK(loop.advance(1).ticks == 1);
    }
    SECTION("negative frame time counts as zero") {
        CHECK(loop.advance(-5 * kMs).ticks == 0);
        CHECK(loop.accumulatedNs() == 0);
        CHECK(loop.advance(kTick).ticks == 1);
    }
}

TEST_CASE("FixedStepLoop caps ticks per frame and drops the backlog", "[game][loop]") {
    FixedStepLoop loop;

    const FrameSteps stall = loop.advance(10 * kTick + 30 * kMs);
    CHECK(stall.ticks == 5);
    // Only the fraction of a tick survives; the five extra ticks are gone, not deferred.
    CHECK(loop.accumulatedNs() == 30 * kMs);
    CHECK(loop.advance(70 * kMs).ticks == 1);
    CHECK(loop.advance(50 * kMs).ticks == 0);

    SECTION("custom cap") {
        FixedStepLoop small(kTick, 2);
        CHECK(small.advance(7 * kTick).ticks == 2);
        CHECK(small.accumulatedNs() == 0);
    }
    SECTION("huge frame time does not overflow") {
        const FrameSteps huge = loop.advance(std::numeric_limits<std::int64_t>::max());
        CHECK(huge.ticks == 5);
        CHECK(loop.accumulatedNs() >= 0);
        CHECK(loop.accumulatedNs() < kTick);
    }
}

TEST_CASE("FixedStepLoop alpha is the elapsed fraction of the next tick, in [0, 1)", "[game][loop]") {
    FixedStepLoop loop;

    CHECK(loop.advance(0).alpha == 0.0F);
    CHECK(loop.advance(25 * kMs).alpha == 0.25F);
    CHECK(loop.advance(25 * kMs).alpha == 0.5F);
    CHECK(loop.advance(50 * kMs).alpha == 0.0F);

    // 99'999'999 / 100'000'000 rounds to 1.0f in float; alpha must still stay below 1.
    const FrameSteps almost = loop.advance(kTick - 1);
    CHECK(almost.ticks == 0);
    CHECK(almost.alpha < 1.0F);
    CHECK(almost.alpha > 0.99F);

    // Every remainder of an uneven frame-time sequence stays in range.
    FixedStepLoop uneven;
    std::int64_t dt = 1;
    for (int frame = 0; frame < 10'000; ++frame) {
        dt = (dt * 7919 + 12'345) % (3 * kTick);
        const FrameSteps steps = uneven.advance(dt);
        REQUIRE(steps.alpha >= 0.0F);
        REQUIRE(steps.alpha < 1.0F);
    }
}

TEST_CASE("FixedStepLoop does not drift over many frames", "[game][loop]") {
    SECTION("60 Hz frames: 16'666'667 ns, which is not a divisor of the tick") {
        FixedStepLoop loop;
        constexpr std::int64_t kFrameNs = 16'666'667;
        constexpr int kFrames = 360'000; // 100 minutes of play
        std::int64_t ticks = 0;
        for (int frame = 0; frame < kFrames; ++frame) {
            ticks += loop.advance(kFrameNs).ticks;
        }
        const std::int64_t total = kFrameNs * kFrames;
        CHECK(ticks == total / kTick);
        CHECK(loop.accumulatedNs() == total % kTick);
    }
    SECTION("irregular 144 Hz-ish frames") {
        FixedStepLoop loop;
        const std::vector<std::int64_t> pattern{6'944'444, 6'944'445, 7'100'003, 6'700'001, 7'000'000};
        std::int64_t ticks = 0;
        std::int64_t total = 0;
        for (int frame = 0; frame < 500'000; ++frame) {
            const std::int64_t dt = pattern[static_cast<std::size_t>(frame) % pattern.size()];
            total += dt;
            ticks += loop.advance(dt).ticks;
        }
        CHECK(ticks == total / kTick);
        CHECK(loop.accumulatedNs() == total % kTick);
    }
}
