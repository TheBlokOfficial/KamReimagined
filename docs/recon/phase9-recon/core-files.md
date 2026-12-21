# Core files recon: World, Application, Shell (before phase 9)

Pinned to `324396c4` (HEAD of `main`, read from `.git/refs/heads/main`; `git` could not be run). Line counts are measured (ripgrep line count); method counts are estimates from a regex over declarations (multi-line signatures and overloads are counted as the regex sees them).

## 1. What the files are

### World (sim)

| File | Lines | Role |
|---|---|---|
| `src/sim/include/kr/sim/world.hpp` | 1599 | the class: public API `:74-750`, private `:751-end`, flat member list at the end |
| `src/sim/src/world.cpp` | 1096 | constructor, tick, house lifecycle, some command applies |
| `src/sim/src/world_save.cpp` | 579 | `visitFields`, save/load/hash |
| `src/sim/src/world_houses.cpp` | 630 | house setup mutators, house changes |
| `src/sim/src/world_check.cpp` | 434 | invariant checks (debug) |
| `src/sim/src/world_commands.cpp` | 310 | `apply(...)` overloads |
| `src/sim/src/world_fields.cpp` | 226 | field registry |
| `world_event.hpp` 304, `world_save.hpp` 37, `world_internal.hpp` 66 | | events; save API; private header for the `World::` .cpp files |
| ~45 further `src/sim/src/*.cpp` files that define `World::` members (`logistics.cpp`, `unit_walk.cpp`, `group_combat.cpp`, `build_*.cpp`, `market.cpp`, `school.cpp` ...) | | each one a cohesive system, each includes `kr/sim/world.hpp` |

Public surface: about 135 method declarations in `world.hpp:120-749` (regex count), against about 280 private ones in `:751-end`; roughly 60 flat data members at the end of the class (assessment.md:12). Public API clusters (by the declaration order in `world.hpp`):
- command queue and tick driver: `enqueue`, `tick`, `finishSetup`, `pendingCommands` (`:120-268`)
- hand settings: controllers, alliances, house locks, unlock rules, unit choices, distribution (`:133-196`)
- fog (`:148-156`), goals and mission events (`:203-222`), statistics and charts (`:229-253`)
- terrain, trees, fields, seen/player tile reads (`:271-325`)
- houses, plans, wares, setup mutators (`addStoreWares`, `placeRecruit`, `setHouseTerms`, `setMarketTrade`: `:326-448`)
- logistics: deliveries, food demands (`:449-478`)
- workers, builders, enter/leave house (`:479-505`)
- rules/tables, registries (units, groups, projectiles, occupancy: `:506-522`)
- movement and routing (`walkUnit`, `closestTile`, jam: `:532-600`)
- group orders (`:602-650`), combat and destruction (`hit`, `kill`, `destroyHouse`: `:679-715`)
- snapshots, dirty rect, events, hash (`:719-749`)

Private side holds the per-system internals: 60 `apply` overloads, `changeHouse` x10, school, market, plans, growth wheels, invariant checks (`:754-1000+`).

State structs that exist: only `HandStats` (`hand_stats.hpp:42`) and the fog state. Everything else is still flat members (`sim.md:68-69`, `:179`).

### Application (game)

| File | Lines | Role |
|---|---|---|
| `src/game/include/kr/game/application.hpp` | 141 | `ApplicationOptions` (about 25 fields: CLI flags plus directory config), `parseCommandLine`, `resolveMapPath`, `runApplication` |
| `src/game/src/application.cpp` | 402 | `runApplication` (`:310-400`) and the start-up: settings read, window create, loader thread with loading page (`:107-306`), music start (`:63-105`), renderers, then builds `Shell` |
| `src/game/src/command_line.cpp` | 252 | CLI parser |
| `src/game/src/startup_assets.{hpp,cpp}` | 81 + 214 | the loaded game data (`StartupAssets`) |

Application is a bootstrap, not a god file: one function, about 270 lines of anonymous-namespace loader helpers. The weight is in the header: `ApplicationOptions` is included by `game_session.hpp`, `match_screen.hpp`, `startup_assets.hpp`, `shell.hpp` (grep `#include <kr/game/application.hpp>`), so any option change recompiles all of them.

### Shell (game) and siblings

