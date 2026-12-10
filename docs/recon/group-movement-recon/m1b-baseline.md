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

Columns: "Last first step" is the dump's "every member moved by" (the tick the last member began its first step);
"Changed tile by" is the first tick at which `movedSince` holds, found by bisecting the pin. They agree except in
`squad_corner`, where some members begin a step early and have not changed tile until tick 48. `squad_reform90` has no
start spread because the leader stays on its tile. `squad_crowd` also holds an idle squad `block` that never moves.

Pins in the files (ceilings, no lower bounds):

| Scenario | Clear `by` | Start spread `by` | `stallTicks` (longest + 10) | `maxStalls` 10 ticks | `pushbacksMax` |
|---|---|---|---|---|---|
| squad_corner | 563 | 53 | 124 | 95 | 3 |
| squad_detour | 462 | 44 | 38 | 58 | 7 |
| squad_gap2 | 439 | 14 | 105 | 41 | 10 |
| squad_gap1 | 501 | 14 | 143 | 61 | 9 |
| squad_crowd | 424 | 14 | 55 | 35 | 6 |
| squad_reform90 | 54 | none | 26 | 3 | 1 |

Not pinned: peak starts and reversals (path overhead), which are for the owner to judge the robotic look and for the
slices to compare.
