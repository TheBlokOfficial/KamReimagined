#pragma once

#include <kr/net/transport.hpp>

#include <cstddef>
#include <cstdint>
#include <ranges>
#include <utility>
#include <vector>

namespace kr::testing {

    // The messages between the host and one remote peer, in both directions. What is sent in a frame arrives
    // at the first frame that is a multiple of `batch` at least `lag` frames later; a batch comes out newest
    // first, so messages overtake each other. Nothing is lost.
    struct Wire {
        struct InFlight {
            std::uint64_t due = 0;
            net::PeerId from = 0;
            std::vector<std::byte> bytes;
        };

        std::uint64_t lag = 0;
        std::uint64_t batch = 1;
        std::uint64_t now = 0;
        std::vector<InFlight> toHost;
        std::vector<InFlight> toPeer;
    };

    // One end of a Wire: sends into `out`, polls what is due in `in`.
    class WireEnd final : public net::Transport {
    public:
        WireEnd(Wire& wire, std::vector<Wire::InFlight>& out, std::vector<Wire::InFlight>& in,
                net::PeerId self, net::PeerId remote)
            : m_wire(wire), m_out(out), m_in(in), m_self(self), m_remote(remote) {}

        bool send(net::PeerId to, std::vector<std::byte> bytes,
                  net::Lane /*lane*/ = net::Lane::Control) override {
            if (to != m_remote) {
                return false;
            }
            const std::uint64_t earliest = m_wire.now + m_wire.lag;
            const std::uint64_t due = (earliest + m_wire.batch - 1) / m_wire.batch * m_wire.batch;
            m_out.push_back({.due = due, .from = m_self, .bytes = std::move(bytes)});
            return true;
        }

        std::vector<net::Received> poll() override {
            std::vector<net::Received> arrived;
            for (const Wire::InFlight& message : std::views::reverse(m_in)) {
                if (message.due <= m_wire.now) {
                    arrived.push_back({.from = message.from,
                                       .bytes = message.bytes,
                                       .kind = net::ReceivedKind::Data,
                                       .reason = net::DisconnectReason::Closed,
                                       .remoteVersion = 0});
                }
            }
            std::erase_if(m_in, [this](const Wire::InFlight& message) { return message.due <= m_wire.now; });
            return arrived;
        }

        void disconnect(net::PeerId /*to*/, std::uint32_t /*data*/) override {}
        void setPeerTimeout(net::PeerId, std::uint32_t, std::uint32_t) override {}
        [[nodiscard]] std::uint32_t roundTripMs(net::PeerId /*to*/) const override { return 0; }

    private:
        Wire& m_wire;
        std::vector<Wire::InFlight>& m_out;
        std::vector<Wire::InFlight>& m_in;
        net::PeerId m_self;
        net::PeerId m_remote;
    };

}