| File | Lines | Role |
|---|---|---|
| `src/game/src/shell.cpp` | 2021 | the run loop, all screens' glue, all multiplayer plumbing, match build, saves |
| `src/game/src/shell.hpp` | 302 | about 60 private methods, 63 members (`:208-299`), 1 public method (`run`) besides the constructor |
| `src/game/src/transition.hpp` | 69 | `Transition` (None, StartMission, LoadSave, EndMatch, Restart, Quit, ShowError) |
| `src/game/src/match_screen.{hpp,cpp}` | 322 + 1002 | the only "screen" class; concrete, no base |
| `src/game/src/game_session.{hpp,cpp}` | 398 + 649 | match state (World, host, renderer link, intents) |
| `src/game/src/game_input.{cpp,hpp}` | 1110 + 291 | match input; also hosts the `--terrain-editor` code path (`game_input.cpp:918,957`) |
| `src/game/include/kr/game/panel_ui.hpp`, `src/game/src/panel_ui.cpp` | 803 + 1221 | match side panel (another large file, outside this brief) |
| `src/menu/src/menu.cpp` + 30 pages | 8772 lines in `src/menu` | the other screen, owned by `Shell::m_menu` |

Shell.cpp clusters (line ranges of `shell.cpp`):

| Cluster | Lines | About |
|---|---|---|
| A. Window, display, settings, audio, music, clicks, speech, language | `:252-310`, `:412-532`, `:1477-1520` | ~230 |
| B. Frame driver and transition dispatch | `:313-410` (mostly network servicing during a match), `:534-656` | ~215 |
| C. Menu frame (maps `MenuRequest` to actions) | `:658-778` | 120 |
| D. LAN discovery and host beacon | `:780-857` | 78 |
| E. Host lobby, router, abort, hosting, lobby saves | `:858-1105` | ~250 |
| F. Join, remote lobby, guest match, desync report | `:1105-1416` | ~310 |
| G. Return to lobby (vote, save) | `:1417-1476` | 60 |
| H. Save, autosave, current save | `:1522-1585` | 65 |
| I. Match build: `startMatch` (`:1603-1855`, 250 lines), `loadMatch` (`:1855`), `enterMatch` (`:1924-2019`, 15 parameters) | `:1586-2019` | ~435 |

Networking (D+E+F+G plus the network branch of `currentFrame`) is about 900 to 950 lines, roughly 45% of the file, and about half of the members in `shell.hpp:225-298` (library, discovery, beacon, listener, lobby, dev guest, join, remote, router, net start flags).

## 2. Fan-in

Direct `#include <kr/sim/world.hpp>`: 148 files (grep, all of `src` and `tests`): 91 in `src`, 57 in `tests`. In `src`: sim 50 (all the system .cpp files), game 25 (of which 17 are headers: `game_session.hpp`, `panel_ui.hpp`, `minimap.hpp`, `seen_view.hpp`, `sound_director.hpp`, `unit_sprites.hpp` ...), content 8 (all headers: `save_file.hpp`, `scenario.hpp`, `match_assembly.hpp`, `original_map.hpp` ...), host 3, render 1 (`terrain_appearance.hpp`), server 1. A `World`-including header in a header propagates: assessment.md:43 measured 243 of 718 TUs (34%) depending on it transitively (kr_sim 46, kr_game 35, kr_content 22, kr_render 9, kr_menu 8, kr_host 7, kr_server 4, tests 112), and 132 s wall / 660 s CPU for one touch (assessment.md:47-52).

`application.hpp`: 10 includes: `app/main.cpp`, `application.cpp`, `command_line.cpp`, `game_session.hpp`, `match_screen.hpp`, `shell.hpp`, `startup_assets.hpp`, `tests/game/command_line_test.cpp`. All inside `game` plus `app`.

`shell.hpp`: 2 includers (`shell.cpp`, `application.cpp`). Shell is a leaf; its size hurts readability and the compile time of the two TUs (shell.cpp 11.6 s, application.cpp 8.5 s, the two slowest, assessment.md:55), not fan-in.

## 3. What is planned

Sources: `docs/architecture/sim.md:64-193`, `docs/recon/world-split-recon/assessment.md`, `docs/status.md:19`, `docs/architecture/overview.md:87`, ADR index grep (no ADR is about the World split; ADR-0024 defines the screens).

