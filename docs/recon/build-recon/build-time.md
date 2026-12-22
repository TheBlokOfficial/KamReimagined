# Build time diagnosis (session 216)

Measured 2026-12-22 on slot1 (detached `main`, b13394e3), `build/debug`, through `tools/kr.ps1`.
Slot1 is left clean; temporary source edits and probe folders are removed. Its `build/debug` is now built at b13394e3.

## Machine and setup

- Ryzen 5 9600X (6 cores, 12 threads), 31 GB RAM, Samsung 980 PRO NVMe, D: has 1.2 TB free.
- Defender real-time protection is on. Exclusions and Dev Drive state need administrator rights, so they are unknown.
- GCC 16.2, Ninja 1.13, GNU ld 2.47. `ld.lld` ships in the same WinLibs folder and is not used. No mold.
- ccache: in use, shared cache in `D:\Cache\ccache`, 19.8 of 20 GB, lifetime hit rate 44% (19.9k of 45.5k).
  1590 uncacheable calls say "could not use precompiled header", although the repo has no PCH.
- No PCH, no unity build, no LTO, no sanitizers. Debug is `-g` without optimisation. `-Werror` on our targets.
- `check.ps1`: reconfigures on every preset run (about 0.7 s), builds **all** targets unless `-Target`, runs ctest.
  Three builds at most machine-wide, `-j6` each, below-normal priority. Slots keep their build folders and use the
  main checkout's dependency sources; third-party code is compiled in every build folder (ccache serves it).
- Build folders are large: `build/debug` 7-9 GB each; about 35 extra folders under the main checkout's `build/`.

## Measurements

"Clean" means no object, library or exe written in another build folder of this project during the run (checked by
file timestamps; a later overwrite could hide an earlier write). Other load (other projects, agents not building) was
not checked.

| Case | Wall | Rebuilt | Load |
|---|---|---|---|
| No-op build | 0.9-1.2 s | 0 | clean |
| First build on a new commit (one trivial TU) | 38.2 s | 1 obj, 24 exe, packs import | clean |
| First edit of one `src/game` .cpp in a clean tree | 29.9 s | 2 obj, 24 exe, packs | clean |
| Revert of that edit (ccache hit) | 26.9 s | 2 obj, 24 exe | clean |
| Same, but `-Target kr_game_tests` | 22.6 s | 2 obj, 1 test exe, packs | clean |
| Further edit in an already dirty tree | 14.3 s | 1 obj, 3 exe | clean |
| Same, `-Target kr_game_tests` | 14.1 s | 1 obj, 1 exe | clean |
| Edit of `kr/sim/world.hpp` | **343.9 s** | 314 obj (1890 CPU s), 18 exe | **under load** (slot2 and slot3 building) |
| Revert of it (all ccache hits) | 39.2 s | 315 obj, 24 exe | clean |
| Filtered run (`test -InFile terrain_editor_test.cpp`, built) | 0.8-1.0 s | 0 (5 tests, 0.06 s) | clean |
| Quick suite on a built tree | 21.4 s (ctest 20.6 s) | 0 | clean |

Quick suite: 1833 tests, 120 s of test CPU; the six "scenario files" parts are about 30 s of it. 1 test skipped.
No full cold build was needed or run.

### Linking (same objects, link command rerun twice, taken after the other slots' last writes)

| Exe | ld | lld | ld, debug stripped | lld, stripped | Size |
|---|---|---|---|---|---|
| kr_game_tests | 5.2-5.5 s | 0.9 s | 4.5 s | 0.6-0.7 s | 568 MB (stripped 28-67) |
| kr_content_tests | 4.0-4.1 s | 0.6 s | 3.2 s | 0.4-0.5 s | 400 MB (20-54) |
| kam_reimagined | 4.2-4.4 s | 0.7-1.3 s | 3.4 s | 0.5 s | 535 MB (23-57) |

`.debug_info` is 463 MB of the 595 MB `kr_game_tests.exe`; code is 12 MB.
The lld-linked test exes started and listed their tests; no test suite was run on them.

## From `.ninja_log` (last entry per output; load at the time unknown)

