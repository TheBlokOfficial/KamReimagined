# Slice 19 code map, worker reaction to closed for worker (pinned to main 2b2ddce)

Spec: `docs/design/economy-g5-market-panel.md` D10 (l.147), D12 (l.149), tick sequence (l.162-165). Paths below are
verified from the code; items marked "inference" are not.

## 1. Worker states and per-tick entry

One task variant per unit, `UnitTask = variant<NoTask, VanishTask, MemberOrderTask, DieTask, GoHomeTask, WorkTask,
DeliverTask, BuildTask, EatTask, HungryWalkTask>` (`src/sim/include/kr/sim/unit.hpp:743`). Per-unit entry
`World::updateUnit` (`src/sim/src/unit_walk.cpp:269-384`); order inside one update, after the action step (l.307-333):

```
343-348 free unit inside, home empty, NoTask, idle stay  -> leaveHouse(id)   (same update)
349 updateHungryWalk   350 updateEat   351 updateGoHome   352 updateWork   353 updateDeliver   354 updateBuild
371-379 finishEntry(...) true -> the same five task updates again (not Build) in the tick the unit hides
```

| D10 case | Representation | Handler |
|---|---|---|
| walking home outside | `GoHomeTask{Walk}`, `WalkAction` (or `AbandonWalkAction` while stepping in, `insideOf` set); `Enter` = step in done, inside; `Rest` = inside 5 ticks (`unit.hpp:407-423`) | `updateGoHome` `citizen_home.cpp:30-100` |
| idle outside, homeless | `GoHomeTask{Seek}` | same |
| idle inside | `WorkTask{Rest}` (new `WorkTask{}` made when `NoTask` and `house.worker == id`, `house_work.cpp:772-775`) | `updateWork` `house_work.cpp:762` |
| working inside | `WorkTask{Work, step, ticksLeft}`, house `workState` Work | `house_work.cpp:776-902` |
| working outside | `WorkTask{Field}` with `FieldStep` Leave, GoOut, ToSpot, Check, Pause, Work, BeforeEffect, AfterEffect, Return, Enter, Store (`unit.hpp:472-484`); woodcutter, stonecutter, fisher, farmer, vintner all use it | `updateFieldWork` `house_work.cpp:905-1089` |
| eating | `EatTask{Walk, Enter, Eat, Leave}` (`unit.hpp:699-722`), worker is inside the inn in Enter/Eat/Leave, `insideOf != home` | `updateEat` `inn.cpp:48-127` |
| hungry loop (no inn) | `HungryWalkTask{Stay1, Out, Stand, In, Stay2}` (`unit.hpp:725-742`) | `updateHungryWalk` `inn.cpp:224` |
| dying | `DieTask`, `isDeadOrDying`; `updateUnit:270` returns before everything; a starved unit (condition 0, walking out to die) skips all tasks (`unit_walk.cpp:334-336`, `starve` l.386-414) | |
| barracks recruit | `unit.home` set, `house.worker != id`, on `house.recruits`; `SetClosedForWorker` already refuses barracks (`world.cpp:1244`) | recruit stays with no extra code if the reaction tests `house.worker == id` |

There is no sim code for "rock-throwing" (grep for rock/throw in `src/sim` hits only the terrain generator and the
fisher comment `house_work.cpp:995`). Not verified what the spec means; inference: a tower/warrior state outside this
slice, nothing to guard.

## 2. Leaving, dropping the home

- `World::leaveHouse(id)` `world.cpp:1591-1640`: inside only; picks the tile below the entrance or a free side, sets
  `AbandonWalkAction` plus `startStep` out, so the unit is on the street from that tick; false = door blocked, retry
  next tick. Used by `updateUnit:347`, `startEat` (`inn.cpp:198`), HungryWalk Stay1, field Leave.
- `World::releaseWorker(id)` `world.cpp:1466-1481`: clears `house->worker` (or drops a recruit) and `unit->home`. It
  leaves `insideHouse`, the task and the thought alone.
