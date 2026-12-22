# ADR-0051: Screen contract and MatchLauncher

- **Status:** Accepted (2026-12-21)
- **Changed by:** ADR-0054, ADR-0057
- **Date:** 2026-12-21
- **Decided by:** user (owner, 2026-12-21)

## Context
- `Shell` holds the menu and the match as concrete types, and every new screen edits the same two transition switches
  and the music and click branches. The map editor (phase 10) is a third screen that must also return to a live state
  after a test match. Rules so far: [ADR-0024](0024-main-menu.md) "Screens".
- A match is built by four functions (`startMatch`, `loadMatch`, `startGuestMatch`, `enterMatch` with 15 parameters)
  and the network side of a running match is a mailbox that `Shell` carries by hand.
- Design, variants, the review's fixes and the tests: [screen-contract.md](../design/screen-contract.md); phase scope:
  [core-split.md](../design/core-split.md).

## Decision
- **Screens are a stack.** `Screen` (virtual `frame`, `onEnter`, `onLeave`, click sound, music panel) and `ScreenStack`
  live in `game`; only the top runs. The stack is never empty; the bottom is the menu once it exists, and a
  command-line match may be the only screen. `onEnter` re-binds the run's renderers, so a suspended screen resumes
  correctly. Transitions stay requests applied between frames (ADR-0024), mapped to stack and launcher calls by a
  `ScreenFlow`; where a finished match goes is data (`MatchOrigin`), not flags.
- **Overlays are not screens.** Panels, results and wait overlays are widgets of the owning screen; the gizmo is a
  component a screen composes, enabled by the launcher only for the editor or, behind a flag, a local match.
- **`MatchLauncher`** builds a `MatchScreen` from a `MatchSource` (`FromMap`, `FromSave`, `FromScenario`, `FromLobby`,
  `AsGuest`) and replaces the four build functions. The editor's "play this map" is `FromMap` on the saved file.
- **Ownership.** `MatchScreen` owns its `GameSession` and a `MatchSaver`; the launcher owns neither afterwards.
  `ScreenFlow` holds a match built early until `MatchBegun` or `StartAborted`, so only Shell-side objects own screens.
  The network side is a `MatchLink&` borrowed from `MultiplayerSession`, with `exchange` once at the head of the frame.
- **Teardown.** A hosted match is released from the router before it is popped; `Shell`'s destructor empties the stack
  above the bottom before the session dies; the stack is declared after everything it borrows.
- **Editor flow follows Remake's:** a main-menu button in the existing stone style opens one editor page (new map with a
  size, map list with filters and minimap); the in-editor Menu tab has Quick play, Load, Save, Settings and Quit; Quick
  play needs a saved map, runs it as a single-player game and returns to the editor with the map open. The editor lives
  in `game` in phase 10; `--terrain-editor` stays until the editor screen replaces it. The editor asks about unsaved
  changes only when there are some ([deviation #112](../design/deviations.md#d112)).

## Alternatives considered
- **Two slots** (menu plus one stage): loses the editor's view and tool on a test match, or needs a separate document
  object to rebuild it from.
- **Closed `std::variant` of screens:** every new screen edits the variant and every visitor in `Shell`; tests need real
  screens, so GL and a window.
- **A modal or layer stack for overlays:** nothing needs it, and a results screen on top of a host's match would stall
  the guests.
- **An `editor` module now:** needs `Screen` below it and its own ADR; a cut for when the editor's size asks for it.

## Consequences
- `Shell` shrinks to services, `top().frame()` and applying a transition; the four flags that say where a match goes
  next go away.
- The editor can be added without touching `Shell`'s switches; the overlay module hooks in through a composed component.
- The match start and the multiplayer plumbing change in structure only: state hashes and save contents must stay equal
  (tests in the note), and no screen or save format changes for the player.
- Slices are cut in [status.md](../status.md).
