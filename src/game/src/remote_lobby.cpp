#include "remote_lobby.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <variant>

namespace kr::game {

    namespace {

        // MapMissing wants the size of the missing map, which the guest learns only from a download's offer;
        // until then any positive value marks the map as lacking.
        constexpr std::uint32_t kUnknownMapSize = 1;
        constexpr std::uint64_t kRejoinPauseMs = 3000;
        constexpr std::uint64_t kRejoinAnswerMs = 8000;
        constexpr std::uint32_t kMatchLinkTimeoutMs = 10000;

    }

    RemoteLobby::RemoteLobby(JoinedLink link, std::span<const content::MapEntry> maps,
                             std::string locationFormat, MapHashLookup mapHash,
                             const content::ImportData* importData)
        : m_maps(maps.begin(), maps.end()), m_locationFormat(std::move(locationFormat)),
          m_mapHash(std::move(mapHash)), m_importData(importData), m_link(std::move(link)),
          m_state(m_link.state) {
    }

    void RemoteLobby::send(const menu::LobbyRequest& request) {
        if (m_left) {
            return;
        }
        if (request.kind == menu::LobbyRequest::Kind::DownloadMap) {
            requestMap();
            // The page shows the bar from the click on, so it is told even when nothing was asked for.
            m_shownDownload.reset();
            return;
        }
        for (const net::Message& message : wireRequests(request, m_state, m_maps, m_mapHash)) {
            static_cast<void>(m_link.transport->send(m_link.host, net::encodeMessage(message)));
        }
    }

    void RemoteLobby::leave() {
        m_attempt.reset();
        if (!m_left) {
            endDownload(MapDownloadStatus::Aborted, net::MapAbortReason::Failed);
            m_left = JoinFailure::ServerStopped;
            m_link.transport->disconnect(
                m_link.host, net::packDisconnectData(net::DisconnectReason::Closed, net::kProtocolVersion));
        }
    }

    menu::LobbyPlayers RemoteLobby::players() const {
        menu::LobbyPlayers players =
            lobbyPlayers(m_state, m_link.self, findLobbyMap(m_maps, m_state.mapKey, m_state.mapHash),
                         m_locationFormat, m_importData);
        players.mapDownload = downloadView();
        return players;
    }

    menu::MapDownloadView RemoteLobby::downloadView() const noexcept {
        // An installed map keeps the bar until the room's state says this peer holds it.
        if (downloading() || m_download.status == MapDownloadStatus::Done) {
            return menu::MapDownloadView::Bar;
        }
        return m_downloads && m_state.mapsOffered ? menu::MapDownloadView::Button
                                                  : menu::MapDownloadView::None;
    }

