#include "remote_lobby.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <variant>

namespace kr::game {

    namespace {

        // MapMissing wants the size of the missing map; the guest cannot know it and no download exists yet,
        // so any positive value marks the map as lacking.
        constexpr std::uint32_t kUnknownMapSize = 1;
        constexpr std::uint64_t kRejoinPauseMs = 3000;
        constexpr std::uint64_t kRejoinAnswerMs = 8000;
        constexpr std::uint32_t kMatchLinkTimeoutMs = 10000;

    }

    RemoteLobby::RemoteLobby(JoinedLink link, std::span<const content::MapEntry> maps,
                             std::string locationFormat, MapHashLookup mapHash,
                             const content::ImportData* importData)
        : m_maps(maps), m_locationFormat(std::move(locationFormat)), m_mapHash(std::move(mapHash)),
          m_importData(importData), m_link(std::move(link)), m_state(m_link.state) {
    }

    void RemoteLobby::send(const menu::LobbyRequest& request) {
        if (m_left) {
            return;
        }
        for (const net::Message& message : wireRequests(request, m_state, m_maps, m_mapHash)) {
            static_cast<void>(m_link.transport->send(m_link.host, net::encodeMessage(message)));
        }
    }

    void RemoteLobby::leave() {
        m_attempt.reset();
        if (!m_left) {
            m_left = JoinFailure::ServerStopped;
            m_link.transport->disconnect(
                m_link.host, net::packDisconnectData(net::DisconnectReason::Closed, net::kProtocolVersion));
        }
    }

    menu::LobbyPlayers RemoteLobby::players() const {
        return lobbyPlayers(m_state, m_link.self, findLobbyMap(m_maps, m_state.mapKey), m_locationFormat,
                            m_importData);
    }

    std::vector<LobbyEvent> RemoteLobby::poll() {
        std::vector<LobbyEvent> events;
        if (m_left) {
            return events;
        }
        if (m_showFirst) {
            m_showFirst = false;
            events.emplace_back(players());
            reportMissingMap();
        }
        for (net::Received& received : std::exchange(m_link.backlog, {})) {
            handle(received, events);
        }
        for (const net::Received& received : m_link.transport->poll()) {
            handle(received, events);
        }
        return events;
    }

    RemoteLobby::MatchLinkUpdate RemoteLobby::pollMatch(std::uint64_t nowMs, std::uint64_t nextKey,
                                                        const OpenRejoinLink& connect) {
        std::vector<LobbyEvent> events = poll();
        keepChat(events);
        if (!m_disconnectReason) {
            return WaitMode::Others;
        }
        if (*m_disconnectReason == net::DisconnectReason::Kicked ||
            m_rejoinRefused == net::RejoinRefusedReason::Dropped) {
            return WaitMode::Refused;
        }
        if (*m_disconnectReason == net::DisconnectReason::Closed) {
            return GuestMatchError::HostQuit;
        }
        if (m_rejoinRefused) {
            return GuestMatchError::MatchUnavailable;
        }
        return pollRejoin(nowMs, nextKey, connect);
    }

    void RemoteLobby::retryAfter(std::uint64_t nowMs) {
        m_attempt.reset();
        m_rejoinSent = false;
        m_rejoinDeadlineMs = nowMs + kRejoinPauseMs;
    }

    RemoteLobby::MatchLinkUpdate RemoteLobby::pollRejoin(std::uint64_t nowMs, std::uint64_t nextKey,
                                                         const OpenRejoinLink& connect) {
        if (!m_rejoinDeadlineMs) {
            retryAfter(nowMs);
        }
        if (nowMs >= *m_rejoinDeadlineMs) {
            if (m_attempt) {
                retryAfter(nowMs);
                return WaitMode::Reconnecting;
            }
            m_attempt = connect();
            if (!m_attempt) {
                retryAfter(nowMs);
                return WaitMode::Reconnecting;
            }
            m_rejoinDeadlineMs = nowMs + kRejoinAnswerMs;
        }
        if (!m_attempt) {
            return WaitMode::Reconnecting;
        }
        const std::vector<net::Received> received = m_attempt->poll();
        for (auto entry = received.begin(); entry != received.end(); ++entry) {
            if (entry->from != m_link.host) {
                continue;
            }
            if (entry->kind == net::ReceivedKind::Disconnected) {
                retryAfter(nowMs);
                break;
            }
            if (entry->kind == net::ReceivedKind::Connected && !m_rejoinSent) {
                m_rejoinSent = m_attempt->send(
                    m_link.host,
                    net::encodeMessage(net::Rejoin{.rejoinKey = m_link.rejoinKey, .nextKey = nextKey}));
            }
            if (entry->kind != net::ReceivedKind::Data || !m_rejoinSent) {
                continue;
            }
            const std::optional<net::Message> message = net::decodeMessage(entry->bytes);
            if (!message) {
                continue;
            }
            if (const auto* accepted = std::get_if<net::RejoinAccepted>(&*message)) {
                m_link.transport = std::move(m_attempt);
                m_link.self = accepted->peer;
                m_link.transport->setPeerTimeout(m_link.host, kMatchLinkTimeoutMs, kMatchLinkTimeoutMs);
                m_rejoinDeadlineMs.reset();
                m_rejoinSent = false;
                m_left.reset();
                m_disconnectReason.reset();
                // The host can send all of its resync state, and chat, in the same poll as acceptance.
                std::vector<LobbyEvent> events;
                for (++entry; entry != received.end(); ++entry) {
                    handle(*entry, events);
                }
                keepChat(events);
                return *accepted;
            }
            if (const auto* refused = std::get_if<net::RejoinRefused>(&*message)) {
                m_rejoinRefused = refused->reason;
                m_attempt.reset();
                return refused->reason == net::RejoinRefusedReason::Dropped
                           ? MatchLinkUpdate{WaitMode::Refused}
                           : MatchLinkUpdate{GuestMatchError::MatchUnavailable};
            }
        }
        return WaitMode::Reconnecting;
    }

