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

- **Editor.** A screen next to the menu and the match; "open this map" and "play this map" go through `MatchLauncher`
  (`core-split.md:31-34`); after a test match the editor is still there with its document, view and tool.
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

**B. Stack.** `ScreenStack` in `Shell` owns `std::vector<std::unique_ptr<Screen>>`; the bottom is the `MenuScreen`
(rules for the exceptions in section 5). Only the top gets `frame()`; those below are suspended (not run, not drawn: every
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
to a live editor. Its cost is a few lines and an invariant (bottom never popped). C is rejected for the editor's growth,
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
    void pop();                                  // refuses the bottom
    [[nodiscard]] Screen& top();
};
```

`Shell` keeps the run-long things (window, UI services, assets, renderers, settings, sound, `ScreenStack`,
`MultiplayerSession`) and shrinks to `frame loop: services, top().frame(), apply(transition)`. The `m_match` tests for
music and clicks (`shell.cpp:414,429,519`) become the two virtuals; the cursor, title and panel reset of `closeMatch`
(`:1590-1592`) become `MatchScreen::onLeave`.

**Stack invariant.** The stack is never empty while the loop runs. The bottom is the menu once it exists. A command-line
match (`--map`, `--scenario`) may be the only screen; its pop builds the menu (with UI files) or ends the run with
today's exit code (without UI files, where `ShowError` also exits with 1). `replaceBottom()` rebuilds the menu in place,
which a language switch needs (`openMenu`, `shell.cpp:1481,1518`). This also removes the existing null dereference of
`m_ui` and `m_menu` when a match ends in a run without UI (`closeMatch`, `shell.cpp:1592,1600`).

**Run-owned renderers.** The terrain renderer, sprite layer and panel belong to the run, and every match re-points them
(`GameSession`'s constructor sets terrain, field grounds, wine soil and fog; `enterMatch` sets team colours and binds the
panel). So `onEnter` of every screen re-binds what that screen draws with: a full terrain upload
(`TerrainState::markAllDirty`, see [terrain-state.md](terrain-state.md)), fog off or its own, team colours, panel state.
The editor resumes through this path, the same one a load uses.

**Teardown order.** A hosted match is popped only after `MultiplayerSession::releaseMatch()` (the router's `endMatch`),
because the router holds a `Host*` into the match's `GameSession`. `Shell::~Shell` empties the stack above the bottom
(release, then pop) before the session is destroyed. `ScreenStack` is declared after `MultiplayerSession` and after the
window, UI, renderers and `ChatLog` it borrows, so it is destroyed first.

**Return vote.** On `returnPassed` in `MatchInbound` the screen writes the paused save through `MatchSaver` before the
simulation phase and runs no tick in that frame. Success returns `ReturnToLobby{save, tick}`; failure sets
`MatchOutbound::returnVoteFailed` (the router's `failReturnVote`) and the frame goes on. The save's tick equals the
notice's tick.

**Live frame.** The frame run from inside the OS size and move loop (`liveFrame`, `shell.cpp:534-541,554-557`) calls the
same "services, `top().frame()`" path; its transition is stashed and applied by the loop as today.

**Transition stays a request vocabulary** (ADR-0024: data in, no screen created by a screen): today's kinds
(`transition.hpp:19`) plus `OpenEditor{source}` (`source`: a new map of a size, or an existing map file and its kind),
`PlayMap{request}` (from the editor, a saved map) and `ReturnToLobby{notice}`. A new
`ScreenFlow` (S1's `screen_flow.cpp`) maps each kind to launcher and stack calls, replacing the switch at
`shell.cpp:558-650`. The loading page stays two-step: flow stores a `PendingLaunch`, the menu draws its loading page,
the next frame launches (`shell.cpp:561-568,624-638`).

**Where a finished match goes** is data, not flags: `MatchOrigin { Menu, Lobby, Editor, CommandLine }` and the campaign
reference travel with the screen. `Editor` pops to the suspended editor, `Menu` and `Lobby` pop and call the menu's
`onMatchEnded` / `showCampaignMap` / `returnToLobby` (`menu.hpp:184,191`), `CommandLine` opens the menu as `closeMatch`
does today (`shell.cpp:1593-1595`). This removes the four flags at `shell.hpp:239-260`. `Restart` carries the origin and
the campaign reference besides today's request or path (`transition.hpp:42-53`); a lobby-solo restart releases the router
first, as now. For `MatchOrigin::Editor` the request is the saved map's `FromMap` request, so Restart reruns it and no
editor callback is needed.

**Overlays.** Three cases, none a screen. (1) Panels, menus, results, wait and desync overlays are widgets in the owning
screen's tree, as `MatchScreen` already does (`match_screen.hpp:208-214`); the editor's tool panels are the same. The
contract adds no layer stack, because no overlay outlives its screen. (2) The gizmo toggle is a component a screen
composes (`OverlayToggle`, plus the draw lists it hands to the map renderer and minimap); the contract only fixes that
the component needs `sim` and `ai` views, not a `Screen`. (3) Who gets it is decided in one place: the launcher sets
`overlays = editor || (flag && !link && !remotePlayers && inputDelay == 1)`, the predicate that already guards the in-match
terrain editor (`shell.cpp:1956,1970-1971`). A lobby match with one human and a loaded multiplayer save are told apart by
it. Results stay a widget of `MatchScreen`, never a screen on top: a host whose hand is decided must keep ticking and
servicing the router for the guests still playing, and a suspended match would stall them.

**Network side through types.** `MatchScreen` borrows a `MatchLink&` (or null for a local match), implemented by
`MultiplayerSession` (S2) for the host room and for the guest's remote lobby:

```cpp
struct MatchOutbound { std::vector<ChatAction> chat; bool returnVote; std::vector<std::uint8_t> drops; ... };
struct MatchInbound  { std::vector<net::TurnBundle> turns; /* chat, votes, notices, waitMode, rtt, speed,
                         desync, lostPeers, endRequest */ };
