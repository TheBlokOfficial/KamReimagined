#include <kr/game/fixed_step_loop.hpp>

#include <algorithm>
#include <cassert>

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

    FrameSteps FixedStepLoop::advance(std::int64_t elapsedNs) noexcept {
        elapsedNs = std::max<std::int64_t>(elapsedNs, 0);

        // Split before adding so that even an absurd elapsed time cannot overflow: m_accumulatedNs <
        // m_tickNs.
        const std::int64_t remainder = m_accumulatedNs + elapsedNs % m_tickNs; // < 2 * m_tickNs
        const std::int64_t dueTicks = elapsedNs / m_tickNs + remainder / m_tickNs;
        m_accumulatedNs = remainder % m_tickNs;

        FrameSteps steps;
        steps.ticks = static_cast<int>(std::min<std::int64_t>(dueTicks, m_maxTicksPerFrame));
        steps.alpha =
            std::min(static_cast<float>(static_cast<double>(m_accumulatedNs) / static_cast<double>(m_tickNs)),
                     kMaxAlpha);
        return steps;
    }

}
