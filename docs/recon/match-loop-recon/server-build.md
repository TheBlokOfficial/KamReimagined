# Recon: headless server build from our modules

Pinned to commit `de63449b` (main tip, 2026-12-10). Never updated. Question: can a headless server executable be built
from the existing modules, and what would it take. Facts cite `path:line`; inferences are marked.

## 1. Module graph

Allowed edges: `docs/architecture/overview.md:42-55` (DEPS table). Declared edges: `src/*/CMakeLists.txt`, line 1-2 of each.

| Module | Declared DEPS | Source |
|---|---|---|
| core | none | `src/core/CMakeLists.txt:1` |
| data | core (+ zlib, yyjson, PRIVATE) | `src/data/CMakeLists.txt:2`, `:55` |
| sim | core, data | `src/sim/CMakeLists.txt:2` |
| ai | core, data, sim | `src/ai/CMakeLists.txt:2` |
| content | core, data, sim, ai | `src/content/CMakeLists.txt:2` |
| platform | core (+ glad PUBLIC, glfw PRIVATE) | `src/platform/CMakeLists.txt:2`, `:13-15` |
| render | core, platform, data, sim | `src/render/CMakeLists.txt:2` |
| ui | core, platform, data, render | `src/ui/CMakeLists.txt:2` |
| audio | core (+ miniaudio PRIVATE) | `src/audio/CMakeLists.txt:2`, `:7` |
| menu | core, platform, data, render, ui, content | `src/menu/CMakeLists.txt:2` |
| game | core, platform, data, sim, content, render, ui, menu, audio, ai | `src/game/CMakeLists.txt:2` |
| app (`kam_reimagined`) | links kr::game, kr::platform | `src/app/CMakeLists.txt:1-2` |

- `kr_add_module` links every DEPS entry PUBLIC (`cmake/KrModule.cmake:31-33`), so a target linking `kr::content` gets
  exactly the closure core, data, sim, ai, content (plus zlib and yyjson through data). Verified by the DEPS lists.
- Source scan: no file under `src/core`, `src/data`, `src/sim`, `src/ai`, `src/content` includes `kr/platform`,
  `kr/render`, `kr/ui`, `kr/audio`, `kr/menu`, `kr/game`, GLFW, glad, `windows.h`, or miniaudio (grep of the five
  trees, zero hits; `src/sim/src` also has no `windows.h` or stdio output).
- Verdict: the closure a server needs (`content` + `ai` + `sim` + `data` + `core`) does **not** reach platform, render,
  ui, audio or GL, directly or transitively. Only `game`, `menu`, `ui`, `render`, `platform` and `audio` do.
- Inference: a server executable needs a place in the graph. `overview.md:57` says tools may depend on no game module
  ("reszta bez modułów gry"), so a server in `tools/` would break the table. `overview.md:59` says a module or edge
  outside the table needs an ADR. `net` (lobby, lockstep) is not in `src/` (`overview.md:51`, `:85`).
- Documentation gap: `overview.md:44` lists "log" in `core`, but `src/core/CMakeLists.txt:3-6` has no log source.

## 2. Game data loading at start

Entry used by the game: `loadStartupAssets()` in `src/game/src/startup_assets.cpp:124`. It calls the UI-free
content loaders first:

- `content::loadSimData(options.dataDir, packDir)` (`startup_assets.cpp:136-137`). Declared at
  `src/content/include/kr/content/world_assembly.hpp:73-74`. Comment at `world_assembly.hpp:40`: "No window, no GL,
  no UI assets."
- `content::loadImportData(dataDir, packDir, sim)` (`startup_assets.cpp:145`; `world_assembly.hpp:99-100`).
- Inputs. Our JSON from `dataDir` (`world_assembly.hpp:71-72`, `SimData` fields at `:43-60`). Remake-derived binary
  packs from `packDir` = `dataDir/packs`: `defines.krpk` for `mapelem`, house and unit defines
  (`world_assembly.hpp:71-72`; `src/content/src/world_assembly.cpp:153`).
- Our data files are a fixed list copied at configure time into the build's `data/` (`src/app/CMakeLists.txt:8-22`).
  The list includes `units/`, `houses/`, `wares/`, `terrain/`, `missions/`, `ai/tactics.json`, `ui/`.
- The packs and the copy of maps and campaigns are produced by the app's CMake: `asset_import --packs` from
  `KR_KAM_REMAKE_DIR` (`src/app/CMakeLists.txt:67-96`); maps and campaigns copied with `kr_copy_maps` and
  `kr_copy_campaigns` (`src/app/CMakeLists.txt:103-106`). Without `KR_KAM_REMAKE_DIR`, the configure only warns and
  "the game cannot start" (`src/app/CMakeLists.txt:97-98`).
- Missions also need `unlocks/` and `events/` imports at build time (`src/app/CMakeLists.txt:24-65`); at runtime
  `ImportData::unlocksDir` and `eventsDir` are optional (`world_assembly.hpp:85-86`).

