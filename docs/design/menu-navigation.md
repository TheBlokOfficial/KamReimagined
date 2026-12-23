# Menu navigation

Design note for backlog B-090: how the main menu moves between pages. Today `Menu::update` is a nested `switch` (page,
then the page's action enum) that grows with every page. This note counts what exists, states what Remake shows the
player, compares it with how mature engines organise menu navigation, and recommends a shape that fits the existing
pages plus the known lobby (slices 7.1b-9a, 7.1b-9b, 7.9) and phase 8 pages. It is input to the design review and an
ADR next to [ADR-0024](../decisions/0024-main-menu.md) and [main-menu.md](main-menu.md). Code is read on `main` at
`cdf5a57e`.

## 1. Current state

**Pages.** 11 page panels in one `UiTree`, one per `Menu::Page` value (`src/menu/include/kr/menu/menu.hpp:153-166`):
Main, SinglePlayer, SingleMap, Options, Loading, Error, Load, Campaigns, CampaignMap, ServerList, Lobby. Ten have a
page class (`menu.hpp:179-188`); Loading is a label only (`src/menu/src/menu.cpp:57-59`). Each page class exposes its
own action enum (`MainAction`, `SinglePlayerAction`, ... `LobbyAction`, e.g. `main_page.hpp:55`, `lobby_page.hpp:40`,
`server_list_page.hpp:113`) and its own `update` signature: four different parameter lists
(`menu.cpp:127,170,277,308`).

**Navigation code.** `Menu::update` is `menu.cpp:118-339`; its `switch (m_current)` spans `menu.cpp:125-337`
(213 lines) of `menu.cpp`'s 341. `Menu::show` (`menu.cpp:83-105`) is the single place that changes the page: it hides
every panel but the target, runs a leave hook (CampaignMap stops the briefing, `:84-86`) and enter hooks (fresh scan
and key list for SingleMap, Load, Campaigns, ServerList, `:89-100`). The `MenuRequest` struct is spelled out field by
field at 11 return sites (`menu.cpp:138,172,191,232,249,255,258,263,294,314,322`).

**Transitions, counted from `menu.cpp:125-337`.**

| Kind | Count | Where |
|---|---:|---|
| Forward page change (replace) | 8 | Main→SP, Main→ServerList, Main→Options (`:128-136`); SP→Campaigns, SP→SingleMap, SP→Load (`:149-157`); Campaigns→CampaignMap (`:212-214`); ServerList→Lobby (`:281-292`) |
| Back to a fixed parent (Back button) | 9 | SP→Main `:158`, Load→SP `:176`, SingleMap→SP `:199`, Campaigns→SP `:216`, CampaignMap→Campaigns `:238`, Options→Main `:252`, ServerList→Main `:278`, Lobby→ServerList `:308-310`, Error→Main `:330` |
| Esc as Back | 8 pages | SP `:144`, Load `:166` (not with a popup), SingleMap `:184`, Campaigns `:207`, CampaignMap `:224`, Options `:246`, ServerList `:272` (not with a popup), Error `:330`; none on Main, Lobby (`:307`), Loading |
| Leave the menu (request to the shell) | 4 sites | Quit `:138`, LoadSave `:172`, StartMission `:190`, `:231` |
| Pass-through request, page stays or backs | 7 sites | SettingsClosed `:248,:254`, LanguageChosen `:258`, DeveloperModeChanged `:263`, LobbyOpened `:294`, LobbyLeft `:314`, LobbyRequests `:322` |
| Entry from outside (shell calls) | 7 functions, 12 call sites | `showLoading` (2 overloads), `showOptions`, `showError`, `showCampaignMap`, `showMain`, `onMatchEnded` (`menu.hpp:100-150`); called at `src/game/src/shell.cpp:405,425,427,436,450,456,462,473,508,521,623,690` |
| Push / pop with history | 0 | none: every Back names its target |

17 distinct page-to-page edges, all replace; the "back" edges form a strict tree rooted at Main (each page has one
parent). Leave actions are duplicated between Esc and Back: Options returns `SettingsClosed` twice (`:246-255`),
ServerList calls `remember()` on Esc only (`:273`), Lobby's leave logic sits inline (`:308-319`).

**Modal popups.** Modality already lives in `ui`: `UiTree::setModal/clearModal/modalActive` (one modal root;
`src/ui/include/kr/ui/widgets.hpp:609-617`) and `UiUpdate::modalKey` (Enter/Esc for the modal,
`widgets.hpp:261-277`), with `ui::Popup` on top (`ui/popup.hpp:33-39`). Popups today: Load's delete confirmation
(`load_page.hpp:77-78`), the three server list windows (`server_windows.hpp:35`), the lobby's Room settings
(`lobby_page.hpp:136`) and the chat's pop-up menu (`chat_panel.cpp:142-165`, per the 7.1b-9 map). All are opened and
closed inside their page; the navigation only asks `popupOpen()` before Esc, on two pages (`menu.cpp:166,272`). The
7.1b-9a player menu is one more in-page `PopUpMenu` (`docs/recon/mp-menu-recon/7.1b-9-map.md:41-53` in git at `2672b98a`) and 9b's download
button and bars are widgets of the lobby's setup and players panels (`7.1b-9-map.md:61-69`); neither adds a page or a
menu-level transition, and 9b's download request fits the existing `LobbyRequest` queue (inference: the map lists the
hook as unread, `7.1b-9-map.md:299`).

