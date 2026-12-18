#include <kr/host/peer_router.hpp>
#include <kr/net/message.hpp>

#include <algorithm>
#include <cstddef>
#include <span>
#include <utility>
#include <variant>

namespace kr::host {

    namespace {

        constexpr std::uint64_t kPendingLimitMs = 60000;
        constexpr std::uint64_t kMatchRttWarmupMs = 2000;

        std::uint32_t disconnectData(net::DisconnectReason reason) {
            return net::packDisconnectData(reason, net::kProtocolVersion);
        }

        // The lobby row of `peer`'s Human slot; 0 when it holds none.
        std::uint8_t rowOf(const net::LobbyState& state, net::PeerId peer) {
            for (std::size_t row = 0; row < state.slots.size(); ++row) {
                if (state.slots[row].kind == net::LobbySlotKind::Human && state.slots[row].peer == peer) {
                    return static_cast<std::uint8_t>(row);
                }
            }
            return 0;
        }

    }

    PeerRouter::PeerRouter(LobbyRoom& room, std::optional<net::PeerId> local,
                           std::function<std::uint64_t()> entropy)
        : m_room(room), m_local(local), m_entropy(std::move(entropy)) {
        m_room.setDelaySource([this](int speedTenths, std::span<const net::PeerId> humans) {
            return inputDelay(speedTenths, m_rtt.maxRttMs(humans), humans.size());
        });
        // A match runs on the machine of the room's host, so a host's own player has to stay the owner; a
        // server runs every player's match alike, so its owner may hand the room on.
        m_room.setPromoteAllowed(!m_local.has_value());
    }

    PeerRouter::~PeerRouter() {
        m_room.setDelaySource({});
        m_room.setPromoteAllowed(true);
    }

    void PeerRouter::addEndpoint(net::Transport& transport) {
        m_endpoints.push_back(&transport);
    }

    void PeerRouter::addLocal(net::Transport& transport, net::PeerId peer) {
        m_endpoints.push_back(&transport);
        m_members.push_back({.transport = &transport, .id = peer, .connectedMs = m_nowMs});
    }

    void PeerRouter::addStandIn(net::Transport& transport, net::PeerId peer) {
        addLocal(transport, peer);
        m_standIns.push_back(peer);
    }

    void PeerRouter::poll(std::uint64_t nowMs) {
        m_nowMs = nowMs;
        if (m_phase != RouterPhase::Lobby && !m_room.started()) {
            enterLobby();
        }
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
        // Not during a start, nor in the match's first moments: the frames the host's own loading blocked
        // read as latency, and the transport's mean takes a moment to forget them; meanwhile the lobby's
        // samples stand.
        if (m_phase == RouterPhase::Lobby ||
            (m_phase == RouterPhase::Match && nowMs >= m_matchSinceMs + kMatchRttWarmupMs)) {
            for (const Member& member : m_members) {
                if (!member.closing) {
                    m_rtt.sample(member.id, nowMs, member.transport->roundTripMs(member.id));
                }
            }
        }
    }

    bool PeerRouter::startMatch(Host& host, net::MatchSnapshot snapshot) {
        if (m_phase != RouterPhase::Start || m_host != nullptr) {
            return false;
        }
        m_host = &host;
        if (!m_starter->sendSnapshot(std::move(snapshot))) {
            m_host = nullptr;
            return false;
        }
        if (m_starter->begun()) {
            enterMatch();
        }
        return true;
    }

    void PeerRouter::abortStart(net::StartFailedReason failure) {
        if (m_phase != RouterPhase::Start) {
            return;
        }
        m_starter->abort(m_local.value_or(0),
                         {.row = m_local ? rowOf(m_room.state(), *m_local) : std::uint8_t{0},
                          .reason = net::StartAbortedReason::PeerFailed,
                          .failure = failure});
        static_cast<void>(finishAbort(std::nullopt));
    }

    void PeerRouter::endMatch() {
        if (m_phase != RouterPhase::Match) {
            return;
        }
        for (const net::PeerId peer : m_handedOver) {
            for (Member& member : m_members) {
                if (member.id == peer && !member.closing) {
                    member.closing = true;
                    member.transport->disconnect(peer, disconnectData(net::DisconnectReason::Closed));
                }
            }
            // Before the reopen, so its broadcast neither seats nor reaches a peer that is on its way out.
            static_cast<void>(m_room.removePeer(peer));
        }
        // The caller destroys the match's Host next; with nobody handed over, nothing is routed to it.
        m_handedOver.clear();
        m_host = nullptr;
    }

    bool PeerRouter::dropPeer(net::PeerId peer) {
        if (m_phase != RouterPhase::Match || std::ranges::find(m_handedOver, peer) == m_handedOver.end()) {
            return false;
        }
        for (Member& member : m_members) {
            if (member.id == peer && !member.closing) {
                member.closing = true;
                member.transport->disconnect(peer, disconnectData(net::DisconnectReason::Kicked));
            }
        }
        // The Host is told now, not when the transport reports the disconnect: a silent peer may take its
        // whole timeout to do so, and the match must run on at once.
        const bool unhooked = m_host->peerLost(peer);
        static_cast<void>(m_room.removePeer(peer));
        return unhooked;
    }

    std::vector<PeerLoss> PeerRouter::takeLost() {
        return std::exchange(m_lost, {});
    }

