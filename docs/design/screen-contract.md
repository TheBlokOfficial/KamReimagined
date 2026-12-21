# Screen contract and `MatchLauncher` (phase 9, seams S1 and S3)

Design note, 2026-12-21. Reviewed ([review](reviews/screen-contract-review.md), "adopt with fixes", all fixes applied
below); decided in [ADR-0051](../decisions/0051-screen-contract-and-match-launcher.md). Scope and order are in
[core-split.md](core-split.md);
code facts are pinned to `main` after `324396c4` ([core-files recon](../recon/phase9-recon/core-files.md)). What the
editor needs: [editor-generator.md](editor-generator.md). Current screen rules: [ADR-0024](../decisions/0024-main-menu.md)
"Screens".

## 1. Problem and constraints

**No screen type.** `Shell` holds `std::optional<menu::Menu>` and `std::optional<MatchScreen>` as concrete types
(`src/game/src/shell.hpp:228-229`); `currentFrame()` picks one by `m_match && !waiting ? m_match->frame() : menuFrame()`
(`shell.cpp:380`). ADR-0024 names a `MenuScreen` (`0024-main-menu.md:16-19`); the code has none, and `menu` knows nothing
of screens (`overview.md:55`).

**Every new screen edits the same two files.** Transitions are applied in one `switch` in `runLoop` (`shell.cpp:558-650`)
and the menu's requests in a second one (`:672-756`). Music and clicks branch on `m_match` (`:414,429,519`). A new
screen touches `transition.hpp`, `shell.hpp/.cpp`, `menu` and the options (recon section 4).

**The menu outlives the match.** It keeps campaign progress, the lobby page and the chat log while a match runs
(`shell.hpp:225,239-241`), and every end of a match returns to a menu page: `EndMatch` (`shell.cpp:570-596`), `Restart`
(`:597-614`), `returnToLobby` (`:1434-1446`). The editor needs the same plus the way back to an editor that is still open.

**A built match can be hidden.** During a network start the match is built, but the menu's loading page is drawn until
`MatchBegin` (`m_awaitingBegin`, `shell.cpp:316,380,396,1845-1848`); every other site must test for it.

**The match's network side is a mailbox with Shell as the courier.** `MatchScreen` has about a dozen setters and `take*`
calls (`match_screen.hpp:98-170`) that `currentFrame` (`shell.cpp:317-379`), `serviceGuestMatch` (`:1187-1245`) and
`passTurnsToMatch` (`:1261-1279`) call every frame. `GameSession::GuestLink` holds a raw `net::Transport*` copied from
the remote lobby (`game_session.hpp:73-76`, used at `game_session.cpp:218-248`) and must be rebound by hand on a
reconnect (`shell.cpp:1207-1210`). The save and autosave writers reach the match as lambdas capturing `Shell::this`
(`shell.cpp:2009-2016`).

**Match build is one 435-line cluster.** `startMatch` (`:1603-1853`), `loadMatch` (`:1855-1914`), `startGuestMatch`
(`:1368-1415`) and `enterMatch` with 15 parameters (`:1924-2019`; `shell.hpp:167-176`) each assemble the save template,
colours, controllers and screen, and several flags (`m_menuCampaign`, `m_matchCampaign`, `m_matchFromLobby`,
`m_lobbyStartPending`, `shell.hpp:239-260`) say where the match goes next.

**Options coupling.** `GameSession` reads two options (`game_session.cpp:41,52`), `MatchScreen` one
(`match_screen.cpp:971`), yet both include `application.hpp` (recon section 1, A1).

**Fixed by earlier decisions.** Transitions are applied between frames and a screen never creates or destroys screens
(`0024-main-menu.md:18-21`; `transition.hpp:16-17`); pause is the host's, not the screen's. A new module or edge needs an
ADR, and the editor lives in `game` until one exists (`overview.md:56,87-88`), so `Screen` can sit in `game` and the
`menu` module stays as it is.

## 2. Requirements

- **Editor.** `OpenEditor` opens an authoring source. Quick play launches a saved map through `MatchLauncher`.
  The player can return to the suspended editor with its document, view and tool. (`core-split.md:34-38`)
- **Overlay toggle.** Any screen can host the future gizmo widget: always in the editor, in a match only behind a
  command-line flag, never in a network match (`core-split.md:35-37`).
