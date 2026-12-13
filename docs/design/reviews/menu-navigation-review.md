# Menu navigation: design review

Review of [menu-navigation.md](../menu-navigation.md) (B-090) against the contract's design-review rules and CLAUDE.md.
Code spot-checked in `src/menu/src/menu.cpp`, `load_page.cpp`, `src/ui/src/popup.cpp` and `widgets.hpp`; Remake
read-only in `D:\Projekty\kam_remake_ref` (behaviour only, nothing copied).

**Verdict: approve with fixes.** Variant A is the right size: Remake's Back is a fixed parent (verified), the known
upcoming pages (9a player menu, 9b download, phase 8 join, kick, password window, Replays, MapEditor, Credits) are
in-page popups, entry points or new rows of the parent table, and B/C add machinery with no consumer. Facts about
`menu.cpp` are accurate (all counts re-derived: 213-line switch, 11 request literals, 8 forward and 9 back edges, 8 Esc
pages, 7 pass-through sites). Findings: 0 blockers, 1 major, 4 minor.

## Verification of the note's claims

| Claim | Result |
|---|---|
| Section 1 citations in `menu.cpp` (`:83-105`, `:118-339`, `:125-337`, request sites, Esc sites) | true |
| `popupOpen()` guards only on Load `:166` and ServerList `:272`; one modal slot in `ui` | true (`popup.cpp:58-72`, `widgets.hpp:613-617`) |
| R2 fixed Back targets | true for the pages spot-checked (Multiplayer `:1000` Main, Lobby `:1058` Multiplayer, Load `:467` SP, Options `:79` Main) |
| R4 Esc closes the server list window first | true (`KM_GUIMenuMultiplayer.pas:980-990`: create, find, password windows, else Back) |
| R3 "Lobby has no Esc" | imprecise, see F3 |
| R1 page change, R5-R9 | not re-read beyond the above; the cited ranges are plausible |

## Findings

**F1 (major) Test section leaves the Esc-versus-popup order and the parent table unpinned.**
`menu-navigation.md:155-163`. Section 6 says A needs no unit test and the owner checks four rows by hand. The one trap
of the new rule is silent and order-dependent. The rule must read `modalActive()` before the page's `update` runs. Today
`popupOpen()` is read before `m_load.update` (`menu.cpp:166` then `:170`), and `LoadPage::update` closes its popup on
Esc through `modalKey` in the same frame (`load_page.cpp:194-208`). If the implementer puts the Esc rule after the
dispatch, or reads `modalActive()` after the page hid the popup, one Esc both closes the popup and leaves the page. The
hand check catches it only if the owner presses Esc on Load with the prompt open and watches for the page change; a
future page whose popup is not a `ui` modal would regress without notice (F2). Fix: in slice N1 make two pure, `Menu`-free
functions in `menu.cpp`'s anonymous namespace or a small `navigation.hpp`: `std::optional<Page> backTarget(Page)` and
`bool escapeLeaves(Page, bool modalActive)`. Add `tests/menu/navigation_test.cpp` (register in `tests/CMakeLists.txt`)
with the critical cases from Remake: every page except Main and Loading has a target; following targets from any page
reaches Main with no cycle; `escapeLeaves(Lobby, false)` is false; `escapeLeaves(p, true)` is false for every `p`.
State in section 8 that N1 calls `escapeLeaves` before the page update, and keep the hand-check list for the rest. This
does not copy a data table into a test; it pins the rule and the tree shape, which the owner would otherwise have to
re-check by hand in every later slice.

**F2 (minor) The Esc rule depends on every in-page overlay being a `ui` modal, and the note does not say so.**
`menu-navigation.md:104-112`, `:168-169`. `modalActive()` is true only when `showPopup` or `setModal` was used
(`popup.cpp:58-61`; the only other `setModal` caller is the pause overlay). The 9a player menu and the chat pop-up menu
are `PopUpMenu` widgets (`menu-navigation.md:43-50`); `src/menu` has no `setModal` of its own. Today that is harmless
because Lobby has no Esc. A later popup-menu on a page with a parent would not block Esc. Fix: add one sentence to
section 5 or the ADR text: "an overlay that must absorb Esc is shown through `ui::showPopup`/`setModal`; a non-modal
`PopUpMenu` closes on its own click-away". Optionally a one-line comment at the Esc rule in `menu.cpp` when N1 lands.

