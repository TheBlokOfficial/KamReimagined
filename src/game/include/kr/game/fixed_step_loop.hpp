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

        // Adds one frame's elapsed time (negative values count as 0) and returns the work for this frame.
        // `speed` (a whole multiplier, >= 1) scales the elapsed time and the cap alike: the per-frame limit
        // stays 0.5 s of game time x speed, and what exceeds it is dropped, not carried over.
        [[nodiscard]] FrameSteps advance(std::int64_t elapsedNs, int speed = 1) noexcept;

        [[nodiscard]] std::int64_t tickNs() const noexcept { return m_tickNs; }
        [[nodiscard]] int maxTicksPerFrame() const noexcept { return m_maxTicksPerFrame; }
        [[nodiscard]] std::int64_t accumulatedNs() const noexcept {
            return m_accumulatedNs;
        } // always < tickNs()

    private:
        std::int64_t m_tickNs;
        int m_maxTicksPerFrame;
        std::int64_t m_accumulatedNs = 0;
    };

}
