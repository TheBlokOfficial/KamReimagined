# Unit actions today vs the owner's actor model

Research note (2026-12-09). Read-only. Paths are relative to `D:\Projekty\KamReimagined` unless prefixed `ref:`
(`D:\Projekty\kam_remake_ref`, checkout `c24539f`, read as behaviour reference only). "Verified" means read in code;
"Inference" is marked.

## 1. Current design

### 1.1 Representation

- One `Pool<Unit>` for people and animals; `Unit` is a plain record (`src/sim/include/kr/sim/unit.hpp:827-940`).
  Animal vs person is decided by owner (`isAnimal`, `unit.hpp:949`), warrior vs citizen by the type table
  (`unit_kind.hpp`). No class per kind: citizens, soldiers and animals share the record and the update loop.
- Step state lives on `Unit`, not in an action: `tile`, `next`, `step`, `stepTotal`, `exchanging`
  (`unit.hpp:830-834`). `isStepping()` is `next != tile` (`unit.hpp:880`). Every moving action (walk, steer, storm,
  abandon-walk, house entry/exit) shares these fields.
- Two POD variants per unit (ADR-0002 pkt 7), saved by alternative index, append-only:
  - `UnitAction` (`unit.hpp:300-301`): `StayAction`, `WalkAction`, `SteerAction`, `FightAction`,
    `AbandonWalkAction`, `StormAction`. `StayAction{ticksLeft, locked, anim, animate}` (`unit.hpp:96-114`) is the
    generic "do an animation for N ticks": idle, work cycle steps, dig, hit a site, house attack swings
    (`house_attack.cpp:113-217`), the corpse (`unit_death.cpp:96-97`).
  - `UnitTask` (`unit.hpp:747-748`): `NoTask`, `VanishTask`, `MemberOrderTask`, `DieTask`, `GoHomeTask`, `WorkTask`,
    `DeliverTask`, `BuildTask`, `EatTask`, `HungryWalkTask`, each an explicit phase enum plus counters.
- Locking: `Unit::isBusy()` (`unit.hpp:884-893`) = storm, locked fight, locked stay. Interruptibility:
  `canInterruptAction` (`combat_policy.cpp:64-78`) and the walk's `canBeInterrupted` (`unit_walk.cpp:29-37`: on a
  node, not pushed, no agreed exchange).

### 1.2 Layers (as built)

```
 Commands (player/AI) ──► World::apply (end of tick)
        │
 Groups  updateGroups (group_order.cpp:~740-792): formation, checkForFight, orders
        │   writes MemberOrderTask.pending; takeMemberOrder (group_order.cpp:628-717)
        │   replaces the action when canInterruptAction allows, else waits / sets walk.newTarget
        ▼
 Units   updateUnits (unit_walk.cpp:254-264): people by slot, then animals
   updateUnit (unit_walk.cpp:268-393), per unit, per tick:
     1 dying / starve         4 ACTION: stay | walk | steer | fight | storm | abandon
     2 enemy check (periodic) 5 TASKS (every tick, each checks its own phase):
     3 arrival completeStep      houseAttack, leaveClosedHome, hungry, eat, goHome,
                                 work, deliver, build   ── write unit.action directly
                              6 ++step / ++animStep    7 finishEntry (+ tasks again)
        │                          │
        ▼                          ▼
 Pathfinder (planRoute, unit_walk.cpp:135-185)   Occupancy / VertexOccupancy (derived)
```

There is no separate "controller" object: tasks, groups, the interaction code and `kill` all assign `unit.action`
directly (62 writes in 18 files; `startStep/completeStep` called from 5 files). Pushing writes another unit's action
(`unit_interaction.cpp:349`).

### 1.3 Scheduling and committing a step

- `updateWalk` (`unit_walk.cpp:458-509`) decides only on a node: `if (unit.isStepping()) return true;` (line 459-461).
  On the node: pending new goal (`takeNewGoal`), goal reached, route end, side-step smoothing, obstacle check
  (may re-route), exchange, held tile → `interact` and wait, else `startStep`.
- `startStep` (`unit_walk.cpp:513-525`) commits at once: sets `direction/next/step=0/stepTotal`, clears the old tile,
  places the new one (immediate reservation, lower slot wins), enters the diagonal vertex.
- Each stepping tick `++step` (`unit_walk.cpp:370-375`); on `step == stepTotal` the next update calls `completeStep`
  (`unit_walk.cpp:447-456`) and in the same update decides and starts the next step: no idle tick between steps.
