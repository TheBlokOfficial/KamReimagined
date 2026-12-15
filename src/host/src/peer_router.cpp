#include <kr/host/peer_router.hpp>
#include <kr/net/message.hpp>

#include <algorithm>
#include <utility>
#include <variant>

namespace kr::host {

    namespace {

        constexpr std::uint64_t kPendingLimitMs = 60000;

        std::uint32_t disconnectData(net::DisconnectReason reason) {
            return net::packDisconnectData(reason, net::kProtocolVersion);
        }

    }

    PeerRouter::PeerRouter(LobbyRoom& room) : m_room(room) {
    }

    void PeerRouter::addEndpoint(net::Transport& transport) {
        m_endpoints.push_back(&transport);
    }

    void PeerRouter::poll(std::uint64_t nowMs) {
        m_nowMs = nowMs;
        for (net::Transport* transport : m_endpoints) {
            for (const net::Received& received : transport->poll()) {
                route(*transport, received);
            }
        }
        for (const DroppedPeer& dropped : m_room.takeDropped()) {
            dropped.transport->disconnect(dropped.peer, disconnectData(dropped.reason));
            for (Member& member : m_members) {
                member.closing =
                    member.closing || (member.transport == dropped.transport && member.id == dropped.peer);
            }
        }
        for (Member& member : m_members) {
            if (!member.closing && !m_room.seated(member.id) && member.id != m_room.state().owner &&
                nowMs - member.connectedMs >= kPendingLimitMs) {
                member.closing = true;
                member.transport->disconnect(member.id, disconnectData(net::DisconnectReason::TimedOut));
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
            if (isMember(transport, received.from)) {
                break;
            }
            if (m_room.addPeer(transport, received.from)) {
                m_members.push_back({.transport = &transport, .id = received.from, .connectedMs = m_nowMs});
            } else {
                transport.disconnect(received.from, disconnectData(m_room.banned(received.from)
                                                                       ? net::DisconnectReason::Banned
                                                                       : net::DisconnectReason::Closed));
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
