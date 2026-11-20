# Game shell audit: application.cpp and game_input.cpp

Scope: `src/game/src/application.cpp` (985 lines incl. blanks), `game_input.cpp` (~950), `game_input.hpp` (247), `game_session.hpp/.cpp` (146/306), `house_panel.cpp` (skimmed). Method: outline plus targeted reads; `updateBuild`, `updateBuildClick`, `showStats/Ratios` (game_input.cpp:535-870) not read in full. **Git touch counts not obtained** (no shell available to this agent); run `git log --oneline -- <file> | Measure-Object` for the four files to fill that in.

## 1. Responsibilities

**application.cpp**

| Lines | Group | Belongs |
|---|---|---|
| 60-109, 772-899 | CLI parsing (`parseCommandLine`, `parseMapSize`, number parsers) | `command_line.cpp` (no window/sim deps; unit-testable) |
| 720-770 | `resolveMapPath` (dir -> .map) | same file |
| 113-148 | `TitleStats` (FPS/title) | `title_stats.hpp` or platform-facing helper |
| 152-164 | `buildMenuHouses` (sim data -> build-menu model) | with the build-page model code |
| 167-183 | `editStatus` (editor/hover text, reads terrain heights) | editor/debug overlay unit |
| 186-396 | Asset loading: `StartupAssets`, five `.rxx` loaders, `acceptDataFile`, `loadStartupAssets`, `createWorldSpriteLayer`, `defaultPlayerColors` | `startup_assets.cpp` (data + GL sprite layer split) |
| 398-495 | World source: `loadStartingMap`, `loadStartingScenario`, `drawMatchSeed`, `chooseLocalHand` (+ mission stat logging) | `match_setup.cpp` (beside `world_assembly`/`scenario`) |
| 504-716 | `Application` frame loop: window poll, layout, input, tick, events, cursor, render | stays (this is the real shell, ~210 lines) |
| 901-983 | `runApplication`: orchestrates all of the above, builds renderers, session, UI, input options | composition root; today ~80 lines of mixed wiring |

**game_input.cpp**

| Lines | Group |
|---|---|
| 24-72, 76-111 | camera init, click-modifier helpers |
| 113-177 | selection validation, event reaction (unit-died reselect, house destroyed), plan switch |
| 179-221 | `cycleHouse`: world query (all houses/plans by type) + selection + camera move |
| 223-491 | **`updateUi`, 269 lines**: tab state, page refresh x4, ratio commands, ~20 house-button actions -> commands, school/barracks choosers, army commands, storm cooldown |
| 493-638 | page-model fill (`showSelection/Build/Stats/Ratios`), `kStatsPlan` table (data in code, 28-48) |
| 640-816 | build mode: drags, plan queue, click handling |
| 818-949 | world hover, selection click, march/attack orders, camera step, picking |

Composition root should keep: parse options, load assets, create window/GL, create session/UI/input, run loop. Today it also decides map-vs-scenario, hand choice, seed, colours (application.cpp:901-983).

## 2. Coupling and seam

- application.cpp includes 13 `kr/data` headers, `render` (sprite renderer, terrain renderer, picking), `sim/terrain_generator`, `sim/world` (lines 6-40). It is the only place that touches both data parsing and GL resource creation; for a launcher that is too wide. (**high**)
- Seam is partly good: `GameSession::enqueue(hand, command)` (game_session.hpp:60) is the only way input mutates the world; `GameInput` only reads `session.world()` (const). Events flow up via `frameEvents()` (game_session.hpp:90). Real seam, keep it.
- Leaks: `GameInput` reads sim internals directly in `onEvents` (game_input.cpp:142-156, iterates `group->members`, `member->next`), `cycleHouse` (179-221, `world.houses().forEachAlive`, `houseTypes().types[..].entranceOffsetX`), and `updateUi` reads `house->notAccept[]`, `schoolQueue`, `pendingMode`, `woodcutterMode` to decide commands (274-465). Order logic that needs sim rules (e.g. mode cycling `% 3`, game_input.cpp:289-299) duplicates sim enum knowledge in the UI glue. (**medium**)
- `GameInput.update` takes `GameSession&` (non-const) just to enqueue and hit-test (`unitAt`) (game_input.hpp:62). It needs a narrow `CommandSink` + `WorldView` rather than the session that also owns renderers. (**medium**)
- `GameSession` (game_session.hpp:32) is sim stepper + scenario script runner + expectation evaluator + terrain/sprite renderer owner + decals/rally-line/tablet drawing + unit hit-test frame state. Its own comment says "knows nothing of the window" but it holds GL renderers (m_terrainRenderer, m_sprites, m_drawList, 7 reusable draw buffers, lines 132-143). This is the "whole world" file: includes render, sim, scenario, ui-free. (**high**)
- `house_panel.cpp` (444): builds UI models directly from `sim::World` (`world.houseEconomy()`, `unitDefinitions()`, `marketRatios()`, lines 56-375). Acceptable as the one glue point, but it is a second reader of sim internals next to game_input; both must change for any new house feature.
- Application holds `m_speed` (application.cpp:713) and `m_verdictTitled`: game speed is match state that belongs with the session/tick loop (`FixedStepLoop`), passed in per frame. (**low**)

