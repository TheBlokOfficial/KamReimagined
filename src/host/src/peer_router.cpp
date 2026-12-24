#include <kr/core/logger.hpp>
#include <kr/host/peer_router.hpp>
#include <kr/net/message.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <span>
#include <utility>
#include <variant>

namespace kr::host {

    std::string logValue(std::string_view text) {
        std::string out = "\"";
        for (const char c : text) {
            const auto byte = static_cast<unsigned char>(c);
            if (c == '"' || c == '\\') {
                out += '\\';
                out += c;
            } else if (byte < 0x20 || byte == 0x7F) {
                out += std::format("\\x{:02x}", static_cast<unsigned>(byte));
            } else {
                out += c;
            }
        }
        out += '"';
        return out;
    }

    namespace {

        std::string_view refusalName(JoinRefusal reason) {
            switch (reason) {
            case JoinRefusal::WrongVersion:
                return "wrong_version";
            case JoinRefusal::DataFiles:
                return "data_files";
            case JoinRefusal::RoomFull:
                return "room_full";
            case JoinRefusal::NameTaken:
                return "name_taken";
            case JoinRefusal::PasswordRequired:
                return "password_required";
            case JoinRefusal::WrongPassword:
                return "wrong_password";
            case JoinRefusal::InvalidName:
                return "invalid_name";
            }
            return "unknown";
        }

