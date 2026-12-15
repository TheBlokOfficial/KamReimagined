#pragma once

#include <kr/host/lobby_room.hpp>
#include <kr/net/transport.hpp>

#include <cstdint>
#include <vector>

namespace kr::host {

    // A peer that left an endpoint of the router.
    struct PeerLoss {
        net::PeerId peer = 0;
        net::DisconnectReason reason = net::DisconnectReason::Closed;
        // False when the room kept the peer: the owner, or a peer it never registered.
        bool removedFromRoom = false;
    };

    // In network wiring the only reader of the endpoints it holds: it polls each once per call and routes
    // every entry into the lobby room. Connected registers the peer in the room, Disconnected removes it,
    // and a lobby message goes to LobbyRoom::receive only when it came from a peer that registered through
    // the same endpoint. The room's own poll() must not be called for these endpoints. Deterministic for the
    // same entries in the same order.
    class PeerRouter {
    public:
        // `room` must outlive the router.
        explicit PeerRouter(LobbyRoom& room);

        // Registers an endpoint the router now reads alone; `transport` must outlive the router and the room.
        void addEndpoint(net::Transport& transport);

        // Polls each endpoint once, in registration order, and routes every entry. `nowMs` is the caller's
        // clock reading, reserved for latency sampling.
        void poll(std::uint64_t nowMs);

        // Takes the peers lost since the last call, in the order their endpoints reported them.
        [[nodiscard]] std::vector<PeerLoss> takeLost();

    private:
        struct Member {
            net::Transport* transport;
            net::PeerId id;
        };

        void route(net::Transport& transport, const net::Received& received);
        bool isMember(const net::Transport& transport, net::PeerId id) const;

        LobbyRoom& m_room;
        std::vector<net::Transport*> m_endpoints;
        std::vector<Member> m_members; // peers the room accepted, in registration order
        std::vector<PeerLoss> m_lost;
    };

}
