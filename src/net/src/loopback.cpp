#include <kr/net/loopback.hpp>

#include <utility>

namespace kr::net {

    LoopbackPair makeLoopbackPair(PeerId firstId, PeerId secondId) {
        auto link = std::make_shared<LoopbackEndpoint::Link>();
        // The constructor is private, so make_unique cannot reach it.
        return {.first = std::unique_ptr<LoopbackEndpoint>(new LoopbackEndpoint(link, true, secondId)),
                .second = std::unique_ptr<LoopbackEndpoint>(new LoopbackEndpoint(link, false, firstId))};
    }

    bool LoopbackEndpoint::send(PeerId to, std::vector<std::byte> bytes, Lane) {
        if (to != m_remote) {
            return false;
        }
        outbox().push_back(std::move(bytes));
        return true;
    }

    std::vector<Received> LoopbackEndpoint::poll() {
        std::vector<Received> received;
        received.reserve(inbox().size());
        for (auto& bytes : inbox()) {
            received.push_back({.from = m_remote, .bytes = std::move(bytes)});
        }
        inbox().clear();
        return received;
    }

    void LoopbackEndpoint::disconnect(PeerId, std::uint32_t) {
    }

    void LoopbackEndpoint::setPeerTimeout(PeerId, std::uint32_t, std::uint32_t) {
    }

    std::uint32_t LoopbackEndpoint::roundTripMs(PeerId) const {
        return 0;
    }

}
