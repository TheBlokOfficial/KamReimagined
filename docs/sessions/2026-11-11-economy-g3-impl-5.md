# 2026-11-11: session 87, G3 implementation 5 (slices #8b, #8c)

## Done

- **8b** (merged `81c7f5c`): `FieldStages::cornRipenAt`/`wineRipenAt` and per-stage `missionDraw` in map_objects.json
  (`c0f6d36`); field growth wheel in `src/sim/src/field_growth.cpp`, separate from the tree wheel, run after
  `growTrees`, rebuilt in `rebuildCaches`, never saved; `setField` queues growing tiles, visits drop stale ones lazily
  (`6c91854`). New public `World::placeField(TilePos, FieldKind, age, stubble)`; `insertMissionField` ends in it.
  Scenario vocabulary: setup list `fields` and tile expectation `fieldAge`. Scenarios `field_corn_growth` and
  `field_wine_growth` measured exactly: corn ripe at 6001..6200, wine at 4601..4800 (`8551baa`).
- **8c** (merged `1d43298`): mission field age = stage `fromAge` + draw below `missionDraw`, `RngKey` domain
  `Terrain = 9`, subject tile, nonce 0. Wine stage 1 always 8, as in Remake. Pinned in `tests/game/original_map_test.cpp`.
  The loader rejects a `missionDraw` that leaves its stage (`fb08f68`).
- Design note W2–W4 corrected from Remake (`e0588d8`): near list measured from the tile below the entrance, the lock
  rule, and the facing (walk-in direction, else the first direction with more than 1 frame).
- Quick suite: 1007/1007 on `main`.

## Open

- **8d (F6)**, not done: `cropField` from the registry instead of tile looks (`mission_terrain.cpp:84-87`, also `isField`
  at 403, 542-552, `keepStandingFields` 596-615), plus the load check. The lambda runs before a `World` exists, so it
  must read `m_result.fields`; a design point.
- **#9 farmer**, researched, not started. Remake answers: candidates within walk range 10 of the tile below the
  entrance; any overlay excludes a corn tile; a tile with a unit whose action is locked is excluded; age 0 sow, 255 cut,
  one pool, cut dropped when corn output ≥ 5; near `dx²+dy² ≤ 25` first. Cut: WalkTool / Work ×6 / WalkBooty; sow:
  Walk / Work1 ×10 / Walk; effect at the end of the work animation, after-work delay 0. A cut target found at age 0 on
  arrival becomes a sow (Work1, 10 cycles, no corn) and walks back with WalkTool. Code: `FieldAction::CornCut/CornSow`
  exist; stubs in `house_work.cpp` (`canWorkAt` 219-239, `planFieldWork` 242-259, `fieldEffect` 263-283,
  `planStoneWork` 285-315 is the model); Work animation is hard-coded at `house_work.cpp:634,642`, so a per-kind work
  action is needed in work_plans.json. No farm entry exists in work_plans.json. Split: 9a sim+data, 9b scenarios.
- **Two owner bugs, not fixed** (agents stopped for budget): (1) a serf delivering a plank or stone to a construction
  site: the ware leaves his hands, a pause, then appears on the site; in Remake both happen in the same tick. (2)
  dragging road plans: a newly crossed tile first shows the placeable gizmo, then the X and plan; in Remake the plan
  shows at once. Branch `fix/game-road-drag-flicker` (worktree under `.claude/worktrees/`) holds unfinished work;
  check old branches `fix/game-plan-flash`/`fix/game-plan-flicker` for a prior house-plan solution.
- Leftovers: `setTreeObject` now also writes field objects (rename candidate); one worktree
  (`agent-ae7ece24100acecee`) could not be removed (permission denied), plus many old `worktree-agent-*` checkouts.

## Next sessions

1. The two owner bugs above.
2. #9a farmer (fresh mapping slice first), then 9b scenarios (harvest trip, sow-only at 5 corn, cut → sow retarget).
3. 8d (F6).

## State

- `main` pushed. Not reviewed: `c45fb84..main`, about 19,000 added lines in `src`.
- Owner checks in game: fields grow and change look; mission fields ripen scattered.
