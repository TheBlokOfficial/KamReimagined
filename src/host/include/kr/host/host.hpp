#pragma once

#include <kr/host/controller_set.hpp>
#include <kr/host/turn_scheduler.hpp>
#include <kr/net/message.hpp>
#include <kr/net/transport.hpp>
#include <kr/sim/world.hpp>

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace kr::host {

    // Why the match is paused; any set source pauses it. Key: the player's pause key. Hold: the stop after
    // the local hand's mission result. Results: the results page opened from the match.
    enum class PauseSource : std::uint8_t { Key, Hold, Results, Count };

    // The game speed of x1, in tenths of a multiplier.
    inline constexpr int kNormalSpeed = 10;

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

        // seal() even while held, the hold kept: a save made during a pause still seals the intents in
        // flight, and the sealed turns are the ones seal() would give unheld.
        std::vector<SealedTurn> sealNow(std::uint64_t nextKey);

        // The room owner, the only peer whose pause and speed requests are accepted; solo: the player's
        // peer. Until set, every request to pause or to change the speed is refused.
        void setOwner(net::PeerId peer) noexcept { m_owner = peer; }

        // Sets (`on`) or clears the pause of `source`; the scheduler is held while any source is set, so no
        // turn is sealed and whoever ticks the world must not tick it. Clearing is never refused. Setting is
        // refused unless `peer` is the owner and the gate holds on `world`: for Key and Results at most one
        // undefeated human peer (Remake pauses a multiplayer game only then); for Hold, the stop after the
        // local result, exactly one registered human peer. True when the source is now as asked.
        bool requestPause(net::PeerId peer, PauseSource source, bool on, const sim::World& world);
        // Sets the game speed to `tenths` of a multiplier (10 = x1), any positive value. Refused unless
        // `peer` is the owner and at most one human peer is undefeated on `world`. Remake also forces the
        // speed back to x1 when a second undefeated human makes the gate close; that needs a second human,
        // which no match has before remote peers exist. True when the speed is now `tenths`.
        bool requestSpeed(net::PeerId peer, int tenths, const sim::World& world);
        // The game speed in tenths of a multiplier, kNormalSpeed until changed. It only decides how fast real
        // time turns into ticks; the world never sees it.
        [[nodiscard]] int speed() const noexcept { return m_speed; }
        [[nodiscard]] bool paused() const noexcept { return m_pauses.any(); }
        [[nodiscard]] bool paused(PauseSource source) const noexcept {
            return m_pauses.test(static_cast<std::size_t>(source));
        }

        [[nodiscard]] TurnScheduler& scheduler() noexcept { return m_scheduler; }
        [[nodiscard]] const TurnScheduler& scheduler() const noexcept { return m_scheduler; }
        // True when more than one registered peer plays a hand: the match is a multiplayer one, in which a
        // hold is refused.
        [[nodiscard]] bool multiplayer() const noexcept { return humanCount(nullptr) > 1; }
        // The messages and intents dropped so far.
        [[nodiscard]] std::size_t dropped() const noexcept { return m_dropped; }

    private:
        struct Peer {
            net::Transport* transport;
            net::PeerId id;
            std::uint8_t hand;
        };

        [[nodiscard]] const Peer* findPeer(const net::Transport* transport, net::PeerId id) const noexcept;
        // The peers that play a hand; with `world`, only those whose hand still plays on it.
        [[nodiscard]] std::size_t humanCount(const sim::World* world) const noexcept;

        TurnScheduler m_scheduler;
        std::vector<Peer> m_peers; // in registration order, which is the order turns are sent in
        ControllerSet m_controllers;
        std::size_t m_dropped = 0;
        std::optional<net::PeerId> m_owner;
        std::bitset<static_cast<std::size_t>(PauseSource::Count)> m_pauses;
        int m_speed = kNormalSpeed;
    };

}
