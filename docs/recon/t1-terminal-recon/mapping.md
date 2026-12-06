# T1 terminal workflow: mapping

Size (`read/write`): **60/170** (read beyond the excerpts / lines to write: `tools/kr.ps1` ~110, `CMakePresets.json` +~25,
README Building ~25, tools/README.md entry ~10; `check.ps1` stays).

Limits of this recon: no shell was available, so `Get-Command cmake, ninja, g++, gcc` was not run; the toolchain
source is derived from files (below). Whether any of them is also on the user's PATH is unverified.

## 1. How the build is set up today

Verified facts:
- Top level `CMakeLists.txt:1-38`: CMake >= 3.28, C++20, `KR_BUILD_TESTS` ON by default, `KR_WARNINGS_AS_ERRORS` ON,
  MinGW gets `-static-libgcc -static-libstdc++` (`CMakeLists.txt:16-22`); subdirs `src`, `tools/market_ratios`,
  `tools/asset_import`, `tools/window_spike`, `tests`.
- `CMakePresets.json` exists (35 lines); `CMakeUserPresets.json` does not exist (it is git-ignored, `.gitignore:5`).
  `build/release` does not exist yet (only the preset does).
- The presets name no compiler or toolchain: they rely on PATH (or on CLion injecting it). Whole file:

```json
CMakePresets.json:1-35
{ "version": 6,
  "configurePresets": [
    { "name": "base", "hidden": true, "generator": "Ninja", "binaryDir": "${sourceDir}/build/${presetName}" },
    { "name": "debug", "displayName": "Debug", "inherits": "base", "cacheVariables": { "CMAKE_BUILD_TYPE": "Debug" } },
    { "name": "release", "displayName": "Release", "inherits": "base", "cacheVariables": { "CMAKE_BUILD_TYPE": "RelWithDebInfo" } }
  ],
  "buildPresets": [ { "name": "debug", "configurePreset": "debug" }, { "name": "release", "configurePreset": "release" } ],
  "testPresets": [ { "name": "debug", "configurePreset": "debug", "output": { "outputOnFailure": true }, "execution": { "jobs": 4 } } ]
}
```
  (reformatted onto fewer lines; the real file is 35 lines). No `release` test preset, no `quick` test preset.
- Toolchain is CLion's bundled one. `cmake-build-debug/CMakeCache.txt:219,361,758` (CLion profile "Debug"):
  `CMAKE_CXX_COMPILER=D:/Programy/JetBrains/CLion 2026.2.3.1/bin/mingw/bin/c++.exe`,
  `CMAKE_MAKE_PROGRAM=.../bin/ninja/win/x64/ninja.exe`, `CMAKE_COMMAND=.../bin/cmake/win/x64/bin/cmake.exe`.
  The three exist (Glob): `D:\Programy\JetBrains\CLion 2026.2.3.1\bin\{cmake\win\x64\bin\cmake.exe, ninja\win\x64\ninja.exe, mingw\bin\g++.exe}`.
  `D:\Programy\JetBrains` also holds a Rider 2026.2.3.1 install. `C:\Program Files\CMake\bin` does not exist.
