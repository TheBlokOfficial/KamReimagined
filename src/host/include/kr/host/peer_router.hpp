#pragma once

#include <kr/host/host.hpp>
#include <kr/host/input_delay.hpp>
#include <kr/host/lobby_room.hpp>
#include <kr/host/map_sender.hpp>
#include <kr/host/match_starter.hpp>
#include <kr/net/message.hpp>
#include <kr/net/transport.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kr::core {
    class Logger;
}

namespace kr::host {

    // Time in milliseconds for a new connection during a match to send Rejoin.
    inline constexpr std::uint64_t kRejoinAnswerMs = 8000;

    // Text from a peer as a log value: in quotes, `"` and `\` escaped, control bytes as \xNN, so it stays
    // on its line and cannot pass for another field.
    [[nodiscard]] std::string logValue(std::string_view text);

    // Which column of the dispatch table the router follows: the lobby; a start, from the room's Start until
    // MatchBegin; the match, from MatchBegin until the room reopens.
    enum class RouterPhase : std::uint8_t { Lobby, Start, Match };

    // Selects PeerRouter::endMatch's variant that keeps the handed-over peers in the room.
    struct KeepPeers {};

    // A peer that left an endpoint of the router.
    struct PeerLoss {
        net::PeerId peer = 0;
        net::DisconnectReason reason = net::DisconnectReason::Closed;
        // False when no room member was removed, for example when it held the slot for return.
        bool removedFromRoom = false;
    };

    // In network wiring the only reader of the endpoints it holds, through the lobby, the start and the
    // match: it polls each once per call and routes every entry, peer events included, so no other reader
    // may poll these endpoints (not the room's poll(), not Host::poll(); a networked session reads only its
    // own loopback, with Host::poll(endpoint)). A message counts only from a peer that registered through the
    // same endpoint. Deterministic for the same entries, clock readings and calls in the same order.
    //
    // Lobby: Connected registers the peer in the room, Disconnected removes it, lobby messages go to
    // LobbyRoom::receive. After routing it disconnects, with its reason, every peer the room dropped (a
    // refused join, a kick, a ban, a peer still without a slot at Start, with GameInProgress); a peer that
    // connects banned is refused the same way. A peer that holds no slot 60 s after it connected is
    // disconnected too, the owner excepted. Each remote peer's round-trip time is sampled into an RttHistory,
    // which chooses D at Start (inputDelay over the humans' highest RTT).
    //
    // Start (the room started): a MatchStarter waits for every human of the MatchStart but the local one and
    // takes their MatchLoaded and StartFailed; the loss of one of them aborts the start, any other loss only
    // removes the peer from the room. An abort sends StartAborted, removes the lost peer from the room and
    // reopens the room, back to Lobby. Once every remote human loaded, MatchBegin goes out and they are
    // handed over, paced, to the match's Host (Match), a stand-in excepted. Lobby messages are dropped.
    //
    // Match: the RTT sampling goes on 2 s after MatchBegin, for the D the match adjusts (matchRttMs()).
    // Intent, TickDone and StateHash of a handed-over peer go to Host::receive; its VoteReturn is a yes vote
    // (Host::castReturnVote), and each poll() ends by failing an expired vote and sending the vote's new
    // states, which a passed vote only logs. TimedOut holds its slot for
    // return. Other disconnects and Drop take it out of the turn gate and remove it from the room.
    // A new connection can present its key to rebind a match slot. Plain joiners get GameInProgress.
    class PeerRouter {
    public:
        // `room` must outlive the router; the router sets the room's delay source and, with a `local`
        // player, refuses its Promote (the match runs on the host, whose player has to stay the owner), and
        // undoes both when destroyed. `local` is the host's own player, whose session loads the start itself
        // and registers it at the match's Host; none where every player is remote (a server), whose owner
        // may promote another human. In Match, when the room hands its ownership on because the owner left,
        // the match's Host follows it (Host::setOwner). `entropy` gives the room its
        // entropy when an aborted start reopens it; without one, the clock reading of that poll() is used.
        // `log` receives refused joins (`event=join_refused`) and rejoin progress errors if supplied and
        // must outlive the router.
        explicit PeerRouter(LobbyRoom& room, std::optional<net::PeerId> local = std::nullopt,
                            std::function<std::uint64_t()> entropy = {}, core::Logger* log = nullptr);
        ~PeerRouter();
        PeerRouter(const PeerRouter&) = delete;
        PeerRouter& operator=(const PeerRouter&) = delete;

