pinned to commit df387d9

# Code map for the main menu and screen state machine

Verbatim excerpts (trimmed to the load-bearing lines). Paths relative to the repo root.

## 1. Startup, loop, shutdown (src/game/src/application.cpp)

Everything is one free function plus an anonymous-namespace `Application` class that owns the window, one
`GameSession`, optional `GameUi`, one `GameInput`. No screen states. `runApplication` (497-583):

```
497  int runApplication(const ApplicationOptions& options) {
499      auto assets = loadStartupAssets(options, error);          // sim data, import data, tileset, trees, houses, units, GUI.rxx
507      if (!options.scenarioPath.empty()) { scenario = loadStartingScenario(options, *assets, error); }
509      else { start = loadStartingMap(options, *assets, error); } // --map file, or generated terrain when mapPath empty
519      auto uiAssets = loadUiAssets(resolveKamDir(options), options.language);   // GUI_a.rxx, locales, texts, 5 fonts
520      auto created = platform::Window::create(kInitialWidth, kInitialHeight, ...);
526      auto terrainRenderer = render::TerrainRenderer::create(assets->tileset, TerrainStyle(...), TerrainTileInputs{...});
537      auto sprites = createWorldSpriteLayer(*assets);             // trees/houses/units/gui in one SpriteRenderer
543      ui = GameUi::create(std::move(*uiAssets), assets->houses);
547      const std::uint64_t matchSeed = scenario ? scenario->seed : (options.matchSeed ? *options.matchSeed : drawMatchSeed());
557      sim::World world = scenario ? std::move(scenario->world) : buildWorld(*start, assets->sim, matchSeed);
562      const std::uint8_t localHand = chooseLocalHand(world, requestedHand);
564      data::UnitDatFile unitDat = std::move(assets->sim.unitDat);
565      data::WareTable wares = std::move(assets->sim.wares);
566      const auto buildMenu = buildMenuHouses(assets->sim);
567      assets.reset(); // the tileset, the trees and the houses now live on the GPU
568      GameSession session(std::move(*terrainRenderer.renderer), std::move(sprites), options, std::move(world), std::move(look), std::move(unitDat));
570      session.setPlayerColors(playerColors);
580      Application application(std::move(*created.window), options, std::move(session), std::move(ui), inputOptions, description);
582      return application.run();
```

Consequence: `assets` (the CPU copy of SimData, ImportData, sprite arrays) is destroyed at line 567, before the loop.
A second mission (menu -> map list -> start) needs SimData/ImportData again (they are not kept) and a new `World`.
Window, `UiRenderer` and `GameUi` are created once and can persist; `TerrainRenderer` and `WorldSpriteLayer` are
moved into `GameSession`. `TerrainRenderer::setTerrain(view, seed, look)` (terrain_renderer.hpp:97) exists, so the
renderer is reusable for another map without recreation (`GameSession` ctor calls it, game_session.cpp:16-25).

Main loop (`Application::run`, 288-309): fixed phase order, all hard-wired to the match.

```
291  while (!m_window.shouldClose()) {
292      phaseWindow();                    // pollEvents, updateLayout
293      const FrameContext frame = beginFrame(previousNs);
294      phaseInput(frame);                // Esc => m_window.requestClose() unless build tab/join mode open (342-344); GameInput::update; F5-F8 speed
295      phaseSimulation(frame);           // m_session.advance(elapsedNs, m_speed, queueEdit)
296      phaseStatus(frame); phaseEvents(); phaseCursor(frame);
299      phaseRender();                    // m_session.draw(...) then m_ui->draw(...), swapBuffers
```

Shutdown: loop ends (`shouldClose` or `--frames N`), `run()` returns 0, destructors run. Esc closes the whole app today
(340-344): the first thing a screen machine changes.

Layout constants: `kInitialWidth = 1280`, `kInitialHeight = 720` (61-62); window title is rewritten every second by
`TitleStats` (69-104). `m_map` (map view rect) and the 224 px panel come from `makeMapRect` (274-276).

### What turns .map/.dat into a World today

Two layers, both outside `game` except the glue:

- module `content` (src/content): `loadMapFile(mapPath, transitions, rules, missionNote)` reads the .map and the .dat of
  the same name and returns `OriginalMapResult{map, error, mission stats}`; `buildWorld(OriginalMap&, SimData, matchSeed)`
  creates the `sim::World` (world_assembly.hpp:94). Scenario JSON: `content::loadScenario` (scenario.hpp:64).
