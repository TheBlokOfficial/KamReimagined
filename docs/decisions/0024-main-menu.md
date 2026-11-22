# ADR-0024: Main menu, screens, saves and settings

- **Status:** Accepted
- **Date:** 2026-11-22
- **Decided by:** orchestrator (see [contract](../../.claude/heliotrop/contract.md), section User decisions)

## Context
Phase 4 turns the start of the game into a menu: main page, single map list, loading a save, options. Today
`Application` starts one mission from the command line, frees the game data after the first world and has no screens, no
saves from the UI and no settings file. The observable layout and rules come from the Remake research and are pinned in
the design note [main-menu.md](../design/main-menu.md); its review is
[reviews/main-menu.md](../design/reviews/main-menu.md). This ADR fixes the technical design. Later phase 4 items (pause
menu, end screen, mission goals, sound) add to it without redesign.

## Decision
**Screens.** `game` gets a `Shell` that owns what lives for the whole run (window, UI services, game data, settings,
world renderers) and two screens: `MenuScreen`, which always exists and keeps its page state, and an optional
`MatchScreen` (today's match code). A screen never creates or destroys screens. A frame returns a `Transition`
(`StartMission`, `LoadSave`, `EndMatch{result}`, `Quit`, `ShowError{text}`), defined in `game` and applied by the shell
between frames. `MatchScreen` can emit `LoadSave`. A transition that builds a match draws the loading page once and
builds synchronously on the main thread. `sim` knows nothing of screens; pause stays the fixed-step loop not stepping.

**`menu` module.** New module `menu`, namespace `kr::menu`, deps `core platform data render ui content`. It holds one
`UiTree` with a page panel per page and one class per page. It returns its own `MenuRequest` (`StartMission{
MatchRequest}`, `LoadSave{path}`, `Quit`); the shell maps it to a `Transition` and calls `menu.onMatchEnded(result)` and
`menu.showError(text)`, so `game → menu` stays one-way. `menu` reads no simulation state: the `content` headers it uses
(`MapCatalog`, save header) include no `sim` header, and a boundary test like `ui.boundary.no_sim_include` enforces it.
This ADR adds the module and its edges to [overview.md](../architecture/overview.md) (`game` depends on `menu`) and
widens the scope of [ADR-0022](0022-content-module.md) for `content` to the map catalogue, saves and match assembly.

**Game data kept.** The shell keeps `SimData` and `ImportData` for the whole run instead of freeing them after the
first world. CPU copies of sprite arrays are still freed after upload.

**Match assembly.** The mission-to-match glue of `application.cpp` moves to `content::assembleMatch(MatchRequest,
SimData, ImportData) → MatchSetup{World, SavedTerrainLook, player colours, local hand, map name, mission mode}`. The
request carries the seed, which is required, so `content` stays deterministic. `drawMatchSeed` and `buildMenuHouses`
stay in `game`. `content::makeRulesWorld(const SimData&)` builds a template world that holds the definitions, for loads.
`sim::WorldBuilder` ([sim.md](../architecture/sim.md)) is a separate refactor inside `sim` and not a prerequisite.

**Map catalogue.** `content::MapCatalog` scans the maps folder for `<name>/<name>.dat` plus `<name>.map` and reads only
header info: the `.dat` player commands, the `.map` header size, the `.txt` keywords, and descriptions resolved from the
per-language `.libx` files. The scan is synchronous on first use and kept in memory; no cache file is written to the
installation. Goals, alliances and colours are parsed when a map is selected. A map is identified by folder kind and
name. If a measured scan exceeds ~200 ms, an index is the follow-up, not a thread.

**Save container and compatibility.** One file per save, `<user dir>/Saves/<name>.krsave`: a header readable without the
body, a session section, then the `sim::saveWorld` bytes. The header holds the magic, container version,
`kWorldSaveVersion`, a fingerprint of the rule definitions `loadWorld` keeps (house types, unit definitions,
passability, tree rules, economy, field stages, wares, market ratios, distribution), the build id (display only), save
time, map name, kind and folder, mission mode, game ticks and local hand. The session section holds player colours,
`SavedTerrainLook`, seed, local hand, mission mode, last save name, camera position and, from phase 5, difficulty by a
version bump. Any mismatch of container version, world version or fingerprint makes the save unloadable and listed in
red; there is no migration before the first release. No map size is stored: `loadWorld` reads the terrain from the
save, and a load fills the template world from `makeRulesWorld`. Autosave follows the behaviour in the note and is
rotated by the shell. Delete moves the file to the recycle bin through a `platform` function. Under `--frames` and
`--scenario` there is no autosave and no settings write.

**Pending queue in the save.** The world save stores the command queue (`m_pending`) in insertion order, because the
order within a hand is state, and the state hash covers it through the same visit. World save version 76. A save is then
valid at any frame. This replaces the empty-queue rule: the lines of [sim.md](../architecture/sim.md) that state it are
updated by this ADR, and the precondition comment in `world_save.hpp` by the slice that implements it.

**Settings.** `data::Settings` is a plain struct with a yyjson reader and writer, stored in
`<user dir>/settings.json`; `platform` provides the user directory (`%LOCALAPPDATA%\KaM Reimagined`). A missing key takes
its default, a bad value is clamped, a malformed file is renamed to `settings.json.bad` and replaced by defaults.
Sections: display, input, language, audio, gameplay, menu memory. Phase 4 options are fullscreen, scroll speed (the
camera speed becomes a setting) and language; brightness waits for research ([backlog](../backlog.md)). A language
change reloads `UiFiles` and rebuilds the UI trees.

**UI toolkit additions.** In `ui` and `render`: a second sprite archive (GUIMain) in the UI atlas, menu button style,
`fntAntiqua`, column list, radio group, checkbox, dropdown, modal popup, and keyboard routing (focused control, then the
page). The edit box and character callback come with the pause menu. Slice-level detail is in the note.

**Command line.** `--map` and `--scenario` still start a match directly and return to the menu when it ends. With no
arguments the game opens the menu; the generated test world needs `--map-size` or `--map-seed`.

**Slices.** M1 to M15 in the note's Slices section, which the roadmap repeats.

**Open owner questions** (listed in the note, none blocks the architecture): the maps folder set, the label under the
logo ([#51](../design/deviations.md#d51)), display options ([#52](../design/deviations.md#d52)), and the tutorials,
whose `.script` the game cannot run.

## Alternatives considered
- **Pages in `game`, no `menu` module** → `game` already has 54 files, and the boundary test needs a module.
- **`Transition` defined in `menu`** → it mixes requests and notifications; `menu` would define a vocabulary it mostly
  does not emit.
- **Save only at a clean command-queue point, or flush the queue on save** → a save never happens while paused, which is
  when the pause menu saves; flushing changes the match.
- **Build id as the save key** → every rebuild would invalidate all saves. World version alone → a saved match would
  silently change after a rules edit.
- **Loader thread and `.mi` cache** → a hidden mechanism for a sub-second build; the installation stays read-only.
- **`sim::WorldBuilder` first** → the menu needs no part of it.

## Consequences
We gain a menu that reaches every phase 4 item, saves valid at any frame, a replay-ready container, and match assembly
shared by the menu, the command line and tests. We lose compatibility of old saves with every rules change (a new
fingerprint) and take one `sim` format bump (version 76), which needs its own mapping and implementation slice. Next:
the slices in the roadmap, with the error page early; research of the brightness formula and the mission goals; the
owner's answers to the open questions.
