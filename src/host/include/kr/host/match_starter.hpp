#pragma once

#include <kr/net/message.hpp>
#include <kr/net/transport.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace kr::host {

    // A remote human the host waits for at a start: the peer, the endpoint it came through and its lobby
    // row.
    struct StartPeer {
        net::Transport* transport = nullptr;
        net::PeerId peer = 0;
        std::uint8_t row = 0;
    };

    // A start that was abandoned: the peer at fault and what every remote human was sent.
    struct StartAbort {
        net::PeerId peer = 0;
        net::StartAborted message;
    };

    // The host's side of one start of a network match, from MatchStart to MatchBegin: it sends the start
    // snapshot to every remote human on the bulk lane, counts each one's MatchLoaded, and once the snapshot
    // went out and every one has loaded sends MatchBegin to all of them. A StartFailed or a lost peer aborts
    // the start: StartAborted goes to every remote human but a lost one. Replies of another start id, from a
    // peer it does not wait for, and anything after the start began or aborted are dropped; a repeated
    // MatchLoaded counts once. It sends but reads no endpoint: its owner routes the replies to it. Not sim
    // state; deterministic for the same calls in the same order.
    class MatchStarter {
    public:
        // `peers` are the remote humans of the start `startId`, in row order; each transport must outlive
        // the starter. With none, the start begins as soon as the snapshot is sent.
        MatchStarter(std::uint32_t startId, std::vector<StartPeer> peers);

        // Sends `snapshot`, its startId set to this start's, to every remote human on the bulk lane, and
        // MatchBegin right after when nobody is left to wait for. False for an oversized snapshot, if the
        // start is no longer waiting for a snapshot, or if a transport refuses the send. The caller aborts a
        // failed start because some peers may already have the snapshot.
        bool sendSnapshot(net::MatchSnapshot snapshot);

        // A message from `peer`: a MatchLoaded or a StartFailed of this start from a peer it waits for
        // counts; the StartFailed aborts with PeerFailed and the peer's reason. Anything else is dropped.
        void receive(net::PeerId peer, const net::Message& message);

        // `peer` was lost: when the starter waits for it and the start has neither begun nor aborted, the
        // start aborts with PeerLost, nothing being sent to `peer`, and the call returns true.
        bool peerLost(net::PeerId peer);

        // Abandons the start for `message`, `peer` being at fault (the host's own player when its own load
        // failed), and sends `message` to every remote human but a lost one. Nothing once begun or aborted.
        void abort(net::PeerId peer, const net::StartAborted& message);

        // True when `peer` is one of the remote humans of this start.
        [[nodiscard]] bool waitsFor(net::PeerId peer) const noexcept;
        [[nodiscard]] std::uint32_t startId() const noexcept { return m_startId; }
        // True once MatchBegin was sent.
        [[nodiscard]] bool begun() const noexcept { return m_begun; }
        // The abort; none while the start runs or once it began.
        [[nodiscard]] const std::optional<StartAbort>& aborted() const noexcept { return m_aborted; }

    private:
        struct Waiting {
            StartPeer peer;
            bool loaded = false;
            bool lost = false;
        };

        [[nodiscard]] Waiting* find(net::PeerId peer) noexcept;
        void beginWhenLoaded();
        void sendToAll(const net::Message& message, net::Lane lane) const;

        std::uint32_t m_startId;
        std::vector<Waiting> m_peers; // in row order
        bool m_snapshotSent = false;
        bool m_begun = false;
        std::optional<StartAbort> m_aborted;
    };

}