    void RemoteLobby::keepChat(std::vector<LobbyEvent>& events) {
        for (LobbyEvent& event : events) {
            if (auto* chat = std::get_if<LobbyChat>(&event)) {
                m_chat.push_back(std::move(*chat));
            }
        }
    }

    void RemoteLobby::handle(const net::Received& received, std::vector<LobbyEvent>& events) {
        if (m_left || received.from != m_link.host) {
            return;
        }
        if (received.kind == net::ReceivedKind::Disconnected) {
            m_disconnectReason = received.reason;
            switch (received.reason) {
            case net::DisconnectReason::Kicked:
                m_left = JoinFailure::Kicked;
                break;
            case net::DisconnectReason::Banned:
                m_left = JoinFailure::Banned;
                break;
            default:
                m_left = JoinFailure::ServerStopped;
                break;
            }
            return;
        }
        if (received.kind != net::ReceivedKind::Data) {
            return;
        }
        std::optional<std::uint32_t> failedSnapshot;
        const std::optional<net::Message> message = net::decodeMessage(received.bytes, &failedSnapshot);
        if (!message) {
            if (m_start && failedSnapshot == m_start->startId && !m_snapshot && !m_snapshotTaken) {
                m_snapshotTaken = true;
                reportLoad(net::StartFailedReason::Decode);
            }
            return;
        }
        if (const auto* state = std::get_if<net::LobbyStateMsg>(&*message)) {
            if (state->state.version < m_state.version) {
                return;
            }
            m_state = state->state;
            events.emplace_back(players());
            reportMissingMap();
        } else if (const auto* line = std::get_if<net::LobbyChatLine>(&*message)) {
            events.emplace_back(LobbyChat{.senderRow = line->senderRow,
                                          .mode = static_cast<menu::ChatMode>(line->mode),
                                          .text = line->text,
                                          .target = line->target});
        } else if (auto* turn = std::get_if<net::TurnBundle>(&*message)) {
            m_turns.push_back(std::move(*turn));
        } else if (auto* waiting = std::get_if<net::Waiting>(&*message)) {
            m_waited = std::move(waiting->hands);
        } else if (const auto* speed = std::get_if<net::GameSpeed>(&*message)) {
            m_hostSpeed = static_cast<int>(speed->tenths);
        } else if (const auto* status = std::get_if<net::PeerStatus>(&*message)) {
            m_matchOwner = status->owner;
            m_status.push_back(*status);
        } else if (const auto* vote = std::get_if<net::VoteState>(&*message)) {
            m_votes.push_back(*vote);
        } else if (std::holds_alternative<net::ReturnToLobby>(*message)) {
            m_returned = true;
            m_turns.clear();
            m_desync.reset();
            // The final vote and any queued presence notices still belong in the shared chat history.
            m_localHand = sim::kNoHand;
            m_matchOwner = sim::kNoHand;
            m_waited.clear();
            m_hostSpeed.reset();
        } else if (const auto* desync = std::get_if<net::DesyncNotice>(&*message)) {
            if (!m_desync) {
                m_desync = *desync;
            }
        } else {
            handleStart(*message);
        }
    }

