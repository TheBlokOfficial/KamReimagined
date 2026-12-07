# P1 mapping: portable zip package

Read-only mapping. Excerpts are verbatim; `...` marks omissions.

## 1. Build

`CMakeLists.txt:3-6,16-22,24-39` (no `install()`, no `include(CPack)` anywhere: grep of all `CMakeLists.txt`/`cmake/` for `install(` found only the Remake-install references)
```cmake
project(KamReimagined
    VERSION 0.1.0
    ...
if(MINGW)
    add_link_options(-static-libgcc -static-libstdc++)
    # Static winpthread does not link with this toolchain either, so libwinpthread-1.dll is
    # copied next to the executable instead (see cmake/KrRuntime.cmake) and ships with the game.
endif()
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(KrModule) include(KrRuntime) include(KrBuildInfo) include(Dependencies)
add_subdirectory(src)
add_subdirectory(tools/market_ratios)  add_subdirectory(tools/asset_import)  add_subdirectory(tools/window_spike)
if(KR_BUILD_TESTS) ... add_subdirectory(tests) endif()
```
`CMakePresets.json:16-21,26-27`: a Release preset exists but is `RelWithDebInfo`, binary dir `build/release`.
```json
{ "name": "release", "displayName": "Release", "inherits": "base",
  "cacheVariables": { "CMAKE_BUILD_TYPE": "RelWithDebInfo" } }
...
{ "name": "game-release", "configurePreset": "release", "targets": ["kam_reimagined"] }
```
Note: RelWithDebInfo defines NDEBUG? (CMake default `-O2 -g -DNDEBUG`: yes, so `--crash-test` is compiled out, `main.cpp:13`.) No "package" preset; tests default ON (`KR_BUILD_TESTS`), so a packaging configure pulls Catch2/stb unless `-DKR_BUILD_TESTS=OFF`.

Player exe: target `kam_reimagined`, `src/app/CMakeLists.txt:1-3` (plain `add_executable`, no `WIN32`):
```cmake
add_executable(kam_reimagined src/main.cpp)
target_link_libraries(kam_reimagined PRIVATE kr::game kr::platform)
kr_set_warnings(kam_reimagined)
```
Output dir `build/release/src/app/` (verified by listing: `kam_reimagined.exe`, `libwinpthread-1.dll`, `settings.json` (stray runtime file, must not ship), `Maps/`, `Campaigns/`, `data/`). Other exes (`asset_import`, `market_ratios`, `window_spike`, tests) are not shipped.

Build-time data into the exe dir, `src/app/CMakeLists.txt:5-22,67-76`:
```cmake
# The game's own data files ship in data/ next to the executable (see ApplicationOptions::dataDir).
foreach (data_file IN ITEMS terrain/terrain_kinds.json ... ai/tactics.json)   # ~30 JSON from assets_src/
    set(data_output "${CMAKE_CURRENT_BINARY_DIR}/data/${data_file}") ... copy_if_different
...
add_custom_target(kam_reimagined_data ALL DEPENDS ${KR_GAME_DATA_OUTPUTS})   # + data/unlocks/, data/events/ via asset_import
add_dependencies(kam_reimagined kam_reimagined_data)
include(KrMaps)
kr_copy_maps("${CMAKE_CURRENT_BINARY_DIR}")        # configure time, from KR_KAM_REMAKE_DIR, list assets_src/maps.json
kr_copy_campaigns("${CMAKE_CURRENT_BINARY_DIR}")   # whole folders from assets_src/campaigns.json
kr_copy_mingw_runtime(kam_reimagined)
```
`cmake/KrMaps.cmake:19-21,34-35,62`: Maps/Campaigns are copied at configure time with `file(COPY)` (only `*.dat *.map *.txt *.libx` for maps; whole folder, incl. ~1200 files with `*.mp3` speeches, for campaigns); without `KR_KAM_REMAKE_DIR` only a WARNING and empty dirs. `cmake/KrRuntime.cmake:12-33` copies `${compiler dir}/libwinpthread-1.dll` into the target's build dir (only if the file exists).

Dependencies (`cmake/Dependencies.cmake`): zlib, yyjson, miniaudio, glad: own STATIC targets (lines 24, 49, 66, 90); GLFW `BUILD_SHARED_LIBS OFF` static (78); Catch2/stb only with tests.

## 2. Runtime DLLs of the exe

Could not run `objdump` (no shell tool in this role). Evidence from a strings scan of `build/release/src/app/kam_reimagined.exe`: the PE import table lists exactly `KERNEL32, USER32, GDI32, SHELL32, dwmapi, msvcrt, libwinpthread-1.dll` (system DLLs except the last). `opengl32/dsound/winmm/ole32/xinput/shcore` etc. appear only as strings, i.e. loaded with `LoadLibrary` by GLFW/miniaudio. No libstdc++/libgcc DLL (static, `CMakeLists.txt:19`). Verify by hand/in the implementer: `objdump -p kam_reimagined.exe | findstr "DLL Name"`.
Conclusion: the only DLL to ship is `libwinpthread-1.dll` (already copied by `KrRuntime.cmake`; for `install()` use `$<TARGET_FILE_DIR:kam_reimagined>/libwinpthread-1.dll` or `install(FILES ...)` from the compiler dir). `opengl32` is the system one; the game needs a GL 4.6 driver.

