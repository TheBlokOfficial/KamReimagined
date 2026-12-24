#pragma once

#include <kr/host/controller_set.hpp>
#include <kr/host/return_vote.hpp>
#include <kr/host/turn_scheduler.hpp>
#include <kr/net/message.hpp>
#include <kr/net/transport.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <span>
#include <vector>

namespace kr::host {

    class TurnInbox;

    // Why the match is paused; any set source pauses it. Key: the player's pause key. Hold: the stop after
    // the local hand's mission result. Results: the results page opened from the match. Question: the
    // player is being asked whether to close the program.
    enum class PauseSource : std::uint8_t { Key, Hold, Results, Question, Count };

    // A match slot with a live link, held for a returning player, or permanently vacated.
    enum class SlotState : std::uint8_t { Connected, Away, Left };

    // The game speed of x1, in tenths of a multiplier.
    inline constexpr int kNormalSpeed = 10;

    // Whether `command` is one no player or controller may send, so the host drops it when one does: only
    // the host reports a hand as left (HandLeft), when it loses that hand's peer, or as absent (HandAbsent),
    // when a saved match starts without that hand's player. A Surrender is not: a player sends it for his own
    // hand.
    [[nodiscard]] bool isHostOnly(const sim::Command& command) noexcept;

    // A registered peer the host lost in the match, as Host::peerLost() reported it.
    struct LostPeer {
        net::PeerId peer = 0;
        std::uint8_t hand = sim::kNoHand; // the hand it played; sim::kNoHand for a peer that only watched
    };

    // The match's authority over commands (ADR-0041): takes the peers' intents, stamps each with the hand of
    // the peer that sent it, never one from the message, and sends every sealed turn to connected peers. It
    // owns no world: whoever ticks the world calls seal() before each tick, then ticks only while mayRun()
    // holds, and enqueues the bundle it receives. Not sim state; deterministic for the same peers and the
    // same messages in the same order.
    class Host {
    public:
        explicit Host(TurnScheduler scheduler = TurnScheduler{}) : m_scheduler(scheduler) {}

        // Registers the peer `peer` of `transport` as the player of `hand`, or as a peer that only receives
        // the turns with sim::kNoHand. A `paced` peer reports TickDone after each of its ticks and the host
        // runs no further than D ticks ahead of it (mayRun()); the caller decides it, because only it knows
        // which peers are remote: the host's own player beside it is never paced. Peer ids are unique across
        // all transports. `transport` must outlive the host. `ticksDone` is the starting world tick count.
        void addPeer(net::Transport& transport, net::PeerId peer, std::uint8_t hand, bool paced = false,
                     std::uint64_t ticksDone = 0);

        // Takes everything that arrived at the peers' transports and passes it to receive(); entries that
        // are not data, bytes that do not decode and bytes from an unregistered peer are dropped.
        void poll();
        // poll() of the one transport `endpoint` only, for wiring where another reader owns the other
        // transports the peers came through and feeds the host through receive() and peerLost().
        void poll(net::Transport& endpoint);

        // An Intent from a player peer goes to the scheduler under that peer's hand; a TickDone from a paced
        // peer raises the ticks it reported, never lowers them; a StateHash from a paced peer is compared
        // with the host's own hash of that tick, or kept until recordHash() gives it (never more than
        // kMaxPendingHashes, oldest dropped) and ignored when the tick is older than the ring. Dropped:
        // anything from a peer without a connected slot, an Intent from a receive-only peer, a TickDone from
        // a peer that is not paced, a HandLeft or HandAbsent (the host's own) and every message kind a peer
        // does not send to the host.
        void receive(net::PeerId peer, const net::Message& message);

        // True when the tick that `tickCount` (the world's tickCount() now) starts may run: every paced peer
        // that is not lost reported at least tickCount - D ticks done, D being the scheduler's delay. Always
        // true while tickCount <= D and without paced peers (solo). Call it after seal(), never before: a
        // gated host still seals the turns its peers wait for.
        [[nodiscard]] bool mayRun(std::uint64_t tickCount) const noexcept;

