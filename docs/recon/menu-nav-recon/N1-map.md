# N1 map: menu navigation core (variant A)

Spec: `docs/design/menu-navigation.md` section 4 variant A (:104-122), section 6 tests (:162-178), section 8 row N1 (:194), parallel-work rule (:197). Review: `docs/design/reviews/menu-navigation-review.md` (not needed beyond the spec; the spec already folds it in).

Branch: `git checkout -b feat/menu-nav-core main`. Touches only `src/menu`, `tests/menu`, `tests/CMakeLists.txt`. Shell untouched. `MenuRequest` struct unchanged.

## Code N1 changes (on main)

| File | Lines | What |
|---|---|---|
| `src/menu/src/menu.cpp` | 83-105 | `Menu::show` stays as is (leave hook for CampaignMap, enter hooks). `back()` calls it. |
| `src/menu/src/menu.cpp` | 118-124 | head of `Menu::update` (setPointerScale, place, `m_tree.update(input)`, clickSound). Stays; the Esc rule goes right after line 124, before the `switch`. |
| `src/menu/src/menu.cpp` | 125-337 | the `switch (m_current)`: split into `updateMain` ... `updateLobby`, leaving an 11-line dispatcher; the 11 `MenuRequest` literals (138,172,191,232,249,255,258,263,294,314,322) become `request(Kind)` calls. |
| `src/menu/include/kr/menu/menu.hpp` | 152-168 | private `enum class Page` + `void show(Page)`: add private decls `back()`, `request(Kind)`, ten `updateX`. |
| `src/menu/include/kr/menu/main_page.hpp` | 20-43 | `MenuRequest` (read only): Kind list None, StartMission, Quit, SettingsClosed, LanguageChosen, LoadSave, DeveloperModeChanged, LobbyRequests, LobbyOpened, LobbyLeft; fields `kind, match, language, savePath, lobby{}`. |
| `tests/CMakeLists.txt` | 215-226 | `kr_add_tests(menu SOURCES ...)`: add `menu/navigation_test.cpp` (list is alphabetical; goes after `menu/lobby_setup_test.cpp`, before `options_layout...`). |
| `tests/menu/navigation_test.cpp` | new | pure-function tests. |

Page-specific facts for the leave effects (from menu.cpp): Back targets (update lines) SP->Main 158, Load->SP 176, SingleMap->SP 199, Campaigns->SP 216, CampaignMap->Campaigns 238, Options->Main 252, ServerList->Main 278, Lobby->ServerList 308-310, Error->Main 330. Leave effects in `back()`: Options returns `SettingsClosed` (248, 254; Esc and Back both); ServerList calls `m_serverList.remember(m_tree)` (273, Esc only today, so Back now also remembers: the intended bug fix); Lobby (308-319): `show(ServerList)`, `m_serverList.showMessage(m_tree, m_lobby.disconnectText())`, and if `m_lobby.external()` drop `m_lobby.takeRequests()` and return `LobbyLeft`.

Esc today: SP 144, Load 166 (`&& !m_load.popupOpen()`), SingleMap 184, Campaigns 207, CampaignMap 224, Options 246, ServerList 272 (`&& !m_serverList.popupOpen()`), Error 330. None on Main, Lobby (:307 comment), Loading.

## Verified facts that shape the design

- `Page` is a private nested enum of `Menu` (`menu.hpp:153`; no other use of `Menu::Page` in `src`). The pure `backTarget(Page)` / `escapeLeaves(Page, bool)` must be testable from `tests/`, so `Page` must be visible: move `Page` out of the class to namespace scope in `kr::menu` (in `menu.hpp`, or a new `navigation.hpp` with the two functions and the enum, which keeps the test from including the whole `Menu` header; `menu.cpp` then includes it). Recommended: new `src/menu/include/kr/menu/navigation.hpp` + `src/menu/src/navigation.cpp`. Check how the menu sources are collected (glob or list) in `src/menu/CMakeLists.txt` (not read; read it, ~20 lines).
- All popups use `ui::showPopup` (modal): `load_page.cpp:238`, `server_windows.cpp:129`, `room_settings.cpp:94`. So `m_tree.modalActive()` (`ui/widgets.hpp:609-617`) replaces `popupOpen()`. Load closes its popup on Esc inside `update` via `modalKey` (`load_page.cpp:194-196`), so the rule must read `modalActive()` before the page update (spec :109-111). `popupOpen()` accessors become unused in menu.cpp (leave them; `load_page.hpp:41`, `server_list_page.hpp:125`).
- Error page: Esc or `ErrorAction::Back` both go Main (330); fits the table.
- `escapeLeaves(Page p, bool modalActive)`: false if modalActive, false for Lobby, false when `backTarget(p)` is empty (Main, Loading), else true. Count is never a valid input.
- Esc rule in `update`: `if (input.wasPressed(Escape) && escapeLeaves(m_current, m_tree.modalActive())) return back();` computed before the `switch`. Original order: Esc was tested before the page update, so a page's own update does not run on the Esc frame; keep that (return `back()` result, which is `{}` except Options and Lobby external).
- `back()` returns `MenuRequest`; Back-button actions in each `updateX` also `return back();`.