- Step durations are integers per type (`UnitDefinitions::stepTicksOf`, `unit.hpp:82-85`): 10/14 ticks at speed 24.

### 1.4 Decisions mid-action

- A walking unit cannot re-decide mid-step: new goals are stored (`walk.newTarget`, `unit.hpp:171-172`; set by
  `takeMemberOrder`, `group_order.cpp:705-716`) and applied on the next node. Enemy checks need
  `canBeInterrupted` (on node) (`unit_walk.cpp:430-445`); the arrival check holds the walk for the tick when an enemy
  is seen (`unit_walk.cpp:289-291`). A pending `Fight` order starts only on a node (`group_order.cpp:683-688`).
  A victim answers an attack only if it is itself interruptible (`combat_fight.cpp:127-130`).
- House attack / storm orders on a walking unit turn the walk into `AbandonWalkAction` (finish the step, then stand;
  `group_order.cpp:645, 666`; `unit_walk.cpp:333-338`).
- Steer (animals) decides only when not stepping (`animal_steer.cpp:86`).
- Stays: unlocked stays are interrupted freely (enemy check, orders, push); locked ones not. A locked fight is left
  only by a forced order to a ranged unit (`combat_policy.cpp:77`).
- Tasks, however, are not gated by action end: every task update runs every tick and inspects the action itself
  (e.g. `updateWork`, `updateDeliver`), so a task can overwrite an action at any tick it chooses.

### 1.5 Interrupts

| Event | What happens | Where |
|---|---|---|
| Death (hit, hunger, fish end) | `kill`: events, leave group, release links; animal → locked stay + `VanishTask`; exchanging → `DieTask{PendingExchange}` waits for the exchange step; else `startDying`: locked animated Die stay, **step fields untouched** | `unit_death.cpp:29-68, 92-103` |
| Dying unit mid-step | `updateDying` returns "continue" after the kill tick, so `updateUnit` still completes the arrival and `++step` (`unit_walk.cpp:285-287, 370-371`): the corpse keeps sliding to `next` (comment "a corpse ending its step", `unit_walk.cpp:364-366`; `UnitDied.tile = next`, `unit_death.cpp:36`) | `unit_death.cpp:105-127` |
| Starvation inside a house | walks out first, dies on the first update outside | `unit_walk.cpp:395-428` |
| Enemy seen | `fightEnemy` replaces the action (only when interruptible) | `combat_fight.cpp:89-131` |
| Blocked path | wait on node, interaction rows (push, exchange, side step, re-route, give up) | `unit_interaction.cpp:204+`, `unit_walk.cpp:480-505` |
| House destroyed | `destroyHouse` clears `insideOf`; a unit stepping in lands on its tile (`finishEntry`, `world_houses.cpp:215-224`); one inside is evicted at once (`evictWorker`, `world_houses.cpp:346+`) | `world_houses.cpp` |
| Group order | pending until `canInterruptAction`; walk redirected on next node | `group_order.cpp:628-717` |

### 1.6 Citizens, soldiers, animals

Shared: `Unit`, step fields, `updateUnit`, `WalkAction`, occupancy, death. Soldiers add `MemberOrderTask` (group
layer), `FightAction`, `StormAction`, enemy checks (only group members search, `unit_walk.cpp:433`). Citizens add the
economy tasks. Animals use `SteerAction` and `VanishTask`, are updated after people (`unit_walk.cpp:255`). No per-kind
"allowed actions" set exists; what a kind does is decided by which task/controller code touches it.

### 1.7 Pathfinding hook

`walkUnitTo` / `startWalkTo` → `planRoute` → `m_pathfinder.findRoute(PathView, RouteQuery)` (`unit_walk.cpp:86-185`);
the route is stored as direction bytes in `WalkAction::route`. Re-routing around obstacles: `checkForObstacle`
(avoidLocked). Callers (tasks, groups, `door_walk.hpp:28-35`) see only `walkUnitTo` returning bool and later the walk
turning into a stay — already a high-level "go to A/B" abstraction.

### 1.8 Save and hash

`Unit::visit` (`unit.hpp:903-939`) serialises every field including the step and both variants by index
(`detail::visitVariant`, `unit.hpp:796-814`); save and per-tick hash share `World::visit`
(`world_save.cpp:561-564`); a schema fingerprint covers every alternative (`world_save.cpp:57-73`). Occupancy and
vertex occupancy are derived, rebuilt on load and checked in debug. Any change of action/task layout is a save
format change.

