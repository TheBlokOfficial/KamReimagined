# 2026-11-11: session 85, G3 implementation 3 (slice #5)

## Scope

- In scope: G3 slice #5 (general target kinds, path-cost search area, stonemason and stone dig), split into 5a, 5b
  and 5c-1 to 5c-3. Independent slices ran in parallel in worktrees.
- Out of scope: #6 onward.

## Done

- **5a** (`6ca34e9`, merged `cfa8bb6`): `FieldAction` and `data::FieldWorkKind` gained Stone, Fish, CornCut, CornSow
  and Wine (append-only, one constexpr conversion). Dispatch is per kind in house_work.cpp: `planFieldWork` switches
  on the house's first kind (the woodcutter's search is `planWoodcutterWork`), plus `canWorkAt`, `workFacing`,
  `workStillFrame` and `fieldEffect`. `carryingTrunk` became `carryingProduct`. The walk hand layers moved to data
  (`walkOut`, `walkBack`, `walkBackEmpty` per fieldWork entry), so `UnitSnapshot` now takes the houses and the economy
  table. No save change.
- **5b** (`8aa9897`, merged `ce71d1c`): `walkAreaWithin` (walk_area.hpp): Dijkstra over Walk tiles, 5 straight and 7
  diagonal, `canStepDiagonal` respected, a local window and a bucket queue, result in row-major order.
- **5c-1** (`cf865b2`, merged `6e41a44`): scenario tile expectations `deposit` (`none`, `stone:3`, `gold:exhausted`)
  and `kind` (a terrain kind name, resolved at scenario load, not at parse).
- **5c-2** (`49e6647`, merged `1340a88`): `digStone` (stone_dig.hpp), the single seam for the dig's terrain effect.
  It lowers one stage, flattens with the new `ignoreElevate` flatten option, and at exhaustion clears the deposit and
  sets the four corners to `stoneGroundKind`: the first of the stand tile's bottom-left, bottom-right, top-left and
  top-right corner kinds among Grass, CoastSand, Dirt, Snow and SnowOnDirt, else Grass.
- **5c-3** (`9e99c0e`, merged `1cba7ab`): the quarry plan (`fieldRange` 16, stone 8 cycles, `produces` stone, house
  steps w1, w2 ×9, w5), `planStoneWork` (output gate at 5 for fresh searches, uniform draw), Stone cases in the
  dispatch, and Store handing over to the in-house Work phase for houses with house steps. A failed dig skips the
  house steps. Scenarios `quarry_dig.json` and `quarry_dig_last.json`: dug at tick 204, back inside at 297, 3 stone
  at 490.
- Quick suite: 998/998 on `main` after the last merge.

## Open

- Render's stage-1 stone ground pick uses tile (x, y+1) only when its four corners are one kind, while `digStone`
  takes the first matching corner. On mixed ground the last stone piece and the ground left after it can differ.
  #6 reworks the exhausted look and should align the two.
- `canWorkAt` for Stone checks the stand by walk connectivity and lock, not by re-running the range search, because
  it runs every tick of the walk.
- The quarry raises no `HouseExhausted` when the stone is gone; that is #14.
- Leftovers from 4c are still open: the local `ore` names in `build_query.cpp:146` and the `state_archive_test`
  helper, and a render test of the stage-1 ground pick.
- Many old `worktree-agent-*` branches from earlier sessions remain in the repository; deleting them is the owner's
  call.

## Next sessions

1. **#6**: the exhausted stone look: clean ground, transitions around tiles with a deposit, and the cost of
   recomputing them. Legacy maps only; a fresh mapping slice first. The owner then compares the look in game.
   Owner observation from the 5c test map: at exhaustion the plain-grass tiles left and upper-left of the stone
   change rotation, because `setVertexKind` drops the saved look of every tile sharing a changed corner and render
   re-picks variant and rotation by hash. #6 should let a neighbour whose drawn ground does not change keep its
   saved tile and rotation.

## State

- Branch `main` pushed; the session branches are merged and deleted.
- Not reviewed: `c45fb84..main`, about 18,200 added lines in `src`.
- Owner checks in game: the stonemason at a mountain (target choice, animations, the mountain lowering and
  vanishing).
