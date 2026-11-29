# 2026-11-20: session 119, door glue, doorOf and ADR-0022 S0–S1b

## Done

- **Door glue.** `src/sim/src/door_walk.hpp` holds `doorOf(world, house)` (tile below the entrance), `stepToDoor`
  (one tick of the way in: `enterHouse` at the door, else `walkUnitTo`; returns Entering, Held, Walking or NoRoute
  and writes nothing else) and `leaveIfInside` (the pure go-out guard). `enterHouse`/`leaveHouse` themselves were
  already shared. `stepToDoor` serves inn.cpp's two walks; citizen_home `walkHome` and house_work's field Return keep
  their own code (a pre-check or a `StayAction` write sits between the door test and the walk, so the call would not
  be simpler); deliver.cpp uses only `doorOf` and `leaveIfInside`. All 26 copies of the entrance-tile expression in
  `sim` now call `doorOf`.
- **ADR-0022 S0, S1a, S1b.** `data::SavedTerrainLook` (with `render::terrainLookFits` as the free check); the
  `content` module with `original_map`, `world_assembly`, `mission_terrain`, `mission_units`, `scenario`,
  `scenario_expect` and `scenario_file` in `kr::content`; tests in `tests/content/`. `data`'s `json_fields.hpp`
  became public (`kr/data/json_fields.hpp`) because the scenario parser uses it. The content tests block links
  `render` for the three `terrainLookFits` checks in `original_map_test`; `content` itself does not.
- **Hash dump** now lives in `tests/content/state_hash_dump_test.cpp`: run
  `$env:KR_HASH_DUMP="<out>"; build\debug\tests\kr_content_tests.exe "[.hash-dump]"`. Every sim slice and the merged
  `main` (50bbe4a) dumped identical to the base taken at 3292331; quick suite 1076/1076, build warning-free.
- **World.cpp cut B map**, [world-cut-b.md](../archive/recon/code-quality-recon/world-cut-b.md), with its four choices
  accepted. The cut was not started: the user ended the session.

## Decisions (orchestrator)

- Door helpers are free functions over `World&` in a private header, so `world.hpp` did not change.
- `json_fields.hpp` public in `data` rather than duplicated in `content`.
- Cut B: the place/complete half (`insertBuiltHouse`, `completeSite`, `unlockReleasedHouses`) moves with the
  lifecycle, `demolishHouse` stays with the commands, `SetUnitChoice` and the terrain applies move, names
  `world_houses.cpp`, `world_fields.cpp`, `world_commands.cpp`.

## Next

1. World.cpp cut B (opus implementer from world-cut-b.md, hash dump before and after; base: dump `main` first).
2. ADR-0022 S2–S5 in parallel with it (disjoint files).
3. Still open from session 117: canonical command sort, empty-queue save precondition, end-of-tick dirty-rect assert.
4. The programme now has an end point set by the user (roadmap, "Ocena i punkt końca"): cut B, S2–S5, step 6, and
   step 5 only as far as phase 4 needs; then a heat-map rerun, and back to the game.
5. About 100 stale agent worktrees from earlier sessions sit in `.claude/worktrees/`; deleting them is the user's call.