- module `game`, application.cpp: `loadMapWithMission` (171-175), `loadStartingMap` (179-217, includes the stderr
  mission stats and the fallback "map starts without its mission" + default colours), `loadStartingScenario` (221-237),
  `defaultPlayerColors` (164-169), `chooseLocalHand` (251-270), `drawMatchSeed` (241-245), `buildMenuHouses` (108-120).
  This glue is the natural body of a `WorldBuilder`; it needs `StartupAssets::sim` and `::importData`.

```
src/content/include/kr/content/world_assembly.hpp
 35  struct SimData { terrainKinds, deposits, mapElements, houseTypes, buildMenu, houseDat, unitDat, wares, marketRatios,
                      marketLook, wareDistribution, workPlans, houseEconomy, unitDefinitions, treeRules, fieldStages };
 69  struct ImportData { transitions, tileDefinitions, objectRules, playerColors, palette };
 89  [[nodiscard]] MissionTerrainRules makeMissionRules(const SimData& sim, const ImportData& importData);
 94  [[nodiscard]] sim::World buildWorld(OriginalMap& map, const SimData& data, std::uint64_t matchSeed, PopulatedIds* ids = nullptr);
src/content/include/kr/content/original_map.hpp
234  [[nodiscard]] OriginalMapResult loadMapFile(const std::filesystem::path& mapPath, const data::TerrainTransitions& transitions,
                                                const MissionTerrainRules* rules, std::string& missionNote);
```

### Command line and options (src/game/include/kr/game/application.hpp)

Flags: `--frames N`, `--seed N`, `--map-seed N`, `--map-size N|WxH`, `--map <file|dir>`, `--scenario <file.json>`,
`--kam-dir`, `--smooth-units`, `--lang <code>` (default "pol"), `--hand N`, `--terrain-editor` (75-78). Fields 24-65;
`dataDir = "data"` (next to the exe; app sets it). No flag selects a save. With neither `--map` nor `--scenario`, a
generated 128x128 world starts (application.cpp:181-193). `resolveMapPath(dir)` (command_line.cpp ~70-119) is the only
directory listing in `src`: it picks `<dir>/<dirname>.map`; there is no map-list scan, no map metadata (name, players).

### Startup data (src/game/src/startup_assets.hpp:19-39)

```
struct StartupAssets { content::SimData sim; std::vector<data::TerrainBaseTile> baseTiles; content::ImportData importData;
  std::vector<std::uint16_t> maskTiles; std::vector<data::RxxSprite> tileset; std::optional<data::TileOverlayRules> overlays;
  std::vector<data::RxxSprite> trees; houses; data::HouseDatFile houseDat; units; gui; };
```
Read straight from the Remake installation (`kamDir/data/Sprites/*.rxx`), the temporary shortcut of ADR-0003 point 7
(startup_assets.cpp:144-147, comment "until the asset importer exists"). `GUI_a.rxx` is read separately in
`loadUiAssets` (game_ui.cpp:45-46), so GUI is read twice (`assets.gui` from `GUI.rxx`, `UiFiles::gui` from `GUI_a.rxx`).

## 2. GameSession, GameUi, GameInput

`GameSession` (game_session.hpp:32-137) is "one running match" but also owns GL renderers:

```
115  bool m_smoothUnits; FixedStepLoop m_loop; float m_alpha; sim::World m_world;
122  std::unique_ptr<ContentScenarioDriver> m_driver;   // scenario script, optional
124  data::UnitDatFile m_unitDat;
125  render::TerrainRenderer m_terrainRenderer;           // GL
126  std::optional<render::WorldSpriteLayer> m_sprites;   // GL
127-136 scratch vectors, m_playerColors, m_frameEvents, m_fallingTrees
```
Ctor (39-41): `(TerrainRenderer, optional<WorldSpriteLayer>, const ApplicationOptions&, World, SavedTerrainLook, UnitDatFile)`.
Per mission: `m_world`, `m_loop`, `m_driver`, `m_playerColors`, `m_fallingTrees`, the look (consumed by `setTerrain`),
`m_unitDat` (same data every mission). Could be shared across missions: the two renderers (needs `setTerrain` per mission),
`m_unitDat`, the UI atlas, fonts, the cursors. Separating stepping from drawing is not done (game-map.md "pressure points").

