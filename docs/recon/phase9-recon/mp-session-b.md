# mp-session-b

Source main: **4638fcc1**. Line spans are inclusive and refer to this baseline.

Queue row 9. Requires MatchLauncher, MatchSaver and the mechanically extracted MultiplayerSession.

| Order | Spec and integration | Acceptance |
|---:|---|---|
| 1 | MatchLink is session-owned and screen-borrowed; local matches may pass null. Partition outgoing chat, drops and vote requests and inbound turns, results, notices, wait/RTT/speed, desync, links and end events. Move active-match mailbox consumption to one exchange at the head of MatchScreen::frame, before simulation. Preserve producer queues, with input-generated outbound emitted at the next exchange. | No Shell setters/take calls for active match messaging, no repeated exchange. Host defeat/results still serves turns while guests play. Quit on link loss leaves the link promptly and bypasses retries. |
| 2 | Buffer guest turns while awaiting/building a snapshot and while pending before or in the MatchBegun batch. Keep initial snapshot inbox separate and merge delivered bundles by its existing key handling at first exchange. Clear buffered turns on abort, host loss or replacement start as well as when the session is discarded. Distinguish abort (room plus message) from host loss while waiting (lobby-ended and host name on ServerStopped). | Loopback checks turn before snapshot, before Begin and in the same batch, without duplication. Synchronous host start still enters immediately. Next start sees no abandoned turn. |
| 3 | Replace GameSession GuestLink's stored transport with GuestUplink supplied by MatchLink. Resolve the current transport and host peer per send, pacer operation or resend; never retain an endpoint across poll/reconnect. On RejoinAccepted resume pending intents by lastIntentSeq at the local tick. | Reconnect works without pointer rebinding and resends only unacknowledged intents. Running host loss becomes ShowError. |
| 4 | Evaluate host returnPassed before simulation. MatchSaver seals intents at frozen T and writes the paused save. On success skip all ticks that frame and return ReturnToLobby with save and T, then release KeepPeers before destroying the match and select the file in the reopened room. On failure reportReturnVoteWriteFailed flushes Failed before returning and permits normal simulation in that same frame. | Successful vote frame runs zero ticks and pause save T matches wire notice. Failed write emits Failed before the first resumed tick, while ordinary exchange runs once. Keep dev return behavior. |
| 5 | Guest ReturnToLobby causes a paused write at the guest tick before pop. Keep host selection distinct; failed guest write logs and still leaves. Preserve incoming final status and vote notices before return. Autosave once at entry to Reconnecting and on deliberate HostQuit. Repeated wait, retry exhaustion after that wait and refusal produce no extra write. | Loopback trace checks guest tick and save attempt order, retained room roster/reset, and exactly the required guest autosave attempts. |
| 6 | Preserve row 8 phase-aware release after typed exchange and keep save routing and legacy controls independent of MatchLink presence. | Run game/host filters and full quick suite with tools/check.ps1 after format. |

This cut converts the active match boundary and moves the save decision to the same frame owner. It relies on row 8 for network objects and room sequencing and preserves transport and save formats.

## Size and fit

**Status size: 1862/1172.** The read count is unique baseline lines beyond the 292 excerpt lines below. The spans list the relevant regions, including pasted lines where a region overlaps. Write estimates count authored or transplanted destination lines and new test lines. Use the corresponding regions in the updated implementation after prerequisites land.

At 24 tokens per source or written line plus the 40k fixed allowance, the estimate is **119.824 k tokens** of 150k for Sonnet. Read the updated design and prerequisites as part of the fixed allowance.

