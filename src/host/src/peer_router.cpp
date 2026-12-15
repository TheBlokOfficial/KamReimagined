#include <kr/host/peer_router.hpp>
#include <kr/net/message.hpp>

#include <algorithm>
#include <utility>
#include <variant>

namespace kr::host {

    PeerRouter::PeerRouter(LobbyRoom& room) : m_room(room) {
    }

    void PeerRouter::addEndpoint(net::Transport& transport) {
        m_endpoints.push_back(&transport);
    }

    void PeerRouter::poll(std::uint64_t) {
        for (net::Transport* transport : m_endpoints) {
            for (const net::Received& received : transport->poll()) {
                route(*transport, received);
            }
        }
    }

    std::vector<PeerLoss> PeerRouter::takeLost() {
        return std::exchange(m_lost, {});
    }

    bool PeerRouter::isMember(const net::Transport& transport, net::PeerId id) const {
        return std::ranges::any_of(m_members, [&](const Member& member) {
            return member.transport == &transport && member.id == id;
        });
    }

    void PeerRouter::route(net::Transport& transport, const net::Received& received) {
        switch (received.kind) {
        case net::ReceivedKind::Connected:
            if (!isMember(transport, received.from) && m_room.addPeer(transport, received.from)) {
                m_members.push_back({.transport = &transport, .id = received.from});
            }
            break;
        case net::ReceivedKind::Disconnected: {
            const bool registered = isMember(transport, received.from);
            if (registered) {
                std::erase_if(m_members, [&](const Member& member) {
                    return member.transport == &transport && member.id == received.from;
                });
            }
            m_lost.push_back({.peer = received.from,
                              .reason = received.reason,
                              .removedFromRoom = registered && m_room.removePeer(received.from)});
            break;
        }
        case net::ReceivedKind::Data: {
            if (!isMember(transport, received.from)) {
                break;
            }
            const auto message = net::decodeMessage(received.bytes);
            if (message && (std::holds_alternative<net::LobbyJoin>(*message) ||
                            std::holds_alternative<net::LobbyRequest>(*message) ||
                            std::holds_alternative<net::LobbyChatPost>(*message))) {
                m_room.receive(received.from, *message);
            }
            break;
        }
        }
    }

}
