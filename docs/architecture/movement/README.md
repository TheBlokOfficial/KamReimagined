# Movement architecture (`kr::sim`)

**Status.** How movement inside `kr::sim` works today: the grid a unit stands on, how it finds and walks a route, how
units meet on the way, animals, and the orders that send groups walking. Each file below holds one mechanism with its
rules, inputs and outputs, invariants, deviations from Remake, gaps and test coverage; there is no global gap list.
Behaviour is bound by [ADR-0009](../../decisions/0009-movement.md), [ADR-0014](../../decisions/0014-astar-route-shape.md)
and [ADR-0008](../../decisions/0008-units.md). Tick order, state ownership and saves are in [sim.md](../sim.md) and
[saves.md](../saves.md), not repeated.

**Scope.** In: whatever moves a unit across tiles or tells a group where to walk. Out: fighting, attack orders, storm
and house attack ([../combat/README.md](../combat/README.md)); houses, work and delivery tasks, hunger
([../economy/README.md](../economy/README.md)); fog ([../../design/fog-of-war.md](../../design/fog-of-war.md)); the
selection, order input and unit rendering in `src/game`, which belong to the UI document (D7). Numbers (speeds, jam
thresholds, pushback limits) live in the data files of [data-files.md](data-files.md), never here. Deviation numbers
refer to [deviations.md](../../design/deviations.md) (Polish, section "Ruch i walka").

**Words.** *Route*: the tile list a search returns. *Vertex*: the tile-corner position a unit occupies while it steps
diagonally. *Walk action*: the unit's current stepping state. *Member task*: the task a group member holds while it
follows a group order. *Slot*: a member's formation place.

## Contents

| File | Holds |
|---|---|
| [grid/passability.md](grid/passability.md) | passability kinds, per-tile bits, diagonal rule, `Direction`, dirty update |
| [grid/walk-areas.md](grid/walk-areas.md) | `WalkConnect` area ids, road areas, the `WalkArea` cost window |
| [grid/occupancy.md](grid/occupancy.md) | `UnitOccupancy`, vertex occupancy, rebuild and invariants |
| [grid/unit-placement.md](grid/unit-placement.md) | spiral search, `canPlaceUnit`, `closestTile`, `reachableWalkTarget` |
| [pathfinding/astar.md](pathfinding/astar.md) | the search from the unit, heap, costs, route shape, limits |
| [pathfinding/route-goals.md](pathfinding/route-goals.md) | `RouteGoal`, `RouteMode`, `walkUnitTo`, house goal, `planRoute`, door walk |
| [walking/step-and-walk-action.md](walking/step-and-walk-action.md) | `WalkAction`, `startStep`, `updateWalk`, speed, diagonal, `stand`, per-unit update order |
| [interaction/obstacles-and-waiting.md](interaction/obstacles-and-waiting.md) | `checkForObstacle`, interaction status, waiting kinds and thresholds |
| [interaction/push-exchange-dodge.md](interaction/push-exchange-dodge.md) | push, exchange, dodge, avoid, side step, `getOutOfTheWay`, site exit |
| [interaction/jam-meter.md](interaction/jam-meter.md) | per-tile jam value, decay, its effect on dodging and routes |
| [animals/steer.md](animals/steer.md) | `SteerAction`, `VanishTask`, turn weights, stuck timeout |
| [units/unit-record.md](units/unit-record.md) | `Unit` fields, action and task variants, `UnitDefinitions`, `InteractionStatus` |
| [groups/group-record.md](groups/group-record.md) | `Group`, members, flag bearer, link, split, slots per row |
| [groups/orders-and-member-task.md](groups/orders-and-member-task.md) | walk order, halt, `MemberOrderTask`, `updateGroups`, order completion, pushback limit |
| [groups/formations.md](groups/formations.md) | slot assignment, `groupOffset`, turn and row change |
| [groups/order-commands.md](groups/order-commands.md) | `OrderGroup*` commands, `mayOrderGroup`, gate, late order rule (#13), `OrderSource` |
| [data-files.md](data-files.md) | `movement.json`, `MovementRules`, movement fields of `units.json` |

## Where movement runs in the tick

Phase numbers are those of [sim.md](../sim.md); the order is a contract.

| Phase | Movement work | Function |
|---|---|---|
| 6 | Group orders: members get their order task, completed orders end | `updateGroups` |
| 7 | Per unit, people by slot then animals by slot: interaction, step, route; animals steer | `updateUnits` |
| 11 | `OrderGroup*` commands, validated by the gate | the `apply` overloads in `group_order.cpp` |
| 13 | Passability update, if dirty ([grid/passability.md](grid/passability.md)) | owned by terrain |

Jam decay is described in [interaction/jam-meter.md](interaction/jam-meter.md); it has no phase of its own. Movement calls into combat at two
points only: `checkForEnemy` in the unit update and `fightBlocksExchange` and `enemyBlocksPush` in the interaction
([../combat/detection/enemy-and-policy.md](../combat/detection/enemy-and-policy.md)).

## Interface for AI

An AI reads `World` between ticks and enqueues commands for its hand; they pass the validation of the player's
([sim.md](../sim.md) "Commands"). Reads: `units()`, `groups()`, the passability and occupancy queries, and
`reachableWalkTarget` for a walk target a group can reach; commands: the `OrderGroup*` family of
[groups/order-commands.md](groups/order-commands.md).
