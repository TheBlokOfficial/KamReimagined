# Step and walk action

Part of the movement architecture (README.md in the parent directory). Code: `unit_walk.cpp` (`updateUnits`,
`updateUnit`, `updateWalk`, `startStep`, `completeStep`, `stand`, `checkForEnemy`), `WalkAction` and the step fields of
`Unit` in `unit.hpp`, `stepTicksOf` in `movement_rules.cpp`. The `Unit` record is
[../units/unit-record.md](../units/unit-record.md); how the route is made is
[../pathfinding/route-goals.md](../pathfinding/route-goals.md).

## What it does

A unit moves tile by tile. A step reserves the next tile at its start and takes a fixed number of ticks; decisions
(new goal, enemy, goal reached, obstacle) are taken only on a node, never inside a step. The step is integer state; no
position is stored (the snapshot derives the position along the step).

## Step state (on `Unit`)

- `tile`: the tile the unit is on; `next`: the reserved tile (`next == tile` when standing, `isStepping()` is
  `next != tile`); `step` and `stepTotal`: ticks done and ticks of this step, fixed when the step starts.
- Between ticks `step == stepTotal > 0` means an arrival not yet processed: the next update of the unit completes it
  (`completeStep`: leave the diagonal vertex, `tile = next`, step fields to 0) and, in the same update, decides and
  starts the next step. There is no idle tick between steps.
- `logicalTile()` is `next` once `2 * step >= stepTotal`, else `tile`: the tile used for sight and range. Pure read.
- `animStep` advances by one in each stepping tick, freezes while the unit waits, and starts at the still frame of
  the direction (`stand` sets it when a walk ends).

## Speed

Per unit type, once at load, from `Speed` in `unit.dat` and the `speed` section of `movement.json`
([../data-files.md](../data-files.md)): straight and diagonal ticks (and storm ticks, used by combat), integer,
round-half-even of `divisor / speed` and `divisor * diagonalPercent / (100 * speed)`. `UnitDefinitions::stepTicksOf(type)`
reads them. A type with no speed has 0 ticks and its walk ends at once.

## `updateUnit` order

People by slot, then animals by slot, after the groups; a lower slot wins a tie for a free tile whatever its hand.
Within one unit:

1. Dying and starvation checks (`updateDying`, `starve`).
2. Periodic enemy check (`checkForEnemy`, every `combat.detect.enemyCheckEvery` ticks), before the arrival, so a unit
   arriving now is checked on its node only. Then the arrival is completed. An enemy seen on arrival holds the walk for
   the tick. Rules of the check: [../../combat/README.md](../../combat/README.md).
3. An animal's step 0 diagonal U-turn takes its crossed vertex here (waits while the other diagonal holds it).
4. The action runs: stay (limited stays tick down), walk (`updateWalk`), steer, fight, storm, abandon-walk.
5. Unless starved, the tasks run (house attack, leaving a house, hungry walk, eat, go home, work, deliver, build).
   The action runs before the task, so a walk a task creates in tick T first moves in tick T+1, as in Remake.
6. `++step` and `++animStep` when stepping (a stay that animates, and a fight, drive their own frame).
7. `finishEntry`: a unit whose go-in just ended runs its task in the same update.

## `updateWalk`

Returns false when the walk is over (the caller then stays and calls `stand`). On a node:

1. A pending goal is taken (`takeNewGoal`) unless the unit is pushed or in an exchange; no route ends the walk.
2. `walkGoalReached` on this node ends the walk, so it may stop short of its route.
3. Route exhausted ends the walk.
4. Unless an exchange is agreed: `smoothDiagSideStep`, then `checkForObstacle`, which may re-route (new walk starts next
   tick) or end the walk with no route ([../interaction/obstacles-and-waiting.md](../interaction/obstacles-and-waiting.md)).
5. The step: direction from `route[routeIndex]`, ticks straight or diagonal. A target off the map or 0 ticks ends the walk.
6. An agreed exchange runs `updateExchange` first.
7. A held target tile, or a diagonal whose vertex is crossed by the other diagonal, calls `interact` and the unit waits
   facing the way it came, keeping its frame.
8. Otherwise `startStep`: set direction, `next`, `step = 0`, `stepTotal`; clear the old tile and place the new one in
   `UnitOccupancy` at once, so a unit updated later in the same tick may already take the freed tile; a diagonal also
   enters its vertex ([../grid/occupancy.md](../grid/occupancy.md)). Then `stepTaken` (index up, count reset, exchange
   flag cleared; the status stays, as in Remake).

A new order can replace a walk only on a node (`canBeInterrupted`: not stepping, not pushed, no agreed exchange).
`AbandonWalkAction` finishes the current step and stands; see [../../combat/groups/storm-and-abandon.md](../../combat/groups/storm-and-abandon.md).

## Invariants

- `UnitOccupancy` is derived from `next`; the vertex occupancy from `tile != next` on a diagonal. Neither is saved;
  debug builds compare them with a rebuild on the first tick and every 64th tick
  (`World::occupancyMatchesUnits`, `world_check.cpp`).
- A step is never undone once started; an obstacle is met only on a node.
- A tick never ends with a step-0 diagonal holding its vertex, except an animal turned back (steer rule).
- Load rejects inconsistent steps and routes (`WalkAction::visit`: bounds, direction codes below 8, `routeIndex` within
  the route, known flags only).

## Deviations from Remake

- Integer step ticks instead of a float `PositionF`; the counts equal Remake's (10 and 14 ticks at speed 24, 6 and 8 at
  40). Internal.
- Update order: slot order instead of hand order and newest-first, so ties never favour a lower hand
  ([ADR-0009](../../../decisions/0009-movement.md) pkt 4). Internal in single player.
- The sideways slide on an exchange is drawn by the renderer from the `exchanging` flag, not part of the simulation.

## Gaps

- Remake kills a unit whose next tile became impassable for it ("shortcut to kill unit in place"); not built.
- Remake's tracking of a moving target unit by the walk itself: see [../pathfinding/route-goals.md](../pathfinding/route-goals.md).

## Tests

`tests/sim/unit_walk_test.cpp`: step ticks per speed, "Steps take 10/14 ticks at Speed 24 and 6/8 at Speed 40",
"A step reserves the next tile and frees the current one in the tick it starts", "Walks start in the tick after
walkUnit and lower slots win a tie for a tile", "The logical tile switches after half of the step's moves", "The
snapshot shows the position along the step", "A diagonal step blocks the crossing diagonal until its arrival is
processed", "Walk animation starts at the still frame, freezes while waiting and keeps the direction", "A walk ends at
once for a step off the map or a unit that cannot walk", "Step fields and the route are saved and hashed; caches are
rebuilt on load", "World load rejects inconsistent steps". The determinism of walking orders is in
`pathfinder_test.cpp` ("walkUnitTo is deterministic ..."). No dedicated test for the tick order of tasks after the
action or for `finishEntry`.