        // The hands to show on the wait overlay: Away slots and Connected peers behind the turn gate, in
        // registration order.
        [[nodiscard]] std::vector<LostPeer> waitedPeers(std::uint64_t tickCount) const;

        // Remembers the given wait list and sends it to Connected peers (net::Waiting); empty ends the wait.
        // Each hand must be below sim::kMaxPlayers. Not simulation state.
        void announceWaiting(std::span<const std::uint8_t> hands);

        // Returns the state of a human slot, or Left if the hand was never registered. Not simulation state.
        [[nodiscard]] SlotState slotState(std::uint8_t hand) const noexcept;

        // Holds a Connected human slot for return, keeping its peer id and place in the gate. Returns false
        // for an unknown peer, an observer, or a slot already Away or Left.
        bool markAway(net::PeerId peer);

        // Moves a Connected or Away human slot to a fresh peer id on the same transport, raising its progress
        // to at least nextKey. Returns the highest intent number received for the slot (kNoSeq before any).
        // Returns nullopt without changing the slot for an invalid peer or a key outside the kept interval.
        [[nodiscard]] std::optional<std::uint32_t> rebind(net::PeerId oldPeer, net::PeerId newPeer,
                                                          std::uint64_t nextKey);
        // After a successful rebind, send the acceptance on the wire, then call this with the new peer id
        // and the same nextKey before processing more reports or sealing turns. Sends the kept turns at or
        // above nextKey, the wait list, speed and any desync notice. An unconnected peer gets nothing.
        void resend(net::PeerId peer, std::uint64_t nextKey) const;
        // The lowest kept turn key, or the scheduler's first open key when there are no kept turns.
        [[nodiscard]] std::uint64_t ringLowKey() const noexcept;

        // The peer `peer` left the match: it leaves the pacing, its later messages are dropped and no turn
        // is sent to it any more. A player peer's hand is not defeated (the network never decides an
        // outcome): a sim::HandLeft{hand} with sim::kNoHand goes to the scheduler, so it is sealed into the
        // next turn and every peer still in the match reports the departure in the same tick. The hand keeps
        // its outcome, houses and units, without orders. From this call on the peer no longer counts as a
        // human for the pause and speed gates, so a single remaining human opens them. Reported once through
        // takeLostPeers(); false, with nothing reported or sealed, for an unregistered or already lost peer.
        bool peerLost(net::PeerId peer);
        // Takes the peers lost since the last call, in the order peerLost() was called.
        [[nodiscard]] std::vector<LostPeer> takeLostPeers();

        // The match's AI controllers (docs/design/multiplayer.md: an AI is a player of the host); replaces
        // the ones set before.
        void setControllers(std::vector<ai::Assignment> controllers);
        // Runs the controllers on `world` as it is now, each command going to submitController(); call it
        // after each tick, and once before the first tick of a new match.
        void runControllers(const sim::World& world);
        // The save container's parts of the controllers as they are now; empty for none.
        [[nodiscard]] std::vector<content::SavedController> savedControllers() const;
        // A controller's command goes to the scheduler under the controller's hand, like a peer's intent with
        // no client number. A HandLeft and a HandAbsent are dropped, as from a peer.
        void submitController(const sim::IssuedCommand& issued);

        // TurnScheduler::sealThrough(nextKey), each sealed turn sent to Connected peers as a TurnBundle
        // whose acks carry the client numbers of that peer's hand only. Returns the sealed turns.
        std::vector<SealedTurn> seal(std::uint64_t nextKey);

        // seal() even while held, the hold kept: a save made during a pause still seals the intents in
        // flight, and the sealed turns are the ones seal() would give unheld.
        std::vector<SealedTurn> sealNow(std::uint64_t nextKey);

        // The room owner, the only peer whose pause and speed requests are accepted; solo: the player's
        // peer. Until set, every request to pause or to change the speed is refused.
        void setOwner(std::optional<net::PeerId> peer) noexcept { m_owner = peer; }

