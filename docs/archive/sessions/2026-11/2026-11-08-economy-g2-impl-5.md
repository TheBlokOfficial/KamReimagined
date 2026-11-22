# 2026-11-08: session 70, G2 implementation 5 (G2-8b, G2-9a to G2-9c)

## Scope

- In scope: G2-8b, the G2-9 code map and split, G2-9a, G2-9b, G2-9c.
- Out of scope: G2-9d onwards; the session stopped at the main-context notice point after G2-9c.

## Done

- **G2-8b** (`b9c64df`): `DemandImportance` renumbered High4 = 0, Norm = 1; `Bid::importance` and `Pair::importance`
  compared first in `better`; a non-Done target is High4. Set in the pass (loop A, loop B pair choice),
  `findNewTarget`, `findBetterTarget`, and both `takeOrderFrom` bid sites. `findBetterTarget` also skips candidates
  less important than the current target, so a lost exact route cannot hand a High4 delivery to a Norm demand (L19).
- **G2-9 map** (`21b0358`): `docs/archive/recon/economy-recon/g2-9-construction-map.md`, split 9a to 9e plus rubble, decisions
  in §7.
- **G2-9a** (`b84092a`): `BuildPhase::Approach`/`Hit` (appended), `BuildTask` fields `hitSpots` (u64 mask),
  `hitSpot`, `hitsLeft`, `hitStage`; new `build_hit.cpp`; `assignBuilder(unit, EntityId<House> site)` with the
  `maxBuilders` cap (builders counted from tasks, `linkBuilder` takes a nullable plan builder field);
  `builderLinksHold` checks hitting tasks; `WorkSalt::HitSpot = 7`; save version 39. Hit cycle 5+6+1 ticks, 5 hits per
  spot, 59 ticks from Hit start to the next Approach. A walk to a spot that fails ends the task. `digWalkMask` applies
  only before Approach, so a hitting builder walks around the site.
- **G2-9b** (`81e61d2`): the hit lands at the swing start: band start takes a ware of the phase (slot 0 wood, slot 1
  stone), +5 progress, Stone at woodCost·50; dry check at each wind-up ends the task; `lockSiteFootprint` turns the
  footprint House at the first Stone hit and moves units off it with `standOutside` (keeps the task, resets the
  action, skips units mid-step or dying); `houseHealth(id)` (int32 max for a Done type without `houseMaxHealth`, 0 for
  a dead house); woodCost 0 goes to Stone at the walk-out end.
- **G2-9c** (`eee9d8d`): `completeSite(House&)`: Done, House lock, slots 0..1 asserted zero, input demand, unlocks,
  diagonal objects, logistics flag, every hitting builder released (`releasePlanBuilder`). Called at the last hit and
  at the walk-out end of a zero-cost type. Diagonal tiles follow Remake (`KM_Houses.pas:703-716`): the tile below the
  entrance and the one to its right, objects that are `diagonalBlocked`, not trees, not field entries.
- Quick suite 929/929 after the last merge.

## Decisions

- The gaps of the G2-9 map are taken as recommended (§7). The owner accepted gap 3: a Fenced site left without a
  builder becomes a job and the next builder resumes at the first tile not yet Digged.
- G2-9 is ~470 lines, not ~280: split into 9a to 9e; rubble (also for destroyed Done houses, implemented nowhere yet)
  is its own slice G2-9f.
- S22 uses `standOutside`, not `evictWorker` (which drops the task and can kill the unit).

## Open

- No builder takes a site on its own until G2-9d; only tests call `assignBuilder(unit, site)`.
- `completeSite` matches the site's builders by comparing `House` addresses (the pool has no id from a reference);
  correct but worth a look in the review session.
- A felled tree holds its stump during the fall, where Remake holds a fall object, so the diagonal clear at completion
  could remove a falling tree's stump that Remake would keep.
- Untested: the diagonal object clear, zero-cost completion (covered only by the dig tests running that path), hit
  spot duplicates from notched footprints, the `woodCost == 0` Stone start.
- Session 69's open items still stand (`pushOffDugTile` cannot fire, `digWalkable` builds a mask per step, the
  `World` ctor's empty ware table, `house_panel.cpp` slot display unchecked).

## Next sessions

1. **G2-9d** (site jobs in `build_assign.cpp`: S17 eligibility, +500 per builder already on the site, `maxBuilders`
   job entries, the Fenced orphan site resuming its dig, early return widened); map §4 row 9d and gaps 3, 6, 8. The
   `Supply` test helper waits for `task() == nullptr` after the walk-out and breaks once the builder takes the site:
   make it wait for `buildState == Wood`. Mapping slice first.
2. G2-9e (site damage: destroyed at damage ≥ progress, wares lost, entrance road), then G2-9f (rubble, research
   first).
3. Owner check of G1 in game and the review session `c45fb84..main`, when the owner picks them.

## State

- Branch: `main`, pushed.
- Tests: quick suite 929/929.
- Not reviewed: `c45fb84..main`, grown by this session's ~650 added lines in `src` and `tests`.