## 3. Data at runtime: resolution and the Remake dependency (MAIN RISK)

Path resolution is relative to the exe, not cwd, `src/app/src/main.cpp:33-35,52-58` (`platform::installDir()` = `GetModuleFileNameW` parent, `src/platform/src/install_dir.cpp:11-26`):
```cpp
const auto installDir = kr::platform::installDir();
kr::platform::installCrashHandler((installDir.empty() ? ... : installDir) / "crash.log");
...
if (!installDir.empty()) {
    commandLine.options.dataDir = installDir / "data";     .mapsDir = installDir / "Maps";
    .campaignsDir = installDir / "Campaigns";   .settingsPath = installDir / "settings.json";   .savesDir = installDir / "Saves";
}
```
So settings, `Saves/` (also `Saves/Campaigns/<id>.txt`), `crash.log` are written NEXT TO THE EXE (ADR-0024 "Portable installation", `docs/decisions/0024-main-menu.md:40`). Fine for an unzipped folder; breaks if unzipped into a read-only dir such as Program Files (writes fail with only a stderr warning, `shell.cpp:227-228,557`). The zip should state "unzip to a writable folder".

BUT the game still reads the Remake installation at runtime, contrary to ADR-0024 line 40 and ADR-0003 point 7 ("Do czasu importera gra czyta pliki Remake'a w runtime", `0003-asset-pipeline.md:40`). `src/game/src/startup_assets.cpp:105-111`:
```cpp
std::filesystem::path resolveKamDir(const ApplicationOptions& options) {
    if (!options.kamDir.empty()) return options.kamDir;              // --kam-dir
    const char* fromEnvironment = std::getenv("KR_KAM_REMAKE_DIR");
    return fromEnvironment != nullptr ? std::filesystem::path(fromEnvironment) : std::filesystem::path();
}
```
and `startup_assets.cpp:141-143`: without it, `error = "no KaM Remake directory: pass --kam-dir <path> or set KR_KAM_REMAKE_DIR"` (startup fails). Files read from `<kamDir>` (verified by grep; list may be incomplete):
- `data/Sprites/`: `Tileset.rxx` (:176), `Trees_a.rxx` (:22), `Units_a.rxx` (:35), `GUI_a.rxx` (:49; also `game_ui.cpp:52`), `GUIMain.rxx` (`game_ui.cpp:61`), `Houses_a.rxx` (:114)
- `data/defines/`: `mapelem.dat` (`world_assembly.cpp:142`), `houses.dat` (:165), `unit.dat` (:187), `tiles.json` (:411); also hashed in `save_file.cpp:30-49` (rules fingerprint, so saves depend on those files)
- `data/gfx/pal0.bbm` (:443), `data/gfx/fonts/*.fntx` (`game_ui.cpp:146`), `data/locales.txt` + `data/text/text.<lang>.libx` (`game_ui.cpp:100,121,137`)
- `data/sfx/sounds.dat`, `data/sfx/speech.eng` (`shell.cpp:292,302`)
- `Music/*` (`application.cpp:82`; none found = warning, no music)
Only maps, campaigns (incl. `images.rxx`, libx, mp3) and own JSON are copied locally. Nothing in CMake copies the above.

Consequence: a zip containing only exe + `data/` + `Maps/` + `Campaigns/` will NOT start without a Remake install. P1 must either (a) ship a Remake-derived tree, or (b) first move all these reads to a game-owned data dir (the ADR-0003 importer / "runtime packs", not implemented: `asset_import` only writes unlock/event JSON). Option (a) is cheap: package a `kam/` subtree (the files above), set `kamDir` default to `installDir / "kam"` (small `main.cpp`/`resolveKamDir` change, keeping `--kam-dir` and env override). Distribution of Remake-derived graphics is a licensing/owner decision: see `docs/research/kam-remake/asset-provenance.md`, `CLAUDE.md` "Never commit graphics ... copied from Remake" (zip is a build artifact, not committed), and the existing `docs/research` distribution-models note (commit fcbba34b). Must go to the owner.

## 4. Console and logging

