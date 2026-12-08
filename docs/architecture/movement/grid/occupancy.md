# Occupancy

Part of the movement architecture ([README](../README.md)). Code: `occupancy.hpp/.cpp` (`UnitOccupancy`,
`VertexOccupancy`), `world.cpp` (`rebuildCaches`, `unitAt`, tick check), `world_check.cpp`
(`occupancyMatchesUnits`), writers in `unit_walk.cpp`, `unit_interaction.cpp`, `world_houses.cpp`, `animal_steer.cpp`,
`combat_fight.cpp`.

## State

Two grids on `World`, both caches of the unit pool, never saved or hashed (ADR-0008 point 2, ADR-0009 pkt 1):

- `m_occupancy` (`UnitOccupancy`): per tile the `Pool<Unit>` slot + 1 of the unit holding it, 0 when free. One unit per
  tile, animals and fish included.
- `m_vertexOccupancy` (`VertexOccupancy`): per map vertex (width + 1 by height + 1) two counters, one for each
  diagonal through it (`NwSe`, `NeSw`).

Both are rebuilt by `World::rebuildCaches` after a load (`rebuild(units)` over Alive and Dying units).

## Rules

- A unit holds the tile in `Unit::next`, its reserved tile, not `tile`. `startStep` clears the old tile and places the
  new one at once, so the tile a unit leaves is free for units updated later in the same tick (the order is in
  [step-and-walk-action.md](../walking/step-and-walk-action.md)).
- A unit inside a house (`insideHouse`) holds no tile: `enterHouse` clears it, `leaveHouse` places the tile it steps to.
  A dying unit keeps its tile until `vanish`/`removeUnit` clears it.
- A diagonal step crosses the vertex shared by the two tiles. While a step is in use the vertex counts one use along
  its diagonal; `canCross` is false when the other diagonal of that vertex is in use. Two units swapping tiles along
  one diagonal share the vertex (the counter reaches 2). Steps along the same diagonal never conflict.
- The vertex is in use from the start of the step until its arrival is processed (`tile != next`). `rebuild` therefore
  counts a unit with `step > 0` and a diagonal `tile -> next`.
- Exception, step 0: an animal's U-turn reserves its tile at step 0 without the vertex; the unit's next update takes it
  (`canCross`, else it waits). A step out of a house started outside the unit's own update (the logistics pass, another
  unit's update) also stays at step 0 without the vertex and takes it in the unit's next update. Within the unit's own
  update `World::m_advancing` marks the window where a started step takes its vertex at once, because the same update
  moves it off step 0.
- A melee fighter holds the vertex towards a diagonal opponent from its `FightAction` fields (`vertexKind`, `vertex`),
  through `canHold`/`hold`/`release`, so `rebuild` also counts fighters. See [melee](../../combat/fight/melee.md).
- Animals are updated after all people (slot order within each class), so people win a contested tile.

## Reads

`World::occupancy()`, `vertexOccupancy()`, `unitAt(tile)` (the unit on a tile, empty id off the map or when free). Tile
queries outside the map answer false through `contains`; the accessors themselves require `contains(tile)`.

## Invariants

- Debug: on tick 1 and every 64th tick after (`kOccupancyCheckInterval`) `occupancyMatchesUnits` rebuilds both grids
  from the pool and compares them with the live ones (`assert`). It runs only in debug builds and reads no state.
- A tick never ends with a step-0 diagonal that holds its vertex: the rebuild skips step 0, so a held vertex would
  diverge. A leaked use would block every crossing along the other diagonal for good. The bug that broke this
  (a house exit started in the logistics pass entered the vertex at step 0 and again next tick) is fixed; its
  analysis is `docs/recon/f164-occupancy-recon/diagnosis.md`.
- `rebuild` returns false for a unit whose `next` is off the grid or taken, a fighter's vertex off the inner vertices,
  or two uses along different diagonals; `rebuildCaches` asserts it on load.

## Deviations from Remake

None numbered. The Remake marks `PositionNext` in `Land.IsUnit` and vertices with `IncVertex`/`DecVertex`; ours are
derived caches checked against the pool, which the Remake does not have.

## Gaps

- The debug check does not run in release builds, so a leak there shows only as units refusing a crossing.
- The second scenario proposed in the F-164 analysis (a logistics-pass exit) is not built; see Tests.

## Tests

- Scenario `starvation_diagonal_exit` (starve exit through a diagonal; fails without the F-164 fix).
- `tests/sim/animal_test.cpp` "T13" cases (U-turn vertex, step 0), `interaction_test.cpp` "A walker waits for an
  occupied vertex without counting", `combat_fight_test.cpp` "World save during a diagonal melee fight restores the
  held vertex".
- `tests/content/mission_units_test.cpp` "Campaign animals wander for 400 ticks, keep the occupancy and replay alike".
- The `World` tick check runs under every debug test, on the first tick and every 64th tick. No dedicated unit test of `UnitOccupancy` or `VertexOccupancy`.