**F3 (minor) R3 misdescribes Remake's lobby Esc and cites it second-hand.**
`menu-navigation.md:70`. The note says Remake's Lobby has no Esc and marks the source "not re-read here". Remake's lobby
does register `OnEscKeyDown` (`KM_GUIMenuLobby.pas:247`), but the handler only cancels the room-settings window or hides
the RMG panel and never leaves (`:1031-1038`). The conclusion (Esc does not leave the lobby) is right, the finding is
not. Remake's Load page likewise closes the delete prompt on Esc before going Back (`KM_GUIMenuLoad.pas:453-459`), and
Options ignores Esc while the key-bindings panel is visible (`KM_GUIMenuOptions.pas:83-87`; we have no such panel). Fix:
reword R3/R4 to "Esc cancels the page's open popup (server list windows, Load delete prompt, lobby settings), otherwise
goes Back; Lobby never leaves by Esc", and add the Load and Lobby citations. The Esc table row for Lobby stays.

**F4 (minor) N1 is called "behaviour unchanged" but changes the server list's Back button.**
`menu-navigation.md:39,161,179` against `menu.cpp:272-280`. Today only Esc calls `m_serverList.remember` (`:273`); the
Back button path (`:278-279`) does not. The hand-check row "the server list remembers its fields on both" is therefore
a behaviour change, and a Remake-consistent one: `BackClick` saves the settings and Esc calls it
(`KM_GUIMenuMultiplayer.pas:980-1001`). Fix: in section 8 N1 change "behaviour unchanged" to "behaviour unchanged except
Back on the server list now remembers the fields, as Remake's `BackClick` does", and note that this is a bug fix, not a
visible improvement needing approval.

**F5 (minor) Size estimates are optimistic on the saving, fine on the cost.**
`menu-navigation.md:114-115,179`. Moving 10 branches into `updateX(...)` functions keeps the four different parameter
lists and adds 10 declarations in `menu.hpp`; the Esc blocks (8 x about 4 lines) and 11 literals (about 40 lines) are
what disappears. A net saving of about 60 lines is plausible only if the declarations are counted in the 120 written;
expect net near zero. This does not change the recommendation (the gain is structure, not lines). The read size (about
550) and one sonnet agent are plausible. Fix: say "net about 0 to -60" and do not use the saving as an argument.

## Answers to the brief's questions

- **Observable behaviour kept.** Yes: fixed Back targets, Esc per page, popups closing before the page, R6 message on the
  server list, R8 match-end landings (all stay in `show*`). Add F3/F4 wording.
- **Coverage of upcoming pages, no speculative generality.** Yes. 9a and 9b need no navigation change (verified: no
  `setModal` in `src/menu`, popups are page-local). Phase 8 join, kick and host failure need `back()` with a reason and
  one entry function. `Menu::leaveLobby(reason)` and the joiner entry are named but deferred to N2, correct: write them
  with the first slice that has a caller. Replays, MapEditor and Credits (R2) are one table row plus one `updateX`
  each. B would be speculative for the current 11 pages.
- **Slice cut.** N1 alone, before 9a, is sound; it edits `menu.cpp`'s branches and `menu.hpp` declarations only. Check
  that 9a does not edit the Lobby branch of `Menu::update` (`menu.cpp:306-328`) while N1 runs; if it does, sequence them
  rather than parallelise. Deferring the `MenuRequest` `std::variant` (Q3) is right: it forces `shell.cpp:496-544` to
  change, and the `request(Kind)` helper removes the noise for now.
- **Test pins from the original.** F1: Esc is Back only without an open popup; Lobby never leaves by Esc; every page's
  Back chain ends at Main. Hand check after N1: the four rows in section 6 plus Back on the server list saving its fields
  (F4).
