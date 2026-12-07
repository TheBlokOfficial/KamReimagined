# F-164 fix handover

State: branch `fix/sim-f164-diagnose`, rebased on `main` (3cf064ba), fix committed; scenarios not done (budget).

## Done

- Fix (option A, one rule, no Unit state): `World::m_advancing` (transient, never saved or hashed, like
  `m_updating`) names the unit whose `updateUnit` has passed the step-0 rule and not yet reached `++unit.step`.
  `leaveHouse` passes `enterVertex = (m_advancing == id)` to `startStep`. Everywhere else (starve before the rule,
  the logistics pass `logistics.cpp:93`, `build_assign.cpp:149`, another unit's update, tasks run by `finishEntry`
  after the advance) the step-0 diagonal stays without its vertex and the step-0 rule (`unit_walk.cpp` ~298) takes it
  in the unit's next update (starve: the same update). Vertex entered once; no tick ends with a step-0 diagonal
  holding it. Exit timing unchanged: the step still goes 0 -> 1 in the same update as before.
- Behaviour note (deviation, uncontended timing unchanged): a step out started outside the unit's update no longer
  blocks the other diagonal until the unit's next update; a lower slot crossing there first makes the leaver wait a
  tick, as the U-turn does. Before, that state was also invisible to a save/load rebuild.
- New common scenario check `occupancy` (`tests/content/scenario_checks.hpp`, reported in
  `scenario_files_test.cpp`): after every tick the world's tile and vertex grids must equal a rebuild (`==`, so a
  doubled count is caught too). All existing scenarios pass it. README row still to add (section "Wspólne kontrole").
- Harness `tests/content/f164_repro_test.cpp` run once with the fix (`tools/check.ps1 -Full -Filter "F-164"`):
  passed, no divergence up to 60000 ticks. Removed from `tests/CMakeLists.txt`; delete the file.
- Quick suite with the fix: green except the draft scenario below (removed before commit).

## To do

1. Delete `tests/content/f164_repro_test.cpp`; add the `occupancy` row to the README common-check table.
2. Starve scenario `starvation_diagonal_exit.json` (draft was: map/houses/unit as `starvation_dies_outside.json`,
   plus group `blocker` 1 `sword_fighter` at [9,15], order tick 22 walk [9,11]; expects: cutter inside 21-39, at 40
   condition 0 and outside, by 60 inside [8,11,10,11], at 60 dead; `checks.stall: false`). It failed only on
   `expect[1]` "group blocker inside [9,11,9,11] during 36..60": measure when the blocker reaches the door tile
   (it may not reach it before 40, or the door tile is not where assumed: woodcutter entrance col 2 of "1120").
   Then confirm it fails without the fix (occupancy check) and passes with it.
3. Logistics-pass scenario: needs vocabulary to place a free serf inside a house (e.g. `units[].insideHouse:
   "<house id>"`), or a delivery whose serf turns hungry en route (`hungryBelow` 360, decay every 10 ticks) and is
   sent to eat by the pass on the hand-over tick, with the door tile held by a unit so the exit is diagonal, and an
   inn with food. Expect the occupancy check green; crossing check needs the free side of the entrance walkable
   (woodcutter: (10,10)-(9,11) is the other diagonal of an SE exit).
4. Exit timing evidence: `starvation_dies_outside.json` (out on 40, dies 51) and `inn_serf_eats.json` (outside from
   289) stay green; the house-exit Q1 tests in the quick suite are green.