- `World::abandonWalk(id)` `abandon_walk.cpp:10-25`: false while pushed or exchanging, true turns the action into
  `AbandonWalkAction` (unit finishes the step). Only for `WalkAction`; the callers write
  `!holds_alternative<WalkAction>(action) || abandonWalk(id)` and retry next tick on false.
- Models: `notAcceptRecruit` block `citizen_home.cpp:59-69` (outside, Walk phase: abandon, `unit.home = {}`,
  `*task = GoHomeTask{}`; note it clears `unit.home` but not `house.worker`, fine for a recruit, wrong for a worker, use
  `releaseWorker`); `destroyHouse` P1 `world.cpp:1768-1770` (`releaseWorker(destroyed.worker)` and the units loop).
- Already handled when `unit.home` becomes empty while a task runs: `updateFieldWork` `house_work.cpp:906-913`
  (abandon walk else `NoTask`, thought None), `updateHungryWalk` `inn.cpp:231-235`, `updateGoHome` `citizen_home.cpp:52-58`.
  They do NOT cover a unit inside: `updateHungryWalk` sets `NoTask` after the l.343 block has run, so a worker would
  stand one tick (see 5).
- Closed house is already skipped by `seekHome` (`citizen_home.cpp:139`) and `assignWorker` (`world.cpp:1456`), so a
  dropped worker never picks the same house again; it seeks another (Quest `?`) or stays homeless.

## 3. House animation state

`HouseWorkState{Empty, Idle, Work}` (`house.hpp:47`), field `House::workState`, `workAnimStart` (`house.hpp:115-119`),
both saved (`house.hpp:216`, `world.cpp:2348`). Writers: `house_work.cpp:853` (cycle start, Work), `:900` (cycle end,
Idle), `:960` (field Leave done, Empty), `:1066` (field Enter, Work), `:1084` (Store, Idle); `citizen_home.cpp:92`
(GoHome Enter, Idle). Empty is set only when a field worker walks out; an in-house worker leaving (or being dropped) never
sets it today. Reader: `houseAnimation` `house_work.cpp:1108-1136` (Work animation only when `workState == Work` and a
worker exists), used by `src/game/src/unit_sprites.cpp:499`, drawn in `src/render/src/world_sprite_layer.cpp:34-38`
(Work, Idle or Empty state decides the loop). D12 therefore needs no render change: setting `workState = Empty` (or Idle)
on the drop stops the animation. `updateHouses` (`citizen_home.cpp:103-121`) only counts unstaffed ticks and emits
`HouseUnstaffed` every `kHouseUnstaffedTicks` while `worker.empty()`; D11 asks to suppress the message while closed, but
the event is emitted from here, so a one-line `house.closedForWorker` guard may belong here (decision for the slice).

## 4. Scenario vocabulary today

- Orders: house orders `setDeliveryMode`, `setHouseAccept`, `setRecruitAccept`, `setWareDistribution`, market ones etc.
  (`src/data/src/scenario_file.cpp:445-449, 782-793`; mapped to commands in `src/game/src/scenario.cpp:957-981`,
  enum `scenario_file.hpp:154-156`). `setClosedForWorker` is missing: add an order kind (parser, enum, mapping, same
  shape as `SetRecruitAccept`: `{house}`, toggle, no bool).
- Unit expectations (`scenario_file.cpp:1080-1082`): `alive`, `onTile`, `inside`, `insideHouse`, `fishCount`,
  `condition(Min/Max)`, `eatingIn`, `carrying`, `thought`. Time keys `at`, `by`, `during`.
- House expectations (`:1086-1089`): `destroyed`, `exhausted`, damage, `outputMin/Max`, `inputMin/Max`, `beastAges`,
  `schoolQueue`, `training`, `recruits`, `eaters`, `marketIn/Out`, `deliveryMode`, `pendingMode`. No worker, no
  `workState`, no `closedForWorker`. Hand: `statsHouses` reads `quantity`, `wip`, `open` (`scenario_expect.cpp:617-619`),
  so `open` already shows the close.
