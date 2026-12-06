# B-057 mapping: loading screen at startup

Written by a mapping pass; read-only on code. Sizes are estimates (no file sizes of the .rxx files could be read).

## 1. Decision and backlog wording

- `docs/status.md:52`: "B-057 | UI | Ekran ladowania przy starcie (zaakceptowany w sesji 138): najpierw wpis w deviations.md; okno przed parsowaniem, parsowanie w watku, upload na GPU porcjami z pompowaniem zdarzen | ? | | | |" (size column empty).
- No session-138 note beyond the row; only `docs/design/deviations.md:59` mentions session 138 (#64, other topic). Verified by Grep over docs/.

## 2. What Remake r16397 shows at startup (Observable)

- A separate OS dialog form, not part of the game UI: `src/KM_Main.pas:265-266` `fFormLoading.Label5.Caption := GAME_VERSION; fFormLoading.Show; //This is our splash screen`, hidden at `KM_Main.pas:345` after init (`fFormLoading.Hide`).
- Content (`src/forms/KM_FormLoading.dfm`): 329x187 dialog, `bsDialog`, `fsStayOnTop`, `poScreenCenter`; embedded 60x60 bitmap icon (`Image1`, line 24-155, inside the form resource, not a game asset), bold "KaM Remake", version, credits (Krom, Alex, Lewin, Rey), `Label1` "Loading ...", `Bar1` TProgressBar Max=8 Step=1 (lines 224-234). `LoadingStep`/`LoadingText` (`KM_FormLoading.pas:24-25,46,54`) are passed into `TKMResource.Create` (`KM_GameApp.pas:213`, `KM_Main.pas:683-684`) so the bar steps while resources load.
- The in-game loading page (`src/gui/pages_menu/KM_GUIMenuLoading.pas:36-41`) is only used for new locale / starting a game: label `TX_MENU_LOADING` (fntOutline, centred, y = h/2-20) and a grey status label below (fntGrey, h/2+10). Not shown at startup.
- Our existing loading page matches it: `src/menu/src/menu.cpp:46-48` title TX 314 at the window centre, tiled GUIMain background (`menu.cpp:42-44`, background #17 per `docs/design/main-menu.md:13`); `docs/design/main-menu.md:55`.
- Conclusion: Remake does show a startup splash, but as a native dialog with an icon and a progress bar, in front of a still-hidden main window. Ours would be drawn in the game window with the menu's loading page (existing sprites only). That is a visible difference in form (no dialog, no credits, no bar unless added), so a deviations.md entry is justified, worded as "ekran w oknie gry zamiast okna dialogowego". Discrepancy with the row: the row implies "if Remake shows none"; it does show one.

## 3. Our startup path (verbatim)

`src/app/src/main.cpp:9-24`: parseCommandLine, set install dirs, `return kr::game::runApplication(commandLine.options);`

`src/game/src/application.cpp:101-168` (order, abridged to the calls):
```
101 int runApplication(const ApplicationOptions& options) {
103     auto assets = loadStartupAssets(options, error);          // blocking CPU: sim data, import data, Tileset/Trees_a/Houses_a/Units_a/GUI_a .rxx, minimap colours
109     settings = data::readSettings(...)                        // only if shouldPersistSettings
121     auto uiAssets = loadUiAssets(resolveKamDir(options), options.dataDir, language, settings.display.loadFullFonts);  // GUI_a.rxx, GUIMain.rxx, language/fonts
124     loadCampaignImages(options.campaignsDir, *uiAssets);      // campaign images.rxx
126     auto created = platform::Window::create(w, h, std::string(core::engineName()));   // window only here, hidden
132     created.window->setMinimumSize(kMinWidth, kMinHeight);
133     created.window->applyPlacement({...}, settings.display.windowPositioned);
140         ui = GameUi::create(std::move(*uiAssets), assets->houses);        // UiRenderer::create: pack atlas + GL upload
142     auto terrainRenderer = render::TerrainRenderer::create(assets->tileset, ...);   // pack + upload
153     auto sprites = createWorldSpriteLayer(*assets);           // SpriteRenderer::create(4 archives)
155-162 assets->tileset = {}; ... = {};                          // CPU copies freed
164     const auto music = startMusic(options, settings.audio);   // scans Music dir, Audio::create (miniaudio device)
166     Shell shell(options, settings, music.get(), std::move(*created.window), std::move(*assets), std::move(ui), std::move(terrainRenderer.renderer), std::move(sprites));
168     return shell.run();
```
`src/game/src/shell.cpp:197-205` `Shell::run`: `applyDisplay(...)`; `m_window.show();` `setModalFrameHandler(...)`; `runLoop()`. So the window is first shown after all parsing and uploading (the window stays hidden the whole startup).

`src/platform/src/window.cpp:484` "Hidden until the caller has placed it (Window::show), so a saved placement never flashes."; `:492` `glfwMakeContextCurrent(impl->handle)` on the creating thread; `:496` `glfwSwapInterval(1)`; `:516-522` `Window::pollEvents` (`input.beginFrame()`, `glfwPollEvents()` unless in modal frame, `applyConfinement()`).

`src/platform/include/kr/platform/window.hpp:55-56`: "create at most one Window at a time, and use it only from the thread that created it." `:67`, `:86` `pollEvents`, `swapBuffers`; `:91` `show()`.

Menu frame (what the loading page draw looks like): `src/game/src/shell.cpp:494` `m_menu->showLoading(m_ui->texts().text(316));` and `:503-509` `glViewport`, `glClearColor(0,0,0,1)`, `glClear`, `m_ui->drawMenu(*m_menu, {w,h})`, `m_window.swapBuffers()`. Page ctor `src/menu/src/menu.cpp:42-48` (title only).

`src/game/src/startup_assets.cpp:127-197` `loadStartupAssets`: pure functions over file paths and `options` returning `StartupAssets` (`startup_assets.hpp:23-50`); failure -> `std::nullopt` + `error`; warnings go to `stderr` (`fprintf`) from the loaders.
`src/game/src/game_ui.cpp:45-75` `loadUiAssets` (reads GUI_a.rxx, GUIMain.rxx, `loadUiLanguage`), `:77-` `loadCampaignImages`; `:202-209` `GameUi::create` -> `render::UiRenderer::create(...)` (`ui_renderer.cpp:428-456`: `packSprites`, `glGetIntegerv`, `linkProgram`, texture upload). `terrain_renderer.cpp:302-330`, `sprite_renderer.cpp:406-430` likewise: pack on CPU, then GL calls in one monolithic `create`.

## 4. Thread safety (findings)

- Verified: no `static`/`thread_local`/`std::mutex` state in `src/data` and `src/content` .cpp files (Grep, no matches); no use of `std::thread`/`async` anywhere in `src` (Grep) other than audio internals not listed. So `readRxx`, `content::load*`, `loadUiLanguage` look reentrant. Not verified: `loadUiLanguage` / font code internals, `data::readRxx` internals, `stderr` writes (interleaving only).
- Everything touching GL must stay on the main thread (only one context, current on it: `window.cpp:492`; Window is single-thread by contract). Splitting is therefore: worker = file parsing + CPU packing; main = GL create + event pump.
- CPU packing (`packSprites`, `packFlat`, `buildTileAtlas`) is mixed with GL in each `create`; the worker can only run it after those functions are split into `pack()` (pure) and `upload()` (GL). That is the render API change behind "upload in chunks".
- Not verified: how long each phase takes (no timing in repo). Needed before choosing chunk size: measure `loadStartupAssets`, `loadUiAssets`, the three `create` calls.

## 5. What the loading screen draws (existing sprites only)

- Match the menu's loading page and Remake's `KM_GUIMenuLoading`: tiled GUIMain #17 background, frame #18 (`main-menu.md:13`), centred title TX 314 (fntOutline), plus a status line below (fntGrey) as in Remake `KM_GUIMenuLoading.pas:40`. The splash's icon/credits are not copied (embedded bitmap, not an existing asset; credits not needed).
- Progress: Remake has a bar (8 steps). No bar sprite is known in the existing assets; the status line ("Loading ... definitions") fits without new graphics. Owner question Q1.
- Bootstrapping constraint: the page needs GUIMain.rxx, a font and texts (via `loadUiAssets`), i.e. a first load before anything can be drawn. Until then the window shows a plain dark clear (glClear), no text. Order: create+place+show window, clear and swap; worker loads UI assets (small subset: GUIMain, fonts, language) first, main thread builds `UiRenderer` and the page, then the rest of the assets load behind it.

## 6. Proposed design

1. `runApplication`: read settings (cheap, needs only the path) before the window; `Window::create` + `setMinimumSize` + `applyPlacement` + `show()` first; draw one cleared frame. Moves `show()` out of `Shell::run` (`shell.cpp:199`) or makes it idempotent; `applyDisplay` (`shell.cpp:198`) stays in `Shell::run`, re-checking that borderless/placement does not flash.
2. A `StartupLoader` (game module, `std::jthread`) runs UI-asset loading first, then `loadStartupAssets`, then `loadCampaignImages`, publishing progress via an atomic step index plus a mutex-guarded status string; result via `std::future`/join. Errors keep the current stderr and exit code 1 (the window is closed then; error text on screen is optional).
3. Main thread loop while the worker runs: `window.pollEvents()`; honour `shouldClose()` (request stop via `std::stop_token`, join, exit 0); draw the loading page with the status line; `swapBuffers()` (vsync paces it). Needed also so Windows does not flag the window as not responding. The modal-frame handler (`window.hpp:69-73`) is optional for this phase.
4. After the join, GPU upload in chunks (B-057b): split `UiRenderer::create`, `TerrainRenderer::create`, `SpriteRenderer::create` into a pure pack step and an upload that can be advanced a step at a time (e.g. per atlas page / per texture); between steps the main loop pumps events and redraws the page. Order: UI first (already needed to draw), terrain, world sprites. Atlas layouts must stay deterministic (they are, pure functions of the sprites).
5. `startMusic` (`application.cpp:67-97`) stays after the load, or moves into a worker step (device open may be slow; not measured). Silent runs (`--frames`, `--scenario`, `shouldPersistSettings` false) skip the screen: no extra frame, so `--frames N` counts and the smoke tests stay unchanged (Recommend; Q2).
6. Not in the simulation: no determinism hazard (nothing touches `sim`); the loader writes no state read by the sim.
7. Tests: none by default (visual); a `--frames` smoke run covers regressions of start; optionally a unit test of the progress/stop handshake if kept in a pure class.

## 7. deviations.md entry (proposed; section "Interfejs i menu", after #69; number #70 is free: Grep found no #70 or higher)

```
<a id="d70"></a>
- **#70 Ekran ładowania przy starcie:** w oknie gry (strona ładowania menu: tło, ramka, napis „Wczytywanie”, linia stanu) zamiast osobnego okna dialogowego Remake'a z ikoną, napisami autorów i paskiem postępu; okno otwiera się przed wczytaniem plików, które idzie w tle, a wysyłanie grafik na GPU odbywa się porcjami z obsługą zdarzeń okna (przyjęte w sesji 138).
```
(Lead with the deviation text; edit the progress-bar wording if the owner picks Q1 differently. Also update the intro count of "numerów 29 i 30 nie ma" only if needed: no change.)

## 8. Size and split

| Slice | Content | Read / write (estimate, k tokens) |
|---|---|---|
| B-057 whole | all of the above | ~110 / ~55: over one ~100k agent |
| B-057a | deviations #70, window-first + `StartupLoader` worker + loading page with status line + event pump; UI assets loaded first | ~55 / ~25 |
| B-057b | split `UiRenderer`/`TerrainRenderer`/`SpriteRenderer` create into pack + stepwise upload; chunked pump | ~60 / ~30 |

B-057a is already visible in game and stands on its own; B-057b depends on a timing measurement (add a stderr timing of the phases in B-057a, so B-057b is sized from facts).

## 9. Open questions for the owner

- Q1 Progress indication: status line only (existing fonts and sprites) vs a bar. Recommend the status line, no new graphics (CLAUDE.md Never).
- Q2 Silent runs (`--frames`, `--scenario`) get no loading screen. Recommend yes (keeps smoke runs and CI the same).
- Q3 Error at startup (missing install): keep stderr + exit 1 (as now) vs show the Error page of the menu. Recommend keep as now in B-057a.
