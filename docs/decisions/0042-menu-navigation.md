# ADR-0042: Menu navigation

- **Status:** Accepted
- **Date:** 2026-12-13
- **Decided by:** user (owner, 2026-12-13; variant A chosen)
- **Design:** [menu-navigation.md](../design/menu-navigation.md) (counts, Remake behaviour, variants; review in
  [menu-navigation-review.md](../design/reviews/menu-navigation-review.md))

## Context
`Menu::update` in `src/menu/src/menu.cpp` is a nested `switch` (page, then the page's action enum) over 11 pages. It
holds 17 page-to-page edges, eight copies of the Esc rule, duplicated leave logic between Esc and Back, and 11
hand-spelled `MenuRequest` literals. The lobby slices (7.1b-9a, 7.1b-9b) and phase 8 pages (join, kick, replays) would
grow it further. Remake's menu has no history: every page has one fixed Back target, and Esc closes the page's open popup
before it goes Back ([ADR-0024](0024-main-menu.md) covers the pages themselves).

## Decision
1. **Variant A: keep the `switch`, give it a small navigation core**, inside `src/menu` only. No new module edge and no
   change to `shell.cpp`.
2. **Back-target table.** A pure `std::optional<Page> backTarget(Page)` holds the fixed parent of each page (none for
   Main and Loading). The parents form a tree rooted at Main, as in Remake.
3. **One shared Back path.** `Menu::back()` shows the parent and runs the exit work of the page left (Options reports
   `SettingsClosed`, the server list remembers its fields, the external lobby drops its requests and reports
   `LobbyLeft` with the message). Back button and Esc both go through it. Back on the server list now remembers the
   fields, as Remake's Back does (a bug fix).
4. **One Esc rule.** A pure `bool escapeLeaves(Page, bool modalActive)` is true when the page has a parent, allows Esc
   (not Lobby) and no modal is open. `Menu::update` reads `m_tree.modalActive()` before the page's `update` runs, because
   a page closes its popup on Esc inside `update`; reading afterwards would let one Esc close the popup and leave the
   page. The rule replaces the eight per-page Esc blocks and the two `popupOpen()` guards. An overlay that must absorb Esc
   is shown through `ui::showPopup` or `setModal`; a non-modal `PopUpMenu` closes on click-away and does not block Esc.
5. **One function per page.** Each page's branch moves into a private `updateX` function; the `switch` becomes a short
   dispatcher. A new page adds one function and one table row.
6. **Request-building helper.** `request(Kind)` replaces the spelled-out `MenuRequest` literals.
7. **`MenuRequest` stays as it is.** Turning it into a `std::variant` of one struct per kind is deferred: it would change
   `Shell::menuFrame` in `shell.cpp`, which other slices are editing.
8. **Order.** Slice N1 implements decisions 1-6 and lands before slice 7.1b-9a, which must not edit the Lobby branch of
   `Menu::update` while N1 runs. Phase 8 adds `Menu::leaveLobby(reason)` on the `back()` path and a joiner entry beside
   `showLobby`.
9. **Tests.** `tests/menu/navigation_test.cpp` covers the pure functions and pins the rules, not a copy of the table:
   every page except Main and Loading has a target and following targets reaches Main without a cycle;
   `escapeLeaves(Lobby, false)` is false; `escapeLeaves(p, true)` is false for every page. The call order (Esc rule before
   the page update) needs a full `Menu` and stays a hand check.

## Alternatives considered
- **B: page interface and router** (`MenuPage` with `update`, `onEnter`, `onLeave`, `backTarget`, outcome applied by
  `Menu`) → all 10 page classes change (about 2,500 lines read, 350-450 written) and pages would name each other's ids,
  against the known additions being in-page popups or new entry points. Worth revisiting if the page count passes about
  15 or pages need per-page navigation tests.
- **C: history stack** (CommonUI or Jetpack style) → Remake's Back is a fixed parent whatever path led to the page, so
  each entry from outside (match end, language rebuild, error page) would have to synthesise the stack to reproduce the
  table. A mechanism whose only job is to rebuild the parent table.
- **Event or command bus** → pages already report upward by value (action enums, `MenuRequest`, `take*()` queues); a bus
  hides who handles what and needs a shared broker, against the explicit-dependency rule.

## Consequences
- `menu.cpp` is restructured with no change to what the player sees, except Back on the server list remembering its
  fields. `shell.cpp` and the public `MenuRequest` API stay untouched.
- Phase 8 entries (kick, lost connection, host failure, join) reuse `back()` and the table instead of adding Esc and leave
  logic per page.
- Navigation order stays covered only by hand checks; the pure functions carry the automated tests.
- `Menu::takeMapPreview` chooses its source by the current page; a new page with a preview adds a branch there, which the
  dispatcher does not cover.