`GameUi` (game_ui.hpp:50-87): owns `UiRenderer`, `UiDrawList`, fonts (heap), `PanelUi m_panel` (the in-game side panel
tree, 224 px) and the system cursors built from GUI sprites. `draw(Viewport, march)` clears the list, relayouts, draws the
panel, then draws the march image; there is no way to draw anything else with it. A menu screen would need its own
`UiTree` over the same `UiRenderer`/fonts/atlas. `UiFiles` (36-43) = `gui`, `fonts`, `texts`, `language`, `atlasSet`.

`GameInput` (game_input.hpp:34-262) takes `GameSession&` in `update` (62-64) and is built from the world's terrain, the
map rect and `Options{localHand, terrainEditor, wares, buildMenu}` (46-57); it keeps selection, build tab, camera, march.
It is per mission (it holds `TerrainView`-derived camera limits) and is constructed in the `Application` ctor
(application.cpp:280-286), so a new mission means constructing a new `GameInput`.

### Save and load today

- `sim::saveWorld(const World&) -> std::vector<std::byte>` and `sim::loadWorld(bytes, World&) -> core::ReadError`
  (src/sim/include/kr/sim/world_save.hpp:24,30). Magic "KRWS", `kWorldSaveVersion = 75`, no migration (UnsupportedVersion
  for any other), bytes after the world are `InvalidValue`, a failed load leaves the world unchanged.
