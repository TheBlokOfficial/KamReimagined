# 2026-11-09: session 73, G2 implementation 8 (G2-11b-2 to G2-14a)

## Scope

- In scope: G2-11b-2 and the merge of `feat/sim-g2-builder-delivery`, G2-12 (corn, wine), G2-13 (mission), G2-14
  (scenario vocabulary for construction).
- Out of scope: G2-14b onwards; the session stopped at the main-context notice point after G2-14a.

## Done

- **G2-11b-2** (`8db679b`, merged `2f15743`): the carrier walks within 1.42 of the builder; a builder more than 1.5
  from the saved `DeliverTask::aim` is followed through the walk's pending goal; beside it a 5-tick hand-over calls
  `handOverBuildWare`, refused → another 5 ticks. A walk that ends short (builder moved less than 1.5) walks again
  instead of abandoning. Save v43.
- **G2-12a** (`53548b7`, merged `6046bfd`): the FieldWork machine is per kind (`fieldWorkSteps`, `fieldWorkWaitStep`,
  `fieldWorkLock` in `unit.hpp`). Corn: each of the 10 hits is its own step, so no hit counter and no save change;
  field registered through the new `World::setField`, which `insertMissionField` also uses.
- **G2-12b** (`a642a51`, merged `7aa1def`): wine with its wood demand on the shared builder-demand path; phase 7 writes
  the wine stage 0 object (54) and registers the field via `setField`.
- **Fix** (`ab3dcff`): a builder's offer check read the door's WalkRoad area, which a one-tile road never gets
  (`labelWalkConnect` drops one-tile areas, faithful); it now reads the WalkRoad flag (research RF §4 line 126).
- **G2-13** (`10320bf`, merged `e422460`): mission fields and the X7 flatten under mission houses were already in the
  importer (`mission_terrain.cpp:placeHouse`); only `SET_HOUSE_REPAIR_MODE` was added (last house of the current hand,
  cleared by `SET_CURR_PLAYER` and a rejected `SET_HOUSE`).
- **G2-14a** (`37c527a`, merged `057b727`): scenario orders name `group` or `hand`; new kinds `housePlan`,
  `fieldPlan`, `removeHousePlan`, `removeFieldPlan`, `repair`; scenario `build_road_plan.json`; README updated.
- Quick suite: 959/959 on `main`.

## Decisions

- Corn hits as steps instead of a saved hit counter.
- The builder offer needs the door tile to be road (flag), not a road area.
- Scenario plan orders share the tick-sorted order list with group orders; the hand is checked at translation.
- G2-12 and G2-14 split into a/b(/c) slices; G2-12b had no mapping slice (the file it changed is ~245 lines and the
  previous implementer's notes were exact).

## Open

- The sim stores no terrain tile ids: corn's plowed tile 62 and wine's soil 55 are not written anywhere; render or game
  must draw them from the field registry and dig state (G2-17/G2-18 or G3).
- Sim passability ignores `cropField`, so animal masks do not change when a field appears.
- Untested: the F9 quirk (a serf arriving during dig2 skips the wait) and the carrier retry path; the 219-tick wine
  minimum is lower when the wood arrives during phase 4 (by the same F9 mechanism) — check against the spec in the
  review session.
- The carrier does not face the builder (direction helpers are private to `group_order.cpp`, `house_attack.cpp`).
- `delivery_target.cpp`: builder records are not taken over by a better carrier (`TODO(G2-later)`).
- Whether Remake keeps the previous `fLastHouse` after a rejected `SET_HOUSE` (we clear it).
- Session 72's open items still stand.

## Next sessions

1. **G2-14b**: a `tile` subject in scenario expectations (overlay, lock, field kind and stage at a tile) and house
   build state and progress conditions (the reserved `construction` key on setup houses stays out unless needed);
   then scenarios for road, corn and wine ticks (F1, F3, F4, design list §10 items 6 and 16). Mapping slice first:
   `scenario_file.cpp` `readExpect` 623-819, `scenario_expect.cpp` `checkArea` 319-351 and `check` 354-383.
2. G2-14c, the measured hit-tick scenario (S13), needs a measurement in the original; ask the owner.
3. G2-15 onwards (build menu, cursor, render).

## State

- Branch: `main` pushed at the session-end docs commit; all session branches merged.
- Not reviewed: `c45fb84..main`, grown by this session's ~700 added lines in `src`.
