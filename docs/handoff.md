# Session 208 handover: phase 9 mapping and implementation

**Traps.** Game processes launched from the same installation share `SavesMP`. Use separate installations or machines
when checking multiplayer saves.

**Owner decisions of 21.12** (step 0 checks each is in the documents; any missing one is added, not re-decided):
editor navigation follows Remake (`docs/research/kam-remake/editor-navigation.md`): one main-menu editor page (new map
with size, map list with filters and minimap), in-editor Menu tab (Quick play, Load, Save, Settings, Quit); Quick play
needs a saved map, plays it as single player and returns to the editor with the map open; entry is a main-menu button
in the existing stone style, no new graphics; the editor lives inside the game in phase 10; the editor tracks unsaved
changes and asks only when there are any, on Quit and on Load (deviation #112); the editor writes terrain directly, not
by commands; trees, fields and JamMeter stay in `World` in phase 9 and write through the `TerrainState` mutators; no
undo in phase 9, but the API must not block it; `--terrain-editor` stays until the editor screen replaces it; save
format and state hash stay unchanged through the whole phase. Any new decision that shapes the whole phase (ownership,
module boundaries, player-visible behaviour) goes to the owner with a recommendation; the implementer decides only what
`core-split.md` leaves to them.

**Start with.** Every phase-9 decision is taken and recorded; do not reopen them. The holistic choices (screen stack,
`MatchSource`/`MatchLink`/`MatchSaver`, ownership and teardown order, `TerrainState` variant A with save and hash
unchanged, editor navigation after Remake, unsaved-changes tracking) are in ADR-0051, ADR-0052 and their design notes.
What the owner left to the implementer is named in the decisions section of `core-split.md` (the `RunPaths` field
list, the `MultiplayerSession` destruction order with a test, which headers get forward declarations).
0. Verify the unchecked design work before mapping (it was committed without the orchestrator reading it): a reviewer
   checks ADR-0051, ADR-0052, `screen-contract.md` and `terrain-state.md` against both reviews in
   `docs/design/reviews/` (every finding applied), re-checks the terrain blocker fix (Lock bit only in `report`,
   `settleNow` leaves `pending`: hash and save format must stay unchanged), and judges three choices the writer made
   beyond its brief (`FromSetup` dropped from `MatchSource`; the editor's `commit()` clears the fog journals;
   `ScreenFlow` holds the pending match). Then fix in place: add the `## Faza 9: etapy` table to `status.md` (template
   in `documents.md`), make the `core-split.md` header no longer say "scope, not design", and have the owner read
   deviation #112 in `deviations.md`. A finding that changes a decision goes to the owner with a recommendation.
1. Take queue row 1 in `status.md`: map the phase-9 slices into `docs/recon/phase9-recon/` per the contract `## Workflow`
   "Mapping" (verbatim excerpts with path and line range, `read/write` sizes, cuts to fit a 150k sonnet agent), starting
   from the slice rows already in `status.md`.
2. Write the sizes into the slice rows and remove row 1.
3. Implement the slices in queue order: thin end-to-end path first, `main` green after each.

To resume, use `faza 9`.