**Shell side.** `Shell::menuFrame` (`shell.cpp:484-561`) maps each `MenuRequest::Kind` to a `Transition` or a local
effect (`:496-544`); `Shell::lobbyFrame` (`:563-580`) pushes room events into the menu (`setLobbyPlayers`,
`addLobbyChatLine`) and turns a start into `Transition::startMission`. Outputs other than the request are pulled once
per frame (`takeClickSound`, `takeMapPreview`, `takeBriefingAudio`, `takeStartedCampaign`, `menu.hpp:88-131`).

**Module boundary.** `menu` may depend on core, platform, data, render, ui, content; `game` on menu among others
(`docs/architecture/overview.md:55-56`). Nothing below needs a new edge.

**Tests.** No test builds a `Menu` (no match for `kr/menu/menu.hpp` or `MenuRequest` under `tests/`); `tests/menu/`
covers pure parts (lobby rules, chat, server list parsing, names). A `Menu` needs real `UiAssets` (fonts) to construct
(`menu.hpp:52-58`).

## 2. Remake: what the player sees

| # | Finding | Tag | Source |
|---|---|---|---|
| R1 | One page at a time: `PageChange` hides every page panel and shows the target; there is no page history. | Internal | `kam_remake_ref/src/gui/KM_InterfaceMainMenu.pas:259-341` |
| R2 | Every Back names a fixed target: SP→Main, SingleMap→SP, Load→SP, CampSelect→SP, Campaign→CampSelect, Options→Main, Credits→Main, Multiplayer→Main, Lobby→Multiplayer, Error→Main, Replays→Main, MapEditor→Main. | Observable | `pages_menu/KM_GUIMenuSinglePlayer.pas:76`, `KM_GUIMenuSingleMap.pas:872`, `KM_GUIMenuLoad.pas:467`, `KM_GUIMenuCampaigns.pas:198`, `KM_GUIMenuCampaign.pas:439`, `KM_GUIMenuOptions.pas:79`, `KM_GUIMenuCredits.pas:138`, `KM_GUIMenuMultiplayer.pas:1000`, `KM_GUIMenuLobby.pas:1058`, `KM_GUIMenuError.pas:52`, `KM_GUIMenuReplays.pas:529`, `KM_GUIMenuMapEditor.pas:903` |
| R3 | Esc cancels the page's open popup, otherwise goes Back; Main has no Esc (research `docs/research/kam-remake/menu-shell.md:7`). The lobby registers Esc but it only cancels the room-settings window or hides the map generator panel and never leaves (we have no Esc on Lobby, `menu.cpp:307`). | Observable | `gui/KM_InterfaceDefaults.pas:682-690` (cited by the research note), `KM_GUIMenuLobby.pas:247,1031-1038` |
| R4 | With a server list window open, Esc closes that window, not the page; likewise Load closes its delete prompt first. | Observable | `KM_GUIMenuMultiplayer.pas:980-990`, `KM_GUIMenuLoad.pas:453-459` |
| R5 | Popups are panels over the page with a full-screen dimming bevel; they belong to their page. | Observable | `KM_GUIMenuMultiplayer.pas:142-200` |
| R6 | Leaving the lobby (Back, kick, broken connection) lands on the server list with a status message; a host failure does the same from the server list. | Observable | `KM_GUIMenuLobby.pas:1050-1059`, `:2841-2847`; `KM_GUIMenuMultiplayer.pas:1004-1010`, `:1013-1030` |
| R7 | Joining is asynchronous: the server list shows "Connecting", then a password window, a failure status, or the lobby as joiner, or as host when the server assigns it. | Observable | `KM_GUIMenuMultiplayer.pas:921-977` |
| R8 | Match end lands on a fixed page by mode: single → SP, campaign → campaign map (or Main), multiplayer → Multiplayer, replay → Replays, error → Error. | Observable | `docs/research/kam-remake/menu-shell.md:97-107` |
| R9 | What persists: pages are long-lived objects, so their state stays while hidden; on show some refresh: Load rescans and clears the delete prompt, SingleMap rescans and reselects the remembered type, Campaigns refreshes its list, Multiplayer re-inits and refreshes servers, the campaign map reloads its campaign; Main, SP, Options and Error just show. | Observable | `KM_GUIMenuLoad.pas:471-483`, `KM_GUIMenuSingleMap.pas:847-859`, `KM_GUIMenuCampaigns.pas:227-231`, `KM_GUIMenuMultiplayer.pas:1013-1030`, `KM_GUIMenuCampaign.pas:411-417` |