    std::vector<LobbyEvent> RemoteLobby::poll() {
        std::vector<LobbyEvent> events;
        if (m_left) {
            return events;
        }
        if (m_showFirst) {
            m_showFirst = false;
            m_shownDownload = downloadView();
            events.emplace_back(players());
            reportMissingMap();
        }
        for (net::Received& received : std::exchange(m_link.backlog, {})) {
            handle(received, events);
        }
        for (const net::Received& received : m_link.transport->poll()) {
            handle(received, events);
        }
        if (const menu::MapDownloadView view = downloadView(); m_shownDownload != view) {
            m_shownDownload = view;
            events.emplace_back(players());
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
            m_unansweredFetches = 0;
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
            if (downloading()) {
                m_receiver.reset();
                m_download.status = MapDownloadStatus::Aborted;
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
            takeState(state->state);
            events.emplace_back(players());
            reportMissingMap();
        } else if (handleMap(*message, events)) {
            return;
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

    bool RemoteLobby::holdsMap() const {
        const content::MapEntry* map = findLobbyMap(m_maps, m_state.mapKey, m_state.mapHash);
        const std::optional<std::uint32_t> hash = map != nullptr ? m_mapHash(*map) : std::nullopt;
        return hash && *hash == m_state.mapHash;
    }

    void RemoteLobby::sendToHost(const net::Message& message) {
        static_cast<void>(m_link.transport->send(m_link.host, net::encodeMessage(message)));
    }

    void RemoteLobby::reportAbsent() {
        if (!m_state.mapKey.empty() && !holdsMap()) {
            sendToHost(net::LobbyRequest{
                .kind = net::LobbyRequestKind::MapMissing, .row = 0, .value = kUnknownMapSize, .text = {}});
        }
    }

    void RemoteLobby::reportMissingMap() {
        if (m_state.mapKey.empty()) {
            return;
        }
        const auto own = std::ranges::find_if(m_state.slots, [&](const net::LobbySlotState& slot) {
            return slot.kind == net::LobbySlotKind::Human && slot.peer == m_link.self;
        });
        if (own == m_state.slots.end()) {
            return;
        }
        if (own->mapBytesTotal == 0) {
            reportAbsent();
        } else if (holdsMap()) {
            // A report about an earlier map can reach the host after it changed the map, and would keep a
            // guest that holds the new one from ever readying.
            sendToHost(net::LobbyRequest{.kind = net::LobbyRequestKind::MapProgress,
                                         .row = 0,
                                         .value = own->mapBytesTotal,
                                         .text = {}});
        }
    }

    bool RemoteLobby::canDownloadMap() const {
        return m_downloads && !m_left && m_state.mapsOffered && !m_state.mapKey.empty() && !downloading() &&
               !holdsMap();
    }

    void RemoteLobby::requestMap() {
        if (!canDownloadMap()) {
            return;
        }
        m_download = {.status = MapDownloadStatus::Requested, .attempt = m_download.attempt + 1};
        sendToHost(net::MapFetch{.mapHash = m_state.mapHash});
        ++m_unansweredFetches;
    }

    bool RemoteLobby::takeAnswer() noexcept {
        if (m_unansweredFetches > 0) {
            --m_unansweredFetches;
        }
        return m_unansweredFetches == 0;
    }

    void RemoteLobby::takeState(const net::LobbyState& state) {
        const bool changed = state.mapKey != m_state.mapKey || state.mapHash != m_state.mapHash;
        const bool running = changed && downloading();
        if (running) {
            endDownload(MapDownloadStatus::Aborted, net::MapAbortReason::MapChanged);
        } else if (changed) {
            m_download = {.attempt = m_download.attempt};
        }
        m_state = state;
        if (running) {
            // Behind this peer's reports about the old map, so that one of them landing after the change
            // cannot leave its progress on the new one.
            reportAbsent();
        }
    }

    void RemoteLobby::expireDownload(std::uint64_t nowMs) {
        if (!downloading()) {
            return;
        }
        if (m_progress.attempt != m_download.attempt || m_progress.status != m_download.status ||
            m_progress.received != m_download.received) {
            m_progress = {.attempt = m_download.attempt,
                          .status = m_download.status,
                          .received = m_download.received,
                          .sinceMs = nowMs};
        } else if (nowMs - m_progress.sinceMs >= net::kMapStallMs) {
            endDownload(MapDownloadStatus::Failed, net::MapAbortReason::Failed);
            reportAbsent();
        }
    }

    void RemoteLobby::endDownload(MapDownloadStatus status, net::MapAbortReason reason) {
        if (!downloading()) {
            return;
        }
        if (m_receiver.transferId() != 0) {
            sendToHost(net::MapAbort{.transferId = m_receiver.transferId(), .reason = reason});
        }
        m_receiver.reset();
        m_download.status = status;
    }

    bool RemoteLobby::handleMap(const net::Message& message, std::vector<LobbyEvent>& events) {
        if (const auto* offer = std::get_if<net::MapOffer>(&message)) {
            // An earlier request's offer is turned down even for the same map: the host has dropped it.
            if (!takeAnswer() || !downloading() || offer->mapHash != m_state.mapHash) {
                sendToHost(
                    net::MapAbort{.transferId = offer->transferId, .reason = net::MapAbortReason::Failed});
                return true;
            }
            if (!m_receiver.start(*offer)) {
                sendToHost(
                    net::MapAbort{.transferId = offer->transferId, .reason = net::MapAbortReason::Failed});
                m_download.status = MapDownloadStatus::Failed;
                reportAbsent();
                return true;
            }
            m_download.status = MapDownloadStatus::Receiving;
            m_download.received = 0;
            m_download.total = m_receiver.total();
            sendToHost(net::LobbyRequest{.kind = net::LobbyRequestKind::MapMissing,
                                         .row = 0,
                                         .value = m_receiver.total(),
                                         .text = {}});
            return true;
        }
        if (const auto* chunk = std::get_if<net::MapChunk>(&message)) {
            takeChunk(*chunk, events);
            return true;
        }
        if (const auto* abort = std::get_if<net::MapAbort>(&message)) {
            // 0 refuses the request; any other id counts only for the transfer that runs.
            const bool refused =
                abort->transferId == 0 && takeAnswer() && m_download.status == MapDownloadStatus::Requested;
            const bool ended = abort->transferId != 0 && abort->transferId == m_receiver.transferId();
            if (refused || ended) {
                m_receiver.reset();
                m_download.status = abort->reason == net::MapAbortReason::Unavailable
                                        ? MapDownloadStatus::Failed
                                        : MapDownloadStatus::Aborted;
                reportAbsent();
            }
            return true;
        }
        return false;
    }

    void RemoteLobby::takeChunk(const net::MapChunk& chunk, std::vector<LobbyEvent>& events) {
        const std::uint32_t id = m_receiver.transferId();
        switch (m_receiver.take(chunk)) {
        case host::MapReceiver::Chunk::Ignored:
            break;
        case host::MapReceiver::Chunk::Accepted:
            m_download.received = m_receiver.received();
            sendToHost(net::LobbyRequest{.kind = net::LobbyRequestKind::MapProgress,
                                         .row = 0,
                                         .value = m_download.received,
                                         .text = {}});
            break;
        case host::MapReceiver::Chunk::Complete:
            m_download.received = m_receiver.received();
            finishDownload(events);
            break;
        case host::MapReceiver::Chunk::Refused:
            sendToHost(net::MapAbort{.transferId = id, .reason = net::MapAbortReason::Failed});
            m_download.status = MapDownloadStatus::Failed;
            reportAbsent();
            break;
        }
    }

    void RemoteLobby::finishDownload(std::vector<LobbyEvent>& events) {
        const std::uint32_t id = m_receiver.transferId();
        const content::MapInstallResult installed =
            m_receiver.install(m_downloads->directory, m_state.mapKey, m_downloads->rules);
        bool listed = false;
        if (installed.error == content::MapInstallError::None) {
            const content::MapCatalog downloads = content::MapCatalog::scan(
                m_downloads->directory, m_downloads->languageChain, m_downloads->rules.playerColors);
            if (const content::MapEntry* map = findLobbyMap(downloads.maps(), installed.folder)) {
                content::putMapEntry(m_maps, *map);
                m_installed = *map;
                listed = holdsMap();
            }
        }
        if (!listed) {
            sendToHost(net::MapAbort{.transferId = id, .reason = net::MapAbortReason::Failed});
            m_download.status = MapDownloadStatus::Failed;
            m_download.error = installed.error == content::MapInstallError::None
                                   ? content::MapInstallError::BadMap
                                   : installed.error;
            reportAbsent();
            return;
        }
        // The whole size says this peer holds the map, so it goes out only now.
        sendToHost(net::LobbyRequest{
            .kind = net::LobbyRequestKind::MapProgress, .row = 0, .value = m_download.total, .text = {}});
        m_download.status = MapDownloadStatus::Done;
        events.emplace_back(players());
    }
}