## 3. Patterns

- **Long functions**: `GameInput::updateUi` 269 lines (game_input.cpp:223-491); `loadStartupAssets` 59 (307-366); `parseCommandLine` 127 (772-899, repeated `if (arg == ...)` ladder with copy-pasted error building, `hasValue` message repeated 5 times); `runApplication` 82 (901-983); `GameInput::updateBuildClick` ~65 (710-774); `Application::render` 25. (**updateUi high; parseCommandLine medium**)
- **Switch-on-type ladder**: `updateUi` is an `if (click.action == ...)` ladder over `ui::HouseAction` with ~20 arms (278-473). Every new house button means editing this function. Shotgun hotspot. (**high**)
- **Duplicated logic**: Store and Barracks ware arms are identical (327-344 vs 345-361); school and barracks chooser arms are near-copies (400-434 vs 435-467: find index, step, clamp, fillsQueue, set choice, enqueue); woodcutter and delivery cycle arms (286-302) differ by type only; four near-identical `load*Sprites` (211-261); same show-4-pages sequence repeated 4 times (237-240, 260-262, 265-268, 93-96). (**medium**)
- **Presentation state in Input class**: `GameInput` holds ~35 members (game_input.hpp:199-244) mixing camera, selection, 3 page-open flags with models, build-drag state, march state, hover flags, school/barracks pending choice. It is a ui-controller god object; selection/build/stats/ratios are separable state machines already separated only by comments. (**high**)
- **Data in code**: `kStatsPlan` table keyed by house-name strings (game_input.cpp:34-47), icon base 141 (49); contradicts "game data in data files". (**low**)
- **Real problems vs size**: Application class itself (504-716) is well phased and small; its size is not a problem. The 930 lines are mostly misplaced launcher/loader code (lines 60-500 and 720-983 = ~75%). Splitting by line count alone gains little; splitting by responsibility does.
- Shotgun cost: adding a feature that has a button, a sim command and a page touches `game_input.cpp` (ladder), `game_input.hpp` (state), `house_panel.cpp` (model), `ui` (widget). Adding a CLI flag touches `application.hpp`, `parseCommandLine`, `runApplication`.
- No save/load code exists in `src/game` (grep for save/load: 0 matches); not an issue yet but `runApplication` will be the hot edit point when it arrives.

## 4. Target shape and order

Files (all `src/game/src/` unless noted):
- `command_line.cpp/.hpp` (public): `ApplicationOptions`, `parseCommandLine`, `resolveMapPath`; table-driven flags.
- `startup_assets.cpp/.hpp`: load data/rxx into `StartupAssets`; `createWorldSpriteLayer` and renderer creation in `render_setup.cpp`.
- `match_setup.cpp/.hpp`: starting map/scenario, seed, local hand, returns `Match{world, look, colours, scenario}`.
- `application.cpp`: `runApplication` (~40 lines wiring) + `Application` frame loop only.
- `title_stats.hpp` (+ `editStatus` into `debug_status.cpp`).
- `game_session.cpp` split: `GameSession` (tick loop, scenario script, events, enqueue) and `WorldView`/`MatchRenderer` (draw, decals, rally, tablets, unitAt); speed moves into session.
- `house_commands.cpp`: `std::optional<sim::Command> commandForHouseClick(const sim::House&, const HouseClick&, ChoiceState&)`; table-dispatched by `HouseAction`, shared store/barracks/chooser helpers. Pure function = unit-testable without window.
- `selection_state.cpp` (selection + event reaction + validate), `build_controller.cpp` (build mode, drags, plan queue), `stats_pages.cpp` (stats/ratios tabs, `cycleHouse`), `game_input.cpp` (camera, hover, orchestration only).

Order (each step builds and runs the existing scenario suite):
1. Extract `command_line` (pure move, zero behaviour risk, add parser unit tests).
2. Extract `startup_assets`, `match_setup`; `runApplication` shrinks. Move-only.
3. Extract `title_stats`/`editStatus`.
4. `house_commands`: lift `updateUi` house ladder into a pure function with dedupe; keep behaviour, then use scenario tests.
5. Split `GameInput` state: selection, build, stats pages, one at a time.
6. Split `GameSession` rendering from stepping and narrow `GameInput`'s session dependency (command sink + const world view). Last, as it changes interfaces.

Decision for owner: step 6 and the `GameInput` split change architecture/public seams; steps 1-4 are mechanical.
