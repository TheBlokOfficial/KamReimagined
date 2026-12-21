# mp-session-a

Source main: **4638fcc1**. Line spans are inclusive and refer to this baseline.

Queue row 8. Requires ScreenFlow. The queue puts MatchLauncher first, so route start builders through the already extracted launcher and saver. This cut moves ownership and lifetime, leaving the working mailbox through a temporary active-match adapter.

| Order | Spec and integration | Acceptance |
|---:|---|---|
| 1 | Move net library, discovery/detail, beacon, listener/host room, DevGuest, joining/remote lobby, router, start metadata and match network counters into MultiplayerSession. Leave shared ChatLog, settings, log and UI alive in their run scope. Keep menu/render and screen ownership in ScreenFlow and use narrow presentation or lifecycle requests from session service. | No copies of borrowed network objects. Leave lobby service order intact: endpoint poll, save request, owner poll, developer guest and second poll, roster/chat ordering, then discovery after current list clicks. Beacon properties and lifetime remain consistent across joins, room close and errors. |
| 2 | Expose room service and launch reports without moving the frame mailbox design yet. Let the run activate the built Host and hand the resulting pending/ready outcome to ScreenFlow. Stage guest start, report load and begin/abort to the same flow. Preserve pending turns already handled by prior cuts. | Lobby stays visible during pending. Same-frame synchronous Match takes the direct activation path. Old dev-return, return vote and chat continue through the extracted implementation until row 9. |
| 3 | Define phase-aware release before deleting a screen. Start with retained room aborts; Start on close resets the router; expiry already returned to Lobby means borrow is clear. Match calls the correct endMatch overload, with KeepPeers plus notice on a retained room. Those calls clear Host but do not by themselves establish Lobby phase. Reopen or close through the existing room protocol before another router poll. Lobby never calls endMatch as a substitute for clearing an in-flight Start. | Expiry, cancellation, hosted pop and window close all clear the router borrow before screen destructor. Preserve current phase/state transitions and peer notices. Guest transport remains alive until the pending or active screen dies. |
| 4 | Declare multiplayer after its run-owned dependencies and before the stack and ScreenFlow pending owner. Router dies before endpoints; DevGuest before room; listener outlives room; EnetLibrary outlives all sockets and transports. In Shell destructor explicitly release and destroy a pending and any active match before destroying multiplayer, including a sole command-line match path where no menu exists. | Test release before pending/active screen destruction and screen before session, with expiry and explicit cancellation in Start and room-preserving/closing paths in Match. Use observer or existing loopback seams. Exercise close during pending host, running host and guest reconnect under ASan when available. |
| 5 | Verify ordinary lobby/start/match/return plus reconnect and LAN discovery using the existing paths. | Run focused game/host tests and full quick suite with tools/check.ps1 after format. |

The network owners and their internal borrow order move together. Leave the active frame's typed exchange, GuestUplink migration and paused-save decision to row 9 so this slice can pin destruction independently.

## Size and fit

**Status size: 1334/1471.** The read count is unique baseline lines beyond the 238 excerpt lines below. The spans list the relevant regions, including pasted lines where a region overlaps. Write estimates count authored or transplanted destination lines and new test lines. Use the corresponding regions in the updated implementation after prerequisites land.

At 24 tokens per source or written line plus the 40k fixed allowance, the estimate is **113.032 k tokens** of 150k for Sonnet. Read the updated design and prerequisites as part of the fixed allowance.

| Extra source file | Inclusive baseline spans | Unique lines |
|---|---|---:|
| src/game/src/shell.cpp | 313–409, 658–778, 780–1475, 1477–1501, 1586–1600, 1662–1685, 1818–1853 | 912 |
| src/game/src/shell.hpp | 86–204, 222–302 | 153 |
| src/game/src/remote_lobby.cpp | 21–90, 236–317 | 152 |
| src/host/src/peer_router.cpp | 65–88, 110–188, 272–289 | 32 |
| src/game/CMakeLists.txt | 1–49 | 49 |
| tests/CMakeLists.txt | 320–355 | 36 |

| Proposed write destination | Lines |
|---|---:|
| multiplayer_session.hpp | 173 |
| multiplayer_session.cpp | 850 |
| screen_flow.hpp | 14 |
| screen_flow.cpp | 54 |
| shell.hpp | 25 |
| shell.cpp | 139 |
| match_launcher.hpp | 10 |
| match_launcher.cpp | 25 |
| src/game/CMakeLists.txt | 3 |
| tests/CMakeLists.txt | 3 |
| tests/game/multiplayer_session_lifetime_test.cpp | 175 |

## Source excerpts

**src/game/src/shell.hpp:243–289**