No `WIN32`/`-mwindows` anywhere (grep), so `kam_reimagined.exe` is a console-subsystem app: double-click opens a console window. stderr use: warnings via `std::fprintf(stderr, ...)` (e.g. `application.cpp:89-100`, `shell.cpp:228`). `crash.log` next to exe, appended on crash only (`main.cpp:34`, `tools/README.md:37`). `crash_handler.cpp:347-354`:
```cpp
// Replaces stderr with a pipe whose reader copies to the console and to the ring. Skipped when the
// process has no usable stderr.
...
if (stdError == nullptr || stdError == INVALID_HANDLE_VALUE) { return; }
```
Under the GUI subsystem stderr is null, so teeStderr is skipped: crash.log keeps reason + stack but loses the "stderr (last output)" section (`crash_handler.cpp:218`; assert text only exists in Debug anyway, since Release has NDEBUG). Options: `set_target_properties(kam_reimagined PROPERTIES WIN32_EXECUTABLE ON)` for Release only (keeps a console in dev/Debug; `main()` works with MinGW under `-mwindows` since GCC links `main` via WinMain stub), or `FreeConsole()`-free approach. Recommend `WIN32_EXECUTABLE $<NOT:$<CONFIG:Debug>>`-style; verify `main`-entry link works with this toolchain (not verified). Warnings then go nowhere (could add a `kam_reimagined.log`; out of scope).

## 5. `tools/check.ps1` conventions (`tools/check.ps1:1-30,66-71`)
- Header comment block with purpose + `Usage` lines; `param(...)` with `[ValidateSet]` for `-Config`, `-BuildDir`, `-MainCheckout`; `$ErrorActionPreference = "Stop"`.
- Dot-sources env: `. (Join-Path $PSScriptRoot "env.ps1")` (`tools/env.ps1:1-8,44`: tool lookup KR_TOOLCHAIN, PATH, CLion; and `if (-not $env:KR_KAM_REMAKE_DIR) { $env:KR_KAM_REMAKE_DIR = "D:\Gry\KaM Remake Beta r16397" }`, so a package script gets the Remake path from there).
- Machine-wide mutex `Global\KamReimaginedChecks` + BelowNormal priority, released in `finally` (a package build should take it too).
- Uses `cmake --preset $Config`, `cmake --build --preset $Config` (or `--build $BuildDir`), `throw "... failed"` after `$LASTEXITCODE -ne 0`, output trimmed with `Select-Object -Last 1`. `tools/kr.ps1` calls it in-process.
- Tools README entry needed: "every new tool gets an entry in `tools/README.md`" (README:39), in Polish.

## Size estimate and split

Likely change set: root `CMakeLists.txt` (+`include(CPack)`, CPACK vars: name, `${PROJECT_VERSION}`, `win64`, ZIP, `CPACK_PACKAGE_FILE_NAME`), `src/app/CMakeLists.txt` (install exe, `libwinpthread`, `data/`, `Maps/`, `Campaigns/`, optional `kam/` subtree, exclude `settings.json`/`Saves`/`crash.log`), preset (`package`: Release, tests OFF), `src/app/src/main.cpp` + `startup_assets.cpp` (kamDir default), `tools/package.ps1`, `tools/README.md`, a README-in-zip. A clean-room smoke test (unzip to temp dir, run with `KR_KAM_REMAKE_DIR` unset and a stripped PATH, `--frames N` flag exists) is the real check.

- read: ~250 lines beyond excerpts (`tools/env.ps1`, `tools/kr.ps1`, `command_line.cpp` for `--frames`, `crash_handler.cpp` init part, `docs/research/.../distribution` note)
- write: ~150-200 (CMake ~70, package.ps1 ~60, main/resolveKamDir ~10, README/docs ~40)

Fits one sonnet implementer (100k, 40k fixed) ONLY if the Remake tree is shipped as-is (option a) and the console switch is the simple property. If the owner wants the game fully self-contained from its own packs (option b: importer producing runtime packs for ~15 file kinds above), that is a separate multi-slice effort (P2+), not P1. Proposed split if wanted: P1a = install/CPack + package.ps1 + DLL + console (no Remake files; documents the requirement), P1b = bundle `kam/` subtree + default `kamDir` + clean-machine smoke test.

## Risks
1. Runtime still needs Remake files (section 3): without resolving, the zip does not run; plus a licensing/owner decision on redistributing them.
2. Saves/settings/crash.log next to exe: fails in Program Files / read-only locations.
3. `file(COPY)` of Maps/Campaigns at configure time, not build time: `install()` must `install(DIRECTORY ${build}/src/app/Maps ...)` from the build dir, and the packaging configure must have `KR_KAM_REMAKE_DIR` set (else empty dirs, only a WARNING: package script should fail on that).
4. Stray build-dir files (`settings.json`, `Saves/`, `crash.log`) must be excluded; `libwinpthread-1.dll` only copied if the compiler dir has it.
5. RelWithDebInfo: ~large exe with debug info; consider `strip` at install (`CMAKE_INSTALL_DO_STRIP`) vs keeping symbols for `addr2line` crash analysis (README:37 depends on same-build exe).
6. GUI subsystem loses stderr tee in crash.log (section 4).
7. Version in zip name: `PROJECT_VERSION` gives `0.1.0`; git hash is separate (`KR_VERSION_LABEL`), CPack file name should not include `-dirty`.
