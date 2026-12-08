# Unit record

Part of the movement architecture (see `docs/architecture/movement/`). Code: `unit.hpp` (`Unit`, the action and task
variants, `UnitDefinitions`), `unit.cpp` (`makeUnitDefinitions`), `unit_kind.hpp/.cpp`, `unit_idle.hpp` (in `src/`),
`unit_walk.cpp` (`updateUnits`, `updateUnit`), `World::insertUnit`, `World::kill`. Unit types and their data are in
`assets_src/units/units.json` and `unit.dat` ([data-files.md](../data-files.md)).

## What it does

One `Pool<Unit>` holds every person and animal. A unit is a plain record: its type, owner, tile, step progress, one
`action` and one `task` (POD variants, ADR-0002 point 7). The action is what the body does this tick (stand, walk,
fight); the task is the long-running job (a delivery, a death, a group order). Units enter the world only through
`insertUnit`, `insertGroup` and `spawnInHouse`.

## State

- **Identity.** `type` (`UnitType`, an id from `units.json`, saved so ids never change), `owner` (a player index, or
  `kNatureOwner` for animals), `group` (empty, or the group listing the unit).
- **Position and step.** `tile` is the node last processed; `next` is the reserved tile, what `UnitOccupancy` holds.
  Standing means `next == tile` and `step == stepTotal == 0` (`isStepping` is `next != tile`). Stepping means `next`
  is a neighbour and `1 <= step <= stepTotal`; `step == 0` is the one case of an animal that turned back along its
  diagonal and only reserved the tile (deviations #14). Between ticks `step == stepTotal` means the unit has reached
  `next` but its update has not yet processed the arrival, so `tile` still holds the node it left and the diagonal
  vertex stays in use. `exchanging` marks a tile swap ([push-exchange-dodge.md](../interaction/push-exchange-dodge.md)).
  `logicalTile` is the nearer of `tile` and `next` (next on a tie), Remake's `PositionRound`, used for reservation,
  sight and ranges.
- **Look.** `direction`, `animStep` (state, because it follows the action history; a placed unit starts at its
  type's still frame so groups do not animate in lockstep).
- **Life.** `hitPoints`, `hpRegenFrom`, `lastShotTick` ([hit-points-and-death.md](../../combat/life/hit-points-and-death.md)).
- **Economy fields.** `condition`, `conditionPhase`, `home`, `insideHouse`, `insideOf`, `thought`, `joinsGroupOnExit`,
  `equippedIn`, `foodRequested`, `deliveryHold`, `fishCount`. D6 does not own them; see
  [economy](../../economy/README.md).

## Actions

`UnitAction` is a `std::variant`; the index is part of the save format, so alternatives are only appended.

| Action | Meaning | Doc |
|---|---|---|
| `StayAction` | standing; `ticksLeft` 0 is no limit; `locked` makes walkers wait instead of pushing; `anim` and `animate` for a corpse | here |
| `WalkAction` | a route node by node, with goal, interaction state and `mode` | [step-and-walk-action.md](../walking/step-and-walk-action.md) |
| `SteerAction` | an animal's aimless wander | [steer.md](../animals/steer.md) |
| `FightAction` | a fight with one opponent, locked from its start | [melee.md](../../combat/fight/melee.md) |
| `AbandonWalkAction` | finishes the step it is on and ends standing on its next tile | [storm-and-abandon.md](../../combat/groups/storm-and-abandon.md) |
| `StormAction` | a member's storm run, locked for the whole run | [storm-and-abandon.md](../../combat/groups/storm-and-abandon.md) |

`isBusy` is true for a storm run, a locked fight or a locked stay: walkers go around a busy unit instead of waiting
for it to move (interaction row 6, [push-exchange-dodge.md](../interaction/push-exchange-dodge.md), and the
pathfinder's avoid mode). `isIdle` is a stay with its time run out and no step in progress. `animationOf` maps each
action to the animation loop it draws from.

## Tasks

`UnitTask` is a variant too, append-only. Owned by this tree: `NoTask`, `VanishTask` (the silent death of an animal:
locked one tick, then removed), `MemberOrderTask` (a group member's order, see
[orders-and-member-task.md](../groups/orders-and-member-task.md)) and `DieTask` (a person's death, phases
`PendingExchange` and `Animating`). The other alternatives are economy's, with their docs: `GoHomeTask`
([citizen-home.md](../../economy/houses/citizen-home.md)), `WorkTask` ([work-cycle.md](../../economy/production/work-cycle.md)),
`DeliverTask` ([delivery-task.md](../../economy/logistics/delivery-task.md)), `BuildTask`
([site-build.md](../../economy/construction/site-build.md)), `EatTask` and `HungryWalkTask`
([inn.md](../../economy/people/inn.md)).

`isDeadOrDying` (a `DieTask` or `VanishTask`) removes a unit from its group and from fights. `isAnimal` is told by
the owner, not by the type's kind, so tests may build animals from any type. `isWarrior` and `isCitizen` read the
kind from the type table; only warriors are offenders and group members.

## Update order

`updateUnits` visits people by slot, then animals by slot, after the groups, with immediate tile reservation: a lower
slot wins a tie for a free tile whatever its hand. `updateUnit` runs, in order: dying, starvation, the enemy check
(its own period, [enemy-and-policy.md](../../combat/detection/enemy-and-policy.md)), the arrival, the action, the
tasks, the step advance, the end of a house entry. The action runs before the task, so a walk a task creates in
tick T moves in tick T+1, as in Remake. A stay with a limit ends in the tick its count reaches 0.

## `UnitDefinitions`

Data, not state: neither saved nor hashed. `makeUnitDefinitions` pairs each type with its `unit.dat` record (a
missing record gives zero stats), builds the step ticks from `movement.json` `speed` (a type with zero ticks cannot
walk) and the die and work animation lengths. It also holds the movement, interaction, jam, group, animal and combat
rule sections, house health and sight, and worker step sounds.

## Invariants

- Occupancy matches the pool: a unit holds `next` (`world_check` compares it with a rebuild in debug).
- `unit.group` matches the group's member list; `home` matches the house's `worker`.
- The saved record rejects an unknown direction, thought or action index, `deliveryHold` outside its range, and a
  Fight pending without an attacked unit; `World` checks type, owner, tile, `next`, step and group on load.
- `insertUnit` does not check passability: Remake keeps a mission unit whose tile a later road made impassable.

## Deviations from Remake

A class hierarchy is replaced by POD variants (ADR-0002 point 7). Animal turn-back: deviations #14.

## Gaps

- Vehicle slots of `unit.dat` (28-29, 38-40) are skipped; no siege machine exists.
- `UnitDefinitions` mixes movement, combat and economy rule sections in one struct.

## Tests

`unit_test.cpp`: "insertUnit places a standing unit with its type's still frame and hit points", "insertUnit refuses
an occupied or outside tile, an unknown type or owner, changing nothing", "insertGroup links the members in order;
the first carries the flag", "insertGroup is all or nothing", "World save, load and hash keep units and groups",
"World load rejects broken unit references and keeps the world", "Stay action fields are saved and hashed with the
unit", "makeUnitDefinitions takes each type's stats from its unit.dat record", "Inserted units enter the snapshot
flagged kNoInterpolate". Death in saves: `world_save_dying_test.cpp`. No dedicated test for `isBusy`, `isIdle` or
`logicalTile` beyond their uses in the interaction tests.
