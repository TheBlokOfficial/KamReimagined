#include <kr/host/match_starter.hpp>
#include <kr/net/enet_transport.hpp>

#include <algorithm>
#include <utility>
#include <variant>

namespace kr::host {

    MatchStarter::MatchStarter(std::uint32_t startId, std::vector<StartPeer> peers) : m_startId(startId) {
        for (const StartPeer& peer : peers) {
            m_peers.push_back({.peer = peer, .loaded = false, .lost = false});
        }
    }

    bool MatchStarter::sendSnapshot(net::MatchSnapshot snapshot) {
        if (m_snapshotSent || m_begun || m_aborted) {
            return false;
        }
        snapshot.startId = m_startId;
        if (snapshot.world.size() > net::kMaxSnapshotBytes) {
            return false;
        }
        const std::vector<std::byte> bytes = net::encodeMessage(snapshot);
        if (bytes.size() > net::kMaxPacketBytes) {
            return false;
        }
        for (const Waiting& waiting : m_peers) {
            if (!waiting.peer.transport->send(waiting.peer.peer, bytes, net::Lane::Bulk)) {
                return false;
            }
        }
        m_snapshotSent = true;
        beginWhenLoaded();
        return true;
    }

    void MatchStarter::receive(net::PeerId peer, const net::Message& message) {
        Waiting* waiting = find(peer);
        if (waiting == nullptr || m_begun || m_aborted) {
            return;
        }
        if (const auto* loaded = std::get_if<net::MatchLoaded>(&message);
            loaded != nullptr && loaded->startId == m_startId) {
            waiting->loaded = true;
            beginWhenLoaded();
        } else if (const auto* failed = std::get_if<net::StartFailed>(&message);
                   failed != nullptr && failed->startId == m_startId) {
            abort(peer, {.row = waiting->peer.row,
                         .reason = net::StartAbortedReason::PeerFailed,
                         .failure = failed->reason});
        }
    }

    bool MatchStarter::peerLost(net::PeerId peer) {
        Waiting* waiting = find(peer);
        if (waiting == nullptr || m_begun || m_aborted) {
            return false;
        }
        waiting->lost = true;
        abort(peer, {.row = waiting->peer.row,
                     .reason = net::StartAbortedReason::PeerLost,
                     .failure = net::StartFailedReason::Other});
        return true;
    }

    void MatchStarter::abort(net::PeerId peer, const net::StartAborted& message) {
        if (m_begun || m_aborted) {
            return;
        }
        m_aborted = StartAbort{.peer = peer, .message = message};
        sendToAll(message, net::Lane::Control);
    }

    bool MatchStarter::waitsFor(net::PeerId peer) const noexcept {
        return std::ranges::any_of(m_peers,
                                   [peer](const Waiting& waiting) { return waiting.peer.peer == peer; });
    }

    MatchStarter::Waiting* MatchStarter::find(net::PeerId peer) noexcept {
        const auto found = std::ranges::find_if(
            m_peers, [peer](const Waiting& waiting) { return waiting.peer.peer == peer; });
        return found == m_peers.end() ? nullptr : &*found;
    }

    void MatchStarter::beginWhenLoaded() {
        if (!m_snapshotSent || !std::ranges::all_of(m_peers, &Waiting::loaded)) {
            return;
        }
        m_begun = true;
        // MatchBegin shares the control lane with the turns, so it reaches each peer before the first live
        // turn as long as the host hands the peers over and seals only after this.
        sendToAll(net::MatchBegin{}, net::Lane::Control);
    }

    void MatchStarter::sendToAll(const net::Message& message, net::Lane lane) const {
        const std::vector<std::byte> bytes = net::encodeMessage(message);
        for (const Waiting& waiting : m_peers) {
            if (!waiting.lost) {
                static_cast<void>(waiting.peer.transport->send(waiting.peer.peer, bytes, lane));
            }
        }
    }

}