- CLion artefacts: `.idea/` (git-ignored, `.gitignore:12`) with `workspace.xml`, `misc.xml`, `modules.xml`, ...;
  `workspace.xml:68-74` has CMake profiles `Debug` (build dir `cmake-build-debug`, `--target kr_game`) and preset-derived
  `release`, `debug - debug`, `release - release` (disabled); `workspace.xml:156-222` has Catch run configs
  `kr_<module>_tests`. `/cmake-build-*/` is git-ignored (`.gitignore:31`). Existing dirs: `cmake-build-debug/`
  (CLion's own, full `_deps` copy) and `build/{debug, data-look, game-map, render-layers, review-fix, terrain-combo,
  tests-layers, water-fix}` (`debug` = preset dir; the others = agent worktree dirs from check.ps1).
- `cmake/`: `KrModule.cmake`, `KrRuntime.cmake`, `KrTests.cmake`, `KrMaps.cmake`, `Dependencies.cmake`. No toolchain file.
  Dependencies are FetchContent from URLs with `FETCHCONTENT_QUIET OFF` (`cmake/Dependencies.cmake:10-115`: zlib 1.3.2,
  yyjson 0.13.0, miniaudio 0.11.26, GLFW 3.4, Catch2 v3.16.1, stb at a commit): first configure needs network.
- `KR_KAM_REMAKE_DIR` cache var defaults from the env var of the same name (`cmake/KrMaps.cmake:6-10`); without it
  Maps/Campaigns stay empty with a warning (`KrMaps.cmake:19-20,47-48`) and the unlock/event import is skipped
  (`src/app/CMakeLists.txt:27`). So the env var must be set at configure time.

## 2. tools/check.ps1 and tools/

```powershell
tools/check.ps1:12-24   param($BuildDir="build/debug", $Target="", [switch]$Full, [switch]$NoTests, $MainCheckout="D:/Projekty/KamReimagined")
$cl = (Get-ChildItem "D:\Programy\JetBrains" -Directory -Filter "CLion*" | Sort-Object Name -Descending | Select-Object -First 1).FullName + "\bin"
$env:PATH = "$cl\cmake\win\x64\bin;$cl\ninja\win\x64;$cl\mingw\bin;$env:PATH"
$env:KR_KAM_REMAKE_DIR = "D:\Gry\KaM Remake Beta r16397"
```
```powershell
tools/check.ps1:26-33   $mutex = New-Object System.Threading.Mutex($false, "Global\KamReimaginedChecks") ... WaitOne()
    (Get-Process -Id $PID).PriorityClass = "BelowNormal"      # inherited by cmake, ninja, gcc, ctest
    $usePreset = ($BuildDir -eq "build/debug")
tools/check.ps1:34-48   preset: `cmake --preset debug`; else if no CMakeCache: configure `--preset debug -B $BuildDir` with
    -DFETCHCONTENT_SOURCE_DIR_{ZLIB,GLFW,STB,YYJSON,MINIAUDIO,CATCH2}=$MainCheckout/build/debug/_deps/<x>-src
    then `cmake --build --preset debug` (or `--build $BuildDir`), `--target $Target` if given
tools/check.ps1:50-59   if not -NoTests: ctest --preset debug (or --test-dir $BuildDir -j 4); unless -Full adds -LE "slow|gpu";
    output to $env:TEMP\kr_ctest_<dir>.txt, prints only lines matching "tests passed|(Failed)|(Timeout)|Total Test time"
