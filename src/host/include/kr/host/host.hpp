#pragma once

#include <kr/host/controller_set.hpp>
#include <kr/host/turn_scheduler.hpp>
#include <kr/net/message.hpp>
#include <kr/net/transport.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace kr::host {

    // The match's authority over commands (ADR-0041): takes the peers' intents, stamps each with the hand of
    // the peer that sent it, never one from the message, and sends every sealed turn to every peer. It owns
    // no world: whoever ticks the world calls seal() before each tick and enqueues the bundle it receives.
    // Not sim state; deterministic for the same peers and the same messages in the same order.
    class Host {
    public:
        explicit Host(TurnScheduler scheduler = TurnScheduler{}) : m_scheduler(scheduler) {}

        // Registers the peer `peer` of `transport` as the player of `hand`, or as a peer that only receives
        // the turns with sim::kNoHand. Peer ids are unique across all transports. `transport` must outlive
        // the host.
        void addPeer(net::Transport& transport, net::PeerId peer, std::uint8_t hand);

        // Takes everything that arrived at the peers' transports and passes it to receive(); bytes that do
        // not decode and bytes from an unregistered peer are dropped.
        void poll();

        // An Intent from a player peer goes to the scheduler under that peer's hand. Dropped: anything from
        // an unregistered or a receive-only peer, a terrain edit (a local tool outside matches), and every
        // message kind a peer does not send to the host.
        void receive(net::PeerId peer, const net::Message& message);

        // The match's AI controllers (docs/design/multiplayer.md: an AI is a player of the host); replaces
        // the ones set before.
        void setControllers(std::vector<ai::Assignment> controllers);
        // Runs the controllers on `world` as it is now, each command going to submitController(); call it
        // after each tick, and once before the first tick of a new match.
        void runControllers(const sim::World& world);
        // The save container's parts of the controllers as they are now; empty for none.
        [[nodiscard]] std::vector<content::SavedController> savedControllers() const;
        // A controller's command goes to the scheduler under the controller's hand, like a peer's intent with
        // no client number. A terrain edit is dropped, as from a peer.
        void submitController(const sim::IssuedCommand& issued);

        // TurnScheduler::sealThrough(nextKey), each sealed turn sent to every peer as a TurnBundle whose
        // acks carry the client numbers of that peer's hand only. Returns the sealed turns.
        std::vector<SealedTurn> seal(std::uint64_t nextKey);

        [[nodiscard]] TurnScheduler& scheduler() noexcept { return m_scheduler; }
        // The messages and intents dropped so far.
        [[nodiscard]] std::size_t dropped() const noexcept { return m_dropped; }

    private:
        struct Peer {
            net::Transport* transport;
            net::PeerId id;
            std::uint8_t hand;
        };

        [[nodiscard]] const Peer* findPeer(const net::Transport* transport, net::PeerId id) const noexcept;

        TurnScheduler m_scheduler;
        std::vector<Peer> m_peers; // in registration order, which is the order turns are sent in
        ControllerSet m_controllers;
        std::size_t m_dropped = 0;
    };

}