- **Multiplayer.** The flow lobby, start, match, results, return to lobby or rematch keeps working, including abort of a
  start, return vote, reconnect and host loss, with no new thing for the player.
- **Typed network side.** No raw transport pointer and no `this`-capturing lambda between match and shell.
- **No speculative generality.** Nothing for screens that do not exist (modal stack, transitions with effects).

**Observable in Remake that must stay** (r16397): the end of a game returns to a menu page chosen by mode: single to
the single-player page, campaign to the campaign map after a win or the main menu after a loss, multiplayer to the
multiplayer page, replay end to the replays page, editor quit to the map-editor page (Observable, `KM_GameApp.pas:653-675`).
A return to the lobby saves a paused game, freezes it and opens the lobby with that save selected (Observable,
`KM_GameApp.pas:690-720`; ours `shell.cpp:1448-1458`). Remake runs one global game object beside a persistent menu
interface (Internal, `KM_GameApp.pas:678`); we keep the persistence, not the global. Whether Remake's editor can play-test a
map was not verified; the editor's quit target above is the only editor flow found (`KM_GUIMapEdMenuQuit.pas:58`).

## 3. Practice of mature engines

**OpenRA.** A static `Ui` holds the widget tree `Root` and a stack of open windows: `OpenWindow` hides the window below
and pushes, `CloseWindow` pops and shows the one below again, `ResetAll` clears the stack (`OpenRA.Game/Widgets/Widget.cs`,
bleed branch, read 2026-12). The game world is a different object from the UI; widgets are menus and HUD, not whole
modes.

