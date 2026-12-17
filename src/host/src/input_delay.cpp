#include <kr/host/input_delay.hpp>
#include <kr/net/message.hpp>

#include <algorithm>
#include <limits>

namespace kr::host {

    std::uint8_t inputDelay(int speedTenths, std::uint32_t maxRttMs, std::size_t humans) {
        if (humans <= 1 || speedTenths <= 0) {
            return net::kMinInputDelay;
        }
        // The 1.2 tick margin is 240 ms in units of maxRtt / 200; 64 bits hold any int x (u32 + 240), so a
        // huge RTT clamps instead of wrapping.
        const std::uint64_t scaled =
            static_cast<std::uint64_t>(speedTenths) * (std::uint64_t{maxRttMs} + 240);
        const std::uint64_t delay = (scaled + 1999) / 2000;
        return static_cast<std::uint8_t>(
            std::clamp<std::uint64_t>(delay, net::kMinInputDelay, net::kMaxInputDelay));
    }

    std::uint8_t adjustedInputDelay(std::uint32_t current, int speedTenths, std::uint32_t maxRttMs,
                                    std::size_t humans) {
        const std::uint8_t lowest = inputDelay(speedTenths, maxRttMs, humans);
        const std::uint32_t padded = maxRttMs > std::numeric_limits<std::uint32_t>::max() - kDelayHysteresisMs
                                         ? std::numeric_limits<std::uint32_t>::max()
                                         : maxRttMs + kDelayHysteresisMs;
        // inputDelay() never falls as the RTT grows, so lowest <= highest and the clamp is well formed.
        const std::uint8_t highest = inputDelay(speedTenths, padded, humans);
        return static_cast<std::uint8_t>(std::clamp<std::uint32_t>(current, lowest, highest));
    }

    void RttHistory::connected(net::PeerId peer, std::uint64_t nowMs) {
        removed(peer);
        m_entries.push_back(
            {.peer = peer, .connectedMs = nowMs, .lastSampleMs = {}, .currentMs = 0, .samples = {}});
    }

    void RttHistory::removed(net::PeerId peer) {
        std::erase_if(m_entries, [peer](const Entry& entry) { return entry.peer == peer; });
    }

    void RttHistory::sample(net::PeerId peer, std::uint64_t nowMs, std::uint32_t rttMs) {
        Entry* entry = find(peer);
        if (entry == nullptr) {
            return;
        }
        entry->currentMs = rttMs;
        if (nowMs < entry->connectedMs + kRttWarmupMs ||
            (entry->lastSampleMs && nowMs < *entry->lastSampleMs + kRttIntervalMs)) {
            return;
        }
        entry->lastSampleMs = nowMs;
        entry->samples.push_back(rttMs);
        if (entry->samples.size() > kRttSamples) {
            entry->samples.erase(entry->samples.begin());
        }
    }

    std::uint32_t RttHistory::maxRttMs(std::span<const net::PeerId> peers) const {
        std::uint32_t highest = 0;
        for (const net::PeerId peer : peers) {
            const Entry* entry = find(peer);
            if (entry == nullptr) {
                continue;
            }
            highest = std::max(highest,
                               entry->samples.empty() ? entry->currentMs : std::ranges::max(entry->samples));
        }
        return highest;
    }

    RttHistory::Entry* RttHistory::find(net::PeerId peer) {
        const auto found = std::ranges::find(m_entries, peer, &Entry::peer);
        return found == m_entries.end() ? nullptr : &*found;
    }

    const RttHistory::Entry* RttHistory::find(net::PeerId peer) const {
        const auto found = std::ranges::find(m_entries, peer, &Entry::peer);
        return found == m_entries.end() ? nullptr : &*found;
    }

}