    void RemoteLobby::handleStart(const net::Message& message) {
        if (const auto* start = std::get_if<net::MatchStart>(&message)) {
            const bool seated = std::ranges::any_of(start->slots, [&](const net::MatchStartSlot& slot) {
                return slot.kind == net::LobbySlotKind::Human && slot.peer == m_link.self;
            });
            if (!seated) {
                return;
            }
            m_start = *start;
            // The link is ordered and the host seals a match's first turn only after its MatchStart, so a
            // bundle still held here belongs to an earlier match; its keys would read as this one's turns.
            m_turns.clear();
            m_desync.reset();
            m_status.clear();
            m_votes.clear();
            m_localHand = sim::kNoHand;
            m_matchOwner = sim::kNoHand;
            m_waited.clear();
            m_snapshot.reset();
            m_snapshotTaken = false;
            m_reported = false;
            m_loaded = false;
        } else if (const auto* snapshot = std::get_if<net::MatchSnapshot>(&message)) {
            // A snapshot of an abandoned start may still arrive after the next start's MatchStart.
            if (m_start && snapshot->startId == m_start->startId && !m_snapshot && !m_snapshotTaken) {
                m_snapshot = *snapshot;
            }
        } else if (std::holds_alternative<net::MatchBegin>(message)) {
            if (m_start && m_loaded) {
                for (const net::MatchStartSlot& slot : m_start->slots) {
                    if (slot.kind == net::LobbySlotKind::Human && slot.peer == m_link.self) {
                        m_localHand = slot.hand;
                    }
                    if (slot.kind == net::LobbySlotKind::Human && slot.peer == m_state.owner) {
                        m_matchOwner = slot.hand;
                    }
                }
                m_link.transport->setPeerTimeout(m_link.host, kMatchLinkTimeoutMs, kMatchLinkTimeoutMs);
                m_begun = true;
                m_start.reset();
            }
        } else if (const auto* aborted = std::get_if<net::StartAborted>(&message)) {
            if (!m_start) {
                return;
            }
            // Named now: the reopened state that follows may no longer hold the lost player's slot.
            std::string name;
            if (aborted->row < m_state.slots.size() &&
                m_state.slots[aborted->row].kind == net::LobbySlotKind::Human) {
                name = m_state.slots[aborted->row].name;
            }
            m_abort = GuestAbort{.message = *aborted, .name = std::move(name)};
            m_start.reset();
            m_snapshot.reset();
        }
    }

    std::optional<net::MatchSnapshot> RemoteLobby::takeSnapshot() {
        if (!m_snapshot) {
            return std::nullopt;
        }
        m_snapshotTaken = true;
        return std::exchange(m_snapshot, std::nullopt);
    }

    void RemoteLobby::reportLoad(std::optional<net::StartFailedReason> failure) {
        if (m_left || !m_start || !m_snapshotTaken || m_reported) {
            return;
        }
        m_reported = true;
        m_loaded = !failure;
        const net::Message message =
            failure ? net::Message{net::StartFailed{.startId = m_start->startId, .reason = *failure}}
                    : net::Message{net::MatchLoaded{.startId = m_start->startId}};
        static_cast<void>(m_link.transport->send(m_link.host, net::encodeMessage(message)));
    }

    bool RemoteLobby::takeBegun() noexcept {
        return std::exchange(m_begun, false);
    }

    void RemoteLobby::requestDrop(std::uint8_t hand) {
        if (ownsMatch() && std::ranges::find(m_waited, hand) != m_waited.end()) {
            static_cast<void>(
                m_link.transport->send(m_link.host, net::encodeMessage(net::DropRequest{hand})));
        }
    }

    void RemoteLobby::sendReturnVote() {
        if (!m_left) {
            static_cast<void>(m_link.transport->send(m_link.host, net::encodeMessage(net::VoteReturn{})));
        }
    }

    std::optional<RemoteLobby::GuestAbort> RemoteLobby::takeAbort() {
        return std::exchange(m_abort, std::nullopt);
    }

    std::string RemoteLobby::hostName() const {
        const auto owner = std::ranges::find_if(m_state.slots, [&](const net::LobbySlotState& slot) {
            return slot.kind == net::LobbySlotKind::Human && slot.peer == m_state.owner;
        });
        return owner != m_state.slots.end() ? owner->name : std::string{};
    }

    void RemoteLobby::reportMissingMap() {
        if (m_state.mapKey.empty()) {
            return;
        }
        const auto own = std::ranges::find_if(m_state.slots, [&](const net::LobbySlotState& slot) {
            return slot.kind == net::LobbySlotKind::Human && slot.peer == m_link.self;
        });
        if (own == m_state.slots.end() || own->mapBytesTotal != 0) {
            return;
        }
        const content::MapEntry* map = findLobbyMap(m_maps, m_state.mapKey);
        const std::optional<std::uint32_t> hash = map != nullptr ? m_mapHash(*map) : std::nullopt;
        if (hash && *hash == m_state.mapHash) {
            return;
        }
        static_cast<void>(m_link.transport->send(
            m_link.host,
            net::encodeMessage(net::LobbyRequest{
                .kind = net::LobbyRequestKind::MapMissing, .row = 0, .value = kUnknownMapSize, .text = {}})));
    }

}
