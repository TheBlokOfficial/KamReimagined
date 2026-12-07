# F-164 fix handover

State: branch `fix/sim-f164-diagnose`, fix committed (e62ffddb); starve scenario, occupancy README row and the
transient-field check done. Left: the logistics-pass scenario. Delete this file once it is done (keep diagnosis.md).

## Done

- `tests/data/scenarios/starvation_diagonal_exit.json`: cutter at [8,12] (condition 4), one-man `blocker`
  sword_fighter at [9,12] ordered to [9,11] at tick 22 (on the door tile from 36). Starve exit on 40 is diagonal (SW
  or SE). Fails without the fix (`occupancy at tick 40`), passes with it.
- README: `zajętość` row in "Wspólne kontrole" and its report example.
- `World::m_advancing` is pure per-tick scratch: set and cleared inside `updateUnit` (`unit_walk.cpp` 310, 369) with
  no return in between; `updateUnit` has one caller (`updateUnits`); not saved, not hashed, default empty on load.

## To do: logistics-pass scenario

A first draft (`inn_serf_diagonal_exit.json`, removed) does NOT reach the pass path: store [5,10] (entrance (4,10)),
woodcutter [9,10] with trunk 1, inn [15,10] with bread 1, road row 11 x 4..14, serf [6,11] condition 371, blocker
sword_fighter [4,12] walk [4,11] at tick 109. Measured: serf on (4,11) carrying trunk at 108, blocker on (4,11) from
121, hand-over 122 with condition 359, exits diagonally, eats by 300. It passes with and without the fix, because a
hungry serf left inside by its hand-over leaves in its own update (`deliver.cpp` ~362-372 -> `updateDeliver` ->
`leaveIfInside`), inside the `m_advancing` window.

The pass reaches `leaveHouse` only when, in one tick, the serf's own update fails to leave (S, SW, SE all blocked or
the vertex crossed) and a higher-slot unit frees a side later in that tick, while the pass is dirty (e.g. the tick
the free serf turns hungry: `starve` marks dirty at condition `hungryBelow - 1`). Likely needs vocabulary
`units[].insideHouse: "<house id>"` (a free serf placed inside) plus three one-man blocker groups on S, SW, SE, the SE
one ordered away so its step starts on the serf's hunger tick (measure with probes). Confirm it fails without the
fix (revert `src/sim/src/world_houses.cpp` from e62ffddb^; note `tools/check.ps1` throws on red, so restore in a
separate command) and passes with it.
