# Woodcutter's in-house animation stays on after the worker leaves: diagnosis

Read-only diagnosis from code (no build, no run). Code state: branch `fix/ingame-settings` at `de7ae61d`.

## 1. What the "woodcutter inside" animation is

- The house animation drawn comes from `HouseAnimation.state` (`src/sim/src/house_work.cpp:1142-1146`), which is
  `House::workState` copied verbatim for any house that is not a school; `src/game/src/unit_sprites.cpp:564-567`
  copies it into the draw item.
- The renderer draws `Idle` whenever `state == Idle`, `Smoke` whenever `state == Work`, and `Work1..5` only when
  `state == Work` and the current step's action matches (`src/render/src/world_sprite_layer.cpp:29-41`).
- The woodcutter's hut has no `houseSteps` (`assets_src/houses/work_plans.json:49-52`), so `work` is always
  `nullopt` for it and `Work1..5` are never drawn. `Work` lasts one tick (set at `FieldStep::Enter`,
  `house_work.cpp:1084`, back to `Idle` at `FieldStep::Store`, `house_work.cpp:1103`). The only long-lived in-house
  animation of the hut is therefore **`Idle`**, drawn while `workState == Idle`. (Inference: which picture the
  woodcutter hut's `Idle` holds is in the binary `houses.dat`, not verifiable here; the owner calls it "the woodcutter
  sitting/working inside".)
- `kChopStillFrame` (`house_work.cpp:38-40`, `:245-247`) is the **unit's** held frame of the outdoor chop, not a house
  animation. It is unrelated to this bug.

So the bug is: `House::workState` stays `Idle` while the worker is outside.

## 2. Where workState is set (all writers)

| Line | Write | When |
|---|---|---|
| `house_work.cpp:867`, `:1084` | `Work` | indoor cycle start; field-work return (`FieldStep::Enter`) |
| `house_work.cpp:918`, `:1103` | `Idle` | indoor cycle end; field-work `Store` |
| `house_work.cpp:978` | `Empty` | **only** in `FieldStep::Leave`, when `leaveHouse` succeeds |
| `citizen_home.cpp:136` | `Idle` | `GoHomeTask` `Enter` phase, once inside (worker only) |
| `citizen_home.cpp:204` | `Empty` | `leaveClosedHome` (closed for worker, D10) |

`World::leaveHouse` (`src/sim/src/world_houses.cpp:245-300`) never touches `workState`, and neither do `kill`
(`src/sim/src/unit_death.cpp:29-68`) nor `releaseWorker` (`world_houses.cpp:173-188`).

## 3. Exit paths and which leak

| Exit of the home's worker | Code | workState after exit | Leaks? |
|---|---|---|---|
| To chop / to plant (field work) | `house_work.cpp:975-981` | Empty | no |
| Closed for worker (inside or outside) | `citizen_home.cpp:192-213` | Empty | no |
| House destroyed | `destroyHouse` removes the house | n/a | no |
| **Hungry, inn reachable: goes to eat** | `updateWork` Rest -> `startEat` (`house_work.cpp:800`) -> `leaveHouse` (`inn.cpp:193-195`); a blocked door retries via `leaveIfInside` (`inn.cpp:65`) | stays **Idle** until it comes home (`citizen_home.cpp:136`) | **yes**, for the whole trip and meal |
| **Hungry, no inn (or none reachable): "show hungry" walk** | `startHungryWalk` (`inn.cpp:210-218`), `HungryPhase::Stay1` -> `leaveHouse` (`inn.cpp:237-241`) | stays **Idle**; nothing sets it on the way back either (`inn.cpp:251-264`) | **yes**, while it stands outside, and the loop repeats every ~20-30 ticks inside + the stand outside |
| **Starving to death inside** (condition 0) | `unit_walk.cpp:411-427`: `leaveHouse` then `kill`, which releases the worker | stays **Idle** with no worker; `houseAnimation` returns the stored state when `worker == nullptr` (`house_work.cpp:1145`) | **yes**, permanently until a new worker arrives and later leaves for field work |
| Killed outside (enemy) after a leaking exit | `kill` -> `releaseWorker` | whatever leaked stays | yes, follows from the two hungry rows |

**Root cause.** The house's `Idle` state is cleared only by the field-work exit and by the closed-for-worker exit.
The other three ways a worker leaves its home (to the inn, the hungry walk, starving out) call `leaveHouse` without
setting `workState = Empty`, so the hut keeps showing its `Idle` animation with the woodcutter outside.

**The "sometimes" condition.** The woodcutter is hungry at the moment its Rest ends (condition below
`hungryBelow`). With no inn (typical early game) this is the hungry walk: the `Idle` picture stays while the
woodcutter stands outside the door, and since the walk repeats while it stays hungry, the leak lasts until it eats.
With an inn it lasts from the step out until it is back in. A woodcutter that starves inside leaves the hut in `Idle`
with no worker at all.

## 4. Remake reference (r16397)

- **Observable** `src/houses/KM_Houses.pas:2447-2457`: `hstIdle` removes `haWork1..haSmoke` and adds `haIdle`;
  `hstWork` and `hstEmpty` remove `haIdle`. So `Idle` is visible only while the state is `hstIdle`.
- **Observable** `src/units/tasks/KM_UnitTaskGoEat.pas:110-118`: phase 0 sets `Home.SetState(hstEmpty)` in the same
  tick the worker starts walking out of its home to the inn.
- **Observable** `src/units/tasks/KM_UnitTaskGoOutShowHungry.pas:41-51`: phase 1 starts the walk out and sets
  `hstEmpty`; phase 5 (back inside, the 20+rand(10) stay starts) sets `hstIdle` again.
- **Observable** `src/units/tasks/KM_UnitTaskDie.pas:69-78`: a unit dying while not visible (inside) sets its home
  `hstIdle` then `hstEmpty`, then walks out.
- **Observable** `src/units/tasks/KM_UnitTaskMining.pas:247-251`: field work sets `hstEmpty` on the walk out (our
  `house_work.cpp:978` matches).
- **Observable** `src/units/KM_Units.pas:568-596`: closed for worker sets `hstEmpty` (inside: `hstIdle` then
  `hstEmpty`), matching `citizen_home.cpp:204`.
- **Internal**: Remake sets the state per task rather than in one exit routine.

Remake never shows `Idle` with the worker outside; ours does, so this is a bug, not a kept behaviour. No later
`Changelog.txt` entry was checked for this point (not needed: r16397 already behaves as above).

## 5. Minimal fix

1. `World::leaveHouse` (`world_houses.cpp:245`): when the unit steps out of its own home and is that home's worker
   (`unit->insideOf == unit->home && house->worker == id`), set `house->workState = HouseWorkState::Empty` (needs a
   non-const `House*`). Clearing to `Empty` also drops Work/Smoke, which Remake gets from `hstIdle` then `hstEmpty`.
   This covers the inn, hungry walk and starvation exits in the very tick of the step out, the same tick Remake sets
   it, and is a no-op for serfs, recruits (`worker != id`) and the closed-for-worker exit (already released).
   `house_work.cpp:978` becomes redundant (may stay or go).
2. `HungryPhase::In` (`inn.cpp:252-264`), where the unit is back inside and `Stay2` starts: set the home's
   `workState = Idle` when the unit is its worker (Remake phase 5). Without it the hut would stay `Empty` while the
   hungry worker sits inside between walks. (The eat return is already covered by `citizen_home.cpp:136`.)

Alternative: set `Empty` at each caller like Remake (startEat, Stay1, starvation). More places to keep in step; the
central one in `leaveHouse` removes the class of bug. Recommended: central.

Why it removes the cause: the state now follows the worker's presence at the one place every exit goes through,
instead of at one of five exit paths.

## 6. Saved / hashed state

- `House::workState` is saved and hashed (`House::visit`, `src/sim/include/kr/sim/house.hpp:225-226`, used by the
  save and the `HashArchive`, `world.hpp:718-728`). The fix changes values written into it, not the layout: **no
  save version or schema change**.
- Hash values of runs with a hungry worker change. No world-level golden hash constants were found in `tests/`
  (only core/data/terrain constants), so no expected test to update is known; a determinism test comparing two runs
  is unaffected.
- `workState` drives only drawing and `houseWorkSound` (`citizen_home.cpp:36-67`, needs `Work`), so no gameplay rule
  changes.
- Old saves taken in the leaked state reload leaked; they self-heal at the worker's next entry (`Idle`) and next exit
  (`Empty`). No migration needed.

## 7. Scenario to pin it (ADR-0017)

Vocabulary exists: unit `condition`, unit `eatingIn` / `insideHouse`, house `workState` / `hasWorker`
(`src/content/include/kr/content/scenario_file.hpp:155-157`, `:326-341`, `:359-365`;
`tests/data/scenarios/README.md:348`). **No missing vocabulary.**

- `inn_worker_leaves_house_empty.json`: copy `tests/data/scenarios/closed_worker_eating_seated.json` (carpenter,
  condition 380, sawmill at [10,6], inn with bread at [10,14]; seated about 360-470) without the close order, and
  expect `{ "at": 400, "unit": "carpenter", "eatingIn": "inn" }` plus
  `{ "at": 400, "house": "mill", "workState": "empty" }`. Today the second reads `idle`. (A sawmill without logs
  rests idle, so the worker reliably goes from Rest straight to eating; a woodcutter would go planting on grass
  first. The leak is house-type independent.)
- `hungry_walk_house_empty.json`: the same without an inn; expect, during the stand outside,
  `"unit": "carpenter", "insideHouse": false` with `"house": "mill", "workState": "empty"`, and after re-entry
  `insideHouse: true` with `workState: "idle"`. Exact ticks to be measured in our sim (as the existing scenario did).
- Optional: starvation inside (condition small, no inn, no food): `"house": "mill", "hasWorker": false,
  "workState": "empty"` by a deadline.

## 8. Files and size (read/write)

| File | Read | Write |
|---|---|---|
| `src/sim/src/world_houses.cpp` (`leaveHouse`, :245-300) | ~60 | ~6 |
| `src/sim/src/inn.cpp` (`updateHungryWalk` In phase, :220-280) | ~60 | ~5 |
| `src/sim/src/house_work.cpp` (:975-981, optional cleanup) | ~10 | ~2 |
| `tests/data/scenarios/` two new files from the template (45 lines) | ~60 | ~100 |
| `tests/data/scenarios/README.md` scenario list, if it indexes files | ~30 | ~4 |

Size: **~220/~120** lines, one `sim` slice, fits one agent.

## 9. If the owner's case is not this

Candidate conditions to try in game, from most to least likely:
1. Woodcutter hungry, no inn: watch the door; the hut keeps its `Idle` picture while it stands outside (this note).
2. Woodcutter hungry with an inn: `Idle` picture during the walk to the inn and the meal.
3. Woodcutter starving to death: picture stays with no worker.
Anything else (e.g. leak right after a chop or plant trip, or after a save/load with a well-fed woodcutter) is not
explained by the code read here and would need a repro save.
