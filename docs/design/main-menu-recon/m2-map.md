pinned to commit 732ab55

# M2 code map: Shell, screens, kept game data

Line numbers are of main at 732ab55. Excerpts are trimmed to load-bearing lines. Reuse code-map.md (pinned df387d9) for GameInput and PanelUi internals; application.cpp changed.

## 1. application.cpp after M1 (618 lines)

Anonymous-namespace helpers (per-run, stay as free functions): `TitleStats` (70-105), `buildMenuHouses` (109), `editStatus` (124), `createWorldSpriteLayer(const StartupAssets&)` (145), `defaultPlayerColors` (165), `loadMapWithMission`/`loadStartingMap`/`loadStartingScenario` (172-238), `drawMatchSeed` (242), `chooseLocalHand` (252), `makeMapRect` (275). `kInitialWidth/Height` 1024x768 (62-63).

`Application` (279-494). Per-match members versus per-run:

```
483  platform::Window m_window;        // per run
484  ApplicationOptions m_options;     // per run
485  platform::Clock m_clock;          // per run
486  TitleStats m_title;               // per run (lead text per match: setLead; m_verdictTitled per match)
487  GameSession m_session;            // per match
488  std::optional<GameUi> m_ui;       // per run (UiRenderer, fonts) + per match (PanelUi state)
489  MapRect m_map;                    // per match
490  GameInput m_input;                // per match
491  int m_speed = kNormalSpeed;       // per match
493  bool m_verdictTitled = false;     // per match
```

Ctor (281-287) builds `m_map` from `m_ui.has_value()` and `m_input(world.terrainView(), m_map, inputOptions)`. The frame loop `run()` (289-310) has the phases window, input, simulation, status, events, cursor, render:

```
292  while (!m_window.shouldClose()) {
293      phaseWindow(); ... phaseRender();
302      ++frames;
303      m_title.onFrame(m_window, frame.nowNs, m_session.world().tickCount(), editStatus(...));
305      if (m_options.maxFrames && frames >= *m_options.maxFrames) break;
```

