# M1b baseline: squad movement before MV1/MV2

Measured at `4b0d133b` (main) with the hidden metrics dump (`[.metrics]`, `tools/README.md`), 20 militia in 5 columns per
squad, order at tick 0, run to tick 1500. Same numbers are in each scenario's `description`. Ticks are absolute (the
order is at tick 0 and takes effect in tick 1). The scenarios in `tests/data/scenarios/` pin ceilings 10% above these
values (see the last table); a movement slice (MV1, MV2) re-runs the dump, lowers the ceilings in the same commit and
refreshes this table.

| Scenario | Clear tick (on slots) | Longest stand | Stands >=10 | Stands >=30 | Pushbacks | First step | Last first step | Changed tile by | Peak starts in one tick | Steps | Reversals |
|---|---|---|---|---|---|---|---|---|---|---|---|
| squad_corner | 511 | 114 | 86 | 7 | 2 | 1 | 16 | 48 | 10 | 527 | 1 |
| squad_detour | 420 | 28 | 52 | 0 | 6 | 12 | 40 | 40 | 16 | 515 | 6 |
| squad_gap2 | 399 | 95 | 37 | 4 | 9 | 12 | 12 | 12 | 20 | 448 | 7 |
| squad_gap1 | 455 | 133 | 55 | 19 | 8 | 12 | 12 | 12 | 20 | 461 | 13 |
| squad_crowd | 385 | 45 | 31 | 5 | 5 | 12 | 12 | 12 | 20 | 498 | 6 |
| squad_reform90 | 49 | 16 | 2 | 0 | 0 | 1 | none | none | 17 | 52 | 0 |
| squad_head_on (west) | 406 | 58 | 52 | 8 | 1 | 12 | 12 | 12 | 20 | 506 | 2 |
| squad_head_on (east) | 399 | 55 | 52 | 8 | 0 | 12 | 12 | 12 | 20 | 505 | 1 |
| squad_reform180 | 84 | 15 | 7 | 0 | 1 | 1 | none | none | 16 | 81 | 1 |

Columns: "Last first step" is the dump's "every member moved by" (the tick the last member began its first step);
"Changed tile by" is the first tick at which `movedSince` holds, found by bisecting the pin. They agree except in
`squad_corner`, where some members begin a step early and have not changed tile until tick 48. `squad_reform90` has no
start spread because the leader stays on its tile. `squad_crowd` also holds an idle squad `block` that never moves.

## After MV1

Same dump after the slot claim by projection (ADR-0040 point 1, branch `feat/sim-mv1-slot-claim`), run to tick 1500.
"Changed tile by" was not bisected again; the `movedSince` pins still hold.

| Scenario | Clear tick (on slots) | Longest stand | Stands >=10 | Stands >=30 | Pushbacks | First step | Last first step | Peak starts in one tick | Steps | Reversals |
|---|---|---|---|---|---|---|---|---|---|---|
| squad_corner | 546 | 47 | 103 | 10 | 1 | 1 | 16 | 10 | 534 | 2 |
| squad_detour | 420 | 28 | 52 | 0 | 6 | 12 | 40 | 16 | 515 | 6 |
| squad_gap2 | 399 | 95 | 37 | 4 | 9 | 12 | 12 | 20 | 448 | 7 |
| squad_gap1 | 455 | 133 | 55 | 19 | 8 | 12 | 12 | 20 | 461 | 13 |
| squad_crowd | 385 | 45 | 31 | 5 | 5 | 12 | 12 | 20 | 498 | 6 |
| squad_reform90 | 91 | 14 | 3 | 0 | 2 | 1 | none | 19 | 64 | 3 |
| squad_head_on (west) | 406 | 58 | 52 | 8 | 1 | 12 | 12 | 20 | 506 | 2 |
| squad_head_on (east) | 399 | 55 | 52 | 8 | 0 | 12 | 12 | 20 | 505 | 1 |
| squad_reform180 | 84 | 15 | 7 | 0 | 1 | 1 | none | 16 | 81 | 1 |

Squads that walk to a far order tile arrive in the same order as before (identical numbers): there the old solver also
kept the identity. A reform on the spot claims along the new facing; squad_reform180 is identical to the baseline,
squad_reform90 settles later (clear 91) with 2 pushbacks over the run (at most 1 by tick 54) and one more 10-tick stand, inside its pins.
squad_corner stands more often (103 stands of 10 ticks or more) and clears later: the members collide on the corner
route, which slot choice does not fix; MV2 lanes are meant to.

Pins in the files (ceilings, no lower bounds). "After MV1" lists the pins MV1 tightened and the two of squad_corner it
loosened (measurement + 10%), to be tightened after MV2:

| Scenario | Clear `by` | Start spread `by` | `stallTicks` (longest + 10) | `maxStalls` 10 ticks | `pushbacksMax` | After MV1 |
|---|---|---|---|---|---|---|
| squad_corner | 563 | 53 | 124 | 95 | 3 | `stallTicks` 57, `pushbacksMax` 2; clear `by` 601 and `maxStalls` 114 loosened after MV1, to be tightened after MV2 |
| squad_detour | 462 | 44 | 38 | 58 | 7 | unchanged |
| squad_gap2 | 439 | 14 | 105 | 41 | 10 | unchanged |
| squad_gap1 | 501 | 14 | 143 | 61 | 9 | unchanged |
| squad_crowd | 424 | 14 | 55 | 35 | 6 | unchanged |
| squad_reform90 | 54 | none | 26 | 3 | 1 | `stallTicks` 24 |
| squad_head_on | 447 west, 439 east | 14 | 68 | 115 (both squads) | 2 west, 1 east | unchanged |
| squad_reform180 | 93 | none | 25 | 8 | 2 | unchanged |

Not pinned: peak starts and reversals (path overhead), which are for the owner to judge the robotic look and for the
slices to compare.

The two squad_head_on rows are the two squads of one scenario, measured at 050b8c8b; stallTicks and maxStalls cover both. Same for squad_reform180.

