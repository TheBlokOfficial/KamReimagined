# F4 map: a unit killed mid-step dies in place

Mapping note (2026-12-09), read-only. Paths relative to `D:\Projekty\KamReimagined`; `ref:` = `D:\Projekty\kam_remake_ref`
(c24539f, behaviour reference only). Start: `actor-model-comparison.md` §1.5, §2 (Evidence F4), §4 slice 1.

## 1. Cause (verified in code)

`kill` -> `startDying` replaces the action with a locked animated Die stay and the task with `DieTask`, and leaves
`tile/next/step/stepTotal` alone. `updateUnit` then keeps running for a dying unit (`updateDying` returns true after the
kill tick) and runs three step-related blocks that move the corpse.

Excerpt, `src/sim/src/unit_death.cpp:92-103` (`startDying`) and `:105-127` (`updateDying`):

```
void World::startDying(EntityId<Unit> id, Unit& unit) {
    releaseFightVertex(unit);
    unit.action = StayAction{.ticksLeft = 0, .locked = true, .anim = data::UnitAction::Die, .animate = true};
    unit.task = DieTask{.phase = DiePhase::Animating, .startTick = m_tick};
    unit.animStep = 0;
    if (dieTicks(unit) == 0) { removeUnit(id, unit); }
}
bool World::updateDying(...) {
    ... PendingExchange branch (108-115): completes a due step, returns true while unit.exchanging ...
    if (m_tick == die.startTick) { return false; }
    if (m_tick - die.startTick >= dieTicks(unit)) { removeUnit(id, unit); return false; }
    return true;            // <- the rest of updateUnit runs for the corpse
}
```

Excerpts, `src/sim/src/unit_walk.cpp` (`updateUnit`), the three sites that move a corpse:

- `:285-288` `const bool arrived = unit.stepTotal > 0 && unit.step == unit.stepTotal; if (arrived) completeStep(unit);` (tile := next, step := 0).
- `:297-304` step-0 diagonal block: `advance = m_vertexOccupancy.canCross(...); if (advance) m_vertexOccupancy.enter(...)`.
- `:364-375` `if (advance && unit.isStepping()) { ++unit.step; if (!animated && !Fight) ++unit.animStep; }` (comment at 364-366 names "a corpse ending its step").

Other readers of the step offset:

- Render position: `src/sim/src/snapshot.cpp:16-33` (`positionOnAxis`: `start + (to-from)*step/stepTotal`), written at `:97-98`. The game interpolates two snapshots (`src/game/src/unit_sprites.cpp:71`). A frozen `step` gives a constant position, so render needs no change (inference from reading; renderer path for corpses not run).
- Logical tile (sight, ranges): `unit.hpp:897-899` `logicalTile()`; projectile lead `projectile.cpp:75-86`, `combat_detect.cpp:83-86` (read the same fields; a frozen corpse is a stationary target there).
- Corpse tile: event `UnitDied.tile = unit->next` (`unit_death.cpp:35-36`), `UnitRemoved.tile = unit.next` (`:144`), tile release `vanish` `src/sim/src/animal_steer.cpp:146-154` (`m_occupancy.clear(unit.next)`, vertex leave only when `step > 0` and diagonal).
- Validity: `world_check.cpp:19-32` `isValidStep` accepts `1 <= step <= stepTotal` at any step, so a frozen mid-step corpse loads.

## 2. Spec rows

| Row | Rule | Remake | Ours today |
|---|---|---|---|
| F4-1 | Death interrupts a walk mid-step at once (action dropped, `PositionF` not moved again) | `ref:src/units/KM_Units.pas:1569-1575` (DoKill, SetAction(nil)); `ref:src/units/tasks/KM_UnitTaskDie.pas:34-39, 80-86` (locked Die stay); stay never writes `PositionF` (`KM_UnitActionStay.pas`); paint at `PositionF` `KM_Units.pas:503-504, 2699` | step keeps running, corpse slides to `next` |
| F4-2 | Exception: during an exchange step the kill waits (`fKillASAP`) | `ref:KM_Units.pas:1555-1562, 2573-2581` | `DieTask{PendingExchange}`, `unit_death.cpp:62-64, 107-116`; keep |
| F4-3 | Corpse keeps `PositionNext` reserved until `CloseUnit` | (comparison §2) | `next` stays occupied until `vanish` (`animal_steer.cpp:153`); keep |
| F4-4 | Step state at death: frozen, `tile` stays, `next` reserved | inference | change: no `completeStep`, no `++step`, no vertex entry for a dying unit |

Trap to handle: a corpse whose diagonal step is at `step == 0` (reserved, vertex not yet taken): the block at
`unit_walk.cpp:297-304` would take the vertex for the corpse, and `vanish` leaves it only when `step > 0`, so the
vertex would leak. The freeze must skip that block too. A kill at `step == stepTotal` (arrival pending): decide
complete-then-stand (tile := next) in `startDying`; it is the only case with a defined tile (open question 1).

## 3. Change shape (write)