        // Sets (`on`) or clears the pause of `source`; the scheduler is held while any source is set, so no
        // turn is sealed and whoever ticks the world must not tick it. Clearing is never refused. Setting is
        // refused unless `peer` is the owner and the gate holds on `world`: Key has none, so the owner's
        // pause stops the match for every peer (a guest has no Host and cannot pause); Results needs no
        // undefeated human peer in the match besides `peer`, so reading statistics never freezes a player
        // still playing, whether or not `peer` itself still plays; Question has the same gate;
        // Hold, the stop after the local result, needs exactly one human peer still in the match. A lost peer
        // never counts. True when the source is now as asked.
        bool requestPause(net::PeerId peer, PauseSource source, bool on, const sim::World& world);
        // Sets the game speed to `tenths` of a multiplier (10 = x1), 1..255. Refused unless `peer` is the
        // owner, so a guest cannot change it; the host's change holds with any number of humans. A changed
        // speed is sent to every Connected peer (net::GameSpeed), so each paces its loop by it. True
        // when the speed is now `tenths`.
        bool requestSpeed(net::PeerId peer, int tenths);
        // Sets the game speed to `tenths` without the owner and human gates of requestSpeed(), for the
        // speed a match starts at; a value below 1 is ignored.
        void setSpeed(int tenths) noexcept;
        // The game speed in tenths of a multiplier, kNormalSpeed until changed. It only decides how fast real
        // time turns into ticks; the world never sees it.
        [[nodiscard]] int speed() const noexcept { return m_speed; }
        [[nodiscard]] bool paused() const noexcept { return m_pauses.any(); }
        [[nodiscard]] bool paused(PauseSource source) const noexcept {
            return m_pauses.test(static_cast<std::size_t>(source));
        }

        // How many of the host's own hashes recordHash() keeps; a guest hash for an older tick is ignored.
        static constexpr std::size_t kHashRing = 16;

        // Records the state hash of the host's own world at `ticks` (its tickCount() after a tick; strictly
        // rising across calls, else ignored). Guest hashes that arrived earlier for that tick are compared
        // now.
        void recordHash(std::uint64_t ticks, std::uint64_t hash);
        // The mismatches found since the last call, in the order found, each as the notice the host would
        // send: the host's hash, the guest's and the guest's peer id. A peer is reported once per match, so
        // a guest that keeps sending wrong hashes cannot grow the queue or the log.
        [[nodiscard]] std::vector<net::DesyncNotice> takeDesyncs();
        // True when a paced peer is registered, so hashes have someone to be compared with.
        [[nodiscard]] bool hasPacedPeers() const noexcept {
            return std::ranges::any_of(m_peers, [](const Peer& peer) { return peer.paced; });
        }
        // True from the first mismatch on: that mismatch was sent to every Connected peer as a
        // DesyncNotice, and the host seals no turn (seal(), sealNow()) and lets no tick run (mayRun()) any
        // more. Final for the match.
        [[nodiscard]] bool desynced() const noexcept { return m_firstDesync.has_value(); }

        // How many ticks apart whoever ticks the world calls adjustDelay(): every tick count divisible by it,
        // Remake's 4 s at x1.
        static constexpr std::uint64_t kDelayAdjustTicks = 40;

        // Re-evaluates D, the scheduler's delay, the only place a match's D changes once it runs: it becomes
        // adjustedInputDelay() of the D now, speed() and `maxRttMs` (the highest round-trip time of the
        // remote peers still in the match, in milliseconds) over the humans still in the match. Call it
        // every kDelayAdjustTicks ticks, between two ticks, and after every change of speed(). Peers agree
        // without being told: a new D only moves how far ahead later turns are sealed, and every turn
        // carries its key. Nothing when no paced peer was ever registered (solo, a developer stand-in), so
        // such a match keeps the D it was built with. True when D changed.
        bool adjustDelay(std::uint32_t maxRttMs);