**0 A.D.** `CGUIManager` keeps a page stack. `SwitchPage` destroys all pages and loads one; `OpenChildPage` keeps the
pages below, which still draw and tick but get no input, and returns a promise settled when the child closes. The stack
may not move pages in memory on push or pop, because a page can push from its own handler
([CGUIManager](https://docs.wildfiregames.com/pyrogenesis/classCGUIManager.html); the pop guard, "fewer than two pages", is
in [JSInterface_GUIManager.cpp](https://sources.debian.org/src/0ad/0.27.1-3/source/gui/Scripting/JSInterface_GUIManager.cpp)).

**Godot.** `change_scene_to_file()` replaces the current scene and deletes the old one; nodes outside it (autoloads) keep
running ([Changing scenes manually](https://docs.godotengine.org/en/stable/tutorials/scripting/change_scenes_manually.html)).
The analogue here: network and audio services are not part of a screen.

**Pushdown automaton.** One state pointer cannot return to "whatever was before"; a stack of states, push and pop, can
([Game Programming Patterns, State](https://gameprogrammingpatterns.com/state.html)).

**Lessons.** Replace-all (0 A.D. `SwitchPage`, Godot) fits mode changes with no way back; a stack (OpenRA, 0 A.D. child,
pushdown) fits "play this map, then return". Services live outside screens. In-screen windows are widgets of the screen,
not screens: OpenRA's stack holds windows, ours would hold modes.

## 4. Variants

**A. Two slots.** `Shell` owns the menu and one `std::unique_ptr<Screen> m_stage` (match or editor). `Screen` has a
virtual `frame()`. Switching replaces the stage. Editor play destroys the editor, so its document must live in a separate
Shell-owned object that the editor screen is rebuilt from.

**B. Stack.** `ScreenStack` in `Shell` owns `std::vector<std::unique_ptr<Screen>>`. Once installed, the `MenuScreen`
occupies the bottom slot. Only the top gets `frame()`; those below are suspended (not run, not drawn: every
screen covers the window). The editor keeps its state under a test match by being suspended.

**C. Closed variant.** `std::variant<MenuScreen, MatchScreen, EditorScreen>` plus `std::visit`. No virtual calls, no new
type for Shell to know, but each new screen edits the variant and every visitor in `Shell`.

| | A. Two slots | B. Stack | C. Variant |
|---|---|---|---|
| Determinism isolation | same: screens do not touch `sim`; only the launcher builds a `World` | same | same |
| Modularity (overview.md) | `Screen` in `game`, no new edge | same | `game` sees all screens by type, no interface for a later `editor` module |
| Testability | fake `Screen` in a flow test | same, covers the order of leave and resume | needs real screens, so GL and a window |
| Simplicity | least code, but an extra "editor document" object | about 60 lines of stack | smallest at three screens, grows with each |
| Fit to the editor | "play this map" loses the editor's view and tool | keeps the editor's document, view and tool; the run's renderers are re-bound on resume (`onEnter`, section 5) | as A |

## 5. Recommendation: B, the stack

**Why B.** It is A's slot generalised, so ADR-0024's rule stays, and it removes the one thing A cannot do cheaply: return
to a live editor. Its cost is a few lines and the stack invariant below. C is rejected for the editor's growth,
A as the runner-up if the owner wants play-test to rebuild the editor from its document.

**Types (in `game`, sketch).**

```cpp
class Screen {                                   // frame is the whole frame: poll, update, draw, present
public:
    virtual ~Screen() = default;
    [[nodiscard]] virtual Transition frame() = 0;
    virtual void onEnter() {}                    // became the top (first time or again); re-binds the run's renderers
    virtual void onLeave() {}                    // covered or about to be destroyed
    virtual ui::ClickSound takeClickSound() { return ui::ClickSound::None; }
    virtual MusicPanel* musicPanel() { return nullptr; }   // track step in, title out; null: no music controls
};
class ScreenStack {                              // owns; apply() only between frames
public:
    void push(std::unique_ptr<Screen>);          // calls onLeave on the old top, onEnter on the new
    void pop();                                  // requires a screen below the top
    void replaceBottom(std::unique_ptr<Screen>);   // rebuilds the menu or replaces the sole command-line match with it
    [[nodiscard]] Screen& top();
};
```

`Shell` keeps the run-long things (window, UI services, assets, renderers, settings, sound, `ScreenStack`,
`MultiplayerSession`) and shrinks to `frame loop: services, top().frame(), apply(transition)`. The `m_match` tests for
music and clicks (`shell.cpp:414,429,519`) become the two virtuals; the cursor, title and panel reset of `closeMatch`
(`:1590-1592`) become `MatchScreen::onLeave`.

**Stack invariant.** Once installed, the menu slot is permanent for the live loop. A command-line match (`--map`,
`--scenario`) may be the sole screen. When it ends, the flow installs the menu in its slot as one between-frame
operation, or ends the run if UI files are unavailable. The live loop never observes an empty stack. Preserve the
exit codes, including 1 for `ShowError` without UI. `replaceBottom()` also rebuilds the menu in place on a language
switch. (`shell.cpp:546-550,616-619,1481,1518,1590-1600`)

**Run-owned renderers.** On each `onEnter`, including resume, bind the World that the screen draws. Set its field
grounds and wine soil before the full `setTerrain` upload with the World's terrain view, the screen's map seed and its
saved look. A dirty update reuses the renderer's seed and saved look even with every tile marked dirty. After
`setTerrain` recreates the fog texture, restore the screen's fog policy and bind the current texture to the sprite layer.
Restore team colours and panel state, including the match's save source, last save name and settings. The editor uses
this same binding when it resumes. (`game_session.cpp:50-52,380,422`, `shell.cpp:1952-1955,1995-2002`,
`terrain_renderer.cpp:426-481`)

**Teardown order.** The router borrows a `Host*` into the match's `GameSession` during both `Start` and `Match`.
Before destroying a pending or active match, the flow calls `MultiplayerSession::releaseMatch()`. Release in `Start`
aborts if the room stays open or resets the router if the session closes. If expiry has already brought the router
back to `Lobby`, its borrow is clear and the flow can destroy the pending screen. Release in `Match`
uses the appropriate `endMatch` overload, including the keep-peers notice when returning to the room. Both overloads
require `Match`. On window close, `Shell::~Shell` releases and destroys the pending screen and any match above the
bottom before destroying the multiplayer session. Declare the stack and pending owner after the session and the
window, UI, renderers and `ChatLog` the screens borrow. (`peer_router.cpp:110-175,272-289`, `shell.cpp:1005-1044,1424-1445`)

**Return vote.** On `returnPassed` in `MatchInbound`, the screen writes the paused save through `MatchSaver` before
the simulation phase. The writer seals intents in flight at the frozen world tick. Success returns
`ReturnToLobby{save, tick}` with the saved tick and skips simulation for the frame. On write failure the screen
immediately reports the result through `MatchLink::reportReturnVoteWriteFailed()`. This outbound call flushes the
router's `Failed` announcement before it returns, so simulation can resume in the same frame. The regular
`exchange` still runs once at frame start. (`shell.cpp:367-380,1448-1457`, `peer_router.cpp:344-357`)

**Guest save boundaries.** On the host's return notice the guest writes its own paused save at its local tick before
the screen is popped, even though the room selects the host's save. A failed guest write is logged and the move to
the room still proceeds. The guest triggers an autosave on entering `Reconnecting` and on deliberate `HostQuit`,
before any resulting exit. Continued wait, reconnect exhaustion after that wait and refusal cause no additional
autosave. (`shell.cpp:1211-1239`)

**Live frame.** The frame run from inside the OS size and move loop (`liveFrame`, `shell.cpp:534-541,554-557`) calls the
same "services, `top().frame()`" path; its transition is stashed and applied by the loop as today.

**Transition stays a request vocabulary.** To today's kinds (`transition.hpp:19`), add `OpenEditor{source}`,
`PlayMap{request}` and `ReturnToLobby{notice}`. `ScreenFlow` replaces the switch at `shell.cpp:558-650`. It
handles `OpenEditor` by opening an authoring source (a new map of the chosen size or an existing map file and its
kind) as an `EditorScreen`. It handles `PlayMap` by launching the saved file through `MatchLauncher` as `FromMap`.
The loading page stays two-step. The flow stores a `PendingLaunch`, the menu draws its loading page and the next
frame launches. (`shell.cpp:561-568,624-638`)

**Where a finished match goes** follows `MatchOrigin { Menu, Lobby, Editor, CommandLine }` and the campaign reference
carried with the screen. A request to return from Quick play to the editor pops to the suspended editor. `Menu` and
`Lobby` pop and call the menu's `onMatchEnded` / `showCampaignMap` / `returnToLobby` (`menu.hpp:184,191`).
`CommandLine` opens the menu as `closeMatch`
does today (`shell.cpp:1593-1595`). This removes the four flags at `shell.hpp:239-260`. `Restart` carries the origin and
the campaign reference besides today's request or path (`transition.hpp:42-53`); a lobby-solo restart releases the router
first, as now. For `MatchOrigin::Editor` the request is the saved map's `FromMap` request, so Restart reruns it and no
editor callback is needed.

**Overlays.** Three cases, none a screen. (1) Panels, menus, results, wait and desync overlays are widgets in the owning
screen's tree, as `MatchScreen` already does (`match_screen.hpp:208-214`); the editor's tool panels are the same. The
contract adds no layer stack, because no overlay outlives its screen. (2) The gizmo toggle is a component a screen
composes (`OverlayToggle`, plus the draw lists it hands to the map renderer and minimap). It reads `sim` and `ai`
views. (3) The future gizmo is available in the editor and, with its command-line flag, in local matches. Multiplayer
matches, including guests and resumes from multiplayer saves, have no gizmo. Results stay a widget of
`MatchScreen`. A host whose hand is decided must keep ticking and servicing the router for guests still playing.

**Legacy development controls.** Preserve `--terrain-editor` and the existing developer inputs during the refactor.
The terrain editor uses the existing gate `flag && !remotePlayers && inputDelay == 1`, where `remotePlayers` is true
for guests or a network start with more than one slot. A fresh solo lobby start with one slot runs at delay 1 and
can pass this gate. A multiplayer save resumed through the lobby uses the supplied start delay even with one human
present. Save routing remains based on the session's network start or guest status, so a fresh solo lobby start
still writes to the multiplayer directory. Preserve the existing multiplayer save-list rule requiring saved network
hands. Presence of a `MatchLink` alone changes neither legacy input eligibility nor save routing.
(`shell.cpp:964-989,1522-1524,1663-1668,1818-1824,1956,1970-1971`, `game_session.hpp:198`)

**Network side through types.** `MatchScreen` borrows a `MatchLink&` (or null for a local match), implemented by
`MultiplayerSession` (S2) for the host room and for the guest's remote lobby:

```cpp
struct MatchOutbound { std::vector<ChatAction> chat; bool returnVote; std::vector<std::uint8_t> drops; ... };
struct MatchInbound  { std::vector<net::TurnBundle> turns; bool returnPassed; /* chat, votes, notices, waitMode, rtt, speed,
                         desync, lostPeers, endRequest */ };
class MatchLink {                                // owned by the session; outlives the screen
public:
    virtual ~MatchLink() = default;
    [[nodiscard]] virtual MatchInbound exchange(MatchOutbound out, std::uint64_t nextTurnKey) = 0;
    virtual void reportReturnVoteWriteFailed() = 0;    // host only, sends Failed before returning
    [[nodiscard]] virtual GuestUplink* uplink() = 0;   // guest only
};
```

The screen calls `exchange` once at the head of its frame, before the simulation phase, so the order in `currentFrame`
stays. A host's or guest's wish to end the match (vote passed, host returned the room, host lost) comes back as the
screen's `Transition` (`ReturnToLobby`, `ShowError`) instead of the shell polling `take*`. `GuestUplink` replaces
`GuestLink`'s raw pointer: it returns the current transport and host peer on every call, so a reconnect needs no rebind in
the session, only `resend(lastIntentSeq)`. The session's setters and `take*` shrink to what the screen alone needs.

**A match built early stays out of the stack.** `ScreenFlow` uniquely owns the built `MatchScreen` as `m_pendingMatch`
while the host router waits in `Start` or the guest waits after its snapshot. The session reports `MatchBegun` and
`StartAborted` to the flow. Begin moves the screen to the stack. Abort releases the match and restores the lobby,
with its start-abort message. A local start or a host that reaches `Match` synchronously is pushed in the same
between-frame launch operation. When the router has nobody to wait for, it can enter `Match` inside `startMatch`
itself. (`peer_router.cpp:110-122`, `shell.cpp:1839-1849`)

**Guest start ordering.** Buffer turns received before or in the same batch as `MatchBegun` for the first match
`exchange`, including turns received while the screen is still being built. Host loss while waiting ends the remote
lobby and shows the existing lobby-ended message, naming the host when the server stopped. This path discards the
pending match and its turns before session teardown. `StartAborted` keeps the guest in the room and shows the
start-abort message. (`shell.cpp:1261-1269,1325-1365`)

## 6. `MatchLauncher`

```cpp
struct FromMap      { content::MatchRequest request; MatchOrigin origin; std::optional<menu::CampaignRef> campaign; };
struct FromSave     { std::filesystem::path path; };
struct FromScenario { std::filesystem::path path; };                      // --scenario
struct FromLobby    { net::MatchStart start; std::optional<host::LobbySave> save; };
struct AsGuest      { net::MatchSnapshot snapshot; /* start, link */ };
using MatchSource = std::variant<FromMap, FromSave, FromScenario, FromLobby, AsGuest>;

struct Launched { std::unique_ptr<MatchScreen> screen; std::string pageText; };  // screen null: pageText is the error
class MatchLauncher {                            // one per run; holds no match
public:
    MatchLauncher(const LaunchContext& run);     // assets, RunPaths, rules fingerprint, renderers, logger, sound
    [[nodiscard]] Launched launch(MatchSource source, MatchLink* link = nullptr);
};
```

It replaces `startMatch`, `loadMatch`, `startGuestMatch` and `enterMatch` (the one `enterMatch` body becomes a private
step and takes one struct). Quick play requires a saved file and runs it as a single-player game
(`FromMap`, `MatchOrigin::Editor`). The saved file is the full input to the launcher. Opening an editor authoring
source is a screen flow operation. The map format and `WorldBuilder` are phase 10's.

**Ownership.** `MatchScreen` owns `GameSession` by value, as now (`match_screen.hpp:291`) and a `MatchSaver`; the
launcher creates both and owns neither afterwards. `MatchSaver` takes the save template, diagnostic base, save
directories, fingerprint and the writers of cluster H (`shell.cpp:1522-1583`), so the `this`-capturing lambdas go; it
borrows `const data::GameplaySettings&` (or the whole settings), not a copy, because the autosave switch is read at call
time and the in-match settings form can change it (`:1543-1545`). What a save changes outside the match (last-save name
on the menu, the lobby's save list, `:1533-1538,1549-1551`) is reported as a taken event, which the shell applies.
`GameSession` takes a `SessionOptions` of its two fields. `RunPaths` (A1) goes to the launcher and saver only.

## 7. Tests to write

1. **Same match, same state.** One map, one save and one scenario started through the launcher give the same state hash
   after N ticks as before the move (`--seed` headless run), and a save written by `MatchSaver` and loaded through
   `FromSave` resumes with the same hash (determinism, save and load).
2. **Save contents.** The header, session and `netMatch` of a save written after `FromMap`, `FromLobby` and `AsGuest`
   starts equal the old ones field for field (`shell.cpp:1747-1768,1385-1399,1936-1951`): a format-level data test.
3. **Stack rules with fake screens.** Check between-frame transitions and `onLeave`/`onEnter` order on push and pop.
   The installed menu slot survives normal returns and a language rebuild. With a sole command-line match, check
   atomic replacement with the menu or exit without UI with the existing code. The running loop always sees a top.
   With same-size editor and match maps that have different seeds and saved looks, record `setTerrain` on entry
   and on editor resume and check that the editor gets its terrain, seed and look back.
4. **Destruction order.** Check expiry and cancellation in `Start` and a hosted match pop in `Match`. The router's
   `Host*` is clear before the pending or active screen dies, and each screen dies before its borrowed session.
   Under ASan, close the window during a pending host start, a running host match and a guest match during
   reconnect.
5. **Overlay and development controls.** Check future gizmo availability in the editor and a local match with the
   flag, and its absence in a match with guests, as a guest and on multiplayer-save resume. Pin the legacy flag and
   save rules independently, including an eligible fresh solo lobby start, a lobby with a guest and a resumed
   multiplayer save.
6. **Multiplayer script on a loopback pair** (`net::makeLoopbackPair`, `game_session.cpp:42`). Check that the first
   `exchange` retains turns delivered before or with
   `MatchBegun`. Check the distinct lobby views for start abort and host loss while waiting, and a synchronous
   start with nobody to wait for. Check reconnect without a rebind and running host loss giving `ShowError`.
   After host defeat the guest keeps receiving turns through the host's results and then receives `ReturnToLobby`.
   On that notice, the guest writes its own paused save at its local tick before leaving and the room selects the
   host's save. Check the autosave at first entry to `Reconnecting` and on deliberate `HostQuit`, and the absence of
   an additional write on repeated wait, reconnect exhaustion or refusal.
7. **Frame order.** `exchange` precedes simulation. A successful return vote frame runs zero ticks and the paused
   save's tick equals the notice's tick. On write failure the router sends `Failed` before ticks resume in the same frame.
8. **End-of-match targets per origin** (Observable, r16397, `KM_GameApp.pas:653-675`), one flow test per origin with fake
   screens: single to the single-player page; campaign win with Continue to the campaign map, loss or Back to the main
   menu; lobby match to the lobby; command line to the menu. Quick play launches the saved map as single-player,
   and its editor-return request resumes the suspended editor with the map open. A return to the lobby by vote
   leaves the paused save at the notice's tick and the room in save mode on it (`KM_GameApp.pas:690-720`).

## 8. Editor screens hosted

Decided by the owner on 21.12; the flow follows Remake's ([editor-navigation.md](../research/kam-remake/editor-navigation.md)).

| Screen | Kind | Reached from | Leaves to |
|---|---|---|---|
| Map editor page: new map with a size, map list with filters and minimap, rename, delete and move popups | menu page in the existing stone style, reached by a main-menu button (no new graphics) | main menu | main menu (Back, Esc), `OpenEditor{source}` |
| Editor | `Screen` in `game`, pushed over the menu | `OpenEditor` | pop to the menu on that page (Quit), `PlayMap` |
| Editor Menu tab: Resize, Quick play, Load, Save, Settings, Quit | widgets of the editor | the editor | the editor |
| Quick-play game | `MatchScreen`, `MatchOrigin::Editor`, single-player | `PlayMap` | pop to the suspended editor on editor return |

**Rules.** The editor is in `game` for phase 10 (an `editor` module would need `Screen` below it and its own ADR). The
page's selection, filters and last new-map size live in the menu, which persists under the stack. Quick play requires a
saved map and runs the saved file as a single-player game; the results' Back returns to the editor with the map open, and
Restart reruns the same request. In-editor Load replaces the open map inside the screen (no transition). The editor asks
before Quit and before in-editor Load only when it holds unsaved changes ([deviation #112](deviations.md#d112)).
`--terrain-editor` stays until the editor screen paints terrain, then is removed with its flag.

## 9. Open questions

None.