## 2. Remake r16397 behaviour that constrains the model

- **Observable: walkers decide only on nodes.** `TKMUnitActionWalkTo.Execute` does arrival work only when
  `PositionF` reached the node (`ref:src/units/actions/KM_UnitActionWalkTo.pas:1179`); following a target, new
  destination, enemy check all sit inside that block (1197-1218). `CanBeInterrupted` = on node and not exchanging
  (1377-1380, 342-346). A soldier never changes target or starts a fight mid-step.
- **Observable: no idle tick between steps.** Arrival and next step start in the same `Execute` (1179-1305).
- **Internal (matches owner's idea): one action at a time; the task runs only when the action ends.**
  `TKMUnit.UpdateState`: `arActContinues` exits before the task (`ref:src/units/KM_Units.pas:2652-2657`); the task
  runs after `arActDone` (2667-2678). Layers named in the comment 2564-2567 (action, task, unit-specific).
- **Internal: per-kind action sets exist** as animation types: `SupportsAction` raises on an unsupported action
  (`ref:src/res/KM_ResUnits.pas:283-294`, `KM_Units.pas:1786-1790`). Close to the owner's "set of actions per kind".
- **Interrupt rules per action** (`CanBeInterrupted`): stay = not locked (`KM_UnitActionStay.pas:136-139`); fight =
  ranged and forced, or not locked (`KM_UnitActionFight.pas:388-391`); storm/go-in-out = not locked
  (`KM_UnitActionStormAttack.pas:217-220`, `KM_UnitActionGoInOut.pas:515-518`); abandon-walk = step done
  (`KM_UnitActionAbandonWalk.pas:125-128`).
- **Observable: death interrupts mid-step immediately**, except during an exchange step (kill postponed via
  `fKillASAP`, `KM_Units.pas:1555-1562`, executed at 2573-2581). `DoKill` drops the action (`SetAction(nil)`,
  1569-1575) and `TKMTaskDie.Create` sets the locked Die stay in the same call for a visible unit
  (`ref:src/units/tasks/KM_UnitTaskDie.pas:34-39, 80-86`). A stay never moves `PositionF` (`KM_UnitActionStay.pas`,
  no write to it), and units are painted at `PositionF` (`KM_Units.pas:503-504, 2699`). Therefore the corpse of a
  unit killed mid-step lies where it was, between tiles, and does not slide (Inference from code, not watched in
  game).
- **Evidence F4** (`docs/status.md:50`): our corpse slides because the step is kept running after death (§1.5). Root
  cause is in `sim` (step fields not frozen by `startDying`, `++step` continues), not only in render; the fix in either
  model is "death stops the step where it is" plus a rule for which tile the corpse holds (Remake keeps
  `PositionNext` reserved until `CloseUnit`).
- **Observable: house destroyed while inside** puts the unit on a tile next update (`KM_Units.pas:2208-2221`).

## 3. Comparison with the owner's actor model

| Owner's point | Today | Verdict |
|---|---|---|
| Every unit is an actor on one tile | Yes: one `Unit` record, tile + reserved `next`; animals on tiles too (deviation from vertex movement) | Matches |
| Per-kind action set | No explicit set; kind is implied by which code drives the unit; Remake has `SupportsAction` | Adopt: a data-driven allowed-action mask per type, asserted when an action starts |
| One action at a time, with a duration | One action variant, yes; but `WalkAction` spans a whole route, stays carry work animations, durations partly in tasks (`ticksLeft` in `WorkTask`, `BuildTask`) | Adjust: make the step (straight/diagonal) the atomic action; keep "walk a route" as a controller above it |
| No re-decision during an action | True for steps (node-only decisions), fights (locked), storm; false for tasks, which run every tick and may overwrite any action | Adopt: tasks/controllers run only when the action ends or an interrupt fires, as Remake does |
| Explicit interrupts per action | Implicit: `isBusy`, `canInterruptAction`, `canBeInterrupted`, special cases in `kill`, `takeMemberOrder`, `abandonWalk` | Adopt: each action declares its interrupt set (death, forced order, push, house lost), one gate function |
| Higher systems never touch action internals | Partly: `walkUnitTo` is high-level, but 18 files write `unit.action` and 5 drive steps; pushes write another unit's action | Adopt: one actor API (`startAction`, `requestInterrupt`), controllers call only it |
| State tree per actor | Flat phase enums per task (`unit.hpp:394-748`); groups above | Keep flat phase machines (they are save-friendly and match Remake's tasks); a "tree" = controller stack task → action is enough |

Where the owner's model must be adjusted for the original's timing:

1. **Same-tick chaining.** An action that ends must let the controller start the next in the same update (no idle tick
   between steps, Remake 1179-1305; finishEntry runs the task in the hide tick, `unit_walk.cpp:380-388`). But a walk a
   task creates in tick T moves in T+1 (`unit_walk.cpp:266-267`). The scheduler needs both rules explicitly.
2. **Waiting is an action, not a failed step.** A blocked walker waits on the node and re-decides every tick
   (interaction rows); model it as a 1-tick `Wait` that the walk controller may replace each tick, or the push/exchange
   timing breaks.
3. **Coupled actions.** An exchange is one step shared by two actors; death during it is postponed (Remake 1555-1562).
   Push is one actor starting an action on another. The model needs a "joint action" or a request the pushed actor's
   gate accepts.
4. **Death interrupts everything at once, mid-step included** (except an exchange), freezing position. A step must
   therefore store its progress so a corpse can stay between tiles (and the renderer must keep the frozen offset).
5. **Unlocked stays are interruptible by default** (idle, after-fight stay, house-attack stays,
   `combat_policy.cpp:69-75`), and a forced order may break a ranged unit's locked fight. "No interrupt unless
   declared" must include these declarations.
6. **Periodic checks while standing** (enemy check every N ticks, steer turns) are controller polls during an
   interruptible action, not new decisions inside a running step.

Criteria:

- Determinism: equal; both are integer, slot-ordered. A single action gate reduces order-dependent writes (fewer
  places that change an action mid-tick) — a gain.
- Modularity / testability: owner's model better: one gate and per-action interrupt tables can be unit-tested and
  expressed in scenarios; today interrupt rules are spread across ~10 functions.
- Performance: neutral; a per-step action object costs nothing more than today's step fields if kept POD.
- Simplicity: better once built; the transition is costly because tasks encode timing in their own `ticksLeft`.
- Fidelity: neutral to better: Remake itself runs tasks only on action end; today's every-tick task updates needed
  many hand-placed order rules (comments on order in `unit_walk.cpp:266-388`).

## 4. Verdict and recommendation

The current design is already close to the owner's model at the bottom (one action, node-only decisions, locked
actions, high-level `walkUnitTo`) and diverges at the top (tasks run every tick and write actions anywhere; no
per-kind action set; interrupts implicit). Do not rebuild from scratch. Refactor toward the actor model in place,
keeping the save layout versioned:

Adopt: per-type allowed-action mask (data file); one action gate (`startAction` / `interrupt(reason)`) with
per-action interrupt sets; tasks/groups as controllers invoked on action end or interrupt; step as the atomic movement
action with route-walk as a controller.
Adjust: same-tick chaining rules; Wait as an action; joint exchange step; death freezes the step (fixes F4); unlocked
stays interruptible.
Keep: POD variants and flat phase enums (save and hash friendly), immediate tile reservation, slot order.

Size and risk (estimate): the movement/combat/economy unit code is ~8.3k lines in 26 files (`unit_walk`,
`unit_interaction`, `group_order`, `house_work`, `deliver`, `build_*`, `world_houses`, …) with ~50 test files in
`tests/sim`. A full rebuild is high risk (timing anchors in tests, save format v-bump, every economy task touched).
Suggested slices, each green on `main`:

1. F4 fix alone: death freezes the step (sim) + render keeps the offset; corpse tile rule from Remake. Small.
2. Action gate: route every `unit.action =` write through one function with an interrupt reason; no behaviour change,
   tests unchanged. Medium, mechanical.
3. Per-type action mask from data, asserted in the gate. Small.
4. Controllers on action end: convert one task at a time (start with `GoHomeTask`, then `EatTask`, `DeliverTask`,
   `WorkTask`, `BuildTask`), each keeping its timing anchors. Medium each.
5. Split `WalkAction` into a step action + route controller; Wait action; joint exchange. Largest and riskiest
   (interaction rows, push tests); last, and only if slices 2-4 show the gain.

Not verified: the renderer's interpolation path for corpses; the exact in-game look of a Remake corpse killed
mid-step (inferred from code).

## 5. Blocked movement

Question (owner, 2026-12-09): a troop moving A to B jams, soldiers wait behind one who does not move and only later
walk around; citizens on roads too. How often does a unit decide, and what happens when its next tile is held?
Tags: Observable = player can see it; Internal = implementation. Tick = 100 ms (10 Hz, `docs/architecture/overview.md:67`;
Remake `SPEED_PACE_DEFAULT` 100 ms, `docs/research/kam-remake/architecture.md:62`).

### 5.1 Our `sim` today

Decision points (verified):

- Per tile, not per tick: `updateWalk` returns at once while `isStepping()` (`src/sim/src/unit_walk.cpp:458-461`). A
  step is 10 ticks straight / 14 diagonal (this note 1.3). On arrival the next decision runs in the same update, no idle
  tick (`unit_walk.cpp:447-509`).
- A blocked unit stands on its node and re-decides **every tick** (`unit_walk.cpp:501-505` calls `interact`). So the
  wait is counted in ticks by `WalkAction::interactionCount` (`unit.hpp:175`), reset to 0 when a step starts
  (`stepTaken`, `unit.hpp:188`).

Blocked-step ladder, first row that decides wins (`unit_interaction.cpp:207-220`; thresholds
`assets_src/units/movement.json:4-11`; count = own count, or max(own, opponent's walk) unless own goal blocked,
`unit_interaction.cpp:65-71`):

| Row | Rule | Threshold (ticks) | Source |
|---|---|---|---|
| 0a-0d | wait, uncounted: crossed diagonal vertex in use; tile reserved by a unit not yet on it; opponent is an animal; doorway (row empty) | none | `unit_interaction.cpp:248-298` |
| 1 | a pusher waits while its pushed unit leaves | uncounted | `:303-314` |
| 2 push | opponent idle (unlocked Stay, not stepping, not animal) is sent aside by `getOutOfTheWay`; pusher waits | count >= 1 (0.1 s) | `:319-352`, json `push` |
| 3 exchange | head-on opponent standing on node: swap, both start in next tick; or opponent in `Waiting` status (count >= 40): forced swap by injecting our tile into its route | count >= 0 head-on; opponent waiting needs its count >= 40 (4 s) | `:358-379`, json `exchange`, `waiting` |
| 4 | pushed walker waits and counts, at 10 picks another tile | 10 (1 s) | `:384-403` |
| 5 dodge | a unit beside the blocked tile (left/right) that wants our tile swaps with us | count 5, then every 8 | `:409-442`, json `dodge` |
| 6 avoid | re-plan avoiding busy units; only if the blocker is `isBusy` (work, fight, storm) | count 10, then every 50 | `:458-497`, json `avoid` |
| 7 side step | step to a free tile beside the blocker and toward the node after it, random pick among best | count 10, then every 15 | `:503-558`, json `sideStep` |
| 8 | wait; count +1; status Trying, or Waiting from count 40 | n/a | `:618-632` |

Also: a tile that is truly impassable (not occupied) triggers side step at once, else re-route
(`checkForObstacle`, `:560-587`).

Troop targets: each member gets one slot tile, `slotOf(group, i)`, matched by an optimal assignment
(`group_order.cpp:574-594`, `formation_assignment.cpp`), and a `MemberOrderTask` with `orderTile = slot`; if the slot is
not exact (off map, impassable, other walk-connect area) it walks to `closestTile` (`group_order.cpp:599-622, 696-697`).
Each member then walks its own route; routes are planned without regard to other units (`planRoute(... avoid=false)`,
`:575-576`), so members do collide with each other and with idle members. A member standing on its slot is an idle
`Stay`, hence pushable. While members walk, `checkOrderDone` sends an idle member that is off its slot or a pushed one
back to its slot, at most `pushbackLimit` times per order (`group_order.cpp:953-988`).

Why a front soldier may not move (verified rules, the situation itself inferred, not watched):

1. It reached its slot and is idle: pushed after 1 tick (row 2), then returns to the slot (pushback counter). Brief.
2. It waits itself, blocked by someone ahead: it is a `Walk`, not pushable; the one behind can only wait. Its own
   exits come at count 10 (side step) and 5/13/21 (dodge, only if a unit beside it wants its tile). The follower's
   count is `max(own, opponent's)`, so both reach 10 together (about 1 s) before anyone side-steps.
3. It was pushed (`Pushed`): stands up to 10 ticks counting before choosing another tile (row 4).
4. It is reserved ahead: the tile it moves to is held by a unit not yet there: uncounted wait (0b).
5. Chain: each link needs its own 1-10 ticks, they are resolved one after another (slot order inside a tick), so a
   column of n units can take up to about n x 1 s to clear (Inference).
6. A busy blocker (work, fight) cannot be pushed; avoid starts only at count 10.

### 5.2 KaM Remake r16397

Constants `ref:src/units/actions/KM_UnitActionWalkTo.pas:125-131`: EXCHANGE 0, PUSH 1, PUSHED 10, DODGE 5 / every 8,
AVOID 10 / every 50, SIDESTEP 10 / every 15, WAITING 40 (all ticks, Internal numbers, Observable effects).

- Decision per node, the blocked unit re-decides each tick: `DoUnitInteraction` ref:1012-1080, called from the walk
  `Execute` only when the next node is due (1289-1292). Count reset to 0 on a free step (1292). Observable: a soldier
  standing still in front of a blocker for 0.1 to ~1.5 s is normal Remake behaviour.
- Row order identical to ours: vertex wait 1021, unit-less reservation wait 1037-1043, animal 1046, house
  entry/exit wait 1054, pushing 1066, push 1067 (713-751, idle = unlocked `Stay`), exchange 1068 (754-813, forced only
  vs `kisWaiting`, i.e. count >= 40 at 1076), pushed 1069 (818-843), dodge 1071 (846-901), avoid 1072 (906-960,
  busy blocker only), side step 1073 (964-988), then Inc count 1079.
- `GetOutOfTheWay` (ref:`src/terrain/KM_Terrain.pas:3963-4048`): weights 40 free, +1 pushable, -0.3 jam, +2 random.
- Is the waiting intentional? Internal: yes, written as "TIMEOUT / FREQ" memo (ref:991-998) and the top-of-file
  memo, with expensive solutions (avoid, side step) throttled for CPU ("FindSideStepPosition is CPU intensive", 972).
  The first wait before a side step is 10 ticks = 1 s, then retried each 1.5 s; for an idle blocker 0.1 s.

### 5.3 Differences and fixes

Finding: the interaction ladder, thresholds and push/exchange rules in `sim` are a row-for-row port of Remake (the code
comments cite the Remake function for each row), and `deviations.md` #50 states military movement is as in r16397.
The jam the owner sees is therefore most likely the original's own behaviour, not a port bug (Inference: not
measured in a running game). Differences found (small):

| Difference | Effect | Where |
|---|---|---|
| Doorway row 0d is empty (`waitDoorway` returns Pass); Remake waits uncounted for a unit entering or leaving a house (ref:1054) | citizens beside houses count up and may side-step or push earlier than in the original | `unit_interaction.cpp:296-298` |
| `getOutOfTheWay` passability: ours `passabilityOf(type)`, Remake maps road to walk (ref:`KM_UnitActionWalkTo.pas:734-736`) | citizens pushed off a road may be offered fewer tiles; not verified for our type table | `unit_interaction.cpp:707` |
| Our weight uses integer jam and random; same shape | none visible | `unit_interaction.cpp:725-727` |

Fix candidates:

A. Keep the original's observable behaviour (no owner approval): (1) fill row 0d to match Remake; (2) verify the
citizen passability mapping; (3) add scenario tests for column of 8 units through a corridor and a troop arriving on
shared slots, recording the clear time, so the owner's "jam" is measured against what Remake would do (needs the
reference expectations from the research docs, since Remake is never run).
B. Visible improvement, needs owner approval and a `deviations.md` entry (#44 says look for a port bug first, no new
mechanics; #50 says military as r16397): (1) lower the thresholds, e.g. side step `after` 10 to about 3 and the
blocked unit with a busy or waiting blocker looking for a free beside tile at once; (2) a follower behind a waiting
walker moving in the same direction takes a free diagonal immediately (no 1 s count); (3) let a unit that waits for a
walker with the same goal stay in column (queue) instead of going around; (4) plan member routes with other
idle members' tiles as a cost (`avoid=true`) so they route around a standing unit from the start; (5) stagger the
slot assignment so front-row slots are filled first. Risk: each changes timing, `movement.json` values and multiplayer
parity with Remake-derived tests; (1) is data only.

Not verified: how long jams really last in game; the unit type passability table; scenario coverage of columns.
