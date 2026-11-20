# 2026-11-20: session 118, code quality step 4 cuts and the content module ADR

## Done

- **Safety net.** Hidden Catch2 test `tests/game/state_hash_dump_test.cpp` (`[.hash-dump]`, never run by ctest)
  writes the final state hash of every scenario file plus mission TSK04 (end and after a mid-run save and load) to
  the file named by `KR_HASH_DUMP`. Byte-identical cuts dump on the base commit and on the cut and compare with
  `fc.exe` (plain `fc` is Format-Custom in PowerShell). Run:
  `$env:KR_HASH_DUMP="<out>"; build\debug\tests\kr_game_tests.exe "[.hash-dump]"` with `KR_KAM_REMAKE_DIR` set.
  The mission script is copied from `mission_determinism_test.cpp`, whose helpers are file-local.
- **Cut 1.** `World::markLogisticsDirty()` is the only writer of the dirty flag (the WIP branch was finished).
- **Cut 2.** Door and entrance tiles go through `data::tileBelowEntrance` / `data::entranceTile` with
  `toTilePos` (`src/sim/src/footprint_pos.hpp`); the two local `doorOf` lambdas are gone. Five `isIdle` copies are one
  in `src/sim/src/unit_idle.hpp`; the different `group_order.cpp` test is now `isIdleMember`. Left as is:
  world.cpp's corner tile beside the entrance, x-offset-only reads in game, the plan tablet's (+1,+1).
- **Cut 3 (world.cpp cut A).** The save visitor and `hashState` moved to `world_save.cpp`, eleven invariant checks to
  `world_check.cpp`, shared helpers to `src/sim/src/world_internal.hpp`. `world.cpp` 2630 → 1864 lines.
- **ADR-0022** (`content` module, Accepted after review): mission import, world assembly, scenarios and the scenario
  parser leave `game`/`data` for `content` (deps core, data, sim). The review found `render::SavedTerrainLook` in
  the moved headers, so slice S0 moves it to `data` first. overview.md has the module and diagram.

All three cuts: quick suite 1076/1076, hash dump identical to the base taken at b244de8.

## Decisions (orchestrator)

- `content` keeps `--scenario` in every build; scenario_file types change namespace to `kr::content`;
  `world_assembly` will front the planned `sim::WorldBuilder`.
- Shared world.cpp helpers live in one private header rather than being duplicated.
- No golden hash constant in the suite: parallel fix sessions change behaviour often, so the dump is a before/after
  tool, not a pinned value.

## Next

1. Step 4 continues: the shared "go inside a house" sequence (`deliver`, `inn`, `school`, `house_work`,
   `build_task`, `citizen_home`; medium risk, timing), then world.cpp cut B (house lifecycle, fields, command
   `apply` overloads). Mapping slice first, hash dump before and after each.
2. ADR-0022 slices in parallel (disjoint files from the sim cuts): S0, S1a, S1b, then S2–S5 as listed in the ADR.
3. Still open from session 117: canonical command sort, empty-queue save precondition, end-of-tick dirty-rect assert;
   the sim.md open item on events emitted outside `tick()` is confirmed (setup and direct calls in plan.cpp,
   world.cpp destroy/kill paths, unit_death.cpp emit into a buffer the next `tick()` clears; game reads it only after
   ticks, so only direct callers can lose events).