```
- check.ps1 hard-codes `D:\Programy\JetBrains` + `CLion*` (newest), the Remake dir, and the main checkout path. Always
  builds the `debug` preset in the main checkout. Takes the mutex for configure, build and test together; never runs the
  game; no `release`; no formatting; no test filter by name/label.
- `tools/README.md:5-27` documents check.ps1, the manual steps (CLion env, clang-format at
  `$cl\..\plugins\clion-radler\DotFiles\windows-x64\clang-format.exe`, quick suite `ctest --preset debug -LE "slow\|gpu"`
  ~13 s idle, full ctest ~160 s), and the worktree variant. The text is Polish (keep the language, `CLAUDE.md` Language).
  It hard-codes `CLion 2026.2.3.1` at line 13.
- Other items in `tools/`: `agent_usage/` (python), `heat_map/` (python), `market_ratios/`, `asset_import/`,
  `ai_boundary/no_world_include.cmake`, `window_spike/`. No other `.ps1`.

## 3. How the game is run

- Target `kam_reimagined` (`src/app/CMakeLists.txt:1`), no custom output dir, so the exe is
  `build/debug/src/app/kam_reimagined.exe` (verified present, together with `libwinpthread-1.dll` next to it; the DLL is
  copied by `kr_copy_mingw_runtime`, `cmake/KrRuntime.cmake:12-33`; only this one DLL is needed, others are linked statically).
- Next to the exe the build puts `data/` (json copies + imported unlocks/events, `src/app/CMakeLists.txt:7-68`), `Maps/`,
  `Campaigns/` (`kr_copy_maps`, `kr_copy_campaigns`, configure time). `src/app/src/main.cpp:17-23`: if
  `platform::installDir()` is non-empty, data/Maps/Campaigns/settings.json/Saves are all resolved from the exe's directory,
  so the working directory does not matter (installDir impl not read; inference from the code above). Settings and saves
  therefore land in `build/<preset>/src/app/` (`settings.json`, `Saves/`).
- Needs `KR_KAM_REMAKE_DIR` env or `--kam-dir <path>` (`src/game/src/startup_assets.cpp:123-130`, error otherwise).
- Options: `README.md:59-81` (`--kam-dir --map-seed --map-size --map --scenario --seed --hand --lang --smooth-units
  --dynamic-fog --unlock-campaigns --terrain-editor --frames`); no option = main menu; `--frames N` exits after N frames.

## 4. How tests run

- One Catch2 exe per module `kr_<module>_tests` (`cmake/KrTests.cmake:9-22`), registered per TEST_CASE by
  `catch_discover_tests(... TEST_PREFIX "<module>." ADD_TAGS_AS_LABELS)`; Catch tags become ctest labels. Extra exe
  `kr_render_gpu_tests`, prefix `render.gpu.`, label `gpu`, `SKIP_RETURN_CODE 4` (`tests/CMakeLists.txt:173-185`); also
  `tests/game/original_map_gpu_test.cpp` tagged `[gpu]`. Boundary checks are plain `add_test`
  (`ui.boundary.no_sim_include`, `menu.boundary.no_sim_include`, `ai.boundary.no_world_include`, `tests/CMakeLists.txt:210-220`).
- Quick suite = `ctest --preset debug -LE "slow|gpu"` (`README.md:26-27`, `tools/check.ps1:52`). Full = no `-LE`.
  A name filter works with `ctest -R <regex>`; a label filter with `-L`.
- Scenario tests: `tests/data/scenarios/*.json` run through `kr_content_tests` (`content/scenario_*_test.cpp`,
  `tests/CMakeLists.txt:223-236`); not a separate command. The game can also run one: `--scenario <file.json>`.
- Several tests need `KR_KAM_REMAKE_DIR` and `SKIP` without it (`tests/asset_import/*_test.cpp:47,109,188`, `unlock_script_test.cpp:24`).
- The test exes also run under CLion Catch run configs; terminal equivalent is running
  `build/debug/tests/<...>/kr_<module>_tests.exe "[tag]"` (path not verified, only the target names).

## 5. Root README.md Building section (verbatim)

```
README.md:11-29
## Requirements
- Windows 10/11, a C++20 toolchain with MinGW-w64 (GCC), CMake 3.28 or newer and Ninja (JetBrains CLion bundles all three)
...
## Building
With the CMake, Ninja and MinGW tools in `PATH` (or in CLion with the `debug` preset):
cmake --preset debug / cmake --build --preset debug / ctest --preset debug
Only the game, without the tests: `cmake --build --preset debug --target kam_reimagined`. The quick test suite, which
skips the `slow` cases and the `gpu` ones (they open a window), is `ctest --preset debug -LE "slow|gpu"`.
`tools/check.ps1` builds and runs the quick suite in one step, queued machine-wide ...; see tools/README.md for its options.
```
The section to rewrite is `README.md:19-29`; `README.md:11-13` (Requirements) also mentions CLion.
CLAUDE.md `## Build` says "MinGW-w64 (GCC) from CLion"; contract Checks section says every build goes through check.ps1
(`.claude/heliotrop/contract.md:40-44`); those mention CLion/check.ps1 and stay valid if check.ps1 is kept.

## Proposed design

Problem: outside CLion nothing puts cmake/ninja/gcc on PATH. check.ps1 solves it privately with a CLion path. Leaving
CLion installed (as a toolchain provider) is a hidden dependency; uninstalling it breaks every command.

Recommendation: one script `tools/kr.ps1` with verbs, plus presets, plus a tiny shared env block.
1. `CMakePresets.json`: add a `quick` test preset (`filter.exclude.label: "slow|gpu"`), a `release` test preset, a `full`
   test preset (no filter). Add build presets `game` (target `kam_reimagined`) per config. Lets all commands be
   `ctest --preset quick` without quoting pains. Presets stay toolchain-free (portable).
2. `tools/kr.ps1 <verb> [-Config debug|release] [args]`, verbs: `build [target]`, `run [game options...]` (builds
   `kam_reimagined` first, then starts `build/<cfg>/src/app/kam_reimagined.exe`, pass-through args), `test [quick|full]
   [-R regex] [-L label]`, `check` (= today's check.ps1 behaviour: delegates to it), `configure`, `format` (changed files).
   Pipe-through: `kr b`, `kr r --scenario x.json`, `kr t` via aliases in the PowerShell `$PROFILE` (`Set-Alias kr ...`,
   optional, one line in README).
3. Toolchain resolution in a shared dot-sourced `tools/env.ps1` (~20 lines): use `cmake/ninja/g++` from PATH when
   present; else look in a config `tools/kr.local.ps1` / env var `KR_TOOLCHAIN` (git-ignored); fall back to the newest
   `D:\Programy\JetBrains\CLion*\bin` as check.ps1 does today. Same for `KR_KAM_REMAKE_DIR` (default
   `D:\Gry\KaM Remake Beta r16397` unless already set). check.ps1 should dot-source this file so there is one source of
   the path (small edit to check.ps1 lines 22-24).
4. Coexistence with the queue: `kr build|test|check` must take the same `Global\KamReimaginedChecks` mutex and the
   BelowNormal priority (otherwise an owner run during agent runs freezes the desktop; the reverse also hurts agents).
   Simplest: kr.ps1 delegates build/test to check.ps1 (`check.ps1 -Target ... -NoTests`, `-Full`) and only `run` is
   outside the queue (it does a queued build first, then runs the game at normal priority; the game must NOT inherit the
   BelowNormal priority). Needs check.ps1 extensions: `-Config release`, `-TestFilter`, `-Label`, which touch ~15 lines.
5. README Building: replace with `tools/kr.ps1` commands (build, run, test), keep raw cmake lines as "what it does".
   Update `tools/README.md` entry (Polish) and the CLion mentions (`README.md:12`, `CLAUDE.md` Build).

Runner-up: separate scripts (`build.ps1`, `run.ps1`, `test.ps1`), simpler per file but triple the env/mutex code.
Deciding reason for the verb script: one place for toolchain env and queueing.

Costs and risks:
- Toolchain still comes from the CLion install unless the owner installs MSYS2/winlibs MinGW-w64 + cmake + ninja (no
  new project dependency, but a machine change; mingw version differences may hit the documented linker issues,
  `CMakeLists.txt:16-21`: blanket `-static` breaks with the bundled MinGW, `libwinpthread` copied by hand).
  A switch of compiler requires a fresh configure (new CMakeCache).
- The existing `build/debug` cache pins the CLion compiler path (`CMakeCache.txt`); moving the toolchain means
  `Remove-Item build/debug` or `cmake --fresh`; FetchContent re-download may hang (reason for the worktree note in tools/README.md:24-27).
- The first configure needs network; `KR_KAM_REMAKE_DIR` must be set at configure, else the maps copy is silently empty.
- clang-format comes from the CLion plugin dir (`tools/README.md:20`); without CLion needs a standalone `clang-format`
  (LLVM release, an external tool, so the owner should consent) or the formatting verb is dropped.
- `.idea/` and `cmake-build-debug/` can be deleted when CLion is gone; both are git-ignored (the latter holds a full
  dependency copy, large). Not part of the slice unless the owner asks.
- Running the game from a terminal: output (printed seed, warnings) goes to the console; settings/saves land in the
  build dir, so `Remove-Item build/...` loses them.

## Open questions for the owner
1. Keep CLion installed as the toolchain provider (cheapest) or install a standalone MinGW-w64 + CMake + Ninja (and
   clang-format) and put them in PATH? Which paths?
2. Should `kr test` and `kr build` always go through the machine-wide queue, or only agents (check.ps1)?
3. Release config for play (RelWithDebInfo in `build/release`) wanted now, or debug only?
4. Short alias (`kr`) in `$PROFILE` acceptable, or only `tools/kr.ps1` called by path?
5. Delete `.idea/` and `cmake-build-debug/` once done?