- Missing for slice 19 checks: house `worker` (none/set or the unit id), house `workState`, house `closedForWorker`;
  unit `home` (set/none) and maybe `task` name. Slice 19 itself can already assert via `insideHouse`, `onTile`,
  `thought`, `outputMin/Max`, `inputMax`, `open`.

## 5. Where it hooks, and risks

Timing facts: commands apply after the units of tick c (`world.cpp:2018` vs `2022`, per slice-18 map), so the flag is
seen by every unit update of c+1.

Proposed single reaction `World::reactToClosedHome(id, unit)` called in `updateUnit` after the action step and BEFORE the
l.343 block (so the walk-out is in the c+1 update, no stand tick), not repeated in the l.371 `finishEntry` block (a
worker stepping in during c+1 hides at the end of c+1 and leaves in c+2, matching spec l.163-164). Guards: owner not
nature, no group, `!isDeadOrDying`, not starved, `!home.empty()`, home is a closed house with `worker == id` (so a
recruit and a destroyed home pass), task not `EatTask` ("eating finishes first"). Per task:

- inside (`insideHouse`, `insideOf == home`): `releaseWorker`, `task = NoTask{}`, thought None, `workState = Empty` if the
  house's worker was this unit (set Idle then Empty collapses to Empty within c+1); the l.343 block then calls
  `leaveHouse` in the same update. `leaveHouse` false (blocked) retries, since the unit is `home.empty()` and `NoTask`.
- outside walking (`WalkAction`): `abandonWalk` first; on false keep everything and retry next tick (only then
  `releaseWorker`). Same pattern as `citizen_home.cpp:63`.
- outside stepping (`AbandonWalkAction`, in or out): drop home and task; if stepping in, `finishEntry` puts the unit
  inside with no home and `NoTask`, and the l.343 block sends it out in c+2.
- outside idle or in a Field step: drop home, `task = NoTask{}`. Risk: `updateFieldWork` leaves a locked work `StayAction`
  (`anim = Work...`, `house_work.cpp:993, 1019, 1028`) that nothing clears, so the unit would keep the chop or fishing
  pose until a new action; the reaction should set `action = StayAction{}` when the action is not a walk and the unit is
  not stepping (as `replan` does l.938).
- `HungryWalkTask`: treated like Work (drop). `EatTask`: untouched. After the meal `updateEat` sets `NoTask` and the same
  update's `updateGoHome` (l.351) creates `GoHomeTask{Walk}` toward the closed home; the next update's reaction drops it.
  A tick of walk start is visible; avoid by also calling the reaction right after `updateEat` or by testing the closed
  flag in `updateGoHome` where `task->phase` is created (l.44).
- Open case: `EatTask{Walk}` while the worker is still inside its home or walking to the inn counts as eating under the
  rule above; the spec says "eating finishes first" but does not separate walk from meal. Decision for the slice.

Cut-step leftovers (inputs stay consumed, per D10):

- Inside work: inputs are subtracted at cycle start (`house_work.cpp:849-852`), the order is spent at start (l.814, plus
  `lastOrderProduced`), the ware is made only at the end (l.872-899). A cut gives a lost input and no product; nothing
  is "promised", no `wareOut` reservation. A mine's ore tile is only picked, dug at the end (l.878), so a cut digs
  nothing. Beasts age only at the end (l.886). `house.workState` must not stay Work.
- Field work: `fieldEffect` already ran at BeforeEffect or Work (fish), felling the tree, cutting the corn or removing
  a fish (`fishCount`), but the product is stored only at `Store` (l.1075-1083), so a cut in AfterEffect, Return, Enter
  or Store loses the trunk, sheaf, grapes, fish, and the tree or field is gone. Plant/sow promise nothing. The hand
  layers come from the task (`carryingProduct`, `unit.hpp:513`), so they vanish with the task.
- A reserved target is not held in World state (the plan lives in the task), so dropping the task leaves no stale
  reservation. Not verified for the fisher's water-tile use and `canWorkAt` (not read).
- Save/hash: the change adds no state field; a dropped worker is an ordinary homeless unit, so save and replay need no
  new fields.