## Spec rows to tick (N1 deliverables)

- [x] `std::optional<Page> backTarget(Page)` (tree: SP, Options, ServerList, Error -> Main; Load, SingleMap, Campaigns -> SP; CampaignMap -> Campaigns; Lobby -> ServerList; Main, Loading none)
- [x] `bool escapeLeaves(Page, bool modalActive)`
- [x] `MenuRequest back()` with leave effects (Options SettingsClosed; ServerList remember; external Lobby drop requests + message + LobbyLeft; non-external Lobby: message only)
- [x] one Esc rule before the dispatch, `modalActive()` read before the page update; the 8 Esc blocks and 2 `popupOpen()` guards removed
- [x] ten private `updateX` functions, `switch` is a short dispatcher
- [x] `request(Kind)` helper replaces the 11 literals
- [x] `tests/menu/navigation_test.cpp` registered: every page except Main and Loading has a target; following targets from any page reaches Main with no cycle; `escapeLeaves(Lobby, false)` false; `escapeLeaves(p, true)` false for every p (iterate Page 0..Count-1)
- [x] behaviour unchanged except Back on the server list now remembers; shell and `MenuRequest` untouched; Lobby branch semantics unchanged (9a conflict rule, spec :197)
- [ ] hand check list for the owner (spec :172-177)

## Size

Read (lines): `menu.cpp` 341 + `menu.hpp` 190 + `main_page.hpp` excerpt 30 + new-file CMake peeks (`tests/CMakeLists.txt` 15, `src/menu/CMakeLists.txt` ~20) + this note ~70 (excerpts replaced by the ranges above; the agent reads `menu.cpp` itself) = about 670.
Write: new `navigation.hpp`/`.cpp` ~50; `menu.cpp` rewritten whole with `Write` (about 360 lines, since a 213-line `Edit` old_string would cost as much as the rewrite); `menu.hpp` edits ~30; test ~45; CMake 2. About 490.

Total about 1160 lines of the ~1350 allowed: fits, with ~190 to spare. Tight if the implementer uses `Edit` for the switch (adds ~213): so tell it to `Write` the whole `menu.cpp`.

**Size: ~670/~490 (spec's ~550/~120 undercounts the writing because the switch is rewritten, not patched). Does not need a split.**

## Fallback split (only if the budget runs short)

Seam 1 (green): navigation.hpp/.cpp with `Page` moved out, `backTarget`, `escapeLeaves`, the test and CMake; `menu.cpp` unchanged except using the namespace `Page` (read ~300, write ~110).
Seam 2 (green): `back()`, Esc rule, `request(Kind)`, `updateX` split (read ~560, write ~400).

## As built

- `Page`, `backTarget` and `escapeLeaves` live in the public header `include/kr/menu/navigation.hpp` (not a private `src/` header): `menu.hpp` needs `Page` for its members, and a public header cannot include a private one. Implementation in `src/navigation.cpp`; test in `tests/menu/navigation_test.cpp`.
- `Menu::back()`, `Menu::request(Kind)` and ten `updateX` are private; `update()` is the Esc rule plus an 11-line dispatcher. `MenuRequest` and `src/game/` untouched.
- Intended visible change: Back on the server list now saves its fields, like Esc.
- Lobby: non-external Back with requests taken the same frame still returns them as before.
- Checks: `tools/check.ps1 -Filter menu` 48/48, full quick suite 1466/1466, clang-format applied.
- Left unticked: the owner's hand check list.