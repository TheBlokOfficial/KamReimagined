# Animal steering

Part of the movement architecture ([README](../README.md)). Code: `animal_steer.cpp` (`canSteer`, `canStepTo`,
`isStuck`, `updateSteer`, `onAnimalActionDone`, `vanish`), `unit_walk.cpp` (`updateUnit`, `updateUnits`), `unit.hpp`
(`SteerAction`, `VanishTask`, `StayAction`), `unit_death.cpp` (`kill` of an animal). Numbers are the `animal` section of
`assets_src/units/movement.json` ([data-files.md](../data-files.md)); speed per type comes from `unit.dat`.
Research: `docs/research/kam-remake/unit-animal-movement.md`, ADR-0009 pkt 9.

## What an animal is

A `Unit` whose `owner` is `kNatureOwner` (255); `isAnimal(unit)` tests the owner, not the type. Animals come only from
the map, mission commands or the editor; nothing breeds or respawns them. They have no group, home or task other than
`VanishTask`.

## Cycle

1. Creation (`createUnit`): a locked `Stay` of `initialStay` (10) ticks; the first move is in tick 11. A locked stay
   cannot be pushed, so people wait for the animal.
2. When the stay ends (`updateUnit`, `NoTask`) `onAnimalActionDone` runs the stuck test and either starts a
   `SteerAction`, or - when `isStuck` - sets a locked stay and `VanishTask`. Without steering data (`canSteer` false:
   `turnRange` 0, no step ticks for the type, or weights 0) the animal just stands.
3. `updateSteer`, once per tick while not mid-step: the animal never decides while stepping.
   - `desire` (a byte) is incremented, then one draw below `turnRange` is compared with it: turn when `draw < desire`,
     or when the tile ahead fails `canStepTo`. The draw is taken first every time, so the number of draws does not
     depend on whether the tile ahead is free. Chance of turning on the k-th step is `min(k, 10) / 10`; at most 10
     straight steps.
   - A turn resets `desire` and picks among the 8 neighbours that pass `canStepTo`: the two at +-45 degrees weigh
     `sideWeight` (6), the rest `otherWeight` (1), one draw below the total. Straight ahead and reverse are allowed.
   - No neighbour: the animal stands and tries again every tick, `stuckFor` counting; above `stuckTicks` (200) the
     steer ends through `onAnimalActionDone` (new steer or vanish). A successful choice resets `stuckFor`.
   - A step starts with `startStep` using the type's straight or diagonal ticks; it shares the walk's step machinery
     ([step-and-walk-action.md](../walking/step-and-walk-action.md)).
4. Vanish: `VanishTask` kills the unit in the update after it was set (`vanish`): clears the tile and any held vertex,
   subtracts the type from the hand's statistics if no `kill` did, and `Pool::kill` frees the slot. No animation or sound; the tile is free for units updated after it in that tick. Death by `kill` (for example a shot) gives
   a locked stay plus `VanishTask` too.

## canStepTo and isStuck

- `canStepTo`: target inside the map, free in `UnitOccupancy`, passable for the species (`passabilityOf`), and for a
  diagonal `canStepDiagonal` and `VertexOccupancy::canCross`. A reserved tile counts as taken. See
  [occupancy.md](../grid/occupancy.md).
- `isStuck`: the tile under the animal is no longer passable, or no neighbour is inside the map, free, passable and
  `canStepDiagonal`. It ignores vertices, so it can pass an animal that cannot actually move; that is as in the Remake.
  It runs only when an action ends, never while the animal walks: a house built under a walking animal does not kill it
  until it next gets stuck.
- Species differ only by passability: wolf over soil and roads, crab over sand off roads, the rest in water
  ([passability.md](../grid/passability.md)).

## Order and randomness

People update first, then animals, each by slot, so people win contested tiles. Each draw uses a `RandomStream` keyed by
seed, `RngDomain::Animal`, the unit's slot and the tick; replay from the seed gives the same walk. `SteerAction`
(`desire`, `stuckFor`) is saved and hashed.

## Diagonal rule

A diagonal step starts at once, as in r16397, except a U-turn along the diagonal just walked: `leave` then re-`enter`
inside one update would show the vertex free to nobody, so the animal waits one tick with the vertex free. If another
step crosses the vertex it waits without limit and without counting `stuckFor`.

## Combat and people

A person who meets an animal on its route waits for it, with no escalation (ADR-0009 pkt 9). Animals are nobody's
enemy and have none (`combat_policy.hpp`); how they are hit is in the combat tree.

## Invariants

- No float, no wall clock; draws are keyed, so order of calls does not matter across units.
- An animal's tile and vertex are released exactly once (`vanish`); the occupancy check covers it.

## Deviations from Remake

- #14: only a U-turn along the diagonal just walked waits a tick ([deviations](../../../design/deviations.md)).
- Vanish kills in the update after the stuck test, as `TKMTaskDie` does; no numbered difference.

## Gaps

- No behaviour beyond wandering: no flee, no schooling, no breeding.

## Tests

`tests/sim/animal_test.cpp`: T13 (initial stay, U-turn waits, vertex taken once, diagonal after diagonal), T14 (turn
chance, weights, vanish with no free neighbour, tile freed in the same tick, 200-tick stuck death, wolf on road and crab
off it), save, hash and replay from the seed. `tests/content/mission_units_test.cpp` "Campaign animals wander for 400
ticks, keep the occupancy and replay alike".