class MatchLink {                                // owned by the session; outlives the screen
public:
    virtual ~MatchLink() = default;
    [[nodiscard]] virtual MatchInbound exchange(MatchOutbound out, std::uint64_t nextTurnKey) = 0;
    [[nodiscard]] virtual GuestUplink* uplink() = 0;   // guest only
};
```

The screen calls `exchange` once at the head of its frame, before the simulation phase, so the order in `currentFrame`
stays. A host's or guest's wish to end the match (vote passed, host returned the room, host lost) comes back as the
screen's `Transition` (`ReturnToLobby`, `ShowError`) instead of the shell polling `take*`. `GuestUplink` replaces
`GuestLink`'s raw pointer: it returns the current transport and host peer on every call, so a reconnect needs no rebind in
the session, only `resend(lastIntentSeq)`. The session's setters and `take*` shrink to what the screen alone needs.

**A match built early stays out of the stack.** `ScreenFlow` holds the built `MatchScreen` as `m_pendingMatch` (host: from
the room's start until `MatchBegin`; guest: from the snapshot). The session only reports `MatchBegun` and `StartAborted`:
the flow pushes the pending screen on the first and drops it on the second. Only Shell-side objects own screens, so the
session never owns something that points back into it. This deletes `m_awaitingBegin` and the hidden-match branch of
`currentFrame`.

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
step; its 15 parameters become one struct). The editor's "open this map" and "play this map" are both `FromMap`: Quick
play runs the saved map file as a single-player game (`MatchOrigin::Editor`), so unsaved edits are not in it and no
in-memory setup crosses this API. The map format and `WorldBuilder` are phase 10's.

**Ownership.** `MatchScreen` owns `GameSession` by value, as now (`match_screen.hpp:291`) and a `MatchSaver`; the
launcher creates both and owns neither afterwards. `MatchSaver` takes the save template, diagnostic base, save
directories, fingerprint and the writers of cluster H (`shell.cpp:1522-1583`), so the `this`-capturing lambdas go; it
borrows `const data::GameplaySettings&` (or the whole settings), not a copy, because the autosave switch is read at call
time and the in-match settings form can change it (`:1543-1545`). What a save changes outside the match (last-save name
on the menu, the lobby's save list, `:1533-1538,1549-1551`) is reported as a taken event, which the shell applies. The
pending match belongs to `ScreenFlow` until `MatchBegun`, then to the stack. `GameSession` takes a `SessionOptions` of its two fields; `RunPaths` (A1) goes to the launcher and the saver only.

## 7. Tests to write

1. **Same match, same state.** One map, one save and one scenario started through the launcher give the same state hash
   after N ticks as before the move (`--seed` headless run), and a save written by `MatchSaver` and loaded through
   `FromSave` resumes with the same hash (determinism, save and load).
2. **Save contents.** The header, session and `netMatch` of a save written after `FromMap`, `FromLobby` and `AsGuest`
   starts equal the old ones field for field (`shell.cpp:1747-1768,1385-1399,1936-1951`): a format-level data test.
3. **Stack rules with fake screens.** Transitions apply only between frames; a screen is never destroyed inside its own
   `frame`; `onLeave` and `onEnter` order on push and pop; the bottom cannot be popped; an editor under a match gets
   `onEnter` again at the match's end. Edge cases: a command-line match as the only screen (its pop builds the menu, or
   ends the run without UI files with today's exit code); `replaceBottom()`; a fake renderer that records `setTerrain`
   shows editor, match, pop giving a `setTerrain` of the editor's terrain.
4. **Destruction order.** Dropping the multiplayer session with a match on the stack pops the match first (the order the
   comments at `shell.hpp:244,271,274,289` guard). The pop of a hosted match calls `releaseMatch()` first. An ASan run
   closes the window during a pending host start, a running host match and a guest match during reconnect, and leaves no
   dangling `Host*` or uplink.
5. **Overlay rule.** The launcher never enables the gizmo for a network match: `FromLobby` alone (one human) and with a
   guest, and `AsGuest`.
6. **Multiplayer script on a loopback pair** (`net::makeLoopbackPair`, as `game_session.cpp:42`): start, `MatchBegun`, return
   vote, abort of a start (no screen pushed), host loss giving `ShowError`, reconnect without a rebind; and the host's
   hand loses, its player opens results, the guest keeps receiving turns until the host leaves the results, then gets
   `ReturnToLobby`.
7. **Frame order.** `exchange` runs before the simulation phase of the same frame. The vote frame runs zero ticks and the
   save's tick equals the notice's tick; a failed write reports `returnVoteFailed` and the match goes on.
8. **End-of-match targets per origin** (Observable, r16397, `KM_GameApp.pas:653-675`), one flow test per origin with fake
   screens: single to the single-player page; campaign win with Continue to the campaign map, loss or Back to the main
   menu; lobby match to the lobby; command line to the menu; editor to the suspended editor. A return to the lobby by
   vote leaves the paused save at the notice's tick and the room in save mode on it (`KM_GameApp.pas:690-720`).

## 8. Editor screens hosted

Decided by the owner on 21.12; the flow follows Remake's ([editor-navigation.md](../research/kam-remake/editor-navigation.md)).

| Screen | Kind | Reached from | Leaves to |
|---|---|---|---|
| Map editor page: new map with a size, map list with filters and minimap, rename, delete and move popups | menu page in the existing stone style, reached by a main-menu button (no new graphics) | main menu | main menu (Back, Esc), `OpenEditor{source}` |
| Editor | `Screen` in `game`, pushed over the menu | `OpenEditor` | pop to the menu on that page (Quit), `PlayMap` |
| Editor Menu tab: Resize, Quick play, Load, Save, Settings, Quit | widgets of the editor | the editor | the editor |
| Quick-play game | `MatchScreen`, `MatchOrigin::Editor`, single-player | `PlayMap` | pop to the suspended editor |

**Rules.** The editor is in `game` for phase 10 (an `editor` module would need `Screen` below it and its own ADR). The
page's selection, filters and last new-map size live in the menu, which persists under the stack. Quick play requires a
saved map and runs the saved file as a single-player game; the results' Back returns to the editor with the map open, and
Restart reruns the same request. In-editor Load replaces the open map inside the screen (no transition). The editor asks
before Quit and before in-editor Load only when it holds unsaved changes ([deviation #112](deviations.md#d112)).
`--terrain-editor` stays until the editor screen paints terrain, then is removed with its flag.

## 9. Open questions

None.
