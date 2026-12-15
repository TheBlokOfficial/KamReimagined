#pragma once

#include <kr/host/lobby_room.hpp>
#include <kr/net/loopback.hpp>
#include <kr/net/message.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>

namespace kr::game {

    // A second human in the lobby for developer mode, so the lobby features that need another player (the
    // player menu's kick and mute, the map download bar) can be tried by hand. An ordinary peer of the room
    // over its own loopback pair: it joins as "Guest", marks itself ready once a map is chosen, and answers
    // every chat line another peer posts with one "Echo: <text>" line (never to its own lines, so no loop).
    // It never plays the match and sends no intent: a start snapshot is answered at once with MatchLoaded, so
    // the host's start goes on, and the guest's hand idles. It only stands in for a player
    // (PeerRouter::addStandIn), so the match neither waits for it nor counts it as a human. Not sim state.
    //
    // So that the map download can be tried by hand, the guest lacks each map it has not "downloaded" earlier
    // in its life (one lobby session): it reports the map missing (786432 bytes), waits 90 frames, sends 3072
    // bytes of progress per frame and readies only when the download ends. A map it already holds is instant.
    class DevGuest {
    public:
        // The room's id for the guest's pair and the guest's own peer id; unique across the room's transports
        // (the local owner is peer 1).
        static constexpr net::PeerId kGuestPeer = 2;

        // Registers the guest's end of a new loopback pair at `room` as `kGuestPeer` (the room's end of the
        // pair is `roomPeer`) and sends its join. `room` must outlive the guest's use, and the guest must
        // outlive the room's polling of its transport.
        DevGuest(host::LobbyRoom& room, net::PeerId roomPeer);
        DevGuest(const DevGuest&) = delete;
        DevGuest& operator=(const DevGuest&) = delete;

        // Reads what the room sent and answers. `roomState` is the room's own state: a kicked peer is told
        // nothing, so the guest sees that it was removed by its row vanishing from it; from then on it sends
        // nothing. Call before the room polls, so its answers are handled the same frame.
        void step(const net::LobbyState& roomState);

        // The room's end of the guest's pair, for a host::PeerRouter that reads it (PeerRouter::addStandIn).
        [[nodiscard]] net::Transport& roomEnd() noexcept { return *m_link.first; }

        // True once the room has removed the guest (kick or ban); the shell opens no new guest until the
        // lobby is reopened.
        [[nodiscard]] bool gone() const noexcept { return m_gone; }

    private:
        enum class Phase : std::uint8_t { Holds, Report, Waiting, Downloading };

        void send(const net::Message& message);

        net::LoopbackPair m_link; // first: the room's end, second: the guest's
        net::PeerId m_roomPeer;
        net::LobbyState m_state;                     // the last state received
        std::optional<std::size_t> m_row;            // the guest's row in m_state
        std::optional<std::uint32_t> m_readyAskedAt; // the state version the last ready request answered
        std::set<std::string> m_held;                // the maps the guest has "downloaded"
        std::string m_mapKey;                        // the map the phase below is about
        Phase m_phase = Phase::Holds;
        std::uint32_t m_done = 0; // bytes of m_mapKey "received"
        int m_waited = 0;         // frames spent in Waiting
        bool m_seated = false;    // the room's state has listed the guest
        bool m_gone = false;
    };

}
