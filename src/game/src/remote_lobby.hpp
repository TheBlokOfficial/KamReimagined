#pragma once

#include "join_flow.hpp"
#include "lobby_session.hpp"

#include <kr/content/map_bundle.hpp>
#include <kr/content/map_catalog.hpp>
#include <kr/game/panel_ui.hpp>
#include <kr/host/map_receiver.hpp>
#include <kr/menu/lobby_players.hpp>
#include <kr/menu/lobby_request.hpp>
#include <kr/net/message.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <variant>
#include <vector>

namespace kr::game {

    // Terminal link failures that take a guest back to the menu.
    enum class GuestMatchError : std::uint8_t { HostQuit, MatchUnavailable };

    // Where a guest installs a downloaded map and what it is checked and listed with. The tables behind
    // `rules` are not owned and must outlive the lobby.
    struct MapDownloadTarget {
        std::filesystem::path directory; // one folder per downloaded map
        content::KrMapRules rules;
        std::vector<std::string> languageChain; // as for content::MapCatalog::scan
    };

    // Idle: none was asked for the room's map. Requested: the host has not answered yet. Receiving: bytes are
    // arriving. Done: the map is installed. Failed: the host refused it, or the bytes did not make the map.
    // Aborted: the room's map changed, the host ended the transfer or the link was lost.
    enum class MapDownloadStatus : std::uint8_t { Idle, Requested, Receiving, Done, Failed, Aborted };

    struct MapDownload {
        MapDownloadStatus status = MapDownloadStatus::Idle;
        std::uint32_t received = 0; // bytes of the transfer
        std::uint32_t total = 0;    // 0 until the host's offer
        // Why the installation of a whole transfer failed; None for every other outcome.
        content::MapInstallError error = content::MapInstallError::None;
        std::uint32_t attempt = 0; // grows with every request, so a new outcome differs from the last
    };

    // The lobby of a guest: the room lives on another machine and this peer talks to it over the link its
    // JoinFlow opened, with the same requests and events as LobbySession. Not sim state.
    class RemoteLobby {
    public:
        // `maps` and `mapHash` give the guest's own maps and their content hashes, maps downloaded earlier
        // among them; the lobby copies the list. `link` is a JoinFlow's JoinedLink; its first state is shown
        // by the first poll(). `importData` resolves the flag colours of a map's computer places for the
        // panel; it must outlive the lobby, and without it no colour shows as taken.
        RemoteLobby(JoinedLink link, std::span<const content::MapEntry> maps, std::string locationFormat,
                    MapHashLookup mapHash, const content::ImportData* importData = nullptr);

        // Sends `request` of the lobby page to the host; the answer comes with a later poll(). DownloadMap
        // asks for the room's map when canDownloadMap() and does nothing otherwise.
        void send(const menu::LobbyRequest& request);

        // Lets this guest download maps. Without it canDownloadMap() stays false.
        void enableMapDownloads(MapDownloadTarget target) { m_downloads.emplace(std::move(target)); }

        // True when a DownloadMap request would ask for the map: downloads are enabled, the host offers them,
        // the room's map is not held here, no download runs and the link is up.
        [[nodiscard]] bool canDownloadMap() const;

        // The download of the room's map; poll() moves it on. A map change sets a finished one back to Idle.
        [[nodiscard]] const MapDownload& mapDownload() const noexcept { return m_download; }

        // Fails a running download the host has not moved on for net::kMapStallMs, which brings the button
        // back with a later poll(). Call it every frame, after poll(); `nowMs` is pollMatch()'s clock.
        void expireDownload(std::uint64_t nowMs);

        // The maps this guest holds: the constructor's and those downloaded since, which a match of the lobby
        // is loaded from (findLobbyMap with the room's hash). A download invalidates references into it.
        [[nodiscard]] const std::vector<content::MapEntry>& maps() const noexcept { return m_maps; }

        // The map installed by a download since the last call, once; maps() holds it too.
        [[nodiscard]] std::optional<content::MapEntry> takeInstalled() noexcept {
            return std::exchange(m_installed, std::nullopt);
        }

        // Takes what the host sent: a new state for the page, chat lines. A page is also given when what it
        // offers about a missing map changed without a state, as after a refused download or a send() of
        // DownloadMap. A state older than the one shown
        // is dropped. When the chosen map is missing here or its content hash differs from the host's and the
        // state does not yet show this peer as lacking it, the host is told (MapMissing), so this peer cannot
        // ready. The messages of a match start are kept for the start's accessors below rather than turned
        // into events. After the link ended, nothing more arrives and left() is set.
        [[nodiscard]] std::vector<LobbyEvent> poll();

        // Opens a fresh link to the same host, with the same local host-peer id, or returns null on failure.
        using OpenRejoinLink = std::function<std::unique_ptr<net::Transport>()>;
        using MatchLinkUpdate = std::variant<WaitMode, net::RejoinAccepted, GuestMatchError>;

