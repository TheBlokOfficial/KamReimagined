# Build speed: survey and change list

Read-only survey, 2026-12-14. No build was run. I had no shell, so `PATH` was not probed: whether `ld.lld` or `ccache`
is on PATH is unverified (neither is in CLion's MinGW or under `D:\Programy`). Web facts carry their source.

## 1. Toolchain today

- `tools/env.ps1:1-8` lookup order: `KR_TOOLCHAIN`, then git-ignored `tools/toolchain.local.ps1` (`$KrToolchain`), then
  PATH, then the newest `CLion*` under `D:\Programy\JetBrains`. It expects `mingw64\bin`, `cmake\bin` and `ninja` in a
  toolchain folder (`env.ps1:23-26`) and puts the found dirs first on PATH (`env.ps1:42`). A missing tool throws,
  except clang-format (`env.ps1:38-40`). It does not look for ccache or lld.
- The CLion install is `D:\Programy\JetBrains\CLion 2026.2.3.1\bin\mingw\bin`. It holds
  `x86_64-w64-mingw32-gcc-15.2.0.exe`, so GCC 15.2.0, plus GNU binutils (`ld.exe`, `ld.bfd.exe`, `ar`). There is no
  `ld.lld`, `lld*`, `clang` or `ccache` there (directory listing).
- `-fuse-ld=lld` is a GCC option (GCC >= 9) that runs an `ld.lld` found on the search path. On a MinGW target it
  needs a PE-capable lld: LLVM ships it as `ld.lld`/`lld` with `-m i386pep`, and `ld64.lld`-style flavours do not
  apply. Support is shaky. GCC maintainers call lld "not supported" for GCC, and one report says it works with
  WinLibs ([search result, 2026-12](https://groups.google.com/g/llvm-dev/c/dMEv8pyy67w)). Unverified here, so test it
  first. A bare `ld.lld.exe` must sit next to `g++` or on PATH. Mixing lld from an LLVM that does not match GCC's
  libstdc++/libgcc is fine for linking, but LTO is not available (no plugin), and nothing here uses LTO.
- Link flags to keep working: `add_link_options(-static-libgcc -static-libstdc++)` (`CMakeLists.txt:19-23`). The
  comment says a blanket `-static` breaks with CLion's MinGW.
  Static `winpthread` also fails, so `libwinpthread-1.dll` is copied (`cmake/KrRuntime.cmake:12-33`). The copy looks for the DLL
  next to `CMAKE_CXX_COMPILER`, so a Plan B toolchain must ship that DLL in the same `bin`.

## 2. tools/check.ps1

- Mutex `Global\KamReimaginedChecks` (`check.ps1:29-31`) is machine-wide: exactly one build or test run at a time
  across all worktrees. This is the main blocker for parallel agents. Per-slot parallelism needs a counting
  semaphore, or a mutex per CPU share, and a `-j` cap per run.
- Below-normal priority (`check.ps1:32-34`), restored in `finally` (`check.ps1:85-89`).
- `-BuildDir` (default `build/$Config`): equal to the preset dir means preset mode (`check.ps1:36`). Otherwise it
  configures once, when `CMakeCache.txt` is missing, with `-DFETCHCONTENT_SOURCE_DIR_<ZLIB|GLFW|STB|YYJSON|MINIAUDIO|CATCH2>`
  pointing at `$MainCheckout/build/debug/_deps/<name>-src` (`check.ps1:40-45`). Dependencies are therefore shared by
  path, so the main checkout's `build/debug` must exist. Sharing is also good for ccache, because dependency source
  paths are identical in every slot.
- `-Target` adds `--target` (`check.ps1:50`). The build has no `-j`, so Ninja uses its default of cores+2. The build
  log goes to `%TEMP%\kr_build_<dir>.txt`.
- `-Filter` becomes `ctest -R` (`check.ps1:76`). Without `-Full`, `-LE slow|gpu` applies. Presets add `jobs: 4`
  (`CMakePresets.json:34`). The non-preset branch passes `-j 4` (`check.ps1:74`), so ctest is already parallel at 4.
  `-Filter` matches the registered per-test name, which has the prefix `<module>.` (`KrTests.cmake:21`).
  `--no-tests=error` is set.
- `-Target` with `-Filter` still builds only that target, but an unrelated test exe is not rebuilt, which is the
  intended area-only workflow.
- `tools/README.md:21-22` says the quick suite takes ~13 s on an idle machine and the full ctest ~160 s.

## 3. CMake

- Generator Ninja via `CMakePresets.json:3-9`; presets `debug` (Debug) and `release` (RelWithDebInfo). No compiler
  launcher or linker flag is set anywhere. Binary dir is `${sourceDir}/build/<preset>`, so each worktree has its own.
- Where to put things: `CMAKE_CXX_COMPILER_LAUNCHER` and `CMAKE_C_COMPILER_LAUNCHER` as cache variables in the
  `base` configure preset, or in `CMakeLists.txt` before `project()` (`find_program(KR_CCACHE ccache)`, set only if
  found, so a machine without it still builds). The linker flag goes next to the existing `add_link_options`
  (`CMakeLists.txt:19`): `-fuse-ld=lld`, behind an option `KR_USE_LLD` with a `find_program(ld.lld)` check.
- ccache blockers, none hard:
  - No `__DATE__`, `__TIME__`, `PCH` or unity use in `src`, `tests`, `cmake` or `tools` (grep: 0 hits; `__FILE__`
    appears only through `assert` and Catch2 macros in library code).
  - `__FILE__` from `assert` (Debug) and Catch2 is an absolute path, so objects of different worktree paths do not
    share cache hits for TUs using them. All test TUs do. Persistent slots at fixed paths avoid the problem.
    Adding `-ffile-prefix-map=${PROJECT_SOURCE_DIR}=.` would also help. I believe ccache does not hash it, but did not verify.
  - `-g` in Debug puts the working directory into debug info. `CCACHE_NOHASHDIR=1` avoids the miss. The cost is that a
    cached object may carry another dir in DWARF, which matters only for debugger path mapping.
  - Generated header `build/<dir>/generated/core/kr/core/build_info.hpp` (`KrBuildInfo.cmake:35-36`) holds the git
    short hash and dirty flag. Every commit changes it, so every TU that includes it misses. ccache hashes content,
    not time, so this is only a miss. Check how many TUs include it (`kr/core/build_info.hpp` includers), and if many,
    keep the hash out of the header and into one small `.cpp`.
  - `configure_file`-written `miniaudio_impl.c` and `stb_image_impl.c` are fixed content, so they hit.
  - The compile command line includes absolute `-I` paths. Use `CCACHE_BASEDIR` (see section 6).
- Size: about 265 `.cpp` under `src` and `tools`, about 205 test `.cpp` in 16 test executables
  (`tests/CMakeLists.txt`): `kr_{core,audio,data,asset_import,sim,platform,render,ui,menu,ai,net,host,content,game}_tests`
  plus `kr_render_gpu_tests` and `kr_game_gpu_tests`. Modules are static libs `kr_<name>` (`KrModule.cmake:25`) with
  `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror`. Largest TU lists: `kr_data_tests` (about 55 files),
  `kr_sim_tests` (about 52), `kr_content_tests` (28, links render+ai+host), `kr_game_tests` (35).
  Link time is probably dominated by `kr_content_tests` and `kr_game_tests`, which pull in the whole tree (inferred, not measured).
- Build-time steps besides compiling: `asset_import` runs as custom commands for unlocks, events and packs
  (`src/app/CMakeLists.txt:16,37,60,84`), all under the target `kam_reimagined_data`, which is part of `ALL`
  and a dependency of `kr_content_tests` (`tests/CMakeLists.txt:296`). So `kr_content_tests` always waits on the import
  after `asset_import` itself builds. Packs are stamp-guarded. I did not measure its cost, so measure it
  separately. Map and campaign copying happens at configure time (`KrMaps.cmake`, `file(COPY)`), which
  makes a first configure slow and copies large Remake folders into every build dir.
- `tests/CMakeLists.txt:299` globs scenario JSONs with `CONFIGURE_DEPENDS`: an edit or add reconfigures. `catch_discover_tests`
  runs each test exe after linking, so link and discovery are on the edit-test path.

## 4. Worktrees today

- Fresh worktree per agent, removed after merge (`.claude/heliotrop/contract.md:31-33`). It starts at an old commit, so
  briefs say `git checkout -b <branch> main`. A fresh worktree rebuilds from zero, 12-15 min for a small fix
  (`contract.md:61-62`). Trial since 2026-12-14: one building agent in the main checkout (`contract.md:61-66`).
  The contract allows at most two building agents (`contract.md:77-78`). No `.claude/worktrees` exists now, and nothing in `settings*.json` mentions worktrees.
- A pool needs, per slot: a fixed path (suggest `D:\Projekty\KamReimagined-slot1..3`, siblings, same depth as
  the main checkout for ccache BASEDIR), `git worktree add` once, a build dir `build/debug` inside it (the preset
  default, so `check.ps1` takes the preset branch, but its dependency redirect is only applied in the non-preset branch,
  so slots must configure via `-BuildDir build/<name>` or the script should pass `FETCHCONTENT_SOURCE_DIR_*` for any
  non-main root), and the dependency source dirs of the main checkout.
- Slot lifecycle rule: an agent claims a free slot (lock file in the slot), runs `git fetch`/`git switch -c <branch> main`,
  and on merge or abandon runs `git switch --detach main`, `git clean -fdx -e build` (leave `build/`). The build dir
  stays warm, and ccache backs the incremental rebuilds after a branch switch.
  Do not delete a slot's `build/`, since that is the point of the pool. Rule needed: a slot is never left on a branch
  that another worktree needs (git forbids one branch in two worktrees).

## 5. Plan B toolchains

- `env.ps1` already resolves a toolchain folder from `KR_TOOLCHAIN` or `tools/toolchain.local.ps1` (`env.ps1:10-16`).
  Its expected layout is `mingw64\bin`, `cmake\bin`, `ninja` (`env.ps1:23-26`). To use LLVM-MinGW: either add
  an `llvm-mingw\bin` entry for `clang++.exe`/`ld.lld.exe`, or point `CMAKE_CXX_COMPILER` through a preset.
  The `g++.exe` requirement (`env.ps1:25`) would need relaxing.
- LLVM-MinGW (mstorsjo), release 20260519 (LLVM 22.1.6), UCRT x86_64 zip. The older 20231128 zip is about 129 MB
  ([winget listing](https://wingetgui.com/apps/MartinStorsjo-LLVM-MinGW-UCRT); size for 20260519 not found). It has
  clang, lld and libc++/libstdc++ choices. Changing from GCC to clang changes the warnings (`-Werror` with `-Wconversion`
  and `-Wshadow` will fire differently) and the `libwinpthread` DLL: llvm-mingw links libc++/libunwind statically and
  the `-static-libgcc -static-libstdc++` flags would need review. It is a larger change than lld alone.
- WinLibs (GCC + LLVM/lld/clang bundle) keeps GCC, so warnings, `libstdc++` and the `-static-libstdc++` flags stay
  and it brings `ld.lld.exe` (one WinLibs user reports `-fuse-ld=lld` works,
  see the thread in section 1). I could not verify the current version or size. This is the lower-risk Plan B. Its
  layout `mingw64\bin` matches `env.ps1` with no script change.

## 6. ccache for Windows

- Official release is a single zip with `ccache.exe` in a folder named after the archive:
  `https://github.com/ccache/ccache/releases/download/v4.13.4/ccache-4.13.4-windows-x86_64.zip`
  ([chocolatey listing](https://community.chocolatey.org/packages/ccache/4.13.5): 4.13.5, April 2026; ccache.dev still lists 4.12).
  Pick the newest x86_64 zip on GitHub releases and pin its SHA256 in the setup script.
- Config (env vars, or `%APPDATA%\ccache\ccache.conf`):
  - `CCACHE_DIR=D:\ccache` (outside the repo, one dir shared by all slots)
  - `CCACHE_MAXSIZE=20G`
  - `CCACHE_BASEDIR=D:\Projekty` (rewrites absolute paths under it to relative before hashing)
  - `CCACHE_NOHASHDIR=1`
  - `CCACHE_COMPILERCHECK=content`, because the default is mtime and size of the compiler, and the compiler is
    stable but a CLion update replaces it. `content` costs a hash of `g++`/`cc1plus` per run.
  - `CCACHE_SLOPPINESS=pch_defines,time_macros` is not needed (no PCH, no time macros).
  - Direct mode is the default and works with Ninja's `-MD -MF` that CMake emits. Keep `CCACHE_DEPEND` unset.
- Pitfalls I could confirm or reasonably expect: (a) the launcher must be given the real compiler path, not a
  `.bat`; (b) MinGW with `-g` and absolute `__FILE__` as above; (c) ccache does not cache linking or `.a` creation, so
  lld gains come separately; (d) `-fdiagnostics-color` and `-Werror` outputs are cached together with the warnings,
  and a hit replays them, which is good; (e) a long Windows command line may hit the 8191 limit if `-I` lists are
  long, but Ninja already uses response files only for link. A search for ccache plus MinGW pitfalls found no
  hard blocker, only scattered old reports (no single source).
- Check with `ccache -s` and `ccache -z` before and after the measured runs.

## 7. Change list for the implementer

1. `CMakeLists.txt`: before `project()`, `find_program(KR_CCACHE ccache)` and set both launcher variables if found;
   behind `KR_USE_LLD` (default ON only when `ld.lld` is found) add `-fuse-ld=lld` to `add_link_options`. Keep the static runtime flags.
2. `tools/env.ps1`: put a `tools\ccache` or `KR_TOOLCHAIN\ccache` dir on PATH when present, set the `CCACHE_*`
   variables from section 6 when not already set. Add `ld.lld.exe` to the tool search, optional like clang-format.
3. `tools/check.ps1`: replace the single mutex by a counting semaphore (3 slots) or per-slot mutex, with `-j`
   capped so the combined load stays near the core count. Apply the `FETCHCONTENT_SOURCE_DIR_*` redirect for any root
   that is not `$MainCheckout`, not only for non-preset build dirs. `-Target` and `-Filter` already exist. Add `-j` to
   the `cmake --build` call if the cap is wanted.
4. `tools/` slot script (new, e.g. `tools/slot.ps1`): create, claim, release and clean a slot, per section 4.
5. `.claude/heliotrop/contract.md` (`## Checks` and `## Overrides`): drop "at most two building agents" for the
   pool and state area-only builds while working, full suite once at the end. This is the orchestrator's file, so
   flag it rather than edit it in the slice.
6. `tools/README.md` (Polish): short entry for the ccache and lld setup and the slots.
7. Check `build_info.hpp` fan-in (section 3) and decide whether to isolate it.
8. Optional second step: a downloader/setup script for ccache and lld that unpacks into the git-ignored toolchain
   folder (`tools/toolchain.local.ps1` already ignored).

## 8. Measurement plan

Run each on an otherwise idle machine, via `tools/check.ps1` for the real path, and record `ccache -s` before and after.

| # | Measure | How | Before | After |
|---|---|---|---|---|
| 1 | Cold build, no cache | fresh `build/<x>` dir, empty `CCACHE_DIR`, `-NoTests` | t1 | t1' |
| 2 | Cold build, warm ccache | delete `build/<x>`, keep cache, same commit | n/a | t2 |
| 3 | Warm incremental, one `.cpp` in `sim` | touch one file, `-Target kr_sim_tests -NoTests` | t3 | t3' |
| 4 | Warm incremental, a widely-included header (`kr/sim/world.hpp`) | same target | t4 | t4' |
| 5 | Link only, largest exe | delete `tests/kr_content_tests.exe` (and `kr_game_tests.exe`), rebuild the target | t5 | t5' (GNU ld vs lld) |
| 6 | Asset import step | build `kam_reimagined_data` alone, clean and no-op | t6 | t6 |
| 7 | Quick suite | `check.ps1` with ctest, `-j` 4 and the CPU-count value | t7 (~13 s documented) | t7' |
| 8 | Two concurrent slots | two slots each running steps 3 and 7 at once | impossible (one mutex) | t8 |

Decide on lld by step 5 and ccache by steps 2 and 3. Verify the lld output with the quick suite and one launch of
`kam_reimagined.exe`, since a mis-linked MinGW binary can start and then crash (reported in the search above).

## 9. Measurements (slice 1, 2026-12-14)

12 logical cores, GCC 15.2 (CLion MinGW), ccache 4.14.4, Debug, machine otherwise idle. "Before" is `main` without the
slice (ninja default -j14, no ccache); "after" is the slice (`check.ps1` caps ninja at -j6, ccache launcher on).

| # | Measure | Before | After |
|---|---|---|---|
| 1 | Cold build (empty ccache) | 154 s (1253 steps) | 202 s (719 steps) |
| 2 | Cold build in a fresh slot, ccache warm | n/a | 131 s (40% hits) |
| 3 | Warm, one `.cpp` in `sim` touched, `kr_sim_tests` | 4.8 s | 3.6 s |
| 5 | Link `kr_content_tests` (exe deleted) | 3.4 s | 4.1 s (GNU ld, unchanged) |
| 7 | Quick suite (1485 tests) | 63 s (-j4) | 55 s (-j6), 56 s (-j4) |
| 6 | `kam_reimagined_data` no-op | 0.07 s | not repeated |

Findings.
- The "12-15 min fresh worktree" figure comes from contention; alone, a cold build is 2.5-3.5 min. Linking is 3-4 s, so
  lld (slice 2) gains at most a few seconds per link.
- ccache rejected every compile at first ("unsupported compiler option"): CMake's C++20 module scanning adds
  `-fmodules-ts -fmodule-mapper -fdeps-format` to each command. `CMAKE_CXX_SCAN_FOR_MODULES OFF` fixes it (no modules
  are used) and removes ~530 scan steps.
- A cold build with ccache costs ~30% over none at -j6 versus -j14 (cache writes, lower -j); the gain comes on later
  builds. A second slot at another path hits only 40%: the test sources miss because `assert` and Catch2 embed the
  absolute `__FILE__`. `-ffile-prefix-map=<root>=.` with `CCACHE_SLOPPINESS=file_macro` gave the same 40% (tried, not
  kept); the cause of the misses is not pinned down.
- `build_info.hpp` is included only by `src/core/src/version.cpp`: no change needed.
- Not measured: header-change rebuild (4), two concurrent slots (8).