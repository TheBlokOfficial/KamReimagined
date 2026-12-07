# F-164 diagnosis: vertex occupancy leak on a house exit started outside the unit's update

## Reproduction

Harness: `tests/content/f164_repro_test.cpp` (throwaway, `[f164][kam][slow]`, committed on this branch only so the
fix slice can rerun it; drop it before merging or turn it into the scenario below). It builds Barbarians
(`Maps/Barbarians/Barbarians.map`, hand 0 local, hands 1-4 AI) through `assembleMatch` with seed
`16615264269372111346`, drives the AI controllers exactly as `GameSession`/`runCommandTick` does (controllers once
before the first tick, then tick, controllers), issues no player command, and after every tick compares
`World::occupancy()`/`vertexOccupancy()` with a fresh `rebuild` of the unit pool.

Run: `tools/check.ps1 -Full -Filter "F-164"` (about 16 s in debug).

## Result

- First divergent tick: **10814** (the world's own assert would fire at 10817, `10817 % 64 == 1`, about 18 game
  minutes in). Tile grid matches; the **vertex grid** differs at vertex **(33,11)** (the corner shared by tiles
  [32,10] and [33,11]).
- Unit: pool slot **54**, serf (type 0) of **hand 1** (AI), condition 306 (hungry).
  - End of 10813: inside house slot 21 (`insideHouse`, `insideOf` 21), task `DeliverTask`, tile = next = [32,10]
    (the entrance).
  - End of 10814: outside, task `EatTask`, action `AbandonWalkAction`, tile [32,10], next [33,11] (diagonal SE
    exit), **step 0/14**.
- The world's grid has the vertex (33,11) in use; `VertexOccupancy::rebuild` skips every unit with `step == 0`
  (`src/sim/src/occupancy.cpp:55`), so it does not. A neighbour (slot 127) had finished its own diagonal exit
  through the same vertex at 10813 and left it correctly; it is not involved.

## Faulty code path

1. The serf's delivery ends inside the house; it is now a free carrier, inside.
2. After `updateUnits`, the logistics pass (`World::tick` -> `updateLogistics`, `src/sim/src/world.cpp:1027-1028`)
   sends a hungry free serf to eat: `src/sim/src/logistics.cpp:93` `sendToEat` -> `startEat`
   (`src/sim/src/inn.cpp:188-191`) -> `leaveHouse` (`src/sim/src/world_houses.cpp:245-294`) -> `startStep`
   (`src/sim/src/unit_walk.cpp:506-518`) with `enterVertex = true`, which enters the diagonal vertex at once.
3. The unit's update for this tick is already over, so its `++unit.step` (`src/sim/src/unit_walk.cpp:363-364`) does
   not run: the tick ends with a diagonal step at **step 0 holding the vertex**, which the rebuild (and the
   documented invariant in `src/sim/include/kr/sim/occupancy.hpp:51-56`: step 0 holds no vertex) does not count.
   This alone diverges for one tick; if that tick is a check tick the assert fires.
4. In the next tick, the unit's own update reaches the step-0 rule at `src/sim/src/unit_walk.cpp:298-303` (meant for
   an animal U-turn that only reserved its tile): `isStepping() && step == 0 && diagonal` -> `enter` **again**. The
   vertex now counts 2 uses; `completeStep` (`unit_walk.cpp:440-444`) leaves it once at arrival, so **one use leaks
   for good**: the vertex then blocks every crossing along the other diagonal forever, and the grid stays diverged
   until the next check tick asserts. That is why the crash appears a few ticks to minutes after the cause.

Root cause: `leaveHouse` (via `startStep(..., enterVertex = true)`) enters the diagonal vertex at step 0, while the
step-0 rule in `updateUnit` enters it again on the next update; any `leaveHouse` reached after the unit's own
`++step` (here the logistics pass's `sendToEat`) leaves a step-0 diagonal that is both invisible to the rebuild and
double-entered next tick.

Link to hunger: real but indirect. It needs a hungry serf of an AI hand (no inn visit by warriors) that becomes free
while inside a house whose free exit side is diagonal (straight S blocked); the hunger message for the player's group
is a coincidence of the same game time when everyone gets hungry.

### Related path, same mechanism (inferred from code, not reproduced)

`starve` (`src/sim/src/unit_walk.cpp:406-407`) calls `leaveHouse` inside `updateUnit` **before** the step-0 rule at
line 298, so a starving unit stepping out diagonally gets the vertex entered twice in the same update (no transient,
straight to a leak). Other `leaveHouse` callers inside the update after line 298 (`unit_walk.cpp:348`,
`deliver.cpp:299`, `inn.cpp:114`, `inn.cpp:235`, `house_work.cpp:977`, `door_walk.hpp:43`) are consistent: the
step is advanced to 1 in the same update. Callers outside `updateUnit` that can reach `leaveHouse`: the logistics
pass (`logistics.cpp:93`) and the builder assignment (`build_assign.cpp:149`, `isStanding` probably excludes inside
builders, check).

## Proposed fix (smallest correct one)

Make the step-0 rule the only place a diagonal step from a standstill takes its vertex when the step is started
outside the unit's update, or make `leaveHouse` never leave a step-0 diagonal with the vertex taken. Options:

- A (recommended): in `leaveHouse`, start the step without the vertex (`startStep(..., enterVertex = false)`) and
  advance it like the unit's update would only when called from inside the update; simpler and uniform: let
  `leaveHouse` always call `startStep(..., false)` and have the step-0 rule at `unit_walk.cpp:298` take the vertex
  on the unit's next update (its `canCross` check already ran in `leaveHouse`'s `free`, so it will normally succeed;
  if a crossing took it meanwhile, the unit waits a tick, as the U-turn does). Then the callers inside `updateUnit`
  after line 298 would get a step at 1 without the vertex: they need the same treatment, so either they also defer
  (the step++ at line 363 must then be skipped for a step-0 diagonal without its vertex, i.e. `advance` false), or
  `leaveHouse` keeps entering and the rule at line 298 is guarded to skip a step whose vertex was already taken.
- B: guard the duplicate: give `Unit` no new state, but in `leaveHouse` called from outside the update set
  `step = 1` (count the exit as started), like the in-update callers effectively do. Changes exit timing by one
  tick for those exits only (observable: a one-tick-shorter exit), needs the owner's or a reviewer's nod.

Not trivial (the right choice depends on the exit timing the house-exit research pinned, Q1 in
`handoff-timing-recon`), so no fix on this branch. The starve path must be covered by the same fix.

## Scenario to capture it (ADR-0017)

`tests/data/scenarios/f164_exit_vertex.json`: a small map, a store with its entrance's S tile blocked (a standing
unit or an object) so the exit is diagonal, a hungry serf (condition below `hungryBelow`) inside the store that
finishes a delivery there or is idle inside as a free carrier, and an inn with food reachable; run ~30 ticks with
the debug occupancy check every tick. Expectation: the run completes without the assert, and a unit walking along
the other diagonal through the same vertex after the serf has passed is not blocked. Vocabulary probably missing:
placing a unit **inside** a house as a free carrier with a given condition, and an expectation that a unit reached a
tile by tick N (check `tests/data/scenarios/README.md`); a second scenario for the starve path (condition 1 inside,
diagonal exit).
