# 2026-11-11: session 86, G3 implementation 4 (slices #6, #7, #8a)

## Scope

- In scope: G3 slice #6 (exhausted stone look), #7 (miners, split into 7a data, 7b sim, 7c scenarios) and the first
  part of #8 (field age), which was split into 8a, 8b and 8c in the roadmap.
- Out of scope: 8b onward.

## Done

- **#6** (`f120fd6`, merged `4f18d0a`): `sim::stoneGroundOfCorners` (stone_dig.hpp) is the one rule for the ground
  under the last stone piece. Sim's `stoneGroundKind` and render's stage-1 pick in `depositTileLook` both call it.
  `tileLook` now keeps a saved map look when it is a plain tile of one kind (`TerrainStyle::isPlainLookOf`) and all
  four current corners are that kind, so grass neighbours of a spent stone keep their map variant and rotation.
  Relabel cost (design Open 5): `PassabilityCache::update` relabels the whole map only when a tile's flags change, so
  an exhaustion costs one full relabel. That is the same path as placing a house, so nothing changed.
- **7a** (`ec0fbb2`): optional `oreArea` (`data::OreArea`: ore, left, top, right, bottom) on the work plan and
  `HouseEconomy`. Plans for `coal_mine`, `iron_mine` and `gold_mine` are in work_plans.json.
- **7b** (`1af5fa6`, merged with 7a in `945c919`): `oreCandidates` and `digOre` (ore_dig.hpp). The ore pick runs at
  cycle start in `updateWork`, uses one `PlanTarget` draw, and is kept in `WorkTask.target`. The dig at the end of
  the house work gates the ware. When there is no ore, the house is flagged exhausted through the woodcutter's
  existing `HouseExhausted` path. Shrink margins are measured from the unclipped rect.
- **7c** (`098e097`, merged `e9543ba`): scenarios `coal_mine_dig`, `coal_mine_last`, `iron_mine_last` and
  `coal_mine_shared`. The first coal comes at tick 417 and the first iron at 401. In the shared case two mines share
  one last tile and the total output is 1. Measured ticks are in each file's description.
- **8a** (`227165c`, merged `39d59ab`): `FieldEntry` holds `age` and `stubble`. The look comes from
  `data::fieldStageIndex` over `fromAge` thresholds in map_objects.json, used by sim, `fieldAllowed`, render and the
  `fieldStage` expectation. Mission stages map to each stage's first age in `missionFieldEntry` (world.cpp), the
  seam for 8c. `kWorldSaveVersion` is 46.
- Remake research for F5: mission fields always get a random age on load, the stage's first age plus a draw below
  half the gap to the next stage. Ripe stages get 31 (corn) or 24 (wine). Design note F5 and Open 1 were corrected.
- Quick suite: 1005/1005 on `main`.

## Open

- Owner decision, session 86: a ripe mission field imports as 255 (deviation #36), not as Remake's 31/24. This
  applies only to fields a mission places as ripe; growing fields ripen as in Remake. 8c implements it.
- `fieldAllowed` rejects stubble at any age other than 0. This fits cut corn (age 0 with stubble); the farmer slice
  #9 should keep it.
- Wine ages 25..254 never occur (25 jumps to 255). They would show stage 2.
- Leftovers from 4c and 5 are unchanged (local `ore` names in `build_query.cpp:146`, the `state_archive_test`
  helper, a render test of the stage-1 ground pick, `canWorkAt` for Stone by connectivity, old `worktree-agent-*`
  branches).

## Next sessions

1. **8b**: the field growth wheel. It holds 200 buckets at phase `tile % 200`, keeps growing tiles only, is rebuilt
   from the registry on load and is not saved. It runs beside `growTrees` before units (`tree_growth.cpp:140-166` is
   the model, called at `world.cpp:1488`). Corn jumps from 32 to 255 and wine from 25 to 255. Growth writes the
   derived tile and object and marks Field dirty. Add the scenario vocabulary `fieldAge` (setup and expectation) first,
   then a measured scenario for corn sow to ripe at 6001..6200 ticks and wine at 4601..4800. A fresh mapping slice
   comes first.
2. **8c**: random mission ages in `missionFieldEntry` with a stateless `RngKey` (domain terrain, subject tile), and
   ripe mission fields at 255 (deviation #36). F6: feed `cropField` from the registry instead of tile looks
   (`mission_terrain.cpp:84-87`) and add the load check. Pin the mapping with a unit test.
3. Then #9, the farmer, which owns cut and sow (F4).

## State

- Branch `main` pushed; the session branches are merged and deleted.
- Not reviewed: `c45fb84..main`, about 18,500 added lines in `src`.
- Owner checks in game: the stone exhaustion look, miners in the three mines, and unchanged mission fields.