What must be kept: R2 to R4, R6 to R9. R1 is Internal; our `show` matches it already. Nothing in Remake's menu needs a
history: every page has exactly one Back target, whatever path led there (Error→Main even when the error came from the
lobby, R2; the campaign map→CampSelect even when reached from a match end, R8).

## 3. Mature engines

| Engine or framework | Navigation model | Source (read 2026-12-13) |
|---|---|---|
| Unreal CommonUI | `UCommonActivatableWidgetStack`: push a widget, only the top one is shown and active; a widget marked back handler deactivates (pops) on the Back action unless it overrides it. Lyra layers several stacks (Game, GameMenu, Menu, Modal) by priority, with confirmations and errors on the Modal layer. | [UCommonActivatableWidgetStack](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/CommonUI/UCommonActivatableWidgetStack), [UCommonActivatableWidget](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/CommonUI/UCommonActivatableWidget), [Lyra CommonUI notes (X157)](https://x157.github.io/UE5/LyraStarterGame/CommonUI) |
| Godot 4 | No built-in menu stack. `change_scene_to_file` replaces the whole scene; screens kept alive are shown and hidden (`CanvasItem.show/hide`) or detached and re-added; a back stack is a user pattern. | [Change scenes manually (4.3)](https://docs.godotengine.org/en/4.3/tutorials/scripting/change_scenes_manually.html) |
| Unity UI Toolkit | No navigation component; Unity's samples keep each screen as a long-lived element and show or hide it from a manager. | [Dragon Crashers sample](https://unity.com/blog/try-the-new-ui-toolkit-sample-now-available-on-the-asset-store) |
| Android Jetpack Navigation | A navigation graph as data; a back stack with the start destination at the bottom; `popUpTo` trims it; deep links synthesise the stack. | [Navigation and the back stack](https://developer.android.com/guide/navigation/backstack), [Principles](https://developer.android.com/guide/navigation/principles) |

What the engines share: pages are long-lived objects shown and hidden (all four); modals are a layer above the page,
not a page (CommonUI's Modal layer, our `UiTree` modal slot); a history stack exists where Back depends on the path
(CommonUI, Jetpack), and where it does not, the stack has to be synthesised for entries from outside (Jetpack deep
links). An event or command bus between pages appears in none of these as the navigation mechanism; the pages report
to one owner (stack, manager, controller), as our pages do through their action enums.

## 4. Variants

All three keep: one `UiTree`, the page classes, `MenuRequest` as the only edge to `game`, the shell's `show*` entry
points, `ui`'s modal slot for popups. None touches `sim` or adds a module edge, so determinism is not affected (the
menu holds no simulation state; overview.md:55) and modularity is equal; they differ in testability, simplicity,
phase 8 effort and cost.

**A. Keep the switch, give it a navigation core (recommended).** In `menu.cpp` only:
- a parent table `backTarget(Page)` (SP→Main, Load→SP, ..., Lobby→ServerList, Error→Main; none for Main, Loading),
  and one `MenuRequest back()` that shows the parent and runs the leave effects of the page left (Options →
  `SettingsClosed`, ServerList → `remember`, external Lobby → drop requests, message, `LobbyLeft`);
- one Esc rule before the dispatch: Esc goes `back()` when the page has a parent, the page allows Esc (not Lobby) and
  `m_tree.modalActive()` is false; this replaces the eight Esc blocks and the two `popupOpen()` guards. The rule reads
  `modalActive()` before the page's `update` runs: a page closes its popup on Esc inside `update` (Load, through
  `modalKey`), so reading afterwards would let one Esc close the popup and leave the page. The rule and the parent table
  are two pure functions, `std::optional<Page> backTarget(Page)` and `bool escapeLeaves(Page, bool modalActive)`;
- an overlay that must absorb Esc is shown through `ui::showPopup` or `setModal`; a non-modal `PopUpMenu` (chat pop-up
  menu, 9a player menu) closes on its own click-away and does not block Esc, which is harmless while its page (Lobby)
  has no Esc;
- each page's branch moves into a private `MenuRequest updateMain(...)` etc., so the `switch` becomes an 11-line
  dispatcher and a new page adds one function and one table row;
- a `request(Kind)` helper replaces the 11 spelled-out `MenuRequest` literals.
Phase 8 adds `Menu::leaveLobby(reason)` (kick, lost connection, host failure: R6) on the same `back()` path, and a
joiner entry beside `showLobby` (R7). Cost: about 340 lines read in `menu.cpp` plus ~190 in `menu.hpp` and the action
enums; about 120 lines written, net about 0 to −60 (the `updateX` functions keep their four parameter lists and add 10
declarations; the gain is structure, not lines).

**B. Page interface and router.** A `MenuPage` interface (`update(PageContext) → PageOutcome{None | Go(page) | Back |
Leave(MenuRequest)}`, `onEnter`, `onLeave`, `backTarget`); `Menu` keeps `std::array<MenuPage*, Count>` and applies the
outcome. Unifies the four `update` signatures and moves each page's request building into the page. Transitions become
data per page, but the pages then name each other's ids, which today only `Menu` knows. Cost: all 10 page classes and
their headers change (about 2,500 lines read, 350 to 450 written); risk of touching every page while 9a/9b work in the
lobby page. Gain over A: a new page touches its own files plus one array slot instead of one function in `menu.cpp`.

**C. History stack (CommonUI / Jetpack style).** B plus `std::vector<Page>` history; Back pops. It contradicts nothing
in the look, but Remake's Back is a fixed parent (R2), so each entry from outside (match end to SP or campaign map, R8;
language rebuild to Options; error page) must synthesise the stack to keep R2, as Jetpack does for deep links. Adds a
mechanism whose only job is to reproduce the parent table. Cost: B plus about 100 lines and changes to the 7 entry
functions.

| Criterion | A: switch + core | B: interface + router | C: history stack |
|---|---|---|---|
| Determinism | not affected (menu holds no sim state) | same | same |
| Modularity (overview.md:55-56) | no new edge | no new edge; pages learn page ids | same as B |
| Testability | navigation still needs a full `Menu`; parent table is a table | pages testable one by one with a `UiTree`, outcome is a value | as B, plus stack synthesis to test |
| Simplicity | one file, one table, one Esc rule | one interface, 10 adapters | interface, stack, synthesis |
| Effort for 9a / 9b | none (in-page popups and panels) | none | none |
| Effort for phase 8 (join, kick, replays, editor page) | one entry fn + one table row + one `updateX` each | one page class + one slot each | as B, plus stack entries |
| Migration (read / write lines) | ~550 / ~120 | ~2,500 / ~400 | ~2,700 / ~500 |
| Remake behaviour kept | R2-R4 by the table and Esc rule | same | needs synthesis to keep R2 |

**Rejected: event or command bus.** Pages already report upward by value (action enums, `MenuRequest`, `take*()`
queues); a publish-subscribe bus would hide who handles what and needs a shared broker passed everywhere, against the
explicit-dependency rule in CLAUDE.md, with no listener that the return value cannot reach.

## 5. Recommendation

**A.** The menu's Back graph is a fixed tree (R2) and Remake has no history, so a stack (C) only rebuilds the table;
the known additions (9a player menu, 9b download, phase 8 join, kick, password window) are in-page popups or new entry
points, not new navigation kinds, so a page interface (B) buys little for its cost. A matches what the engines do where
Back is path-independent (show and hide long-lived pages, modals in their own layer, which `ui` already has), removes
the duplicated Esc and leave logic that would otherwise grow with every phase 8 entry, and stays inside `src/menu`,
clear of the parallel work in `shell.cpp`. Runner-up: B, worth it if the page count passes ~15 or pages begin to need
per-page navigation tests (deciding reason: cost ×4 for a benefit the known pages do not use).

## 6. What to pin with tests

Most navigation shows at once in the game, but one trap is silent and order-dependent: the Esc rule must read
`modalActive()` before the page update. N1 therefore adds `tests/menu/navigation_test.cpp` (registered in
`tests/CMakeLists.txt`) over the pure `backTarget` and `escapeLeaves`, pinning the rule and the tree shape, not a copied
table:
- every page except Main and Loading has a target; following targets from any page reaches Main with no cycle;
- `escapeLeaves(Lobby, false)` is false; `escapeLeaves(p, true)` is false for every page `p`.

The call order (`escapeLeaves` before the page update) is not testable without a `Menu`, so it stays in the hand check
after N1, every row Remake-consistent:
- Back and Esc on each page land on R2's target; Esc on Main and in the Lobby does nothing.
- With a popup open (Load delete confirmation, a server list window), Esc closes the popup and the page stays (R4).
- Options left by Esc or Back writes the settings (SettingsClosed); the server list remembers its fields on both (Back
  is the visible change, see N1).
- Leaving the external lobby shows the disconnect message on the server list (R6).
If variant B were chosen, the critical test would be per page: a given input yields the expected `PageOutcome`.

## 7. Questions for the owner

1. Variant: A (switch with a navigation core), B (page interface) or C (history stack)? Recommendation: A.
2. Esc rule: "Esc never leaves a page while any modal is shown", for every page, instead of today's guard on two pages.
   This is Remake's behaviour (R4), so it is the default unless the owner objects.
3. `MenuRequest` as a `std::variant` of one struct per kind instead of one struct with fields per kind? Recommendation:
   not now; it changes `Shell::menuFrame`, which is being edited in parallel, and the helper of A removes the noise.
4. Order: N1 as its own small slice before 7.1b-9a (it touches only `src/menu`, so it does not wait for 7.3e-5)?
   Recommendation: yes, before 9a as decided; 9a and 9b do not depend on it.

## 8. Slices

| # | Slice | Area | Size read/write | Green seam |
|---|---|---|---|---|
| N1 | Pure `backTarget` and `escapeLeaves` with `navigation_test.cpp`, `back()` with leave effects, one Esc rule calling `escapeLeaves` with `modalActive()` before the page update, per-page `updateX` functions, `request(Kind)` helper; behaviour unchanged except Back on the server list now remembers the fields, as Remake's `BackClick` does (a bug fix, not a change needing approval) | menu, tests | ~550 / ~120 | menu only; shell untouched |
| N2 (phase 8, with the first joining slice) | `Menu::leaveLobby(reason)` on the `back()` path and a joiner entry beside `showLobby`; shell calls them on kick, lost connection, join success | menu, game | ~400 / ~40 | additive API, old calls unchanged |

9a must not edit the Lobby branch of `Menu::update` (`menu.cpp:306-328`) while N1 runs; if it has to, the two slices are
sequenced, not parallel. Both fit one sonnet agent. N2 is not a separate slice if the phase 8 lobby protocol slice can carry ~40 lines.

## Outside the brief

- The in-game menu (pause pages in `game`) may have a similar dispatch; not read here.
- `Menu::takeMapPreview` chooses its source by `m_current` (`menu.hpp:88-90`); a new page with a preview adds a branch
  there too, which A's dispatcher does not cover.