    std::vector<StartAbort> PeerRouter::takeAborts() {
        return std::exchange(m_aborts, {});
    }

    const PeerRouter::Member* PeerRouter::findMember(net::PeerId id) const {
        const auto found = std::ranges::find(m_members, id, &Member::id);
        return found == m_members.end() ? nullptr : &*found;
    }

    void PeerRouter::enterStart() {
        const net::MatchStart& start = *m_room.matchStart();
        std::vector<StartPeer> peers;
        for (const net::MatchStartSlot& slot : start.slots) {
            if (m_local == slot.peer) {
                continue;
            }
            if (const Member* member = findMember(slot.peer)) {
                peers.push_back({.transport = member->transport,
                                 .peer = slot.peer,
                                 .row = rowOf(m_room.state(), slot.peer)});
            }
        }
        m_starter.emplace(start.startId, std::move(peers));
        m_phase = RouterPhase::Start;
    }

    void PeerRouter::enterMatch() {
        // MatchBegin went out first, so every peer holds it before the first turn the host seals for it.
        m_room.handOver(*m_host, m_local, m_standIns);
        m_handedOver.clear();
        for (const net::MatchStartSlot& slot : m_room.matchStart()->slots) {
            if (m_local != slot.peer && std::ranges::find(m_standIns, slot.peer) == m_standIns.end()) {
                m_handedOver.push_back(slot.peer);
            }
        }
        m_starter.reset();
        m_matchSinceMs = m_nowMs;
        m_phase = RouterPhase::Match;
    }

    std::uint32_t PeerRouter::matchRttMs() const {
        std::vector<net::PeerId> inMatch;
        if (m_phase == RouterPhase::Match) {
            for (const net::PeerId peer : m_handedOver) {
                if (const Member* member = findMember(peer); member != nullptr && !member->closing) {
                    inMatch.push_back(peer);
                }
            }
        }
        return m_rtt.maxRttMs(inMatch);
    }

    bool PeerRouter::finishAbort(std::optional<net::PeerId> lost) {
        m_aborts.push_back(*m_starter->aborted());
        // In a started room removePeer broadcasts nothing, so the reopen sends the one state everybody
        // returns to.
        const bool removed = lost && m_room.removePeer(*lost);
        m_room.reopen(m_entropy ? m_entropy() : m_nowMs);
        enterLobby();
        return removed;
    }

    void PeerRouter::enterLobby() {
        m_starter.reset();
        m_host = nullptr;
        m_handedOver.clear();
        m_phase = RouterPhase::Lobby;
    }

    bool PeerRouter::lose(net::PeerId peer) {
        switch (m_phase) {
        case RouterPhase::Start:
            if (m_starter->peerLost(peer)) {
                return finishAbort(peer);
            }
            break;
        case RouterPhase::Match:
            if (std::ranges::find(m_handedOver, peer) != m_handedOver.end()) {
                static_cast<void>(m_host->peerLost(peer));
            }
            break;
        case RouterPhase::Lobby:
            break;
        }
        // In Match too, so the slot is open when the room reopens after the match.
        const bool removed = m_room.removePeer(peer);
        // The match's pause and speed rights follow the room's ownership to its next owner.
        if (m_phase == RouterPhase::Match && m_host != nullptr) {
            if (const std::optional<net::PeerId> owner = m_room.owner()) {
                m_host->setOwner(*owner);
            }
        }
        return removed;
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
            if (m_phase != RouterPhase::Lobby) {
                transport.disconnect(received.from, disconnectData(net::DisconnectReason::GameInProgress));
            } else if (m_room.addPeer(transport, received.from)) {
                m_members.push_back({.transport = &transport, .id = received.from, .connectedMs = m_nowMs});
                m_rtt.connected(received.from, m_nowMs);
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
                m_rtt.removed(received.from);
            }
            const bool removed = registered && lose(received.from);
            m_lost.push_back({.peer = received.from, .reason = received.reason, .removedFromRoom = removed});
            break;
        }
        case net::ReceivedKind::Data: {
            if (!isMember(transport, received.from)) {
                break;
            }
            if (const auto message = net::decodeMessage(received.bytes)) {
                routeData(received.from, *message);
            }
            break;
        }
        }
    }

    void PeerRouter::routeData(net::PeerId from, const net::Message& message) {
        switch (m_phase) {
        case RouterPhase::Lobby:
            if (std::holds_alternative<net::LobbyJoin>(message) ||
                std::holds_alternative<net::LobbyRequest>(message) ||
                std::holds_alternative<net::LobbyChatPost>(message)) {
                m_room.receive(from, message);
                if (m_room.started()) {
                    enterStart();
                }
            }
            break;
        case RouterPhase::Start:
            if (std::holds_alternative<net::MatchLoaded>(message) ||
                std::holds_alternative<net::StartFailed>(message)) {
                m_starter->receive(from, message);
                if (m_starter->aborted()) {
                    static_cast<void>(finishAbort(std::nullopt));
                } else if (m_starter->begun()) {
                    enterMatch();
                }
            }
            break;
        case RouterPhase::Match:
            if ((std::holds_alternative<net::Intent>(message) ||
                 std::holds_alternative<net::TickDone>(message) ||
                 std::holds_alternative<net::StateHash>(message)) &&
                std::ranges::find(m_handedOver, from) != m_handedOver.end()) {
                m_host->receive(from, message);
            }
            break;
        }
    }

}