| Extra source file | Inclusive baseline spans | Unique lines |
|---|---|---:|
| src/game/src/shell.cpp | 313–409, 1187–1475, 1522–1583, 1818–1853 | 337 |
| src/game/src/shell.hpp | 242–302 | 61 |
| src/game/src/remote_lobby.cpp | 21–362 | 290 |
| src/game/src/remote_lobby.hpp | 1–175 | 175 |
| src/game/src/game_session.cpp | 86–141, 169–295 | 127 |
| src/game/src/game_session.hpp | 72–174, 349–379 | 134 |
| src/game/src/match_screen.cpp | 152–217, 660–731 | 115 |
| src/game/src/match_screen.hpp | 57–170, 248–322 | 189 |
| src/host/src/peer_router.cpp | 65–89, 110–180, 272–289, 344–357 | 114 |
| tests/host/return_vote_test.cpp | 1–110 | 110 |
| tests/game/mp_long_run_test.cpp | 1–125 | 125 |
| src/game/CMakeLists.txt | 1–49 | 49 |
| tests/CMakeLists.txt | 320–355 | 36 |

| Proposed write destination | Lines |
|---|---:|
| match_link.hpp | 105 |
| multiplayer_session.hpp | 51 |
| multiplayer_session.cpp | 227 |
| remote_lobby.hpp | 19 |
| remote_lobby.cpp | 35 |
| game_session.hpp | 25 |
| game_session.cpp | 44 |
| match_screen.hpp | 39 |
| match_screen.cpp | 118 |
| match_launcher.hpp | 10 |
| match_launcher.cpp | 25 |
| match_saver.hpp | 8 |
| match_saver.cpp | 20 |
| screen_flow.hpp | 18 |
| screen_flow.cpp | 45 |
| shell.hpp | 10 |
| shell.cpp | 32 |
| src/game/CMakeLists.txt | 3 |
| tests/CMakeLists.txt | 3 |
| tests/game/multiplayer_session_exchange_test.cpp | 220 |
| tests/game/match_return_vote_test.cpp | 115 |

## Source excerpts

**src/game/src/shell.cpp:326–348**

~~~cpp
                for (const host::LostPeer& dropped : m_match->takeDropped()) {
                    if (m_router->dropPeer(dropped.peer)) {
                        m_log.log(core::LogLevel::Info, "{}",
                                  m_ui->texts().text(kHostDroppedText, m_match->playerName(dropped.hand)));
                    }
                }
                if (m_match->takeReturnVote()) {
                    static_cast<void>(m_match->matchHost().castReturnVote(LobbySession::kOwnerPeer, nowMs()));
                }
                serviceRouter();
                m_match->setChat(m_chatLog, m_lobby->players());
                for (const LobbyEvent& event : m_lobby->poll()) {
                    if (const auto* line = std::get_if<LobbyChat>(&event)) {
                        addMatchChatLine(m_lobby->players(), *line);
                    }
                }
                postPeerNotices(*m_match, m_router->takeStatus());
                bool returnPassed = false;
                for (const net::VoteState& vote : m_router->takeVoteStates()) {
                    m_match->postVoteState(vote);
                    returnPassed = returnPassed || vote.outcome == net::VoteOutcome::Passed;
                }
                m_match->setPeerRtt(m_router->matchRttMs());
~~~

**src/game/src/shell.cpp:367–379**

~~~cpp
                // Between two frames: no tick has run since the vote passed and none runs before the save.
                if (returnPassed) {
                    returnAfterVote();
                } else if (m_match->takeDevReturn() && !playerMode()) {
                    returnToLobby();
                }
            }
            if (m_remote) {
                if (std::optional<Transition> ended = serviceGuestMatch()) {
                    return *std::move(ended);
                }
            }
        }
~~~

**src/game/src/shell.cpp:381–395**

~~~cpp
        if (m_match && !waiting) {
            // The posts the player entered this frame go to the room like the lobby's.
            for (ChatAction& post : m_match->takeChatPosts()) {
                menu::LobbyRequest request;
                request.kind = menu::LobbyRequest::Kind::Chat;
                request.text = std::move(post.text);
                request.value = post.target;
                request.chatMode = post.mode;
                if (m_router) {
                    m_lobby->send(request);
                } else if (m_remote) {
                    m_remote->send(request);
                }
            }
        }
~~~

**src/game/src/shell.cpp:1207–1244**

