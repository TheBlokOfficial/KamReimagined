# Obstacles and waiting

Part of the movement architecture (see `docs/architecture/movement/`). Code: `unit_interaction.cpp` (`interact`,
`waitVertex`, `waitReserved`, `waitAnimal`, `waitDoorway`, `markWaiting`, `checkForObstacle`, `smoothDiagSideStep`),
`WalkAction` and `InteractionStatus` in `unit.hpp`. Thresholds are in the `interaction` section of
`assets_src/units/movement.json` ([data-files.md](../data-files.md)).

## What it does

A walker standing on a node whose next tile is held by a unit, or whose diagonal vertex is crossed, runs the
interaction rows in one fixed order until one decides; each tick it stays blocked it is called again.
`World::updateWalk` ([step-and-walk-action.md](../walking/step-and-walk-action.md)) calls `interact` only when the
step cannot start; a step that can start never reaches it. Each row is one function with its threshold in data, so a
rule is replaced by replacing either.

## The rows

| Row | Function | Decides when | Counts |
|---|---|---|---|
| 0a | `waitVertex` | diagonal step and the vertex is in use, or the occupant still stands on this tile | no |
| 0b | `waitReserved` | the tile is reserved by a unit not on it yet (by `logicalTile`) | no |
| 0c | `waitAnimal` | the occupant is an animal | no |
| 0d | `waitDoorway` | never: always passes | no |
| 1 | `checkPushing` | the walker is Pushing | no |
| 2-3 | push, exchange | see [push-exchange-dodge.md](push-exchange-dodge.md) | no |
| 4 | `checkPushed` | the walker is Pushed | yes |
| 5-7 | dodge, avoid, side step | see [push-exchange-dodge.md](push-exchange-dodge.md) | no |
| 8 | `markWaiting` | always | yes |

"Counts" is `WalkAction::interactionCount`, the ticks blocked on this node. Rows 0a-0d and 1 stand without counting,
so a walker behind an animal or behind a reserved tile waits without escalating. A step taken resets the count and
clears `kDoExchange` (`WalkAction::stepTaken`).

## Rules

- **Deciding count.** Rows compare their thresholds with the larger of the walker's count and its walking
  opponent's, so two blocked walkers escalate together. While `kDestBlocked` is set only the walker's own count
  counts, so it never inherits another's escalation.
- **Row 0b opponent.** A unit still stepping off the tile (before half its step) counts as the opponent, found by
  scanning the 8 neighbours for a unit holding this tile as `tile` and `logicalTile`. With no unit at all only the
  vertex blocks, and 0a waits.
- **Status.** `InteractionStatus`: `None` (walking, or blocked without a solution yet), `Pushing`, `Pushed`,
  `Trying` (its push failed), `Waiting` (blocked long: others may force an exchange with it). The status survives a
  step taken; only an exchange, a re-route or a new walk resets it, so a Waiting walker that waits without counting
  stays Waiting.
- **`markWaiting` (row 8).** Reports `Trying`, or `Waiting` once the count reaches the `waiting` threshold or the goal
  is blocked, then increments the count. The count saturates, so a blocked goal waits without limit.
- **`kDestBlocked`.** Set by row 6 (`blockGoal`, see [push-exchange-dodge.md](push-exchange-dodge.md)): lowest
  priority, no exchange started by this walker, status Waiting at once.
- **`checkForObstacle`.** Run on every node tick before the step, not during an agreed exchange. If the next tile
  is no longer passable for the unit (a tree, wall or house appeared) or its diagonal is forbidden, the walker tries
  a side step at once, whatever the count; failing that it plans a fresh route from its tile and replaces the walk
  (interaction state from scratch, goal, `house` and `mode` kept); with no route the walk ends (`NoRoute`).
  Result `Clear`, `ReRouted` (the new walk starts next tick) or `NoRoute`.
- **`smoothDiagSideStep`.** When the next two nodes form a diagonal zigzag around a straight line (a jog left by a
  side step) and the tile between is passable and free, both steps become the straight one. Run every tick of a wait,
  so a jog is undone as soon as the unit it went around has gone. It checks neither diagonals nor tile locks, as
  in Remake.
- **Determinism.** One `UnitMove` random stream (`moveRandom`) and one `Combat` stream per walker per update, keyed by
  seed, unit slot and tick. No float state.

## Inputs and outputs

In: the walker's `WalkAction`, `UnitOccupancy`, `VertexOccupancy` ([occupancy.md](../grid/occupancy.md)), the
passability cache ([passability.md](../grid/passability.md)). Out: the walker's `WalkAction` (count, status, flags,
route) and, through the later rows, other units' actions.

## Invariants

- `interactionCount`, `status` and `flags` are saved; load rejects unknown flag bits and a status past `Waiting`.
- The opponent's walk can be replaced during the tick (its fight check, row 2): later rows re-read it.

## Deviations from Remake

None numbered. Differences in the code:
- `fDoesWalking` is the predicate `Unit::isStepping` (`tile != next`), not a stored flag.
- Remake ends a worker's walk whose next tile nears an enemy tower in range and does not push a worker into one;
  neither is built.
- Remake's doorway wait (row 0d) is a stub: no house-entrance action is checked.

## Gaps

- Row 0d `waitDoorway` is empty; a unit going in or out of a house does not hold others.
- Tower-range avoidance for workers (above) is proposed in the research, not built.
- Door and entrance slides are in [route-goals.md](../pathfinding/route-goals.md), not here.

## Tests

`interaction_test.cpp`, tag `[interaction]`: "A walker behind an animal waits without counting", "A walker waits for
an occupied vertex without counting", "A walker waits for a reserved tile without counting", "A walker behind a unit
stepping off the tile counts from the first tick", "Interactions use the larger count of both walkers", "A blocked
walker reports Waiting at wait count 40", "A Waiting walker stays Waiting while it waits without counting", "A step
taken resets the wait count but keeps the status", "A new obstacle on the route is side-stepped, routed around or
ends the walk", "A re-route after a new obstacle drops the interaction status", "A diagonal detour around a free tile
is smoothed into a straight line", "A diagonal step that canStepDiagonal forbids is never taken", "Interaction state
survives a save and load mid-escalation", "Interactions are deterministic". Scenarios `march_obstacle`,
`march_column_pass` (`tests/data/scenarios/`).
