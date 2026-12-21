# Review: screen contract and `MatchLauncher` (phase 9, S1 and S3)

Target: `docs/design/screen-contract.md` (2026-12-21), against `shell.hpp/.cpp`, `match_screen.hpp/.cpp`,
`game_session.hpp/.cpp`, `transition.hpp`, `peer_router.hpp` and ADR-0024 at `main` (`80518804`; `shell.*` unchanged since
the recon pin `324396c4`, `match_screen.hpp` and `game_session.hpp` shifted by 1-3 lines).

Verdict: **adopt with fixes.** The stack (B) is the right shape: it is the only variant that returns to a live editor
without an extra document object, and keeping results, wait and desync overlays as widgets of `MatchScreen` is what
keeps a host's match ticking for the guests after the host's own defeat. The spot-checked citations hold. Four gaps must
be closed in the note before the ADR. The ownership graph is two-way, not one-way (F1). The run's renderers are shared
state that a suspended editor does not keep (F2). The vote-return save loses its "no tick before the save" guarantee
(F3). The "bottom never popped" invariant does not cover command-line, no-UI and language-switch runs (F4).

## Findings (most severe first)

**[major] F1. screen-contract.md:166,180-182,207-211, test 4 at :224-225: the session also points into the screen.**
The note has the screen borrow `MatchLink&` from a session that "outlives the screen". But `PeerRouter` keeps
`Host* m_host` into the match's `GameSession` from `startMatch` until the router leaves the match phase
(`peer_router.hpp:106,222`, set at `shell.cpp:1840`). Today every path that drops a hosted match first calls
`m_router->endMatch(...)`: Restart (`shell.cpp:601-604`) and `returnToLobby` (`:1436-1439`). `dropLobby` resets the router
before anything else (`:1426`). Member order does the rest (`m_match` at `shell.hpp:229` is declared before `m_router` at
`:289`, so the router dies first). With `m_pending` owned by the session, the session owns a screen whose `GameSession`
holds a `MatchLink&` back into that session. The router inside the session holds `Host*` into it. Neither declaration
order is safe. Scenario: the player closes the window during a hosted start (pending match). The session's destructor runs
its members in reverse order, and depending on that order either the router outlives the `Host` it points to, or the
pending screen outlives the link it borrows. Fix: (a) hold the built-but-hidden match in `ScreenFlow` (`m_pendingMatch`),
not in the session, which only reports `MatchBegun` and `StartAborted`. Then only Shell-side objects own screens. (b) Add
to section 5 a teardown rule: "a hosted match is popped only after `session.releaseMatch()` (router `endMatch`), and
`Shell::~Shell` empties the stack above the bottom (release, then pop) before the session is destroyed; `ScreenStack` is
declared after `MultiplayerSession` and after the window, UI, renderers and `ChatLog` it borrows". (c) Extend test 4 to
cover: pop of a hosted match calls release first; window close during a pending host start and during a guest match
leaves no dangling `Host*` or uplink (ASan run).

**[major] F2. screen-contract.md:96-97,108,112-113: "keeps everything" is not true for the run's renderers.** The terrain
renderer, the sprite layer and the panel belong to the run (ADR-0024; `shell.hpp:223-224`) and are re-pointed by every
match. The `GameSession` constructor calls `setTerrain`, `setFieldGrounds` and `setWineSoilTile` (`game_session.cpp:50-52`)
and sets the fog (`:380`). `enterMatch` sets the team colours (`shell.cpp:1952-1955`) and binds the panel's settings and
save source (`:1995-2002`). Scenario: editor, then "play this map", then 2000 ticks of a test match, then Back. The editor
is on top again, but the renderer holds the match's heights, fog and fields and the sprites hold the match's colours, so
the editor draws a world that is not its document until something re-uploads it. Fix: add to the `Screen` contract
"`onEnter` re-binds every run-owned renderer the screen draws with: full terrain upload (`TerrainState::markAllDirty`, see
the terrain-state review), fog off or its own, team colours, panel state". Add test 3b with a fake renderer that records
`setTerrain`: editor → match → pop gives a `setTerrain` of the editor's terrain. Drop "no extra object" from the variant
table's B column, or qualify it.

**[major] F3. screen-contract.md:174-176: the return-vote save can run after a tick.** Today a passed vote is acted on
between frames. `returnAfterVote` writes the paused save before any tick (`shell.cpp:367-369`, comment at `:367`). If the
write fails, it calls `m_router->failReturnVote()` and the match goes on (`:1448-1456`). With `exchange` at the head of
the frame and "comes back as the screen's Transition", the note does not say that the screen must skip
`phaseSimulation` in that frame, write through `MatchSaver` before it, and report a failed write back to the router.
`MatchOutbound` has no field for that. Scenario: the vote passes, the screen runs the frame's ticks, then returns
`ReturnToLobby`. The host's save holds tick T+k while the notice the guests act on says otherwise, or a failed write
leaves the guests waiting in a vote that neither passed nor failed. Fix: in section 5 state "on `returnPassed` in
`MatchInbound` the screen writes the paused save before the simulation phase and runs no tick in that frame; success
returns `ReturnToLobby{save, tick}`, failure sets `MatchOutbound::returnVoteFailed` and the frame goes on". Make test 7
"the vote frame runs zero ticks and the save's tick equals the notice's tick".