- `loadWorld` loads into an existing `World`, "keeping its definitions" (house types, unit definitions, passability,
  tree rules, house economy, field stages, wares): the caller must first build a world from the same data, so a load
  needs a `World` with the right size/definitions first (the file holds no map path or name; inference from the header
  comment, I did not read world_save.cpp's visit).
- Not saved (inference from the comments): `SavedTerrainLook`, player colours, local hand, scenario schedule
  (scenario.hpp:79-85: "The schedule is scenario data, not world state, so it is not saved"; game_session.hpp:134-136
  falling trees "not saved").
- `grep saveWorld|loadWorld` finds callers only in tests/ (tests/content/scenario_support.hpp:79-84 etc.); nothing in
  `src/game` or `src/app` calls them: no file path, no UI trigger, no save list, no autosave.
- The m_pending issue:

```
src/sim/include/kr/sim/world.hpp
123  // Whether commands wait for the next tick(); saveWorld() needs none.
124  [[nodiscard]] bool hasPendingCommands() const noexcept { return !m_pending.empty(); }
1337 std::vector<IssuedCommand> m_pending;
src/sim/include/kr/sim/world_save.hpp
22   // Precondition: no queued commands (World::hasPendingCommands() false). The queue is not saved, so a
23   // caller ticks first or waits; debug builds assert it.
src/sim/src/world.cpp
800  void World::enqueue(const Command& command) { m_pending.push_back({.hand = kNoHand, .command = command}); }
804  void World::enqueue(std::uint8_t hand, const Command& command) { m_pending.push_back({.hand = hand, .command = command}); }
937-949 stable_sort(m_pending by hand); run each; m_pending.clear();
```
`GameInput` enqueues player orders at once (`GameSession::enqueue` game_session.hpp:57), they run at the end of the next
tick. A save from the UI must therefore wait for a frame in which `hasPendingCommands()` is false, or tick first
(the release assert fires only in debug; in release the queued command would be silently lost). The queue is also part of
what a replay or save would need if commands are accepted between ticks.

## 3. Widget toolkit (src/ui) and drawing

Controls today (src/ui/include/kr/ui/widgets.hpp:74-84):

```
enum class ControlKind : std::uint8_t { Panel, Image, Button, Bevel, Label, PercentBar, ImageStack, Frame, TrackBar };
```
Builders (188-200): `addPanel`, `addImage`, `addButton` (icon), `addFlatButton`, `addBevel`, `addFrame`, `addLabel(box,
text, FontId, parent, TextAlign)`, `addPercentBar`, `addTrackBar(box, maxValue, parent)`, `addImageStack`. `Control`
(96-150): `box`, `parent`, `visible`, `enabled`, `down`, `hint`, `sprite/sprite2`, `anchors`, `tileX/tileY`, `lightness`,
`text` + `font` + `align` + `wrap` + `middle` + `textColor`, bevel alphas, `percent`, `value/maxValue`.
Update model (215): `UiUpdate update(const platform::Input&)` -> `{captured, clicks[], changes[]}`; a click is a release over
the control the press began on (left or right). `draw(UiDrawList&, windowHeight)` (219). Hint bar at fixed x = 259 (176).
Fonts (40): `Outline, Grey, Metal, Game, Mini`, `UiFont{FntxFont*, atlasSet, firstPage, mode}`. Text: `layoutText`,
`measureText`, '|' newline, "[$BBGGRR]" colours, left/center/right, wrap (text_layout.hpp:16-79). Pages: `addPage`,
`placePage`, `showPage`, `gridBox` (panel_kit.hpp:15-47).

Render API used: `render::UiRenderer::create(gui, houses, pageSize)`, `.atlas()`, `.setFontPages(...)`,
`.draw(const UiDrawList&, Viewport)` (ui_renderer.hpp:35-54); `UiAtlasMap::gui(n)` is GUI.rxx sprite n (1-based) ->
slot n-1, plus 5 flag slots from Houses_a.rxx (ui_atlas.hpp:13-34). `UiRenderer::create` takes only `gui` and
`houses`: the atlas has no slot for another archive (GUIMain.rxx) and the controls' `sprite` is a slot id into that
single atlas.

Exists: panel, image (stretch/tile/centre), button (icon or caption), flat button, bevel, label (wrap, align), percent bar,
track bar (mouse + wheel), image stack, frame outline, hover/press/click events, hint bar, hidden pages.

Missing for a menu (no occurrence in src/ui):
- list box with columns, scroll bar, selectable rows (map list, save list); no scrolling/clipping control beyond
  `UiDrawList` scissor use inside draws.
- checkbox, radio, drop-down, edit box (text input).
- keyboard focus and navigation: the tree reads only the mouse; keys are read by `PanelUi`/`GameInput` directly.
- text input: platform has `Key` edges and scroll but no GLFW char callback (window.cpp:226-274 registers key, mouse
  button, cursor pos/enter, window pos/size/maximize/iconify/scale, focus, scroll only), so no typed characters, no
  clipboard; an edit box (save name) needs a char event in `platform::Input`.
- button caption style of the menu skin (Remake uses GUIMain #9 as the button background, gui-widgets.md:20,216), centred
  layout for 1024x768 (gui-widgets.md:201), modal/overlay, dimmed background, window-size independence (widgets anchor
  in pixels; `relayout(windowHeight)` is panel-specific).
- sound on click (audio module not started).

## 4. Assets: menu sprites

- The asset importer does not exist yet. `tools/` has code_metrics, heat_map, analyze_transcripts, market_ratios only
  (tools/README.md:7-13); ADR-0003 plans `tools/asset_import` (docs/decisions/0003-asset-pipeline.md:27) and says the game
  reads the Remake files at runtime until then (line 40). `assets_src/` holds our own data (JSON etc.), no sprites.
- `GUIMain` appears in no file under `src/`, `tools/`, `assets_src/`, `cmake/` (grep -i GUIMain|guimain). The runtime loads
  `Trees_a.rxx`, `Houses_a.rxx`, units, `GUI.rxx`, `GUI_a.rxx`, `Tileset.rxx`, only (startup_assets.cpp, game_ui.cpp:45).
  `data::readRxx(path, RxxLayout::Standard)` (rxx_file.hpp:109) would read GUIMain.rxx, but GUIMain has no team-colour masks
  and uses a per-sprite palette table `RX_GUIMAIN_PAL[1..40]` (docs/research/kam-remake/data-formats.md:54,68) and always
  RGBA8 (line 128); whether `parseRxx` handles it was not verified.
- Research already on it: docs/research/kam-remake/asset-inventory.md:15,29,87 (GUIMain.rxx, `RX#` 5), gui-widgets.md:20,
  201, 213-216 (menu uses GUIMain; button background GUIMain #9; menu laid out for 1024x768, panel centred, height
  clipped to min(window, 768); GL_NEAREST). HD variants (`guimainh`) are in asset-inventory.md:97, unverified.
- docs/architecture/game-map.md:40-49 (proposal) puts screens in `game` and notes screens need map and save listing from
  `content`/`data`, and a save safe point.
- docs/backlog.md:170 says to take the shell split up before the first phase 5 screen.

## 5. Staleness check of the older docs

- game-map.md "application.cpp and GameSession" pressure point (129-133) still holds: runApplication hard-wires one map or
  scenario, one hand, one session. Its "17 kinds" of WorldEvent and "fingerprint (version 72)" are stale: save version is 75.
- I did not re-read game-shell.md (section titles only); the facts above come from code, not from it.