Graphics dependency at start (not needed by sim, but in the game's start path):

- `loadStartupAssets` also reads `packs/sprites/tileset.krpk` (`startup_assets.cpp:162-166`), computes minimap colours
  from it (`:171-173`) and map-preview rules from those colours (`:178`). Houses sprites: `loadHouseSprites`
  (`:107-108`).
- `StartupAssets` keeps "only sim and importData" after GPU upload (`src/game/src/shell.hpp:124`).
- Verdict: no sim or content loader needs a sprite, a GL context or the UI. The sprite-derived minimap and menu
  preview are in `game` (`startup_assets.cpp` lives in the game module, `src/game/CMakeLists.txt:36`). A server
  calls `content::loadSimData` and `content::loadImportData` directly and skips `loadStartupAssets`.
- Inference: `content::makeMapPreviewRules` (`startup_assets.cpp:178`) and the minimap colours are needed only by menu
  and minimap, not by the tick.
- The `dataDir` argument is set by `app` from the install directory (`src/app/src/main.cpp:61-67`).

Not verified: whether `shouldPersistSettings`-style branches or `content::rulesFingerprint` (`shell.cpp:171`) need
more than the data files (not traced further).

## 3. Executables, targets, main loop

Targets (CMake):

- `kam_reimagined`: `src/app/CMakeLists.txt:1-2`, `main.cpp` at `src/app/src/main.cpp:33-69`.
- Tools: `market_ratios` (`CMakeLists.txt:32`), `asset_import` (`tools/asset_import/CMakeLists.txt:5-9`; links kr::data
  only), `window_spike` (opt-in, `tools/window_spike/CMakeLists.txt:2`, GLFW).
- Tests: `kr_add_tests` (`tests/CMakeLists.txt`), GPU tests `kr_render_gpu_tests` and `kr_game_gpu_tests`
  (`tests/CMakeLists.txt:181-183`, `:323-324`).

Main loop path:

- `main` -> `kr::game::runApplication(options)` (`src/app/src/main.cpp:68`) -> `runApplication`
  (`src/game/src/application.cpp:307`).
- `runApplication` always creates a window: `platform::Window::create(...)` (`application.cpp:323`), error exit
  `:326-327`. Renderers are created (`:366-378`). Then `Shell` (`:391-392`). So there is no headless path today.
- `Shell` owns window, sprites and terrain renderer (`src/game/src/shell.hpp:121-127`).
- `GameSession` takes `render::TerrainRenderer&` and `WorldSpriteLayer*` in its constructor
  (`src/game/src/game_session.hpp:57-58`), and `draw()` and `unitAt()` are render-coupled (`:107`, `:114`).
- `GameSession::advance` (`src/game/src/game_session.cpp:47-70`) runs `m_loop.advance` (`FixedStepLoop`) and then
  `simulateTick`. `simulateTick` (`:85`) uses the content command loop; the tick itself does not touch render.
  `FixedStepLoop` is in `src/game/src/fixed_step_loop.cpp` (not traced for platform use).
- The UI-free core of the loop is `content::runCommandTick(world, sources)`
  (`src/content/include/kr/content/command_loop.hpp:40`), documented as the one loop shared by the game session,
  scenario runs and log replay (`command_loop.hpp:11-13`). `startCommandLoop` at `:36`.
- Verdict: the tick can be driven from `content` alone. The window, renderers, `Shell` and `GameSession` are in
  `game` (which links render, ui, menu, audio).

## 4. Logging

- No logging facility. `core` has no log source (`src/core/CMakeLists.txt:3-6`). `platform/log_file.hpp:7-11` only
  redirects stderr to `log.txt` in the windowed build, and does nothing with a console attached.
- Ad hoc output: `std::fprintf(stderr, "warning: ...")` and `"error: ..."` in `application.cpp:315-316`, `:326`, `:359`,
  `:372`; `startup_assets.cpp:64`, `:110`, `:143`, `:151`; `shell.cpp:230`, `:597`; timings
  `application.cpp:118-124` (`"startup: ..."`). Level is by text prefix only.
- Crash log: `installCrashHandler(installDir/"crash.log")` (`src/app/src/main.cpp:39-40`), Windows x64 only
  (`src/platform/src/crash_handler.cpp:4`).
- `sim` writes nothing to stdout or stderr (grep: no `printf`/`cerr` calls in `src/sim`; the hits were
  `WorldBuildInputs` names, false positives).
- Server implication (inference): a headless server needs a logger with levels and a stdout or file sink. None exists.

## 5. Build constraints and dependencies

Toolchain: C++20, CMake >= 3.28, warnings as errors by default (`CMakeLists.txt:1`, `:8`, `:15`;
`cmake/KrModule.cmake:7-19`). MinGW static runtime block is MinGW-only (`CMakeLists.txt:17-23`), and the
MinGW DLL copy is in `src/app/CMakeLists.txt:109`.

FetchContent, all in `cmake/Dependencies.cmake`, fetched unconditionally from the root (`CMakeLists.txt:29`):

| Library | Version (pinned) | Used by | Source |
|---|---|---|---|
| zlib | 1.3.2 | data (inflate `.rxx`) | `cmake/Dependencies.cmake:17-22` |
| yyjson | 0.13.0 | data (JSON) | `:42-47` |
| miniaudio | 0.11.26 | audio | `:56-61` |
| GLFW | 3.4 | platform (PRIVATE) | `:79-84` |
| glad2 | vendored (`third_party/glad`) | platform (PUBLIC) | `:89-92` |
| Catch2 | v3.16.1 (tests only) | tests | `:100-105` |
| stb_image | commit `2c980bb` (tests only) | tests | `:114-119` |

- For a headless server, the needed set is zlib and yyjson only (`src/data/CMakeLists.txt:55`). GLFW, glad and
  miniaudio are not linked by the closure. Note: `Dependencies.cmake` still fetches all of them at configure
  (`CMakeLists.txt:29`); an option gating platform or audio fetches would be a change.
- Adding a library needs explicit consent in the brief (CLAUDE.md, Never section). A server needs no new library.

Portability (only evident blockers):

- Windows code is guarded by `_WIN32` in platform and audio: `src/platform/src/window.cpp:1`,
  `install_dir.cpp:5`, `log_file.cpp:5`, `recycle.cpp:3`, `src/audio/src/audio.cpp:28`.
- `crash_handler.cpp:4` guards on `_WIN64 && __x86_64__`; behaviour on Linux not traced.
- `install_dir.cpp:12-17` uses `GetModuleFileNameW`; the non-Windows branch was not read.
- No `windows.h` or `_w*` calls in `core`, `data`, `sim`, `ai`, `content` (section 1 scan).
- Path handling is `std::filesystem` (`application.hpp:6`, `world_assembly.hpp:73`).
- The asset pipeline (`asset_import`, `KR_KAM_REMAKE_DIR` configure option) was not checked for Linux.
- Verdict: no evident blocker in the server closure. The unchecked items are the asset pipeline and `install_dir`.

## 6. Config and command line

- Options: `ApplicationOptions` (`src/game/include/kr/game/application.hpp:25-91`), parsed by `parseCommandLine`
  (`application.hpp:122`; implementation `src/game/src/command_line.cpp`). Usage string at `application.hpp:101-106`.
- Flags (`command_line.cpp:128-218`): `--frames`, `--seed`, `--map-seed`, `--map-size`, `--map`, `--scenario`,
  `--smooth-units`, `--dynamic-fog`, `--unlock-campaigns`, `--dev`/`--player`, `--lang`, `--hand`,
  `--terrain-editor`. Unknown flags are errors.
- Paths are not CLI options: `app` sets `dataDir`, `mapsDir`, `campaignsDir`, `settingsPath`, `savesDir` from the
  install directory (`src/app/src/main.cpp:61-67`).
- Settings: `settings.json` in the install directory (`src/data/include/kr/data/settings.hpp:13`), read in
  `application.cpp:313`, written in `shell.cpp:229`. Skipped for `--frames` and `--scenario` runs
  (`application.hpp:124-128`).
- Build-time: `KR_PLAYER_BUILD` (`CMakeLists.txt:14`, `src/app/CMakeLists.txt:114-115`), `KR_KAM_REMAKE_DIR`
  (`src/app/CMakeLists.txt:27`).
- Blocker-like coupling (not a hard blocker): `parseCommandLine`, `ApplicationOptions` and `kCommandLineUsage` live
  in the `game` module (`src/game/CMakeLists.txt:9` for `command_line.cpp`). A server that uses them links game.
  `ApplicationOptions` itself includes only `kr/content/match_request.hpp` (`application.hpp:3`).

## 7. Summary of what a server would take

Facts that bound the work:

1. Closure is clean: `content` + `ai` + `sim` + `data` + `core` has no platform, render, ui, audio or GL (section 1).
2. The tick is reachable without a window: `content::runCommandTick` (section 3). The sim needs only the
   `SimData` and `ImportData` loaders (section 2).
3. Missing today: a target that is not `kam_reimagined`; a headless entry (`runApplication` always opens a window);
   a logger; a server-side option parser (or a move of `parseCommandLine` out of `game`).
4. Data: the server target needs the same data and pack copy rules as `kam_reimagined`
   (`src/app/CMakeLists.txt:8-106`), which are written inside `src/app`. They must be factored out or duplicated.
   Configure still needs `KR_KAM_REMAKE_DIR`.
5. Placement: a new module row in `overview.md` (ADR required per `overview.md:59`), or a target in `src/app`
   depending on `content` and `sim` (`overview.md:56` allows app to depend on game only, so that is also an edge
   outside the table).
6. Unverified: `FixedStepLoop` platform use, `install_dir` non-Windows branch, asset pipeline on Linux.

Blockers found: none in code. Decisions needed: module placement and ADR (item 5), logging design, and whether
`parseCommandLine` moves out of `game`.