        // Services the running match and any rejoin attempt. nowMs is monotonic wall-clock time in ms,
        // nextKey is the first unconsumed turn. On acceptance the caller must rebind the match's
        // borrowed link and replay intents before the next frame. The replacement's resync messages
        // are available through the normal take/read methods.
        [[nodiscard]] MatchLinkUpdate pollMatch(std::uint64_t nowMs, std::uint64_t nextKey,
                                                const OpenRejoinLink& connect);

        // The last state as this guest's Players panel shows it.
        [[nodiscard]] menu::LobbyPlayers players() const;
        // Version of the last lobby state received from the host.
        [[nodiscard]] std::uint32_t rosterVersion() const noexcept { return m_state.version; }

        // Why the host link ended (the host kicked or banned this peer, or went away); empty while it is up.
        [[nodiscard]] const std::optional<JoinFailure>& left() const noexcept { return m_left; }

        // Closes the link; the guest leaves the room.
        void leave();

        // The host abandoned the start: `message` names the slot at fault and why, `name` that slot's
        // player as the lobby knew him when the start was abandoned (empty when the slot held no human).
        struct GuestAbort {
            net::StartAborted message;
            std::string name;
        };

        // A start that seats this guest runs: from its MatchStart until MatchBegin or StartAborted.
        [[nodiscard]] bool starting() const noexcept { return m_start.has_value(); }
        // The running start's MatchStart; empty when none runs.
        [[nodiscard]] const std::optional<net::MatchStart>& start() const noexcept { return m_start; }
        // The saved hands of the room's save in the last state; empty outside save mode.
        [[nodiscard]] const std::vector<net::LobbySavedHand>& savedHands() const noexcept {
            return m_state.savedHands;
        }
        // The peer id the host knows this guest by.
        [[nodiscard]] net::PeerId self() const noexcept { return m_link.self; }
        // The running start's snapshot, once: a snapshot of another start, or a second one, was dropped.
        [[nodiscard]] std::optional<net::MatchSnapshot> takeSnapshot();
        // Answers the taken snapshot of the running start: MatchLoaded without `failure`, else StartFailed
        // with it. Only the first call per taken snapshot sends; without one, nothing is sent.
        void reportLoad(std::optional<net::StartFailedReason> failure);
        // True once, after the host's MatchBegin for a start this guest reported loaded; the start then no
        // longer runs. A MatchBegin before MatchLoaded was sent is dropped.
        [[nodiscard]] bool takeBegun() noexcept;
        // The host's StartAborted of the running start, once; the start then no longer runs.
        [[nodiscard]] std::optional<GuestAbort> takeAbort();
        // The name of the room owner's row in the last state; empty when it shows none.
        [[nodiscard]] std::string hostName() const;

        // The turn bundles poll() read since the last call, in arrival order: the host seals the first of
        // them before this guest hears MatchBegin, so they are kept whatever the start's state, and the
        // caller hands them to its match (GameSession::pushTurn). A MatchStart that seats this guest drops
        // the bundles not yet taken: they belong to an earlier match. This is the only reader of the link.
        [[nodiscard]] std::vector<net::TurnBundle> takeTurns() { return std::exchange(m_turns, {}); }
        // The host's DesyncNotice of the running match, once: the match is frozen and the caller hands the
        // notice to it. A MatchStart that seats this guest drops one not yet taken.
        [[nodiscard]] std::optional<net::DesyncNotice> takeDesync() { return std::exchange(m_desync, {}); }
        // Peer statuses received from the host since the last call, in arrival order. A MatchStart
        // that seats this guest clears any unread statuses from an earlier match.
        [[nodiscard]] std::vector<net::PeerStatus> takeStatus() { return std::exchange(m_status, {}); }
        // The host's return vote states received since the last call, in arrival order. A MatchStart that
        // seats this guest clears any unread ones from an earlier match.
        [[nodiscard]] std::vector<net::VoteState> takeVotes() { return std::exchange(m_votes, {}); }
        // The chat lines pollMatch() read since the last call, in arrival order; the lines of a poll() the
        // caller made itself come with that poll's events instead.
        [[nodiscard]] std::vector<LobbyChat> takeChat() { return std::exchange(m_chat, {}); }
        // True once after the host's ReturnToLobby: the match ended into the lobby and this guest stays in
        // the room. Receiving it dropped the match's buffered turns, statuses, votes, waited hands and
        // desync notice; the host's room state follows on the link.
        [[nodiscard]] bool takeReturn() noexcept { return std::exchange(m_returned, false); }
        // Sends this guest's yes vote to return to the lobby; nothing when the link is down.
        void sendReturnVote();
        // True when this guest holds match ownership according to the host's last status, or the lobby
        // state at MatchBegin until a status arrives. False while the link is down.
        [[nodiscard]] bool ownsMatch() const noexcept {
            return !m_left && m_localHand != sim::kNoHand && m_matchOwner == m_localHand;
        }
        // Asks the server to drop a hand from the current wait, if this guest owns the match.
        void requestDrop(std::uint8_t hand);
        // The hands the host last said it waits for (net::Waiting); empty: nobody, or none said yet. A
        // MatchStart that seats this guest clears it.
        [[nodiscard]] const std::vector<std::uint8_t>& waitedHands() const noexcept { return m_waited; }
        // The speed in tenths the host last announced (net::GameSpeed); empty until it announces one, so the
        // match keeps the speed it started at.
        [[nodiscard]] std::optional<int> hostSpeed() const noexcept { return m_hostSpeed; }
        // The host link for match intents and TickDone. Acceptance in pollMatch() replaces it.
        [[nodiscard]] net::Transport& transport() noexcept { return *m_link.transport; }
        [[nodiscard]] net::PeerId hostPeer() const noexcept { return m_link.host; }