1. `unit_walk.cpp` `updateUnit`: after `updateDying` returns true, treat the unit as dying: skip `completeStep` (285-288),
   the step-0 vertex block (297-304) and the `++step/++animStep` of the step (370-375); keep the animated-stay branch
   (376-379). One local `const bool dying = holds<DieTask>(task) && phase == Animating` (name of the phase check from
   `isDeadOrDying`, `unit.hpp`), about 10 lines. `PendingExchange` must still advance (its step is a live exchange).
2. `startDying`: if `step == stepTotal && stepTotal > 0` call `completeStep` (decision 1). A comment fixing the rule.
3. Update the stale comment at `unit_walk.cpp:364-366` ("a corpse ending its step") and the comment at `:285-290` if it
   mentions dying.
4. Docs: `actor-model-comparison.md` row F4 pointer, status.md row (owner Polish file; the implementer ticks it).

Save/hash: no layout change (`Unit::visit`, `unit.hpp:903-939` already writes step fields; `isValidStep` accepts the
frozen state). No schema fingerprint or save version bump. Per-tick state hashes of runs that kill a stepping unit
change (that is the intended behaviour change); any test that pins such a hash or tick-anchor changes with it (the
anchors found in `tests/sim` kill standing units: `combat_hp_test.cpp:142-158, 176-188`, so none expected; the full
sim suite must be run to find the rest).

## 4. Scenario vocabulary (ADR-0017, `docs/architecture/content/scenario/vocabulary-tables.md:67-78`)

Existing: death by starvation of a walking unit needs no new order (a woodcutter with `condition` k on a field walk;
cf. `tests/data/scenarios/starvation_dies_outside.json`, `starvation_serf_dies.json`; unit expectations `alive`,
`onTile`, `insideHouse`, `during`/`at`, `src/content/include/kr/content/scenario_file.hpp:329-344`). Combat kills
(`attackUnit`) work too but the tick is hard to pin.

Missing: the unit subject has only `onTile` (integer tile); the evaluator cannot read a mid-step position. Add to
`ScenarioUnitExpect` one key, e.g. `"position": [x100, y100]` (hundredths of a tile, `unitPositionX/Y`,
`snapshot.hpp:27-28` converted from `core::Fixed` raw; same unit as the group distance keys, `scenario_expect_table.cpp`
`parseDistance`), exact, plus optionally `"stepping": true|false` (`unit.isStepping()`). Rows to touch per the how-to:
`scenario_file.hpp` (struct), `scenario_expect_table.cpp` (a parse row and a check next to `onTile`, `:975-988`, with the
parse helper at `:252`), `tests/content/scenario_file_test.cpp` (parse case), `tests/data/scenarios/README.md`. No
`ScenarioTrack` change: two `during` entries with the same measured position express "does not move"; the position is
measured once and written into the file, as the repo does with ticks.

Scenario to add: `tests/data/scenarios/unit_killed_mid_step_stays.json`: woodcutter walking out of its hut to a tree,
`condition` set so the hunger hit lands mid-step, `checks.stall` false. Expect: `alive` true while the corpse lies,
`position` identical on every tick of the Die animation (`during`), `alive` false after `Count(Die)` ticks. The tick
and position are measured by running it once (needs the runner; build included in the estimate).

## 5. Tests

- Add: the scenario above (it is the critical test: a regression of the slide shows as a position change).
- Add (C++, `tests/sim/unit_walk_test.cpp`): none beyond the scenario, except a diagonal case if the scenario is
  straight: a corpse killed at step 0 of a diagonal leaves the vertex occupancy clean after removal (state-hash and
  `VertexOccupancy::rebuild` check run in debug). One case, about 25 lines.
- Change: none expected; run `tests/sim` (combat_*, group_order_test, world_save_*), `tests/content` scenario files.
- Not tested (CLAUDE.md): render pixels.

## 6. Size and fit

| | lines |
|---|---|
| Read beyond the excerpts | `unit_walk.cpp:266-393` (130, excerpts partly cover), `unit_death.cpp:29-127` (100), `unit.hpp` DieTask/isDeadOrDying (~40), `scenario_expect_table.cpp:240-260, 960-1000` (~70), `scenario_file.hpp:329-344`, `scenario_parse_*` for the unit key (~60), a sample scenario (~40), `scenario_file_test.cpp` one case (~40), `README.md` of scenarios (~40) = about 450 |
| Write | sim ~15, content ~45, test ~25, scenario ~50, docs ~10 = about 145 |

Size `450/145`. Estimate 450 lines read at ~13 tokens = 6k, 145 written ~3k, plus tool overhead: ~15k on top of the
fixed ~88k + ~40k build = ~143k of 150k. Fits an opus agent, tightly. No split needed if the scenario runner build is
incremental; if the first scenario run needs a second measure-and-rewrite cycle the margin is gone, so give the agent
the measured numbers by pointing it at the existing starvation scenarios as templates.

## 7. Open questions

1. A kill at `step == stepTotal`: complete the step (corpse on `next`, a standing corpse) or freeze at the last node
   position? Recommendation: complete (the position equals `next` either way; `tile == next` keeps `isStepping` false).
2. Does the owner want `position` in hundredths of a tile or the raw `core::Fixed`? Recommendation: hundredths, as the
   group distance keys.
3. Not verified: a Remake corpse killed mid-step visually (inferred from code only).
