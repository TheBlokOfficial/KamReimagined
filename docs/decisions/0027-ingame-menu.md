# ADR-0027: In-game menu and pause

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** orchestrator (see [contract](../../.claude/heliotrop/contract.md), section User decisions)

## Context
The Menu tab of the match sidebar (save, load, settings, quit) and the pause are the last screens of phase 4 that still
lack a design. The observable behaviour is pinned in the design note [ingame-menu.md](../design/ingame-menu.md), its
review is [reviews/ingame-menu-review.md](../design/reviews/ingame-menu-review.md). The screens, `Transition`, the
`menu` module and the save container come from [ADR-0024](0024-main-menu.md); the results screen and the hold popup that
share the pause gate come from [ADR-0025](0025-mission-goals.md). This ADR fixes the technical design.

## Decision
**Pause is shell-side and has reasons.** `MatchScreen` keeps a set of pause sources (the P key, the mission-end hold
popup, the results screen, and the open menu only if a later decision makes it pause). One predicate `maySimulate()` is
true when the set is empty, and `phaseSimulation` steps only then. P toggles only its own source and is ignored while a
popup owns the input. While the gate is closed a `GameSession` method clears the frame events and keeps the
accumulator, so events of the last stepped frame are not delivered again; `m_previousNs` keeps running, so there is no
catch-up burst. Pause is no `sim::Command`: the state hash, command log and replays do not see it. In multiplayer it
becomes a lockstep control message "stop after tick T", gated at the same predicate, never a `sim::Command`.

**Pages in `menu`, built into the match tree.** `InGameMenuPage`, `QuitPage`, `SavePage` and `LoadSidebar` are
sub-panel pages of the match's `UiTree`, with `menu` still free of `sim` and `game`. The scan, status check and
fingerprint test move into a shared `SaveCatalog`; layout is new (180 wide, names only, ordered by name). A full-window
modal control carries the pause overlay and the Settings form, so the existing "modal blocks input below" rule applies.

**One owner of settings.** The shell's `Settings` holds the values; the main menu and the in-match form read and write
through it. Scroll speed is set live by `GameInput::setScrollSpeed`, and autosave reads its setting on every tick.
Settings are written when the form closes.

**Save and load.** `SaveAs(name, session, camera) -> bool` is a `MatchHost` callback, provided by generalising the
shell's autosave, synchronous. The name rules reject the reserved `autosave` stems; Save is disabled without a save
template; an in-match save updates `menu.lastSave`. Load from a match calls `closeMatch()` (a silent end shared with
`endMatch`: reset panel, release cursor, restore title, no `onMatchEnded`), opens the menu if absent, shows the loading
page for one frame and uses the existing `m_pendingLoad` path.

**Quit.** Yes opens the results screen "Mission canceled" as an internal `MatchScreen` state, once ADR-0025's results
screen exists; until then it returns `Transition::endMatch`, which shows the Single Player page. Esc with nothing to
close does nothing.

**Input.** A single-line `ui` edit control fed by a GLFW character callback in `platform::Input`. Esc, F5-F8 and P are
read in `MatchScreen::phaseInput`, so the text-focus and paused checks sit there, and `GameInput` gets a `worldInput`
flag for clicks, drags and hotkeys.

**Slices.** IG1 to IG6 in the note's Slices section: IG1 pause (~250), IG2 menu page and Quit (~250), IG3 `SaveCatalog`,
Load and in-match load (~300), IG4 edit control and basic Save (~300), IG5 save rules (~200), IG6 settings owner and
modal (~250). Pause comes first because the hold popup needs it. Showing mission goals in the menu (deviation #57) is a
later slice owned by ADR-0025.

## Alternatives considered
- **One `m_paused` bool** → the hold popup and the player's pause would clear each other.
- **Pause as a `sim::Command`** → it changes no state, and in lockstep it is a session message agreed by all peers.
- **Skip `advance` while paused** → the last frame's events are delivered again every paused frame.
- **A second copy of the settings in the match** → changes are lost at the next `saveSettings` and display reverts.
- **Reuse the 1024-wide main-menu pages in the sidebar** → they do not fit 180 wide; only the logic is shared.
- **Pause behind the open menu** → Remake does not, and the player may want to save with the game running.
- **Worker thread for saving** → a save this size is as short as autosave, which is already synchronous.
- **Quit by `EndMatch` only** → skips the "Mission canceled" screen with its restart path that Remake has.

## Consequences
We gain a menu that matches Remake's observable flow, a pause gate that the hold popup, results screen and later
lockstep share, and one place for settings. We lose Remake's modal form and its own rows (the modern options panel,
[#52](../design/deviations.md#d52)) and show one loading frame on an in-match load. Next: the slices IG1 to IG6, with
IG1 first; the mission-goals slice that brings the results screen wires Quit Yes to it, or IG2 does if it lands later,
and its G3 text "Quit from Esc" becomes "Quit page Yes".