        // Lets the peers fetch the room's map from `source` while in Lobby (MapSender).
        // LobbyState::mapsOffered is set, and cleared while the room's map is one `source` lacks or holds
        // with other content. Without this call every MapFetch is refused. A transfer ends with its peer's
        // link, with a change of the room's map, at the room's Start and after net::kMapStallMs without an
        // acknowledgement.
        void offerMapDownloads(MapSender::Source source);

        // Registers an endpoint the router now reads alone; `transport` must outlive the router and the room.
        void addEndpoint(net::Transport& transport);

        // Registers an endpoint of a peer on this machine that the room already holds (LobbyRoom::addPeer),
        // a loopback end that never reports Connected: its messages are routed like a remote peer's.
        // `transport` must outlive the router and the room.
        void addLocal(net::Transport& transport, net::PeerId peer);

        // addLocal() of a peer that only stands in for a player, to try the lobby by hand (the developer's
        // test guest): it gets the snapshot and its MatchLoaded counts like a remote human's, but the match
        // never takes it over, so its hand idles, no turn is sent to it, the host neither waits for its
        // TickDone nor counts it as a human (pause and speed stay allowed), and its messages in the match are
        // dropped.
        void addStandIn(net::Transport& transport, net::PeerId peer);

        // Polls each endpoint once, in registration order, and routes every entry. `nowMs` is the caller's
        // clock reading in milliseconds, never decreasing: it times the pending-peer limit and the RTT
        // samples.
        void poll(std::uint64_t nowMs);

        // In Start, once the host's own player loaded the start and `host` was built for the match (with the
        // MatchStart's D and speed): sends `snapshot` to every remote human (MatchStarter::sendSnapshot), and
        // when they all loaded, sends MatchBegin and hands them over to `host`; with no remote human that
        // happens at once. The caller seals the turns 0..D-1 only once phase() is Match. `host` must outlive
        // the Match phase, which lasts until the room reopens. False, doing nothing, outside Start or when
        // called twice for one start.
        bool startMatch(Host& host, net::MatchSnapshot snapshot);

        // In Start, the host's own load failed: aborts the start with PeerFailed and `failure`, the local
        // player's row at fault (row 0 without a local player), as a peer's StartFailed would. Nothing
        // outside Start.
        void abortStart(net::StartFailedReason failure);

        // In Match, the host's own player left the match: disconnects every handed-over peer with Closed
        // and removes it from the room, so no guest waits on for turns that will never come and none is
        // seated in the reopened room. A stand-in stays. From here on nothing reaches the match's Host, which
        // may be destroyed; the caller then reopens the room (LobbyRoom::reopen), and the next poll() returns
        // to Lobby. Nothing outside Match.
        void endMatch();

        // In Match, the match ends into the lobby with its peers kept: every Connected handed-over peer gets
        // `notice` and stays a member of the room, seated and linked; a handed-over peer that is Away is
        // disconnected with Closed and removed from the room, which empties its row. Nothing is handed to
        // the match's Host from here on, as with endMatch(). The caller then reopens the room
        // (LobbyRoom::reopen), which unreadies the guests and keeps the owner, and the next poll() returns
        // to Lobby. Nothing outside Match.
        void endMatch(KeepPeers, const net::ReturnToLobby& notice = {});

        // In Match, the host's player drops a handed-over peer that stalls the match: disconnects it with
        // Kicked, removes it from the room and unhooks it from the match's Host (Host::peerLost), so the
        // turn gate no longer waits for it and its hand leaves like a disconnected one's; the outcome of the
        // hand comes from the simulation alone. The transport's later Disconnected for it changes nothing
        // more. False, doing nothing, outside Match, for a peer that was not handed over or is already Left.
        bool dropPeer(net::PeerId peer);

        [[nodiscard]] RouterPhase phase() const noexcept { return m_phase; }