~~~cpp
        if (const auto* accepted = std::get_if<net::RejoinAccepted>(&update)) {
            m_match->resumeGuest({.toHost = &m_remote->transport(), .hostPeer = m_remote->hostPeer()},
                                 accepted->lastIntentSeq);
        }
        if (m_remote->takeReturn()) {
            m_syncingRemoteRoster = rosterVersion == m_remote->rosterVersion();
            // The host's room state follows on this link and reaches the lobby page through remoteLobbyFrame.
            m_log.log(core::LogLevel::Info, "the host returned the match to the lobby");
            // The guest's own paused, at its own tick; the lobby loads the host's.
            if (const std::string name(kPausedSaveName); !m_match->saveNamed(name)) {
                m_log.log(core::LogLevel::Warning, "cannot write the save {}", name);
            }
            closeMatch();
            m_menu->returnToLobby(m_remote->players());
            return Transition::none();
        }
        passTurnsToMatch();
        const auto* wait = std::get_if<WaitMode>(&update);
        // The host-lost autosave, from which a guest can host the match on: once when the link is lost
        // (before a reconnect, which may still succeed) and when the host quit on purpose (610). A refusal
        // writes none: this player was put out of the match. A link that cannot come back after a
        // Reconnecting wait was saved when the wait began.
        const bool linkLost = wait != nullptr && *wait == WaitMode::Reconnecting &&
                              m_match->waitMode() != WaitMode::Reconnecting;
        const auto* error = std::get_if<GuestMatchError>(&update);
        if (linkLost || (error != nullptr && *error == GuestMatchError::HostQuit)) {
            m_match->autosaveNow();
        }
        if (error != nullptr) {
            std::string text = guestMatchErrorText(m_ui->texts(), *error, m_remote->hostName());
            m_log.log(core::LogLevel::Info, "lost the host during the match: {}", text);
            return Transition::showError(std::move(text));
        }
        m_match->setWaitMode(wait != nullptr ? *wait : WaitMode::Others);
        for (const std::uint8_t hand : m_match->takeGuestDrops()) {
            m_remote->requestDrop(hand);
        }
        return std::nullopt;
~~~

**src/game/src/shell.cpp:1261–1278**