Esc handling, 340-345 (runs BEFORE `m_input.update`, so a frame where GameInput closes the build tab or join mode also sees Esc; the guard reads state from before this frame's update):

```
343  if (input.wasPressed(platform::Key::Escape) && !m_input.buildOpen() && !m_input.joining()) {
344      m_window.requestClose();
```

GameInput itself consumes Esc at game_input.cpp:797 (build tab) and :852 (join mode).

`runMenu` (498-520), a separate loop with its own `frames` counter:

```
498  menu::MenuRequest runMenu(platform::Window& window, GameUi& ui, const ApplicationOptions& options) {
499      menu::Menu menu(ui.assets(), ui.texts());
...  pollEvents; request = menu.update(window.input(), size); return on != None; clear; ui.drawMenu(menu, ...); swap;
515      if (options.maxFrames && ++frames >= *options.maxFrames) break;
519  return menu::MenuRequest::Quit;
```

`runApplication` (524-616), in order: `loadStartupAssets` (526), `loadUiAssets` (531), `Window::create` (533) with `setMinimumSize`, `GameUi::create(uiAssets, assets->houses)` (542), then the menu (544-547):

```
544  if (ui && !options.startMatch && runMenu(*created.window, *ui, options) != menu::MenuRequest::StartMatch) return 0;
```

Then the match build (549-615): load scenario or map; `playerColors`; `TerrainRenderer::create` (563-569) MOVES `assets->baseTiles` and `assets->importData.transitions` into `TerrainStyle` (565-566); `createWorldSpriteLayer` + `setTeamColors(withSelectionColors(playerColors))` (574-578); seed (580-584); `ContentScenarioDriver` (586-589); `buildWorld(*start, assets->sim, matchSeed)` (590); `chooseLocalHand` (595); and, at 597-600:

```
597  data::UnitDatFile unitDat = std::move(assets->sim.unitDat);
598  data::WareTable wares = std::move(assets->sim.wares);
599  const auto buildMenu = buildMenuHouses(assets->sim);
600  assets.reset(); // the tileset, the trees and the houses now live on the GPU
601  GameSession session(std::move(*terrainRenderer.renderer), std::move(sprites), options,
                            std::move(world), std::move(look), std::move(unitDat));
```

then `setPlayerColors`, `setScenarioDriver`, `GameInput::Options{localHand, terrainEditor, wares (moved), buildMenu}`, `Application(...)`, `run()`.

Findings:
- `assets.reset()` at 600 is the only place game data dies. For a second match, `sim`, `importData` must stay; the moves of `sim.unitDat`, `sim.wares` (597-598) become copies. The `std::move(importData.transitions)` at 566 and `std::move(baseTiles)` at 565 must become copies or be taken once (renderer creation happens once per run). Without the copy, `loadMapWithMission` (174-175, uses `importData.transitions` and `makeMissionRules`) breaks on the second match. `buildWorld` takes `const SimData&` (world_assembly.hpp:94), so it is fine.
- Quirk: the first match with a map currently reads `importData.transitions` after the move? No: the map is loaded at 554 before the renderer is created at 563, so it works today only because of that order.
- `m_ui` empty (a UI file is missing): today the match runs without the panel and the menu is skipped (544 requires `ui`). The M2 menu needs `GameUi`; keep "no UI: start the match directly, Esc quits".
- Esc fires `requestClose` in a match; the shell should return `Transition::EndMatch` there instead. Careful with the build-tab guard: it uses pre-update state (see above), keep it as it is.
- Nothing in the file is global state; `Application` is local to this TU. Not in any header.

## 2. GameSession and GameUi

game_session.hpp:39-41, game_session.cpp:16-25:

```
GameSession(render::TerrainRenderer terrainRenderer, std::optional<render::WorldSpriteLayer> sprites,
            const ApplicationOptions& options, sim::World world, data::SavedTerrainLook look, data::UnitDatFile unitDat);
: m_smoothUnits(options.smoothUnits), m_world(std::move(world)), m_unitDat(std::move(unitDat)),
  m_terrainRenderer(std::move(terrainRenderer)), m_sprites(std::move(sprites)) {
    m_terrainRenderer.setFieldGrounds(render::fieldGrounds(m_world.fields(), m_world.fieldStages()));
    m_terrainRenderer.setWineSoilTile(render::wineSoilTile(m_world.fieldStages()));
    m_terrainRenderer.setTerrain(m_world.terrainView(), options.mapSeed, std::move(look));
```

Members (115-136): `m_smoothUnits`, `m_loop` (FixedStepLoop), `m_alpha`, `m_world`, `m_driver`, `m_unitDat`, `m_terrainRenderer` (BY VALUE, owned), `m_sprites` (optional WorldSpriteLayer, BY VALUE), scratch vectors (`m_markSprites`, `m_quadTiles`, `m_tabletSprites`, `m_decals`, `m_drawList`, `m_frameSprites`), `m_playerColors`, `m_frameEvents`, `m_fallingTrees`. Header includes terrain_renderer.hpp and world_sprite_layer.hpp.

- `GameSession` owns and therefore destroys both renderers (member destruction; GL objects released in `TerrainRenderer::~TerrainRenderer`, terrain_renderer.hpp:90). Ending a match today would free the GPU tileset. Hence a restart needs them owned by the shell.
- `setTerrain` is called once, in the GameSession ctor (game_session.cpp:24); it is the only caller outside the renderer (terrain_renderer.cpp:407 is the resize fallback in `update`). Header contract (terrain_renderer.hpp:95-98): uploads the whole terrain, `saved` look ignored if it does not fit; `heightsTexture()` valid until the next `setTerrain` (113). `setFieldGrounds` and `setWineSoilTile` must be called first (they apply from the next `setTerrain`): the ctor order already does this, but their state from the previous match persists in the renderer until set again, so the ctor still must set both.
- Unverified: whether `setTerrain` on a renderer that already holds a different-size terrain reallocates its textures cleanly (read terrain_renderer.cpp:375-410 before M2a; the header says size change falls back to `setTerrain` in `update`, which suggests it does).
- `WorldSpriteLayer` has per-match state? `setTeamColors` (application.cpp:577) is per match (player colours of the mission); fall-trees live in GameSession. Check `WorldSpriteLayer` for other per-match state (not read).
- `m_unitDat` is a per-match copy today because of the move out of `sim`; with SimData kept, `GameSession` could take `const UnitDatFile&` (lifetime = shell) or keep a copy (cheap, simplest).

game_ui.hpp:52-94, game_ui.cpp:127-150:

```
class GameUi { UiRenderer m_renderer; UiDrawList m_list; std::unique_ptr<UiFonts> m_fonts;
                PanelUi m_panel /* holds the texts */; m_cursorSprites; m_cursors; m_marchPivots; m_cursorsBuilt; m_shownCursor; }
GameUi::GameUi(...): m_panel(treeAssets(m_renderer.atlas(), assets, houses, *m_fonts), std::move(assets.texts))
const ui::UiAssets& assets() const { return m_panel.tree().assets(); }   // used by the menu
const LocalizedTexts& texts() const { return m_panel.texts(); }
```

Split: per-run UI services = `m_renderer`, `m_list`, `m_fonts`, `LocalizedTexts`, `ui::UiAssets` (atlas, sprite sizes, fonts), cursors (`m_cursors`, `m_marchPivots`, `showCursor`, `buildCursors`), `drawMenu`. Per-match = `PanelUi` widget state (tree, speed indicator, group/house panels), built from the UiAssets + texts, plus `draw(...)` which calls `m_panel.relayout/draw`. Today the menu even reads assets/texts out of `m_panel`, so the services are entangled with the panel. Minimal M2 route: keep `GameUi` as the per-run object and add `resetPanel()` (rebuild `m_panel` from `treeAssets(...)`: needs `UiFiles::gui`/`guiMain`/`houses` sizes kept, or a copy of the `ui::UiAssets` and `LocalizedTexts`); alternative route: new `UiServices` (renderer, fonts, assets, texts, cursors) and `GameUi` as a thin per-match wrapper with the panel. Note: `UiFiles::gui/guiMain` sprites are CPU copies (`treeAssets` only reads sizes from them at ctor; `m_cursorSprites` keeps the 12-ish cursor sprites). A rebuilt panel needs `result.spriteSizes` and `result.atlas`, both stored in `UiAssets` already, so the `ui::UiAssets` can be copied from `m_panel.tree().assets()` (check that it is copyable; its fonts are pointers into `*m_fonts`, which is on the heap and stays alive for the run).

## 3. StartupAssets (startup_assets.hpp:19-39)

```
content::SimData sim; std::vector<data::TerrainBaseTile> baseTiles; content::ImportData importData;
std::vector<std::uint16_t> maskTiles; std::vector<data::RxxSprite> tileset;
std::optional<data::TileOverlayRules> overlays; trees; houses; houseDat; units; gui;
```

- Needed again for match 2 (CPU): `sim` (all of `SimData`, incl. `unitDat`, `wares` that are moved out today, `buildMenu`, `mapElements`, `houseTypes`), `importData` (`transitions` moved out today; `playerColors`; `tileDefinitions`, `objectRules`, `palette`). `options.dataDir` and `options.kamDir` for scenario palette (application.cpp:225).
- Already on GPU after the first match setup: `tileset`, `maskTiles`, `overlays`, `baseTiles` (inside `TerrainRenderer` via `TerrainStyle`; `TerrainRenderer::create` at 563 uploads them), `trees`/`houses`/`units`/`gui` (inside `SpriteRenderer`, 151-152). `houses` is also passed to `GameUi::create` at 542 (UI flags).
- `createWorldSpriteLayer(assets)` (145-162) consumes: `trees`, `houses`, `units`, `gui` (pixels for `SpriteRenderer::create`, plus `spriteGeometry(...)` for the CPU side), `sim.mapElements`, `houseDat`, `sim.houseTypes`, `sim.marketLook`. Geometry stays inside the layer; after creation the four sprite arrays are free.
- So: keep `sim` + `importData` (+ `houseDat` is a copy of `sim.houseDat`, a duplicate and can go), free `tileset, maskTiles, overlays, baseTiles, trees, houses, units, gui` right after the renderers are created ("CPU copies freed after upload"). This is a trivial change: a `struct GameData { SimData sim; ImportData importData; }` or simply `std::move` the two out of `StartupAssets`.
- The TerrainRenderer is built with the style of the transitions at startup. If `importData.transitions` is copied rather than moved, both live (size small: terrain_transitions.json; check `TerrainTransitions` size if worried).

## 4. `--frames N`

`ApplicationOptions::maxFrames` (application.hpp:26, parsed at command_line.cpp:135). Two counters, each local: `runMenu` line 500/515 (menu frames, returns Quit) and `Application::run` line 291/302/305 (match frames, `break` then `return 0`). `--map/--scenario/...` set `startMatch=true` (command_line.cpp:150,163,177,186), so with them the menu is skipped and only the match counter runs. Today, `--frames 5` with the menu returns after 5 menu frames; a match after the menu then also gets a fresh counter (never reached via the menu path with `--frames` because the menu returns Quit first).
Proposal: one `frames` counter in the Shell loop, incremented once per presented frame whichever screen runs, `break` at `>= maxFrames`; it ends the run in either screen. Smoke runs (`--frames N`) stay one-run bounds. Decide: do the menu frames count (recommended: yes, simplest, a total).

## 5. Tests

`tests/game` constructs only `GameInput` (tests/game/game_input_test.cpp:63,86,105, with a private include path, tests/CMakeLists.txt:220). No test constructs `Application`, `GameSession`, `GameUi`, `StartupAssets` or calls `runApplication` (grep over tests: only game_input_test). M2 breaks no test unless it changes the `GameInput` ctor `(TerrainView, MapRect, Options)`. Any test for `Transition`/`Shell` would be new. `Options` (wares, buildMenu moved in at 609-612) stays as is, so it keeps compiling.

## 6. Sizes and proposed split

Lines: application.cpp 618, game_session.cpp 323, game_ui.cpp 220 (game_input.cpp 995, panel_ui.cpp 212). Whole of M2 touches application.cpp heavily (about 300 lines of it moves into new files) plus the sprite/renderer ownership change in GameSession and a panel reset in GameUi; one slice is too large, so three.

Ownership proposal:
- Shell (per run): `platform::Window`, `platform::Clock`, `ApplicationOptions`, `TitleStats`, `StartupAssets` reduced to `GameData{sim, importData}`, `GameUi` (renderer, fonts, texts, cursors), `TerrainRenderer`, `std::optional<WorldSpriteLayer>`, the frame counter, the pending `Transition`.
- MenuScreen (always): `kr::menu::Menu` + page state; `frame(Shell&, FrameContext) -> Transition`.
- MatchScreen (optional): `GameSession`, `GameInput`, `MapRect`, `m_speed`, `m_verdictTitled`, panel state; lends the shell's renderers (pointers or references, never destroys them).
- `GameSession` takes `render::TerrainRenderer&` and `render::WorldSpriteLayer*` (not owning); its ctor keeps `setFieldGrounds`, `setWineSoilTile`, `setTerrain`; `WorldSpriteLayer::setTeamColors` per match.
- `Transition` in a new `transition.hpp` in `src/game/src/` (a `std::variant` or struct): `StartMission`, `LoadSave`, `EndMatch{result}`, `Quit`, `ShowError{text}`; applied between frames by `Shell::apply`.

Slices (each playable):
- M2a: keep game data and make renderers reusable. Files: startup_assets.hpp/.cpp (split `GameData`, free GPU-uploaded arrays), game_session.hpp/.cpp (borrowed renderers), application.cpp (copies instead of moves, no `assets.reset()`, no behaviour change: still one match). Est. about 120-180 new/changed lines. Playable: yes, same behaviour.
- M2b: Shell and match restart path without menu UI change. New `shell.hpp/.cpp` (window, services, GameData, renderers, `buildMatch(options, request) -> MatchScreen or error`, `apply(Transition)`), new `match_screen.hpp/.cpp` (today's `Application` phases moved verbatim, returns `Transition` instead of `requestClose`/`break`), `transition.hpp`; application.cpp shrinks to `runApplication`: create shell, run loop. Menu still the M1 `runMenu`, but Single Player now loops: menu, match, Esc ends the match, back to the menu, start again. Est. about 300 new lines (mostly moved). Needs `GameUi::resetPanel` or the panel split (add to this slice: about 40 lines in game_ui.cpp/hpp).
- M2c: `menu_screen.hpp/.cpp` (wrap `Menu`, page state kept across matches), single frame counter for `--frames`, `ShowError{text}` shown in the menu instead of `return 1` for a failed load of the second match, `EndMatch{result}` stub, removal of `runMenu`. Est. about 150-200 lines.

If the implementer prefers fewer slices, M2b+M2c fit in 3-4 files each but are near the 300-line limit; keep three.

## Blockers and open decisions

- No blockers found.
- Decide: panel reset approach (`GameUi::resetPanel` versus an `UiServices` split). Recommendation: `resetPanel` (smaller, `GameUi` keeps the entangled menu access through `m_panel`); verify `ui::UiAssets` and `LocalizedTexts` are copyable.
- Decide: a failed second-match load returns to the menu with `ShowError` (recommendation) versus `return 1` as today.
- Decide: the `--frames` total across screens (recommended).
- Behaviour change to be confirmed by the owner (visible): Esc in a match now goes to the menu, not closing the game, as the brief says; without a UI (m_ui empty) there is no menu, so Esc should keep closing.
- To verify before M2a: `TerrainRenderer::setTerrain` with a different map size (terrain_renderer.cpp:375-410), and per-match state inside `WorldSpriteLayer` (anything besides team colours and the falling-tree list).
