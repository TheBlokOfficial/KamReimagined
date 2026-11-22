# Main menu and screens

Design note for phase 4: the main menu, the single map list, loading a save, options, and the screen machine that
later also carries the pause menu and the end-of-mission screen. Behaviour comes from the Remake research
([menu-shell.md](../research/kam-remake/menu-shell.md), [menu-single-map.md](../research/kam-remake/menu-single-map.md),
[menu-load-save.md](../research/kam-remake/menu-load-save.md), [menu-options.md](../research/kam-remake/menu-options.md));
the current code is mapped in [code-map.md](main-menu-recon/code-map.md) (pinned to `df387d9`). Mission goals, the
building unlock tree, the pause menu and sound get their own research and notes; this note leaves room for them.

## What the player sees

**Shell.** A fixed 1024×768 panel, centred, with its height clipped to the window; pages are never scaled. The tiled
GUIMain #17 background fills the whole window; the GUIMain #18 frame is drawn on every page. The version label sits at
(8,8) from the window corner, in `fntAntiqua`, on every page (Remake shows it on the main page only, [#51](deviations.md#d51)). The minimum window is 1024×768. Today's start
window (1280×720) is below that, so the default window becomes 1024×768 or the size stored in the settings.

**Main page.** Logo GUIMain #4 at (300,120), decorations #5 and #6 stretched ×1.3 at (50,220) and (705,220), a
label under the logo ("Reimagined", [#51](deviations.md#d51)) at (512,300) in `fntMetal`, and seven 350×30 menu buttons at x 337, y 340 + {0, 40, 80, 120, 160,
200, 290}: Single Player, Multiplayer, Map Editor, Replays, Options, Credits, Exit. Buttons of later phases
(Multiplayer, Map Editor, Replays, Credits) are shown disabled, so the layout matches from the start. Exit closes the
game at once with no confirmation. Esc does nothing on the main page.

**Single Player page.** The same logo, label and decorations; buttons Town Tutorial (y 0), Battle Tutorial (40),
Campaigns (100, disabled until phase 6), Play Single Map (160), Load Saved Game (200), Back (290). The two tutorials
are shown disabled, like Campaigns, until our own mission event format exists (owner decision 4). Esc goes back to
Main.

**Single map page.** Laid out as in [menu-single-map.md](../research/kam-remake/menu-single-map.md) section 1: on the
right the map-type radio (Scenario, Building, Fighting, Special) above a list with columns mode icon, location count,
title with a grey hint line, and size class. On the left: title, description memo, minimap, location and colour
dropdowns, win and defeat goal rows, allies and enemies rows. Back and Start sit at the bottom left. Rules from section
2 of the research: Start is enabled only for a valid selection; double click and Enter start; Esc goes back; a header
click sorts, and a second click reverses. The default order is by name A–Z. The radio and the selected map per radio
are remembered across runs.

Phase 4 leaves out three controls: the difficulty dropdown (difficulty becomes mission data in phase 5), the AI type
dropdown (one AI, [#10](deviations.md#d10)) and the Readme PDF button. All three are hidden in Remake, too, when a map
does not offer them, so the screen stays faithful for maps without them. Goal rows come with the mission goals note.
The minimap preview comes with the minimap renderer; until then its area stays empty.

**Load page.** As in [menu-load-save.md](../research/kam-remake/menu-load-save.md) section 1: title, a list with
columns mode icon, file name, date, map name, game time and version, the buttons Load, Delete and Back, and a minimap
area. Delete asks for confirmation in a popup; Enter confirms and Esc cancels. A save of another version is shown in red
with the error text and cannot be loaded, as in a Remake release build. Remake's default sort could not be established
from source, so ours is date, newest first. The last loaded or saved file is selected on open.

**Options page.** One three-column panel with no OK or Cancel: each control applies at once, and the file is written on
Back and at exit. The settings are modern, not modelled on Remake's options page
([#52](deviations.md#d52)). Phase 4 shows window mode (windowed, borderless fullscreen), VSync, scroll speed and
language; the window size is remembered with no resolution or refresh rows.
Brightness is left out until its effect is researched and rendered (backlog). The language row appears only in the main
menu, and a change rebuilds the interface at once. Sound rows come with audio, autosave rows with saves, and the other
rows with their features. The panel is built so the in-game options window of the pause menu reuses it.

**Loading and error pages.** Loading: "Loading... Please wait" (TX 314) centred, with the status lines below it
(definitions, initializing, script). Error: title TX 315, a word-wrapped message, and a Back button to Main. A mission
that fails to parse or a save that fails to load shows the error page.

**Flow.** Startup opens the main page. Start or Load shows the loading page for one frame, then the match.
When a single-player match ends (win, defeat or quit) the Single Player page is shown. Until the pause menu exists,
Esc in a match returns to the menu instead of closing the game, which it does today.

## Technical design

**Screens.** `game` gets a `Shell` that owns what lives for the whole run: the window, the UI services (UI renderer,
fonts, texts, atlas), the game data, the settings and the world renderers. It also owns two screens: the `MenuScreen`,
which always exists and keeps its page state while a match runs, and an optional `MatchScreen`, today's `Application`
match code: `GameSession`, the in-game panel UI and `GameInput`. A screen never creates or destroys screens. Its frame
returns a `Transition` value (`StartMission`, `LoadSave`, `EndMatch{result}`, `Quit`, `ShowError{text}`), defined in
`game`, and the shell applies it between frames. `MatchScreen` can emit `LoadSave` itself (Remake's in-game load is a
silent stop with no page change). A transition that builds a match first draws the loading page once, then builds
synchronously on the main thread. Building a mission takes well under a second, so a loader thread would add a
hidden mechanism for nothing. Pause stays the fixed-step loop not stepping; `sim` learns nothing of screens.

**Menu module.** The pages go to a new module `menu` (namespace `kr::menu`, deps `core platform data render ui
content`), not to `game`, which already has 54 files ([game-map.md](../architecture/game-map.md)). `menu` holds one
`UiTree` with one page panel per screen page, switched with the existing `addPage`/`showPage`, and one small class per
page (build plus handlers). Its update returns its own `MenuRequest` (`StartMission{MatchRequest}`, `LoadSave{path}`,
`Quit`), which the shell maps to a `Transition`. The shell tells the menu what happened through
`menu.onMatchEnded(result)` and `menu.showError(text)`, so the edge `game → menu` stays one-way and the pause menu and
end screen add `Transition` values without touching `menu`. `menu` reads no simulation state: the edge `menu → content`
exists for the map catalogue and save headers, whose headers include no `sim` header (only `save_file` and
`match_assembly` do, and `menu` does not include those), and a boundary test like `ui.boundary.no_sim_include` enforces
it.

**Game data kept.** `runApplication` frees `SimData` and `ImportData` after the first world (`assets.reset()`). The
shell keeps them for the whole run instead, so every match is built from them; the CPU copies of the sprite arrays
are still freed after upload to the GPU.

**Match assembly.** The glue in `application.cpp` that turns a mission into a match (`loadMapWithMission`,
`defaultPlayerColors`, `chooseLocalHand`, `drawMatchSeed`, `buildMenuHouses`) moves to `content` as `assembleMatch(
MatchRequest, SimData, ImportData) → MatchSetup{World, SavedTerrainLook, player colours, local hand, map name, mission
mode}`. The request names the map, the chosen location, the colour and the seed, which is required: `content` stays
deterministic and testable. `drawMatchSeed` (an entropy source) and `buildMenuHouses` (UI data from `SimData`, not per
match) stay in `game`. The command line, the menu and the tests use `assembleMatch` alike. A load needs a world that
holds the definitions without a map: `content::makeRulesWorld(const SimData&)` builds this template world next to it. The `sim::WorldBuilder` of [sim.md](../architecture/sim.md) is a refactor of the setup
mutators inside `sim`. The menu needs no part of it, so it stays a separate item and is not a phase 4 prerequisite.

**Map catalogue.** `content::MapCatalog` scans only `<install dir>/Maps` for `<name>/<name>.dat` plus `<name>.map`. For each map it reads only the header info: the `.dat` commands `SET_MAX_PLAYER`,
`SET_TACTIC`, `SET_USER_PLAYER`, `SET_HUMAN_PLAYER`, `SET_AI_PLAYER` and `SET_ADVANCED_AI_PLAYER`; the `.map` header size;
and the `.txt` keywords (descriptions, `SetSpecial`, `PlayableAsSP`, coop and block flags). Most descriptions are
`SmallDescLIBX` and `BigDescLIBX` references, which the catalogue resolves from the per-language `<name>.<locale>.libx`
files beside the map. Goals, alliances and
colours are parsed when a map is selected, as Remake does. The scan runs synchronously the first time the page opens,
and the result stays in memory for the run. No cache file is written. If
a measured scan exceeds ~200 ms, an index is the follow-up, not a thread. A map is identified by
its folder name, not by CRC.

**Saves, maps and replays.** Map, save and replay share one container and one serialization mechanism (versioned
sections) but are distinct file kinds. A map is authored starting content (terrain, objects, houses, units, hands,
goals, descriptions, which locations are playable) and stays editable source; it is not a save. A save is a match
record: header, session, the starting snapshot (world at tick 0 plus the match seed), the command log from tick 0, and
the current world. A replay is the same record without the need for the current world (checkpoints optional, for
seeking). So any save can later be played back as a replay up to its tick, a finished match writes a replay, and
neither needs the original map file. Recording the command log from tick 0 starts with the save slice (M13), so saves
made in phase 4 stay replayable; the replay viewer is a later phase. The own map format ADR (overview.md "Format map i
misji") is still later; until then the map files in `Maps/` are the `.map`/`.dat` pair and `assembleMatch` reads them.

One file per save: `<install dir>/Saves/<name>.krsave`. It holds a header readable without the other sections:

| Section | Fields |
|---|---|
| Header | magic, container version, `kWorldSaveVersion`, rules fingerprint, build id (display only), save time (UTC), map name, mission mode, game ticks, local hand |
| Session | player colours, `SavedTerrainLook`, seed, local hand, mission mode, last save name, camera position, difficulty (phase 5, by a version bump) |
| Start | starting snapshot: world at tick 0 and the match seed |
| Commands | command log from tick 0 |
| World | `saveWorld` bytes of the current world |

**Compatibility.** A save loads only when the container version, `kWorldSaveVersion` and the fingerprint all match.
The fingerprint covers the rule definitions `loadWorld` keeps (house types, unit definitions, passability, tree rules,
economy, field stages, wares, market ratios, distribution), so a rules edit cannot silently change a loaded match. Any
mismatch makes the save unloadable (no migration before the first release), listed in red. The build id is shown in
the Version column only, so a rebuild does not invalidate saves. The container version is separate from the world
version. A replay needs the same rules, so it uses the same key.

A load needs no original map file and no map size in the header: the shell builds a template world with
`makeRulesWorld` from the kept definitions, and `loadWorld` reads the terrain from the save. The world save also stores
the pending command queue (`m_pending`) in insertion order and the state hash covers it, world save version 76. A save
is then valid at any frame, a command issued just before it is never lost, and the debug-only precondition goes away.
This closes the roadmap item on saving from the UI. Autosave follows Remake: on by default, every 600 ticks and at
tick 0, five kept, `autosave01` the newest, rotated by the shell after the write; "autosave at game end" is a setting,
off by default. It gives the Load page saves before the pause menu exists. Delete moves the file to the recycle bin
through a `platform` function, as Remake does. Under `--frames` and `--scenario` nothing is autosaved and no settings
are written, so automated runs never touch the owner's saves or settings.

**Settings.** `data::Settings` is a plain struct with a JSON reader and writer (yyjson already sits in `data`). The
file is `<install dir>/settings.json`: the installation is portable, and `platform` provides the exe directory. A
missing key takes its default, an out-of-range value is clamped,
and a malformed file is renamed to `settings.json.bad`, logged, and replaced by defaults. Sections: display (window
size and position, window mode, VSync), input (scroll speed), language, audio (volumes, music on, shuffle: stored before audio
exists), gameplay (autosave on, interval, count, at game end), menu memory (map radio, map per radio, last save). The
stored window position is checked against the current monitors, as Remake does. Scroll speed replaces the camera's
`kScrollSpeed` constant: the slider position maps to the stored value (×2.5, default position 2).

**UI toolkit additions in `ui`.**

| Addition | Used by | Note |
|---|---|---|
| Second sprite archive in the UI atlas (GUIMain), `UiAtlasMap::guiMain(n)` | all menu pages | the mapping checks that `parseRxx` reads GUIMain's per-sprite palette variant |
| Menu button style (GUIMain #9 background, caption) | all pages | |
| `fntAntiqua` in `FontId`, its font file loaded in `loadUiAssets` | version label, error title | first atlas and style slice |
| Column list: header with click to sort, rows with hint line, scroll bar, selection, double click, keys (arrows, Home, End, PgUp, PgDn, Enter, type to search) | map list, save list | |
| Radio group, checkbox | map type, options | |
| Dropdown with popup list and unselectable separator | location, colour, later options | |
| Modal popup with dimmed input below it | delete confirmation, later in-game dialogs | |
| Keyboard routing: the focused control gets keys, then the page (Enter, Esc) | all pages | |

The edit box and the GLFW character callback come with the in-game save name (pause menu), not here.

**Language at runtime.** Texts and fonts load once in `loadUiAssets` today. A language change on the Options page makes
the shell reload `UiFiles` (texts, and fonts when the locale needs others) and rebuild the menu tree. It is a slice of
its own, late in the list.

**Command line.** `--map` and `--scenario` still start a match directly, with no autosave and no settings write; when
it ends, the menu opens. With no arguments the game opens the menu; the generated test world starts only with `--map-size` or `--map-seed`.

**Tests (critical only).** The map catalogue over the real `Maps` folder (count listed, a few known maps' players,
mode and size, the size-class thresholds, a map with `.libx` descriptions). The settings reader: round trip, missing
keys, clamping, malformed file. The save container: header round trip, a fingerprint mismatch refused, and save then
load gives the same state hash as running on, including a save with pending commands taken in the middle of a tick
schedule. Autosave rotation naming.

## Owner decisions

1. **No Remake files at run time.** The game reads nothing from the Remake installation while running, maps included.
   The installation is portable and has its own folders next to the exe: `Maps/`, later `Campaigns/`, plus `Saves/` and
   the settings file. Remake's maps are not canonical, mostly community maps. A wanted map is brought into `Maps/` at
   build time by the import step of [ADR-0003](../decisions/0003-asset-pipeline.md) from a list in `assets_src/`, never
   committed as a copied game file. Maps whose behaviour depends on Remake scripts are left out until our own mission
   event format exists. The map catalogue scans only `Maps/`.
2. **Label under the logo.** "Reimagined" in the same font and place; version text "KaM Reimagined - <version>"
   ([#51](deviations.md#d51), accepted).
3. **Display and other settings** are modern, not modelled on Remake's options page: window mode (windowed, borderless
   fullscreen), VSync, remembered window size; no resolution or refresh dropdowns ([#52](deviations.md#d52), accepted).
   Remake's options list does not decide which settings exist; its research stays a reference for layout style only.
4. **Unsupported features are shown disabled.** The two tutorials stay disabled until our own mission event format,
   like Campaigns.

## Slices

Ordered so each merged slice shows in game; lines are production estimates. The error page comes early, so every later
slice routes its failures to it. The pending-queue save is a `sim` slice of its own (opus), preceded by a mapping slice.

| # | Goal | Files (main) | Lines |
|---|---|---|---|
| M1 | `menu` module and the main page as the startup screen: GUIMain in the UI atlas, menu button style, `fntAntiqua`, background, frame, logo, decorations, label, version, buttons, Exit; default window 1024×768; boundary test; Single Player starts today's default match through the smallest screen switch | new `src/menu/`, `render/ui_atlas*`, `ui/widgets*`, `game/startup_assets*`, `game/application*` | ~300 |
| M2 | `Shell`, `Transition` and `MatchScreen` extracted from `Application`, game data kept; Esc in a match returns to the menu; a second match from the menu | `game/application*`, new `game/shell*`, new `game/match_screen*` | ~300 |
| M3 | Single Player page (tutorials disabled); `content::assembleMatch` `content::assembleMatch` (glue moved from `application.cpp`); loading page; match end returns to the Single Player page | `menu/single_player*`, `content/match_assembly*`, `game/shell*` | ~250 |
| M4 | Error page; parse and load failures routed to it | `menu/error*`, `game/shell*` | ~120 |
| M5 | `content::MapCatalog` (scan of `Maps/`, `.dat`/`.map`/`.txt` and `.libx` header info) with a test; a CMake configure step copies the maps listed in `assets_src/maps.json` (at first 2–3 that run with `--map` today) from the frozen installation into `Maps/` next to the exe; single map page with a plain name list, Start and Back | `content/map_catalog*`, `menu/single_map*`, `tools/asset_import`, `assets_src/`, `tests/content/` | ~300 |
| M6 | Column list widget replaces the plain list | `ui/column_list*`, `menu/single_map*` | ~300 |
| M7 | Radio widget; map type radio, title, description | `ui/widgets*`, `menu/single_map*` | ~200 |
| M8 | Dropdown widget; location and colour dropdowns; allies and enemies rows | `ui/dropdown*`, `menu/single_map*` | ~280 |
| M9 | Settings file and `Saves/` in the install directory (portable), window size, menu memory (map radio and selection); no settings write under `--frames` or `--scenario` | `data/settings*`, `platform/install_dir*`, `game/shell*` | ~250 |
| M10 | Checkbox widget; options page with window mode (platform window), VSync, scroll speed (camera speed from the setting) | `ui/widgets*`, `menu/options*`, `platform/window*`, `game/camera*` | ~300 |
| M11 | Mapping slice for M12: the places in `world_save`, the tick driver and the state hash, and the spec rows | none (excerpts) | 0 |
| M12 | `sim`: pending queue in the world save in insertion order, covered by the state hash, version 76; the `world_save.hpp` precondition comment updated | `sim/world_save*`, `sim/world_hash*` | ~80 |
| M13 | Save container with the rules fingerprint, starting snapshot and command log from tick 0, `content::makeRulesWorld`, autosave with rotation, minimal Load page (list, Load, Back) | `content/save_file*`, `game/match_screen*`, `menu/load*` | ~300 |
| M14 | Modal popup; Delete with confirmation, to the recycle bin | `ui/popup*`, `menu/load*`, `platform/recycle*` | ~250 |
| M15 | Language switch: reload `UiFiles`, rebuild the UI trees; language row on the Options page | `game/shell*`, `menu/options*`, `game/startup_assets*` | ~200 |

Later, with their own notes: goal rows (mission goals), the minimap preview (minimap renderer), sound rows and menu
music (audio), the in-game options window and save naming (pause menu).
