#pragma once

#include <kr/net/transport.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace kr::host {

    // The input delay D of a match in ticks, Remake's input lag: ceil(speed x (maxRtt / 200 ms + 1.2)) with
    // speed = speedTenths / 10, in integers ceil(speedTenths x (maxRttMs + 240) / 2000), clamped to
    // [net::kMinInputDelay, net::kMaxInputDelay]. With at most one human in the room it is the minimum, as
    // nobody's commands travel. `speedTenths` below 1 counts as 0. Pure; any input is valid.
    [[nodiscard]] std::uint8_t inputDelay(int speedTenths, std::uint32_t maxRttMs, std::size_t humans);

    // How far below a D boundary, in milliseconds of RTT, the highest RTT must fall before a running match
    // lowers D: an RTT that hovers at a boundary would otherwise move D up and down at every evaluation.
    inline constexpr std::uint32_t kDelayHysteresisMs = 50;

    // The D a running match moves to from its `current` D: inputDelay() of the same inputs when that is
    // higher, so a worse connection is followed at once; otherwise `current`, lowered only as far as
    // inputDelay() of `maxRttMs` + kDelayHysteresisMs, never raised by it. With at most one human both
    // bounds are the minimum. Always within [net::kMinInputDelay, net::kMaxInputDelay]. Pure; any input is
    // valid.
    [[nodiscard]] std::uint8_t adjustedInputDelay(std::uint32_t current, int speedTenths,
                                                  std::uint32_t maxRttMs, std::size_t humans);

    // The round-trip times kept per remote peer to choose D at Start and to adjust it in the match: at most
    // one sample a second, the last kRttSamples of them, none in the first kRttWarmupMs after the connect,
    // while the transport's mean still starts from its default. Times are the caller's clock in milliseconds;
    // it reads no clock itself. Not sim state; deterministic for the same calls.
    class RttHistory {
    public:
        static constexpr std::size_t kRttSamples = 20;
        static constexpr std::uint64_t kRttWarmupMs = 2000;
        static constexpr std::uint64_t kRttIntervalMs = 1000;

        // Starts the history of `peer`, connected at `nowMs`; a known peer starts again empty.
        void connected(net::PeerId peer, std::uint64_t nowMs);
        // Forgets `peer`; nothing for an unknown one.
        void removed(net::PeerId peer);
        // The transport's round-trip time of `peer` read at `nowMs`. It becomes the peer's current value, and
        // a kept sample once the warm-up is over and kRttIntervalMs passed since the last kept one, the
        // oldest dropped beyond kRttSamples. Ignored for an unknown peer.
        void sample(net::PeerId peer, std::uint64_t nowMs, std::uint32_t rttMs);
        // The highest kept sample of any of `peers`; a peer without one counts with its current value (0
        // before any sample), an unknown peer with 0.
        [[nodiscard]] std::uint32_t maxRttMs(std::span<const net::PeerId> peers) const;

    private:
        struct Entry {
            net::PeerId peer = 0;
            std::uint64_t connectedMs = 0;
            std::optional<std::uint64_t> lastSampleMs;
            std::uint32_t currentMs = 0;
            std::vector<std::uint32_t> samples; // oldest first
        };

        [[nodiscard]] Entry* find(net::PeerId peer);
        [[nodiscard]] const Entry* find(net::PeerId peer) const;

        std::vector<Entry> m_entries; // in connect order
    };

}