**[major] F4. screen-contract.md:95,131,150: "the bottom is the `MenuScreen`, never popped" does not hold for three
existing runs.** (1) A command-line start (`--map`, `--scenario`, `startMatch`) has no menu until the match closes
(`shell.cpp:546-550`, `:1593-1595`). (2) A run without UI files has no menu at all, and `ShowError` exits with 1
(`:616-619`). (3) A language switch rebuilds the menu in place (`openMenu` re-emplaces it, `:1481`, from
`switchLanguage` `:1518`). Fix: replace the invariant with "the stack is never empty while the loop runs; the bottom is
the menu once it exists; a command-line match may be the only screen, and its pop builds the menu (with UI) or ends the
run (without UI, exit code as today); `replaceBottom()` rebuilds the menu". Add these cases to test 3.

**[minor] F5. screen-contract.md:207-212: `MatchSaver` must read the autosave switch live.** `autosave` reads
`m_settings.gameplay.autosave` at call time because the in-match settings form can change it (`shell.cpp:1543-1545`). Fix:
`MatchSaver` borrows `const data::GameplaySettings&` (or the whole settings), not a copy.

**[minor] F6. screen-contract.md:147-150, open question 1 at :233-234: Restart has no carrier for the new sources.**
Restart today carries a `MatchRequest` or a path (`transition.hpp:42-53`). Campaign and lobby origin travel through
`m_menuCampaign`/`m_lobbyStartPending`, and a lobby-solo restart releases the router first (`shell.cpp:600-605`). A
`FromSetup` match has neither request nor path, so "Restart reruns the same setup" cannot be expressed. Fix: Restart
carries `MatchOrigin` and the campaign ref; for `MatchOrigin::Editor`, Restart pops to the editor and the flow asks the
editor for a fresh `FromSetup` (`EditorScreen::playSetup()`, called by `ScreenFlow` between frames). Alternatively, hide
Restart for editor matches.

**[minor] F7. screen-contract.md:157: "network" is undefined for the overlay rule.** A lobby match with one human runs
with `inputDelay 1` and no remote players, while a loaded multiplayer save is a network save. Fix: use the predicate that
already guards the in-match terrain editor (`shell.cpp:1956,1970-1971`): `overlays = editor || (flag && !link &&
!remotePlayers && inputDelay == 1)`. Test 5 covers `FromLobby` alone and with a guest, and `AsGuest`.

**[minor] F8. Host defeat with a guest playing is preserved but not pinned.** After the host's hand is decided, the host
refuses the hold and only a popup shows (`match_screen.cpp:719-725`). The results page is a widget, so the host's frame
keeps ticking and servicing the router behind it. A results *screen* pushed on top would suspend the match ("only the top
gets `frame()`") and stall every guest. Fix: state this as the reason for overlay case (1). Add to test 6 "the host's hand
loses, its player opens results, and the guest keeps receiving turns until the host leaves the results, then gets
`ReturnToLobby`" (`shell.cpp:574-575,1434-1446`).

**[minor] F9. The modal-loop frame is not mentioned.** `liveFrame` runs a frame from inside the OS size/move loop and
stashes its transition (`shell.cpp:534-541,554-557`). Fix: one line in section 5: the live frame calls the same
"services, `top().frame()`" path, and its transition is applied by the loop as today.

## Fit with the terrain-state note

Each `MatchScreen` owns its `GameSession`, which owns its `World` and through it its `TerrainState`. The editor owns its
document's `World` (the editor places finished houses and units, editor-generator.md:31-32), and "play this map" hands the
launcher a separate `MatchSetup` with its own `World` (`match_assembly.hpp:22-23`). No `TerrainState` is shared, so the
notes compose. The one coupling is F2: on resume the editor calls `markAllDirty()` and re-uploads, the same path a load
uses. The editor writes terrain only while it is the top screen, so no match is running at that time.

## What to pin with a test (beyond the note's section 7, which stands)

- **Observable (Remake r16397, `KM_GameApp.pas:653-675`):** end-of-match targets per origin. Single to the single-player
  page. Campaign win with Continue to the campaign map; loss or Back to the main menu (ours, `shell.cpp:585-594`). Lobby
  match to the lobby. Command line to the menu. Editor to the suspended editor. One flow test per origin with fake screens.
- Return to lobby by vote: paused save written at the notice's tick, room in save mode on it (`KM_GameApp.pas:690-720`;
  F3).
- Teardown with ASan: window close in a pending host start, a running host match and a guest match during reconnect (F1).
- Editor resume re-uploads its terrain (F2). Stack edge cases of F4.

## Outside the brief

- A run without UI files whose match ends dereferences the empty `m_ui` and `m_menu`: EndMatch → `endMatch` →
  `closeMatch` → `m_ui->resetPanel()` (`shell.cpp:1592`), then `m_menu->onMatchEnded()` (`:1600`). This is reachable when
  the outcome is decided with no UI (`match_screen.cpp:716-717`). F4's rule covers it; until then it is an existing bug.
