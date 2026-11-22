# 2026-11-03: session 59, G1 woodcutter and economy scenarios

## Scope

- In scope: G1-7a and G1-7b (woodcutter) from the roadmap queue, economy vocabulary for scenario tests.
- Out of scope: logistics and delivery (G1-8, G1-9), UI and render (G1-10), the door-step fix found in game (G1-4c,
  next), G2 research, the review session.

## Done

All code went through feature branches, a warning-free build and green quick and scenario suites, then was merged
into `main` and pushed.

- G1-7a1, sapling data: `saplings` in `map_objects.json`, tree type from the four vertex kinds of a tile
  (`World::treeTypeAt`, deviation #33), `World::canPlantAt` (T5), `World::pickSapling`. `fb5dd2e`.
- G1-7a2, the plan: range, chop or plant, tree and spot choice (T1–T4, C7) in `WorkTask` phase `Field` with
  `FieldAction`, `target`, `stand`, `sapling`; save version 26. `400f5df`.
- G1-7b1, field automaton: `FieldStep` (Leave … Store) in `updateFieldWork`, `carryingTrunk()` for render; the range
  is `fieldRange` in `work_plans.json`. `820f225`.
- G1-7b2, robustness: replan on a lost target (C5), lock and clear-around checks (T2), planting re-check (C4),
  `HouseExhausted` event and flag (H6); save version 27. `2cdc5d5`.
- Scenario vocabulary: `houses[].wares` (replaces the unsupported `stock`), house `outputMin/Max`, `inputMin/Max`,
  `exhausted`, an `area` subject with `treesMin/Max`, `saplingsMin/Max`, unit `insideHouse`; palette `grown_tree`.
  `de45350`, `5a6845e`.
- Scenarios `woodcutter_chop`, `woodcutter_plant`, `woodcutter_shared_tree`, `woodcutter_exhausted` replace the
  hand-built field cases in `tests/sim/woodcutter_plan_test.cpp`. `a4afdc6`.
- Research note [economy-house-go-in-out.md](../../../research/kam-remake/economy-house-go-in-out.md): Remake's door step
  and citizen walk layers compared with ours. `7c58e7c`.
- CLAUDE.md Tests: sim behaviour is tested as scenario files, not as worlds built by hand. `81985a6`.
- Quick suite 849/849, scenarios 19/19 on `2126115`.

## Decisions

- Deviation #33 (user): the tree type for planting comes from the vertex kinds, not the tile id table.
- `fieldRange` sits at plan level in `work_plans.json`, required when `fieldWork` is present.
- Exhausted (H6): any tree in `World::trees()` within range counts, without reachability or species checks; the
  flag is set when the plan sets out to fell with no tree in range.
- Two woodcutters may still pick the same tree while both walk, as in Remake; the later one replans on arrival.
- Scenario "tree" = a tile in `World::trees()` (saplings included, stumps excluded).

## User decisions

- Deviation #33 accepted (vertex kinds, consistent with passability).
- Tests of sim behaviour go into headless scenarios (ADR-0017); a hand-built Catch2 world hid a working automaton
  behind two setup errors.

## Found in game (owner)

- The woodcutter vanishes on the tile below the entrance; Remake walks it onto the entrance tile and hides it on the
  last tick. Exit appears on the street tile and stands still for the door time. Gap and Remake rules in the research
  note above.
- Citizens walk without a hand: Remake draws a body plus a hand layer chosen by the work phase; we draw the body only.
- The chop shows only swings: no tree fall animation, and nothing distinct in the 10 ticks before the fall and the
  20 after it. What Remake plays in those phases is not researched yet.

## Open

- Slices returned partial 5 of 11 times this session; see the report. A process change may follow.
- Sapling species and planting: crop fields are not tracked, so Remake's "no field above, left, above-left" check is
  missing (G2).
- The comment at `src/sim/src/house_work.cpp:239` ("no spot to plant is no exhaustion") contradicts the code.
- Road connectivity 8 vs 4 neighbours, market `accepts`, kills inside houses, saving between `destroyHouse` and the
  sweep, `map_objects.json` read twice: as in session 58.

## Next sessions

1. **G1-4c door step**, then G1-8a in the [roadmap](../../../roadmap.md) queue. Read this note, the research note above
   and [ADR-0015](../../../decisions/0015-economy-g1.md).
2. G1-10b render (hand layer, full chop, tree fall) can run in parallel with the sim slices once its research exists.

## Next briefs

### G1-4c: door step

```
Agent: heliotrop:implementer, model opus; branch fix/economy-door-step
Goal: entering and leaving a house as in Remake (docs/research/kam-remake/economy-house-go-in-out.md): going in,
  the unit walks street tile -> entrance tile (dirN, one normal step), drawn, hidden on the last tick on the
  entrance tile; going out, it appears on the entrance tile and walks to the street tile (S, or SW/SE sidestep).
  The entrance tile is held while walking in, the street tile from the start of the exit. Exit with the street tile
  taken: free left or right neighbour (Work-domain RNG when both), else push an idle allied unit, else wait inside.
Facts: today enterHouse sets insideHouse on the street tile (world.cpp ~429-440, house_work.cpp ~383-388) and
  placementOf hides it (game/unit_sprites.cpp ~138); leaveHouse puts it on the street tile and it stands doorTicks
  (world.cpp ~442-467, house_work.cpp ~313-328). Used by GoHomeTask (citizen_home.cpp) and the field automaton.
Tests: scenarios — unit onTile entrance during the step and insideHouse after; a blocked street tile sidesteps.
Size: <= ~120 production lines; the push of an idle ally may be its own slice if it does not fit.
```

### G1-10b research first: woodcutter render

```
Agent: heliotrop:researcher, model sonnet; note docs/research/kam-remake/economy-woodcutter-render.md
Questions: which unit.dat slot each woodcutter phase draws (walk out, chop Work, the 10 ticks before the fall, the
  20 after, walk back, plant) and which hand layer goes with each walk; how the falling tree is drawn (mapelem
  animation, length, when the stump appears). Start from economy-house-go-in-out.md and economy-work-task.md.
```

## State

- Branch: `main` `7c58e7c` plus this session's documents; pushed.
- Tests: quick suite 849/849, scenarios 19/19.
- Not reviewed: `c45fb84..main` +21502/−9291 lines, 304 files (this session +1719/−112, 40 files).
