#include <kr/game/fixed_step_loop.hpp>

#include <algorithm>
#include <cassert>
#include <limits>

namespace kr::game {

    namespace {

        // Largest float below 1: a remainder of tickNs - 1 would otherwise round up to exactly 1.0f.
        constexpr float kMaxAlpha = 0x1.fffffep-1F;

    }

    FixedStepLoop::FixedStepLoop(std::int64_t tickNs, int maxTicksPerFrame) noexcept
        : m_tickNs(tickNs > 0 ? tickNs : kDefaultTickNs),
          m_maxTicksPerFrame(maxTicksPerFrame > 0 ? maxTicksPerFrame : kDefaultMaxTicksPerFrame) {
        assert(tickNs > 0);
        assert(maxTicksPerFrame > 0);
    }

    FrameSteps FixedStepLoop::advance(std::int64_t elapsedNs, int speedTenths) noexcept {
        speedTenths = std::max(speedTenths, 1);
        const std::int64_t tick = m_tickNs * kSpeedScale; // in 1/10 ns
        // Clamped before scaling so that an absurd elapsed time cannot overflow.
        const std::int64_t elapsed =
            std::clamp<std::int64_t>(elapsedNs, 0, std::numeric_limits<std::int64_t>::max() / speedTenths) *
            speedTenths;

        // Split before adding so that even an absurd elapsed time cannot overflow: m_accumulatedTenthNs <
        // tick.
        const std::int64_t remainder = m_accumulatedTenthNs + elapsed % tick; // < 2 * tick
        const std::int64_t dueTicks = elapsed / tick + remainder / tick;
        m_accumulatedTenthNs = remainder % tick;

        FrameSteps steps;
        const std::int64_t cap =
            std::max<std::int64_t>(1, std::int64_t{m_maxTicksPerFrame} * speedTenths / kSpeedScale);
        steps.ticks = static_cast<int>(std::min<std::int64_t>(dueTicks, cap));
        steps.alpha = std::min(
            static_cast<float>(static_cast<double>(m_accumulatedTenthNs) / static_cast<double>(tick)),
            kMaxAlpha);
        return steps;
    }
}