~~~cpp
        content::MapCatalog m_mpMaps;
        // The library is created on first network use and must outlive every transport and beacon socket.
        std::optional<net::EnetLibrary> m_enet;
        std::optional<net::BeaconListener> m_discovery;
        // Details and ping of the selected LAN row; lives with m_discovery.
        std::optional<LanRoomDetails> m_lanDetails;
        std::optional<net::BeaconAnnouncer> m_hostBeacon;
        net::BeaconSnapshot m_hostBeaconSnapshot;
        bool m_hostBeaconWarned = false;
        // The hosted lobby's listener outlives the room.
        std::unique_ptr<net::EnetTransport> m_listener;
        // The lobby room the player hosts while the lobby page is shown and while a match started from it
        // runs; dropped on Back and when that match ends elsewhere than at the lobby.
        std::optional<LobbySession> m_lobby;
        // The pending start comes from the lobby (a Restart of such a match carries it over), and the running
        // match does: its end then reopens the lobby.
        bool m_lobbyStartPending = false;
        bool m_matchFromLobby = false;
        // The room's MatchStart of the hosted lobby's start under way, from the room's Start until MatchBegin
        // or the start's abort; none otherwise (a Restart included, which runs on this machine alone).
        std::optional<net::MatchStart> m_netStart;
        // A network start waits for MatchBegin: the menu's loading page shows instead of the match, built or
        // not (a guest shows it from MatchStart on, before its snapshot arrives).
        bool m_awaitingBegin = false;
        // The running match host's dropped() count already logged; the log reports only its growth.
        std::size_t m_hostDropped = 0;
        // The running match host's D already logged; the log reports each change.
        std::uint32_t m_hostDelay = 1;
        // The test guest of the open lobby (developer mode only); declared after the lobby so it is destroyed
        // first, while the room still exists.
        std::optional<DevGuest> m_devGuest;
        // The join the player started from the server list, and the lobby it ends in; declared after the
        // library, which their transports must not outlive. Never both at once. Joining runs no match: a
        // guest's Start is not wired yet.
        std::optional<JoinFlow> m_join;
        bool m_passwordShown = false; // the join's Password window is open
        struct JoinTarget {
            std::string address;
            int port = 0;
        } m_joinTarget; // the joined room's address, for its title and for opening a rejoin link
        std::optional<RemoteLobby> m_remote;
        // The first roster after a match or aborted start sets the baseline for lobby arrivals and
        // departures.
        bool m_syncingRemoteRoster = false;
        // The only reader of the hosted lobby's endpoints (the owner's, the guest's, the listener's);
        // destroyed before all of them.
        std::optional<host::PeerRouter> m_router;
~~~

**src/host/src/peer_router.cpp:110–180**

~~~cpp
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
~~~

**src/host/src/peer_router.cpp:272–289**

~~~cpp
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
~~~

**src/game/src/shell.cpp:1006–1048**

~~~cpp
    void Shell::serviceRouter() {
        m_router->poll(nowMs());
        for (const host::PeerLoss& loss : m_router->takeLost()) {
            if (!m_match) {
                m_log.log(core::LogLevel::Debug, "lobby peer {} left", loss.peer);
            }
        }
        if (const std::vector<host::StartAbort> aborts = m_router->takeAborts(); !aborts.empty()) {
            abortToLobby(aborts);
        }
    }

    void Shell::abortToLobby(const std::vector<host::StartAbort>& aborts) {
        const std::optional<net::MatchStart> start = std::exchange(m_netStart, std::nullopt);
        std::vector<std::string> lines;
        for (const host::StartAbort& abort : aborts) {
            std::string name;
            if (start) {
                for (const net::MatchStartSlot& slot : start->slots) {
                    if (slot.kind == net::LobbySlotKind::Human && slot.peer == abort.peer) {
                        name = slot.name;
                    }
                }
            }
            std::string line = startAbortLine(m_ui->texts(), abort.message, std::move(name));
            m_log.log(core::LogLevel::Info, "start aborted: {}", line);
            lines.push_back(std::move(line));
        }
        if (m_match) {
            closeMatch();
        }
        m_awaitingBegin = false;
        m_pendingStart = false;
        m_menuRequest.reset();
        m_lobbyStartPending = false;
        m_matchFromLobby = false;
        // The router reopened the room already; the owner's view only has to catch up with it.
        m_lobby->syncState();
        m_menu->returnToLobby(m_lobby->players());
        for (std::string& line : lines) {
            addLobbySystemLine(std::move(line));
        }
    }
~~~

**src/game/src/shell.cpp:1417–1446**

~~~cpp
    void Shell::dropLobby() {
        m_syncingRemoteRoster = false;
        m_hostBeacon.reset();
        m_join.reset();
        m_passwordShown = false;
        if (m_remote) {
            m_remote->leave();
            m_remote.reset();
        }
        m_router.reset();
        m_devGuest.reset();
        m_lobby.reset();
        m_listener.reset();
        m_lobbyStartPending = false;
        m_matchFromLobby = false;
    }

    void Shell::returnToLobby(const net::ReturnToLobby& notice) {
        // The guests are told and stay in the room: one left in the match would wait for turns forever.
        if (m_router) {
            m_router->endMatch(host::KeepPeers{}, notice);
        }
        closeMatch();
        m_matchFromLobby = false;
        m_lobby->reopen(roomEntropy());
        if (!notice.saveName.empty()) {
            selectReturnSave(notice.saveName);
        }
        m_menu->returnToLobby(m_lobby->players());
    }
~~~

**src/game/src/shell.cpp:1839–1853**

~~~cpp
        if (wire) {
            if (!m_router->startMatch(m_match->matchHost(), std::move(*wire))) {
                abandonStart(net::StartFailedReason::Decode);
                return true;
            }
            // With nobody to wait for the router begins at once; else the match waits for MatchBegin.
            m_awaitingBegin = m_router->phase() != host::RouterPhase::Match;
            if (m_awaitingBegin) {
                m_menu->showLoading(m_ui->texts().text(kWaitingText));
            } else {
                m_netStart.reset();
            }
        }
        return true;
    }
~~~

**src/game/src/shell.cpp:396–409**

~~~cpp
        if (waiting && m_router && m_router->phase() == host::RouterPhase::Match) {
            m_awaitingBegin = false;
            m_netStart.reset();
        }
        serviceHostBeacon();
        if (m_match && m_ui && m_ui->panel().takeSettingsClosed()) {
            saveSettings(); // the form closed: written once, as when the Options page closes
        }
        playClicks();
        if (std::exchange(m_lobbySystemCue, false) && m_soundDirector) {
            m_soundDirector->playChat(SoundDirector::ChatCue::System);
        }
        updateMusic();
        return transition;
~~~
