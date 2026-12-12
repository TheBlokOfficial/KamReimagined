#include <kr/host/turn_scheduler.hpp>

#include <algorithm>
#include <utility>

namespace kr::host {

    TurnScheduler::TurnScheduler(std::uint32_t delay, std::uint64_t firstOpenKey)
        : m_delay(std::max<std::uint32_t>(delay, 1)), m_firstOpenKey(firstOpenKey) {
    }

    void TurnScheduler::submit(std::uint8_t hand, std::uint32_t clientSeq, const sim::Command& command) {
        m_waiting.push_back({.issued = {.hand = hand, .command = command}, .clientSeq = clientSeq});
    }

    std::vector<SealedTurn> TurnScheduler::sealThrough(std::uint64_t nextKey) {
        std::vector<SealedTurn> sealed;
        const std::uint64_t last = nextKey + m_delay - 1;
        if (m_held) {
            return sealed;
        }
        for (; m_firstOpenKey <= last; ++m_firstOpenKey) {
            sealed.push_back({.key = m_firstOpenKey, .commands = {}});
        }
        // Into the last turn, so an intent never runs sooner than D allows when D has just grown.
        if (!sealed.empty()) {
            sealed.back().commands = std::exchange(m_waiting, {});
        }
        return sealed;
    }

    void TurnScheduler::setDelay(std::uint32_t delay) noexcept {
        m_delay = std::max<std::uint32_t>(delay, 1);
    }

}
