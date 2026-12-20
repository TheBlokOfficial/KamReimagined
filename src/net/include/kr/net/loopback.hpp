#pragma once

#include <kr/net/transport.hpp>

#include <deque>
#include <memory>
#include <utility>
#include <vector>

namespace kr::net {

    class LoopbackEndpoint;

    // Two in-process endpoints wired to each other, FIFO in both directions, no threads. The first endpoint
    // reaches the second under the id `secondId` and sees the second's messages as coming from it; the second
    // likewise reaches the first under `firstId`. The endpoints share state, so they must outlive no longer
    // than the pair's last owner and be used from one thread.
    struct LoopbackPair {
        std::unique_ptr<LoopbackEndpoint> first;
        std::unique_ptr<LoopbackEndpoint> second;
    };

    [[nodiscard]] LoopbackPair makeLoopbackPair(PeerId firstId = 0, PeerId secondId = 1);

    class LoopbackEndpoint final : public Transport {
    public:
        // Only to the one remote peer; any other `to` returns false.
        // The lane is ignored; loopback has no peer events, no disconnect and no latency.
        bool send(PeerId to, std::vector<std::byte> bytes, Lane lane = Lane::Control) override;
        [[nodiscard]] std::vector<Received> poll() override;
        void disconnect(PeerId to, std::uint32_t data) override;
        void setPeerTimeout(PeerId to, std::uint32_t minimumMs, std::uint32_t maximumMs) override;
        [[nodiscard]] std::uint32_t roundTripMs(PeerId to) const override;

    private:
        friend LoopbackPair makeLoopbackPair(PeerId firstId, PeerId secondId);

        struct Link {
            std::deque<std::vector<std::byte>> towardFirst;
            std::deque<std::vector<std::byte>> towardSecond;
        };

        LoopbackEndpoint(std::shared_ptr<Link> link, bool isFirst, PeerId remote)
            : m_link(std::move(link)), m_isFirst(isFirst), m_remote(remote) {}

        std::deque<std::vector<std::byte>>& inbox() const {
            return m_isFirst ? m_link->towardFirst : m_link->towardSecond;
        }
        std::deque<std::vector<std::byte>>& outbox() const {
            return m_isFirst ? m_link->towardSecond : m_link->towardFirst;
        }

        std::shared_ptr<Link> m_link;
        bool m_isFirst;
        PeerId m_remote;
    };

}