    private:
        void handle(const net::Received& received, std::vector<LobbyEvent>& events);
        void handleStart(const net::Message& message);
        // Moves the chat lines of `events` to the ones takeChat() hands out.
        void keepChat(std::vector<LobbyEvent>& events);
        void reportMissingMap();
        // True when this peer holds the room's map with the room's content.
        [[nodiscard]] bool holdsMap() const;
        // Tells the host this peer lacks the room's map, its size unknown.
        void reportAbsent();
        void sendToHost(const net::Message& message);
        void requestMap();
        void takeState(const net::LobbyState& state);
        // What the page offers about a missing map.
        [[nodiscard]] menu::MapDownloadView downloadView() const noexcept;
        // Counts the host's answer to a MapFetch. True when it answers the last one sent.
        [[nodiscard]] bool takeAnswer() noexcept;
        // Handles a map download message. True when `message` was one.
        [[nodiscard]] bool handleMap(const net::Message& message, std::vector<LobbyEvent>& events);
        void takeChunk(const net::MapChunk& chunk, std::vector<LobbyEvent>& events);
        void finishDownload(std::vector<LobbyEvent>& events);
        // Ends a running download as `status`, dropping its bytes, and tells the host.
        void endDownload(MapDownloadStatus status, net::MapAbortReason reason);
        [[nodiscard]] bool downloading() const noexcept {
            return m_download.status == MapDownloadStatus::Requested ||
                   m_download.status == MapDownloadStatus::Receiving;
        }
        void retryAfter(std::uint64_t nowMs);
        [[nodiscard]] MatchLinkUpdate pollRejoin(std::uint64_t nowMs, std::uint64_t nextKey,
                                                 const OpenRejoinLink& connect);

        std::vector<content::MapEntry> m_maps;
        std::optional<MapDownloadTarget> m_downloads;
        MapDownload m_download;
        host::MapReceiver m_receiver;
        std::uint32_t m_unansweredFetches = 0; // MapFetches of this link with no offer or refusal yet
        // How far the running download was when it last moved, and the clock reading then.
        struct Progress {
            std::uint32_t attempt = 0;
            MapDownloadStatus status = MapDownloadStatus::Idle;
            std::uint32_t received = 0;
            std::uint64_t sinceMs = 0;
        };
        Progress m_progress;
        std::optional<content::MapEntry> m_installed;         // until taken
        std::optional<menu::MapDownloadView> m_shownDownload; // that of the last page given
        std::string m_locationFormat;
        MapHashLookup m_mapHash;
        const content::ImportData* m_importData;
        JoinedLink m_link;
        net::LobbyState m_state; // the last state received
        bool m_showFirst = true;
        std::optional<JoinFailure> m_left;
        std::optional<net::DisconnectReason> m_disconnectReason;
        std::unique_ptr<net::Transport> m_attempt;
        bool m_rejoinSent = false;
        std::optional<std::uint64_t> m_rejoinDeadlineMs;
        std::optional<net::RejoinRefusedReason> m_rejoinRefused;
        std::optional<net::MatchStart> m_start;
        std::optional<net::MatchSnapshot> m_snapshot; // the running start's, until taken
        bool m_snapshotTaken = false;
        bool m_reported = false; // MatchLoaded or StartFailed was sent for the running start
        bool m_loaded = false;   // what was sent is MatchLoaded
        bool m_begun = false;
        bool m_returned = false; // a ReturnToLobby arrived, not yet taken
        std::optional<GuestAbort> m_abort;
        std::vector<net::TurnBundle> m_turns;
        std::optional<net::DesyncNotice> m_desync;
        std::vector<net::PeerStatus> m_status;
        std::vector<net::VoteState> m_votes;
        std::vector<LobbyChat> m_chat; // read during the match, not yet taken
        std::uint8_t m_localHand = sim::kNoHand;
        std::uint8_t m_matchOwner = sim::kNoHand;
        std::vector<std::uint8_t> m_waited;
        std::optional<int> m_hostSpeed;
    };

}