        constexpr std::uint64_t kPendingLimitMs = 60000;
        constexpr std::uint64_t kMatchRttWarmupMs = 2000;
        constexpr std::size_t kMaxPeerMessageBytes = 64 * 1024;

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
                           std::function<std::uint64_t()> entropy, core::Logger* log)
        : m_room(room), m_local(local), m_entropy(std::move(entropy)), m_log(log) {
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

    void PeerRouter::offerMapDownloads(MapSender::Source source) {
        m_maps.emplace(std::move(source));
        m_room.setMapsOffered(true);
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
        for (const RefusedJoin& refused : m_room.takeRefusedJoins()) {
            if (m_log != nullptr) {
                m_log->log(core::LogLevel::Info, "event=join_refused peer={} reason={} name={}", refused.peer,
                           refusalName(refused.reason), logValue(refused.name));
            }
        }
        for (const DroppedPeer& dropped : m_room.takeDropped()) {
            dropped.transport->disconnect(dropped.peer, disconnectData(dropped.reason));
            if (m_maps) {
                m_maps->drop(dropped.peer);
            }
            for (Member& member : m_members) {
                member.closing =
                    member.closing || (member.transport == dropped.transport && member.id == dropped.peer);
            }
        }
        for (Member& member : m_members) {
            if (member.closing ||
                nowMs - member.connectedMs < (member.awaitingRejoin ? kRejoinAnswerMs : kPendingLimitMs)) {
                continue;
            }
            if (member.awaitingRejoin || (!m_room.seated(member.id) && member.id != m_room.owner())) {
                member.closing = true;
                member.transport->disconnect(
                    member.id, disconnectData(member.awaitingRejoin ? net::DisconnectReason::GameInProgress
                                                                    : net::DisconnectReason::TimedOut));
            }
        }
        // Not during a start, nor in the match's first moments: the frames the host's own loading blocked
        // read as latency, and the transport's mean takes a moment to forget them; meanwhile the lobby's
        // samples stand.
        if (m_phase == RouterPhase::Lobby ||
            (m_phase == RouterPhase::Match && nowMs >= m_matchSinceMs + kMatchRttWarmupMs)) {
            for (const Member& member : m_members) {
                if (!member.closing && !member.awaitingRejoin) {
                    m_rtt.sample(member.id, nowMs, member.transport->roundTripMs(member.id));
                }
            }
        }
        if (m_phase == RouterPhase::Match && m_host != nullptr) {
            flushVoteStates();
        }
        // After the routing, so this poll's acknowledgements and map change count.
        if (m_maps && m_phase == RouterPhase::Lobby) {
            m_room.setMapsOffered(m_maps->holds(m_room.state()));
            m_maps->pump(m_room.state(), nowMs);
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

    void PeerRouter::endMatch(KeepPeers, const net::ReturnToLobby& notice) {
        if (m_phase != RouterPhase::Match) {
            return;
        }
        const auto bytes = net::encodeMessage(notice);
        for (const MatchSlot& slot : m_matchSlots) {
            if (m_host->slotState(slot.hand) == SlotState::Connected) {
                static_cast<void>(slot.transport->send(slot.peer, bytes));
                continue;
            }
            // An Away peer's link is dead or dying and its row is emptied: its player joins the reopened room
            // like a new one.
            if (Member* member = findMember(slot.peer); member != nullptr && !member->closing) {
                member->closing = true;
                member->transport->disconnect(slot.peer, disconnectData(net::DisconnectReason::Closed));
            }
            static_cast<void>(m_room.removePeer(slot.peer));
        }
        // The kept peers stay members of the room with their links; only the match's own state goes.
        m_matchSlots.clear();
        m_status.clear();
        m_votes.clear();
        m_dropRequests.clear();
        m_host = nullptr;
    }

    void PeerRouter::endMatch() {
        if (m_phase != RouterPhase::Match) {
            return;
        }
        for (const MatchSlot& slot : m_matchSlots) {
            if (Member* member = findMember(slot.peer); member != nullptr && !member->closing) {
                member->closing = true;
                member->transport->disconnect(slot.peer, disconnectData(net::DisconnectReason::Closed));
            }
            // Before the reopen, so its broadcast neither seats nor reaches a peer that is on its way out.
            static_cast<void>(m_room.removePeer(slot.peer));
        }
        // The caller destroys the match's Host next; with nobody handed over, nothing is routed to it.
        m_matchSlots.clear();
        m_status.clear();
        m_votes.clear();
        m_dropRequests.clear();
        m_host = nullptr;
    }

    bool PeerRouter::dropPeer(net::PeerId peer) {
        const auto slot = std::ranges::find(m_matchSlots, peer, &MatchSlot::peer);
        if (slot == m_matchSlots.end() || m_host->slotState(slot->hand) == SlotState::Left) {
            return false;
        }
        if (Member* member = findMember(peer); member != nullptr && !member->closing) {
            member->closing = true;
            member->transport->disconnect(peer, disconnectData(net::DisconnectReason::Kicked));
        }
        // The Host is told now, not when the transport reports the disconnect: a silent peer may take its
        // whole timeout to do so, and the match must run on at once.
        return lose(peer, net::DisconnectReason::Kicked);
    }

    std::vector<PeerLoss> PeerRouter::takeLost() {
        return std::exchange(m_lost, {});
    }

    std::vector<StartAbort> PeerRouter::takeAborts() {
        return std::exchange(m_aborts, {});
    }

    std::vector<net::PeerStatus> PeerRouter::takeStatus() {
        return std::exchange(m_status, {});
    }

    std::vector<net::VoteState> PeerRouter::takeVoteStates() {
        return std::exchange(m_votes, {});
    }

    std::vector<net::DropRequest> PeerRouter::takeDropRequests() {
        std::vector<net::DropRequest> result;
        for (const OwnerDrop& drop : std::exchange(m_dropRequests, {})) {
            if (drop.sender == m_room.owner()) {
                result.push_back(drop.request);
            }
        }
        return result;
    }

    PeerRouter::Member* PeerRouter::findMember(net::PeerId id) {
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
        if (m_maps) {
            m_maps->clear();
        }
    }

    void PeerRouter::enterMatch() {
        // MatchBegin went out first, so every peer holds it before the first turn the host seals for it.
        m_room.handOver(*m_host, m_local, m_standIns);
        for (const net::MatchStartSlot& slot : m_room.matchStart()->slots) {
            if (m_local != slot.peer && std::ranges::find(m_standIns, slot.peer) == m_standIns.end()) {
                if (const Member* member = findMember(slot.peer)) {
                    m_matchSlots.push_back({.key = m_room.rejoinKey(slot.peer),
                                            .transport = member->transport,
                                            .peer = slot.peer,
                                            .hand = slot.hand});
                }
            }
        }
        m_starter.reset();
        m_matchSinceMs = m_nowMs;
        m_phase = RouterPhase::Match;
    }

    std::uint32_t PeerRouter::matchRttMs() const {
        std::vector<net::PeerId> inMatch;
        for (const MatchSlot& slot : m_matchSlots) {
            if (m_host->slotState(slot.hand) == SlotState::Connected) {
                inMatch.push_back(slot.peer);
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
        m_matchSlots.clear();
        m_status.clear();
        m_votes.clear();
        m_dropRequests.clear();
        m_phase = RouterPhase::Lobby;
        // A peer that connected while the room was closed waits to say whether it rejoins; with the room open
        // again it is a joiner like any other, so it registers now, as a connect in the lobby would.
        for (Member& member : m_members) {
            if (!member.awaitingRejoin || member.closing) {
                continue;
            }
            member.awaitingRejoin = false;
            if (m_room.addPeer(*member.transport, member.id)) {
                member.connectedMs = m_nowMs;
                m_rtt.connected(member.id, m_nowMs);
            } else {
                member.closing = true;
                member.transport->disconnect(member.id, disconnectData(m_room.banned(member.id)
                                                                           ? net::DisconnectReason::Banned
                                                                           : net::DisconnectReason::Closed));
            }
        }
    }

    bool PeerRouter::lose(net::PeerId peer, net::DisconnectReason reason) {
        if (m_maps) {
            m_maps->drop(peer);
        }
        if (m_phase == RouterPhase::Start && m_starter->peerLost(peer)) {
            return finishAbort(peer);
        }
        const auto slot = std::ranges::find(m_matchSlots, peer, &MatchSlot::peer);
        if (slot == m_matchSlots.end()) {
            return m_room.removePeer(peer);
        }
        if (reason == net::DisconnectReason::TimedOut) {
            if (m_host->markAway(peer)) {
                m_room.markAway(peer);
                syncOwner();
                announceStatus(slot->hand, net::PeerPresence::Lost);
            }
            return false;
        }
        if (!m_host->peerLost(peer)) {
            return false;
        }
        const bool removed = m_room.removePeer(peer);
        syncOwner();
        announceStatus(slot->hand, net::PeerPresence::Left, reason == net::DisconnectReason::Kicked);
        return removed;
    }

    void PeerRouter::flushVoteStates() {
        m_host->updateReturnVote(m_nowMs);
        for (const net::VoteState& state : m_host->takeVoteStates()) {
            announceVote(state);
            if (state.outcome == net::VoteOutcome::Passed && m_log != nullptr) {
                m_log->log(core::LogLevel::Info, "return vote passed");
            }
        }
    }

    void PeerRouter::announceVote(const net::VoteState& state) {
        const auto bytes = net::encodeMessage(state);
        for (const MatchSlot& slot : m_matchSlots) {
            if (m_host->slotState(slot.hand) == SlotState::Connected) {
                static_cast<void>(slot.transport->send(slot.peer, bytes));
            }
        }
        m_votes.push_back(state);
    }

    void PeerRouter::failReturnVote() {
        if (m_phase == RouterPhase::Match) {
            announceVote({.hand = sim::kNoHand, .needMore = 0, .outcome = net::VoteOutcome::Failed});
        }
    }

    void PeerRouter::syncOwner() {
        m_host->setOwner(m_room.owner());
    }

    void PeerRouter::forgetMember(net::PeerId peer) {
        std::erase_if(m_members, [peer](const Member& member) { return member.id == peer; });
        m_rtt.removed(peer);
    }

    void PeerRouter::announceStatus(std::uint8_t hand, net::PeerPresence presence, bool dropped) {
        net::PeerStatus status{.hand = hand, .status = presence, .dropped = dropped};
        if (const auto owner = m_room.owner()) {
            const auto slot = std::ranges::find(m_matchSlots, *owner, &MatchSlot::peer);
            if (slot != m_matchSlots.end()) {
                status.owner = slot->hand;
            } else {
                const auto& startSlots = m_room.matchStart()->slots;
                const auto local = std::ranges::find(startSlots, *owner, &net::MatchStartSlot::peer);
                if (local != startSlots.end()) {
                    status.owner = local->hand;
                }
            }
        }
        const auto bytes = net::encodeMessage(status);
        for (const MatchSlot& slot : m_matchSlots) {
            if (m_host->slotState(slot.hand) == SlotState::Connected) {
                static_cast<void>(slot.transport->send(slot.peer, bytes));
            }
        }
        if (m_local) {
            m_status.push_back(status);
        }
    }

    void PeerRouter::rejoin(Member& member, const net::Rejoin& request) {
        const auto refuse = [&member](net::RejoinRefusedReason reason) {
            static_cast<void>(
                member.transport->send(member.id, net::encodeMessage(net::RejoinRefused{reason})));
            member.closing = true;
            member.transport->disconnect(member.id, disconnectData(net::DisconnectReason::Closed));
        };
        if (m_phase != RouterPhase::Match || m_host == nullptr) {
            refuse(net::RejoinRefusedReason::NotInMatch);
            return;
        }
        const auto slot = std::ranges::find(m_matchSlots, request.rejoinKey, &MatchSlot::key);
        if (request.rejoinKey == 0 || slot == m_matchSlots.end() || slot->transport != member.transport) {
            refuse(net::RejoinRefusedReason::Unknown);
            return;
        }
        const SlotState before = m_host->slotState(slot->hand);
        if (before == SlotState::Left) {
            refuse(net::RejoinRefusedReason::Dropped);
            return;
        }
        const net::PeerId old = slot->peer;
        const net::PeerId peer = member.id;
        const auto lastSeq = m_host->rebind(old, peer, request.nextKey);
        if (!lastSeq) {
            if (m_log != nullptr) {
                m_log->log(core::LogLevel::Warning,
                           "rejoin peer {} requested turn {}, kept interval [{}, {}]", peer, request.nextKey,
                           m_host->ringLowKey(), m_host->scheduler().firstOpenKey());
            }
            refuse(net::RejoinRefusedReason::Unknown);
            return;
        }
        m_room.rebind(old, peer);
        slot->peer = peer;
        syncOwner();
        member.awaitingRejoin = false;
        m_rtt.connected(peer, m_nowMs);
        if (before == SlotState::Connected) {
            slot->transport->disconnect(old, disconnectData(net::DisconnectReason::Closed));
            forgetMember(old);
        }
        static_cast<void>(slot->transport->send(
            peer, net::encodeMessage(net::RejoinAccepted{.peer = peer, .lastIntentSeq = *lastSeq})));
        m_host->resend(peer, request.nextKey);
        if (before == SlotState::Connected) {
            announceStatus(slot->hand, net::PeerPresence::Lost);
        }
        announceStatus(slot->hand, net::PeerPresence::Returned);
    }

    void PeerRouter::route(net::Transport& transport, const net::Received& received) {
        Member* member = findMember(received.from);
        switch (received.kind) {
        case net::ReceivedKind::Connected:
            if (member != nullptr) {
                break;
            }
            if (m_phase != RouterPhase::Lobby) {
                m_members.push_back({.transport = &transport,
                                     .id = received.from,
                                     .connectedMs = m_nowMs,
                                     .awaitingRejoin = true});
            } else if (m_room.addPeer(transport, received.from)) {
                m_members.push_back({.transport = &transport, .id = received.from, .connectedMs = m_nowMs});
                m_rtt.connected(received.from, m_nowMs);
            } else {
                const bool banned = m_room.banned(received.from);
                // No name yet: a banned peer is turned away before it can ask for one.
                if (banned && m_log != nullptr) {
                    m_log->log(core::LogLevel::Info, "event=join_refused peer={} reason=banned",
                               received.from);
                }
                transport.disconnect(received.from, disconnectData(banned ? net::DisconnectReason::Banned
                                                                          : net::DisconnectReason::Closed));
            }
            break;
        case net::ReceivedKind::Disconnected: {
            if (member == nullptr || member->transport != &transport) {
                break;
            }
            forgetMember(received.from);
            const bool removed = lose(received.from, received.reason);
            m_lost.push_back({.peer = received.from, .reason = received.reason, .removedFromRoom = removed});
            break;
        }
        case net::ReceivedKind::Data: {
            if (member == nullptr || member->transport != &transport || member->closing) {
                break;
            }
            if (member->awaitingRejoin && m_nowMs - member->connectedMs >= kRejoinAnswerMs) {
                break;
            }
            // Everything a peer may send is far below this; the large messages (snapshots, bundles) only
            // travel from the host, so a stranger cannot make the host decode megabytes.
            if (received.bytes.size() > kMaxPeerMessageBytes) {
                break;
            }
            if (const auto message = net::decodeMessage(received.bytes)) {
                if (const auto* request = std::get_if<net::Rejoin>(&*message);
                    request != nullptr && (member->awaitingRejoin || m_phase != RouterPhase::Match)) {
                    rejoin(*member, *request);
                } else if (member->awaitingRejoin) {
                    if (const auto* joining = std::get_if<net::LobbyJoin>(&*message)) {
                        if (!member->closing && m_log != nullptr) {
                            m_log->log(core::LogLevel::Info,
                                       "event=join_refused peer={} reason=game_in_progress name={}",
                                       received.from, logValue(joining->name));
                        }
                        member->closing = true;
                        transport.disconnect(received.from,
                                             disconnectData(net::DisconnectReason::GameInProgress));
                    }
                } else {
                    routeData(received.from, *message);
                }
            }
            break;
        }
        }
    }

    bool PeerRouter::routeMapMessage(net::PeerId from, const net::Message& message) {
        if (const auto* fetch = std::get_if<net::MapFetch>(&message)) {
            if (const Member* member = findMember(from)) {
                // Only a seated peer has given the room's password.
                if (m_maps && m_phase == RouterPhase::Lobby && from != m_local && m_room.seated(from)) {
                    m_maps->fetch(*member->transport, from, fetch->mapHash, m_room.state());
                } else {
                    static_cast<void>(member->transport->send(
                        from,
                        net::encodeMessage(
                            net::MapAbort{.transferId = 0, .reason = net::MapAbortReason::Unavailable}),
                        net::Lane::Bulk));
                }
            }
            return true;
        }
        if (const auto* abort = std::get_if<net::MapAbort>(&message)) {
            if (m_maps) {
                m_maps->cancel(from, abort->transferId);
            }
            return true;
        }
        return false;
    }

    void PeerRouter::routeData(net::PeerId from, const net::Message& message) {
        // In every phase: a guest counts the answers to its fetches, so none may go unanswered.
        if (routeMapMessage(from, message)) {
            return;
        }
        switch (m_phase) {
        case RouterPhase::Lobby:
            if (const auto* post = std::get_if<net::LobbyChatPost>(&message)) {
                static_cast<void>(m_room.relayInLobby(from, *post, m_nowMs));
                break;
            }
            if (std::holds_alternative<net::LobbyJoin>(message) ||
                std::holds_alternative<net::LobbyRequest>(message)) {
                m_room.receive(from, message);
                if (const auto* request = std::get_if<net::LobbyRequest>(&message);
                    m_maps && request != nullptr && request->kind == net::LobbyRequestKind::MapProgress) {
                    m_maps->acknowledge(from, request->value);
                }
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
            if (std::holds_alternative<net::VoteReturn>(message) &&
                std::ranges::find(m_matchSlots, from, &MatchSlot::peer) != m_matchSlots.end()) {
                static_cast<void>(m_host->castReturnVote(from, m_nowMs));
                break;
            }
            if (const auto* post = std::get_if<net::LobbyChatPost>(&message)) {
                std::vector<net::PeerId> reachable;
                if (m_local) {
                    reachable.push_back(*m_local);
                }
                for (const MatchSlot& slot : m_matchSlots) {
                    if (m_host->slotState(slot.hand) == SlotState::Connected) {
                        reachable.push_back(slot.peer);
                    }
                }
                static_cast<void>(m_room.relayInMatch(from, *post, m_nowMs, reachable));
                break;
            }
            if (const auto* drop = std::get_if<net::DropRequest>(&message);
                drop != nullptr && !m_local && from == m_room.owner()) {
                m_dropRequests.push_back({.sender = from, .request = *drop});
                break;
            }
            if ((std::holds_alternative<net::Intent>(message) ||
                 std::holds_alternative<net::TickDone>(message) ||
                 std::holds_alternative<net::StateHash>(message)) &&
                std::ranges::find(m_matchSlots, from, &MatchSlot::peer) != m_matchSlots.end()) {
                m_host->receive(from, message);
            }
            break;
        }
    }

}