- **World**: target is state structs with one owner each, `WorldBuilder`, `WorldView` (`sim.md:64-123`). Done: `HandStats`, fog state, per-system .cpp files (about 45), `world_save/_check/_commands/_houses/_fields` cuts, layout fingerprint test (`saves.md:68`, assessment slice 1). Not done: every other struct (`TerrainState`, `GrowthState`, `PlanState`, `LogisticsState`, `MovementState`, `GroupState`, `CombatState`, `HandSettings`, `TickState`), `WorldBuilder`, `WorldView` (`sim.md:68-69`, `:179-189`). The assessment estimates option B (structs behind a facade) at 6-8 slices and C (builder and view) at 3-5 more plus an ADR (`assessment.md:33-34`) and recommends doing B after the phase 8 audit and before phase 9 (`:31`). The status table repeats this as the first item of phase 9, with the goal "callers include only their domains instead of `world.hpp`" (`status.md:19`). The phase 8 audit marker is `8c044cfc` (`status.md:73`); I did not check whether the post-8 audit has been run.
- **Application and Shell**: no plan. `sim.md` is sim-only, the assessment mentions neither, and grepping `docs/architecture`, `docs/design` and `status.md` for Shell/MatchScreen finds nothing. The only design text is ADR-0024 "Screens" (`docs/decisions/0024-main-menu.md:16-21`): Shell owns the run-long things plus two screens (menu always, match optional), "a screen never creates or destroys screens", transitions applied between frames. That fits the code, but it was written for two screens and Shell has since absorbed the whole multiplayer stack (ADR-0043 era). `overview.md:87` says the map editor lives in `game` and a new `editor` module needs an ADR.

## 4. Where an editor plugs in

Today there is no screen abstraction. Facts:
- `Shell` holds `std::optional<menu::Menu> m_menu` and `std::optional<MatchScreen> m_match` as concrete types (`shell.hpp:228-229`). `MatchScreen::frame()` is a plain method (`match_screen.hpp:89`); no base class or interface exists (grep `virtual|class \w*Screen` in `src/game`: only `MatchScreen`).
- `currentFrame()` picks the frame by `m_match && !waiting ? m_match->frame() : menuFrame()` (`shell.cpp:380`); transitions are applied in one `switch` in `runLoop` (`shell.cpp:558-650`), and the menu's requests are mapped in a second `switch` in `menuFrame` (`:672-756`).
- The existing "editor" is `TerrainEditor` (`terrain_editor.hpp:32`), a mouse-to-command translator embedded in `GameInput` and switched on by `--terrain-editor`; it works inside a running match and sends commands into the live `World`. It is height and kind painting only (`EditMode::Height/Kind`). It is not a screen and cannot be reused as one.
- What a new screen needs from Shell today: window, clock, title, UI, options, minimap data, sound (`MatchHost`, `match_screen.hpp:57-69`), plus the terrain renderer and sprite layer, which `GameSession` takes from the Shell members.

Adding an editor screen today means touching, by hand:
1. `transition.hpp`: new kinds (for example `OpenEditor`, `CloseEditor`).
2. `shell.hpp/.cpp`: a new `std::optional<EditorScreen> m_editor`, a new branch in `currentFrame` (`:380`), cases in `runLoop` (`:558`), a builder like `enterMatch`, cleanup in `closeMatch`/`dropLobby`-style paths, `playClicks`/`updateMusic` branches that test `m_match`.
3. `src/menu`: a `MenuRequest::Kind` and a main-menu button (`main_page`, `menu.hpp`), and the matching case in `menuFrame`.
4. `application.hpp` and `command_line.cpp` for an `--editor` flag; `src/game/CMakeLists.txt` for new files.
So every edit lands in the 2021-line `shell.cpp` and the 302-line `shell.hpp`, and each branch has to be guarded against the 63 members of the multiplayer and match state.

## 5. Recommendation

Judged on payoff for the editor work, then the generator. Estimates are rough line moves, not effort promises.

### Shell (the main problem)