| Build folder | TUs | compile CPU s | tests TUs / s | src TUs / s | deps TUs / s | exe links / s |
|---|---|---|---|---|---|---|
| main debug | 840 | 1506 | 338 / 1121 | 346 / 198 | 146 / 180 | 27 / 76 |
| slot1 debug | 803 | 1113 | 319 / 767 | 329 / 326 | 146 / 11 | 26 / 72 |
| slot2 debug | 801 | 461 | 319 / 287 | 327 / 140 | 146 / 30 | 25 / 68 |
| slot3 debug | 801 | 1109 | 318 / 676 | 328 / 409 | 146 / 8 | 26 / 83 |

The sums mix ccache hits and misses, so only the order of the files means anything. Link "seconds" include test
discovery (running the exe to list its tests).

25 slowest objects, slot1 (s): shell.cpp 14.2, guest_start_test 12.5, mp_long_run_test 11.6, lobby_server_test 11.3,
join_flow_test 10.3, match_launcher.cpp 10.2, match_pacer_test 10.1, host_rejoin_run_test 10.0, world_save_test 9.3,
application.cpp 9.0, match_screen.cpp 8.6, kr_map_test 8.2, scenario_files_test 8.0, display_world_test 7.9,
game_session.cpp 7.8, host_delay_test 7.8, group_order_test 7.4, mission_determinism_test 7.4, save_file_test 7.2,
screen_flow_test 7.2, editor_screen.cpp 7.2, own_map_lobby_test 7.1, game_input.cpp 6.9, mission_units_test 6.9,
host_pacing_run_test 6.6. Main checkout's list is nearly the same, led by guest_start_test and mp_long_run_test.

## Causes

### 1. Every commit, branch switch or first edit relinks everything

`cmake/KrBuildInfo.cmake` writes the commit hash and a `-dirty` flag into `kr/core/build_info.hpp` at configure time,
and every preset run reconfigures. Only `src/core/src/version.cpp` includes it, but `kr_core` is linked into every
exe. So all 24-26 exes relink, and since `asset_import` is one of them, the packs import reruns
(`src/app/CMakeLists.txt:93-104`, 234 MB, 4550 files; the step took 14.7, 17.0 and 26.0 s). Seen in the ninja edges:
`version.cpp.obj` rebuilt on the new-commit, first-edit and revert runs, not on the further edit in a dirty tree.

### 2. A header in sim or data rebuilds 40-60% of the project

Dependents out of 802 objects (`ninja -t deps`): `data/json.hpp` 481, `data/color.hpp` 473, `anim_loop.hpp` 427,
`unit_dat.hpp` 422, `ware_types.hpp` 412, `unit_types.hpp` 409, `sim/direction.hpp` 379, `terrain_kind.hpp` 379,
`core/fixed.hpp` 359, `sim/house.hpp` 351, `sim/terrain.hpp` 348, `sim/command.hpp` 345, `sim/world.hpp` 314,
`catch_test_macros.hpp` 319, `windows.h` 37, `<iostream>` 12. No glm or nlohmann in the project.
`world.hpp` itself includes 33 project headers. `json.hpp` is small (standard headers only); it is widely reached
through other data headers.

### 3. Test files never hit ccache across checkouts

`tests/CMakeLists.txt` passes absolute checkout paths as `-DKR_..._DIR="D:/.../slots/slot1/..."`. `CCACHE_BASEDIR`
does not rewrite paths inside `-D` values. 242 of 802 compile commands carry one (they are test files, which are the
larger share of compile time). Probe: two identical sources in two folders with different `-D` paths both missed;
with the same `-D` value the second one hit. So each slot and the main checkout compile these again.

Also: a warm cache of 20 GB at 99% evicts; its effect on the hit rate was not measured.

## What is not explained

One iteration costs 1-40 s, or about 6 minutes after a widely included header changes (that number under load).
How many such builds a slice makes, and how long it waits in the three-build queue, was not measured. These data do
not show that building alone turns half an hour into three hours.

## Ranked measures (saved time per effort)