        // In Match, the highest round-trip time in milliseconds of the handed-over peers still in the match
        // (RttHistory::maxRttMs), for Host::adjustDelay(); 0 outside Match or with none left.
        [[nodiscard]] std::uint32_t matchRttMs() const;

        // Takes the peers lost since the last call, in the order their endpoints reported them.
        [[nodiscard]] std::vector<PeerLoss> takeLost();

        // Takes the starts aborted since the last call, in order.
        [[nodiscard]] std::vector<StartAbort> takeAborts();

        // Takes this match's statuses for the local player, in wire order. A dedicated server queues none.
        [[nodiscard]] std::vector<net::PeerStatus> takeStatus();

        // Takes the return vote's states since the last call, in order, for the local player or, on a
        // dedicated server, for the server to act on a passed vote; they went to the Connected handed-over
        // peers as VoteState already.
        [[nodiscard]] std::vector<net::VoteState> takeVoteStates();

        // In Match, a vote that passed could not be carried out (the save write failed): tells every
        // Connected handed-over peer and the local player that the vote failed, and the match goes on. A
        // passed vote is already cleared, so a new one can start at once. Nothing outside Match.
        void failReturnVote();

        // Takes dedicated-match requests still authorized by the current room owner. The server checks
        // the requested hands against its wait timer before dropping them.
        [[nodiscard]] std::vector<net::DropRequest> takeDropRequests();

    private:
        struct Member {
            net::Transport* transport;
            net::PeerId id;
            std::uint64_t connectedMs = 0;
            bool closing = false; // a disconnect was already issued for it
            bool awaitingRejoin = false;
        };

        struct MatchSlot {
            std::uint64_t key;
            net::Transport* transport;
            net::PeerId peer;
            std::uint8_t hand;
        };

        struct OwnerDrop {
            net::PeerId sender;
            net::DropRequest request;
        };

        void route(net::Transport& transport, const net::Received& received);
        void routeData(net::PeerId from, const net::Message& message);
        // Handles the map download messages of the lobby. True when `message` was one.
        [[nodiscard]] bool routeMapMessage(net::PeerId from, const net::Message& message);
        void rejoin(Member& member, const net::Rejoin& request);
        void announceStatus(std::uint8_t hand, net::PeerPresence presence, bool dropped = false);
        void syncOwner();
        // Fails an expired return vote, then sends the Host's queued vote states to Connected peers, keeps
        // them for the local player and logs a passed vote. In Match only.
        void flushVoteStates();
        // Sends `state` to the Connected handed-over peers and keeps it for takeVoteStates().
        void announceVote(const net::VoteState& state);
        // Handles a link loss. True when the room removed the peer.
        bool lose(net::PeerId peer, net::DisconnectReason reason);
        [[nodiscard]] Member* findMember(net::PeerId id);
        void forgetMember(net::PeerId peer);
        void enterStart();
        void enterMatch();
        // Ends an aborted start: removes `lost` from the room, reopens it and returns to Lobby. True when the
        // room removed `lost`.
        bool finishAbort(std::optional<net::PeerId> lost);
        void enterLobby();

        LobbyRoom& m_room;
        std::optional<net::PeerId> m_local;
        std::function<std::uint64_t()> m_entropy;
        core::Logger* m_log;
        std::uint64_t m_nowMs = 0;
        std::uint64_t m_matchSinceMs = 0; // the clock reading at which the router entered Match
        RouterPhase m_phase = RouterPhase::Lobby;
        std::vector<net::Transport*> m_endpoints;
        std::vector<Member> m_members; // live links in registration order, including pending joiners
        std::vector<PeerLoss> m_lost;
        std::vector<StartAbort> m_aborts;
        std::vector<net::PeerStatus> m_status;
        std::vector<net::VoteState> m_votes;
        std::vector<OwnerDrop> m_dropRequests;
        RttHistory m_rtt;
        std::optional<MapSender> m_maps;       // with offerMapDownloads() only
        std::optional<MatchStarter> m_starter; // in Start only
        Host* m_host = nullptr;                // from startMatch() until the router returns to Lobby
        std::vector<MatchSlot> m_matchSlots;   // handed-over slots, including Left until endMatch()
        std::vector<net::PeerId> m_standIns;   // addStandIn()'s peers, never handed over
    };

}