~~~cpp
    void Shell::passTurnsToMatch() {
        if (!m_match) {
            return;
        }
        for (net::TurnBundle& bundle : m_remote->takeTurns()) {
            static_cast<void>(m_match->pushTurn(std::move(bundle)));
        }
        if (m_match->takeReturnVote()) {
            m_remote->sendReturnVote();
        }
        m_match->setGuestWaited(m_remote->waitedHands());
        m_match->setGuestCanDrop(m_remote->ownsMatch());
        if (const std::optional<int> speed = m_remote->hostSpeed()) {
            m_match->setGuestSpeed(*speed);
        }
        if (const std::optional<net::DesyncNotice> desync = m_remote->takeDesync()) {
            reportDesync(*desync);
        }
~~~

**src/game/src/shell.cpp:1325–1340**

~~~cpp
        // Turns that follow MatchBegin in the same batch, or precede it, wait in the match from here on.
        passTurnsToMatch();
        if (m_remote->left()) {
            // Name the host if they leave while guests are waiting for the start.
            const bool inStart = m_remote->starting() || m_awaitingBegin;
            if (m_match) {
                closeMatch();
            }
            m_awaitingBegin = false;
            const std::string text = inStart && *m_remote->left() == JoinFailure::ServerStopped
                                         ? m_ui->texts().text(kHostQuitText, m_remote->hostName())
                                         : joinFailureText({.kind = *m_remote->left()}, m_ui->texts(), {});
            m_log.log(core::LogLevel::Info, "left the remote lobby: {}", text);
            dropLobby();
            m_menu->showLobbyEnded(text);
            return;
~~~

**src/game/src/shell.cpp:1353–1365**

~~~cpp
        if (m_remote->starting() && !m_awaitingBegin) {
            m_awaitingBegin = true;
            m_menu->showLoading(m_ui->texts().text(kWaitingText));
        }
        if (const std::optional<net::MatchSnapshot> snapshot = m_remote->takeSnapshot()) {
            startGuestMatch(*snapshot);
        }
        if (m_remote->takeBegun()) {
            if (m_match) {
                m_match->setChat(m_chatLog, m_remote->players());
            }
            m_awaitingBegin = false; // the next frame runs the match
        }
~~~

**src/game/src/shell.cpp:1448–1458**

~~~cpp
    void Shell::returnAfterVote() {
        const std::string name(kPausedSaveName);
        // The write seals the intents in flight first, so the file holds the world at its tick T with the
        // turns after it.
        if (!m_match->saveNamed(name)) {
            m_log.log(core::LogLevel::Warning, "cannot write the save {}; the return vote fails", name);
            m_router->failReturnVote();
            return;
        }
        returnToLobby({.saveName = name, .tick = m_match->worldTick()});
    }
~~~

**src/game/src/game_session.cpp:217–253**

~~~cpp
    MatchPacer GameSession::pacer() {
        if (m_guest) {
            return MatchPacer::forPeer(m_inbox, *m_guest->toHost, m_guest->hostPeer);
        }
        return MatchPacer::forHost(*m_host, m_inbox, *m_link.first, *m_link.second);
    }

    void GameSession::dropInFlight(std::uint32_t clientSeq) {
        m_intents.acknowledge(clientSeq);
    }

    void GameSession::enqueue(std::uint8_t hand, const sim::Command& command) {
        // The host drops a host-only command without an ack, so sending one would leave it in flight, shown
        // as pending, for good.
        if (host::isHostOnly(command)) {
            return;
        }
        m_issued.push_back(command);
        if (m_guest) {
            m_intents.send(*m_guest->toHost, m_guest->hostPeer, hand, command);
        } else {
            m_intents.send(*m_link.second, kHostPeer, hand, command);
        }
    }

    void GameSession::resumeGuest(GuestLink link, std::uint32_t lastIntentSeq) {
        m_guest = link;
        m_intents.resume(*link.toHost, link.hostPeer, lastIntentSeq, m_world.tickCount());
    }

    bool GameSession::pushTurn(net::TurnBundle bundle) {
        return m_guest && pacer().pushTurn(std::move(bundle));
    }

    void GameSession::restoreGuestInbox(host::TurnInbox inbox) {
        m_inbox = std::move(inbox);
    }
~~~

**src/game/src/game_session.cpp:262–280**

~~~cpp
    void GameSession::sealForSave() {
        const auto acked = [this](std::uint32_t seq) { dropInFlight(seq); };
        if (!m_host) {
            // A guest seals nothing, but turn T must go into the world: the save's turns block starts after
            // T, so a held turn T left in the inbox would be lost.
            pacer().enqueueDueTurn(m_world, acked);
            return;
        }
        pacer().sealForSave(m_world, acked);
    }

    content::SavedTurns GameSession::savedTurns() const {
        if (!m_host) {
            return host::saveGuestTurns(m_inbox, m_networkStart ? m_networkStart->inputDelay : 1U,
                                        m_world.tickCount());
        }
        return host::saveTurns(m_host->scheduler(), m_inbox, m_world.tickCount());
    }

~~~

**src/host/src/peer_router.cpp:344–357**

~~~cpp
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
~~~

**src/game/src/remote_lobby.cpp:207–230**

~~~cpp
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
~~~

**src/game/src/remote_lobby.cpp:263–290**

~~~cpp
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
~~~

**src/game/src/match_screen.cpp:182–204**

~~~cpp
    Transition MatchScreen::frame() {
        phaseWindow();
        const FrameContext context = beginFrame();
        phaseInput(context);
        phaseSimulation(context);
        phaseStatus(context);
        phaseEvents();
        phaseCursor(context);
        phaseRender();

        m_title.onFrame(m_window, context.nowNs, m_session.world().tickCount(),
                        editStatus(m_input, m_session.world().terrainView()) +
                            (m_session.fogAnimation().panelOpen()
                                 ? " | " + m_session.fogAnimation().panelText()
                                 : std::string()));
        if (m_restarting && m_restart) {
            return *m_restart;
        }
        if (!m_loadPath.empty()) {
            return Transition::loadSave(std::move(m_loadPath)); // the shell closes this match silently
        }
        return m_ended ? Transition::endMatch(*m_ended, m_continued) : Transition::none();
    }
~~~