        [[nodiscard]] TurnScheduler& scheduler() noexcept { return m_scheduler; }
        [[nodiscard]] const TurnScheduler& scheduler() const noexcept { return m_scheduler; }
        // Seeds the resend history from a save's restored inbox, before any live turns are sealed.
        void restoreTurnHistory(const TurnInbox& inbox);
        // True when more than one registered peer plays a hand, lost ones included: the match is a
        // multiplayer one for good, so the hands' outcomes and departures are still reported after the
        // others left.
        [[nodiscard]] bool multiplayer() const noexcept {
            return std::ranges::count_if(m_peers,
                                         [](const Peer& peer) { return peer.hand != sim::kNoHand; }) > 1;
        }
        // Counts the yes vote of `peer`'s hand to return to the lobby, `nowMs` being the caller's wall clock.
        // The electorate is the human slots that are Connected now; a vote from outside it, a second one or
        // one from an observer is ignored (false). The resulting state is queued for takeVoteStates(). The
        // host's own player votes through this too. Not simulation state.
        bool castReturnVote(net::PeerId peer, std::uint64_t nowMs);
        // Fails a vote past its deadline; call it once per service with the wall clock.
        void updateReturnVote(std::uint64_t nowMs);
        // Takes the vote states queued since the last call, oldest first: every cast, a vote a change of
        // slot state passed (markAway(), rebind(), peerLost()) and an expiry. The caller sends them.
        [[nodiscard]] std::vector<net::VoteState> takeVoteStates();
        // The messages and intents dropped so far.
        [[nodiscard]] std::size_t dropped() const noexcept { return m_dropped; }

    private:
        struct Peer {
            net::Transport* transport;
            net::PeerId id;
            std::uint8_t hand;
            bool paced;
            SlotState state = SlotState::Connected;
            std::uint64_t ticksDone; // the highest TickDone a paced peer reported
            std::uint32_t lastIntentSeq = net::kNoSeq;
            bool desyncReported = false; // a mismatch of this peer is already queued for takeDesyncs()
        };

        [[nodiscard]] const Peer* findPeer(const net::Transport* transport, net::PeerId id) const noexcept;
        [[nodiscard]] Peer* findPeer(net::PeerId id) noexcept;
        static void sendTurn(const Peer& peer, const SealedTurn& turn);
        std::uint64_t pruneTurnRing();
        void pollEndpoint(net::Transport& endpoint);
        // The peers still in the match that play a hand, other than `except`; with `world`, only those whose
        // hand still plays on it.
        [[nodiscard]] std::size_t humanCount(const sim::World* world,
                                             std::optional<net::PeerId> except = std::nullopt) const noexcept;
        // The hands of the human slots that are Connected, the return vote's electorate.
        [[nodiscard]] std::vector<std::uint8_t> voters() const;
        // After a slot changed state: recounts the return vote over the new electorate.
        void recountReturnVote();

        struct OwnHash {
            std::uint64_t ticks;
            std::uint64_t hash;
        };

        // A guest's hash for a tick the host has not recorded yet (the guest ran ahead of the host's world).
        struct PendingHash {
            net::PeerId peer;
            std::uint64_t ticks;
            std::uint64_t hash;
        };
        static constexpr std::size_t kMaxPendingHashes = 64;
        void compareHash(net::PeerId peer, const OwnHash& own, std::uint64_t peerHash);

        TurnScheduler m_scheduler;
        std::deque<OwnHash> m_ownHashes; // oldest first
        std::vector<PendingHash> m_pendingHashes;
        std::vector<net::DesyncNotice> m_desyncs;
        std::optional<net::DesyncNotice> m_firstDesync;
        std::deque<SealedTurn> m_turnRing;
        net::Waiting m_waiting{};
        std::vector<Peer> m_peers;    // in registration order, which is the order turns are sent in
        std::vector<LostPeer> m_lost; // not yet taken
        ControllerSet m_controllers;
        std::size_t m_dropped = 0;
        ReturnVote m_returnVote;
        std::vector<net::VoteState> m_voteStates; // not yet taken
        std::optional<net::PeerId> m_owner;
        std::bitset<static_cast<std::size_t>(PauseSource::Count)> m_pauses;
        int m_speed = kNormalSpeed;
    };

}