| # | Measure | Expected saving (estimate) | Effort | New tool / risk |
|---|---|---|---|---|
| 1 | Stop the commit hash and dirty flag from relinking everything in development builds (stamp only the release package, or only the game exe) | 15-25 s on every first edit, commit, branch switch and merge | small | none; check who relies on the version label (not checked) |
| 2 | Link with lld (`-fuse-ld=lld`) | link 5-6x faster (measured); full relink about 13 s wall to 3 s; edit loop 14 s to about 8 s | one line in CMake | no download, already in WinLibs; run the full suite once, since debugger behaviour and binaries differ. No effect on warnings; simulation code generation unchanged |
| 3 | Give tests their data paths without `-D` (CTest environment, or one generated .cpp per test exe) | the 242 test TUs hit across checkouts: up to about 1000 CPU s, about 3 min wall, per other checkout after a shared change | medium | none; running a test exe by hand must still find the paths |
| 4 | Do not rerun the packs import when only `asset_import` relinked (depend on a tool version or on importer sources) | 15-25 s where measure 1 does not apply (any change in core or data) | small-medium | stale packs if the dependency misses a source |
| 5 | Filtered runs build only their area's target (`kr.ps1 test` passes `-Target`) | nothing in a dirty-tree edit loop; after a header change skips the other test exes, by estimate 2-4 min | small | a break in another target shows only at merge |
| 6 | Run fewer builds at once after shared-header changes; merge header changes before other slots start | avoids the oversubscription (3 x 6 jobs on 12 threads); not measured | process | none |
| 7 | Narrow `world.hpp` and the data headers it pulls (forward declarations, split) | proportional to files no longer reached; up to minutes per header edit | large, do opportunistically | none |
| 8 | `-g1` for development | smaller objects and exes (debug info is 80% of the exe); compile saving not measured; link gain small beyond lld | one line | loses local variables in the debugger |
| 9 | Larger ccache (e.g. 50 GB) | unknown; disk has 1.2 TB free | one line in env.ps1 | none |
| 10 | Defender exclusion for the build folders and ccache (owner, by hand) | unknown, not measured | minutes | lowers protection of those folders |
| - | PCH | not measured; needs ccache `sloppiness` settings or calls become uncacheable | medium | can hide a missing include |
| - | Unity build | not measured, not recommended | medium | changes what warnings and anonymous namespaces see |
| - | Sharing built third-party libs, splitting test exes | little: dependencies are about 10 CPU s with cache hits | medium | - |

## To repeat on an idle machine (end of session)

All in `D:\Projekty\KamReimagined\.claude\slots\slot1`, one at a time, with no other build running.

1. Header edit, default jobs, then `-j10` (change the number between runs so ccache misses):

```powershell
Add-Content src/sim/include/kr/sim/world.hpp "`nnamespace kr::sim { inline constexpr int kProbe = 1; }"
Measure-Command { tools/kr.ps1 build }
git checkout -- src/sim/include/kr/sim/world.hpp; tools/kr.ps1 build
$env:KR_JOBS = 10
Add-Content src/sim/include/kr/sim/world.hpp "`nnamespace kr::sim { inline constexpr int kProbe = 2; }"
Measure-Command { tools/kr.ps1 build }
git checkout -- src/sim/include/kr/sim/world.hpp; Remove-Item Env:KR_JOBS; tools/kr.ps1 build
```

2. Cold full build, current flags against `-g1` plus lld, then the full suite on the variant:

```powershell
. tools/env.ps1; $env:CCACHE_DISABLE = 1
$d = 'ZLIB','GLFW','STB','YYJSON','MINIAUDIO','ENET','CATCH2' | % { "-DFETCHCONTENT_SOURCE_DIR_$_=D:/Projekty/KamReimagined/build/debug/_deps/$($_.ToLower())-src" }
cmake --preset debug -B build/m-base @d; Measure-Command { tools/kr.ps1 build -BuildDir build/m-base }
cmake --preset debug -B build/m-var @d "-DCMAKE_CXX_FLAGS_DEBUG=-g1" "-DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=lld"
Measure-Command { tools/kr.ps1 build -BuildDir build/m-var }
tools/kr.ps1 test -BuildDir build/m-var -Full
Remove-Item -Recurse -Force build/m-base, build/m-var; Remove-Item Env:CCACHE_DISABLE
```

3. Front-end against back-end cost of the slowest files (not done): take the commands of `shell.cpp`,
   `guest_start_test.cpp`, `mp_long_run_test.cpp`, `lobby_server_test.cpp`, `join_flow_test.cpp` from
   `build/debug/compile_commands.json`, run each without ccache with `-ftime-report -o NUL`, and once with `-E` to
   count preprocessed lines.
