#pragma once

#include <cstdint>

namespace kr::game {

    // What one rendered frame has to do: run `ticks` simulation ticks, then draw with `alpha` in [0, 1), the
    // fraction of the next tick already elapsed, to interpolate between the last two simulation states.
    struct FrameSteps {
        int ticks = 0;
        float alpha = 0.0F; // presentation only, never fed back into the simulation
    };

    // Converts variable frame times into a whole number of fixed simulation ticks. Window-free and
    // clock-free, so it is fully testable: the caller passes the measured frame time.
    //
    // Time is accumulated in integer nanoseconds, so no rounding error builds up: after any frame sequence
    // the total number of ticks equals floor(sum of frame times / tick length), as long as the cap never hit.
    // The cap prevents a death spiral after a stall (debugger, window drag): the backlog beyond it is dropped
    // and the game runs slower for a moment instead of trying to catch up.
    class FixedStepLoop {
    public:
        static constexpr std::int64_t kDefaultTickNs = 100'000'000; // 10 Hz, as in KaM
        static constexpr int kDefaultMaxTicksPerFrame = 5;

        // Preconditions: tickNs > 0, maxTicksPerFrame > 0 (asserts; release falls back to the defaults).
        explicit FixedStepLoop(std::int64_t tickNs = kDefaultTickNs,
                               int maxTicksPerFrame = kDefaultMaxTicksPerFrame) noexcept;

        // Tenths of a speed multiplier: the game speed x1.5 is 15.
        static constexpr int kSpeedScale = 10;

        // Adds one frame's elapsed time (negative values count as 0) and returns the work for this frame.
        // `speedTenths` (the multiplier in tenths, >= 1: 10 is x1, 15 is x1.5) scales the elapsed time and
        // the cap alike: the per-frame limit stays 0.5 s of game time x speed, rounded down to whole ticks,
        // and what exceeds it is dropped, not carried over. Game time is kept in tenths of a nanosecond, so a
        // fractional speed loses nothing; only whole ticks ever reach the simulation.
        [[nodiscard]] FrameSteps advance(std::int64_t elapsedNs, int speedTenths = kSpeedScale) noexcept;

        [[nodiscard]] std::int64_t tickNs() const noexcept { return m_tickNs; }
        [[nodiscard]] int maxTicksPerFrame() const noexcept { return m_maxTicksPerFrame; }
        [[nodiscard]] std::int64_t accumulatedNs() const noexcept {
            return m_accumulatedTenthNs / kSpeedScale;
        } // always < tickNs()

    private:
        std::int64_t m_tickNs;
        int m_maxTicksPerFrame;
        std::int64_t m_accumulatedTenthNs = 0; // game time towards the next tick, in 1/10 ns
    };

}