| # | Seam | Extract into | Rough size |
|---|---|---|---|
| S1 | Screen contract and transition dispatch: a small `Screen` base (`frame()` returning `Transition`, plus what the Shell needs to ask of every screen: wants music, wants cursor), `runLoop`'s switch and `currentFrame`'s dispatch become `ScreenFlow`; add `OpenEditor`/`CloseEditor` | `screen.hpp`, `screen_flow.{hpp,cpp}` | 250-400 lines touched, medium; do first because the editor needs a slot. Keep `MatchScreen` network calls via a typed pointer, not through the base |
| S2 | Multiplayer plumbing: clusters D, E, F, G, the network branch of `currentFrame` (`:317-379`), the net members (`shell.hpp:244-298`) | `MultiplayerSession` (lobby host, join, remote lobby, router, discovery, beacon, desync) with a narrow interface to Shell (`frame()`, `matchStarted`, `matchEnded`) | 900-1000 lines moved, 2 slices, large but mechanical; cuts shell.cpp roughly in half. Does not change behaviour, risk is lifetime order (the destruction order comments at `shell.hpp:244,271,274,289`) |
| S3 | Match build and save: clusters H and I (`startMatch`, `loadMatch`, `enterMatch`, `saveAs`, `autosave`, `currentSave`) | `MatchLauncher` (map or save to `GameSession` plus `MatchScreen`); `enterMatch`'s 15 parameters become one struct | 500 lines moved, medium. The editor's "open this map" and "play this map" reuse it. Small extra: audio, clicks, music, display (cluster A, 230 lines) to `Presentation`/`AudioController`, small |

Order: S1, S3, S2. S2 is the largest cut but does not unblock the editor; do it when shell.cpp is next opened for multiplayer work, or as the third slice if the owner wants the file gone.

### Application

| # | Seam | Extract into | Rough size |
|---|---|---|---|
| A1 | Split `ApplicationOptions` into CLI flags and run paths/dirs (`dataDir`, `mapsDir` ... `savesMpDir`), so path changes and the future editor flags do not recompile `game_session.hpp`/`match_screen.hpp` | `RunPaths` (or `AppPaths`) in its own header | ~100 lines, small |
| A2 | Start-up loader (`StartupClock`, `LoadProgress`, `loadStartupFiles`, `runLoadingScreen`, `application.cpp:107-306`) | `startup_loader.{hpp,cpp}` | ~200 lines, small, mechanical |
| A3 | (optional) music start (`:63-105`) with the audio parts of Shell cluster A | `music_player` | ~50 lines, small |
Application is third priority; it is small enough that A1 is the only one with a compile-time or editor payoff.

### World

| # | Seam | Extract into | Rough size |
|---|---|---|---|
| W1 | `TerrainState` (terrain, trees, fields, growth wheels, dirty rect, passability cache) behind the facade (`sim.md:74-75`, assessment slice 3) | `terrain_state.hpp` plus the owner functions | medium, about 1 slice. Editor and generator both mutate terrain; this gives them one owner and one dirty-rect rule |
| W2 | `WorldBuilder`: setup mutators (`insertBuiltHouse`, `add*Wares`, `placeRecruit`, `setHouseTerms`, `setMarketTrade`, `world.hpp:396-448`) and populate-from-map/save, per `sim.md:119-123` | `world_builder.{hpp,cpp}` | large (3-5 slices, ADR, touches `scenario_order_table.cpp` and all scenario code; assessment option C). It is what an editor-produced map (and a generator) needs to get a populated World without running ticks. Format work (own map format) is separate and sits in `content`/`data`, not in World |
| W3 | Header diet so callers stop including `world.hpp`: read-only `WorldView`/narrow headers for the 17 game headers and 8 content headers that include it (section 2) | `world_view.hpp` plus forward declarations | medium, spread over slices; the only seam that reduces the 132 s touch cost (assessment.md:59). Remaining state structs (`PlanState`, `LogisticsState`, `MovementState`, `GroupState`, `CombatState`, `HandSettings`, `TickState`) are slices 4-6 of the assessment (1 to 2 each), needed for W3 to bite but not for the editor |

Order for the editor: W1, then W2 (only when the map format is designed, since the builder's input is that format), W3 in parallel with others. Plan-wise: the assessment's slice 1 (layout fingerprint test) is already done (`saves.md:68`).

## Not verified
- Public/private method counts are regex estimates. Member counts are from `shell.hpp` (read) and assessment.md (World); I did not recount World's members.
- Whether the post-phase-8 audit has run, and whether any ADR is planned for S1.
- Compile-time effect of S1-S3: shell.cpp is a leaf, so only its own compile time (11.6 s) and readability change.
- `git rev-parse` was not available; the commit comes from the ref file.
