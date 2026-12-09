# M1 map: blocked movement as in Remake (doorway row, push-aside passability, jam scenarios)

Mapping note (2026-12-09), read-only. Paths relative to `D:\Projekty\KamReimagined`; `ref:` = `D:\Projekty\kam_remake_ref`
(c24539f, behaviour reference only). Start: `actor-model-comparison.md` §5.

## 1. Row 0d `waitDoorway`

Excerpt, `src/sim/src/unit_interaction.cpp:294-298`:

```
// 0d, without counting: KaM Remake waits for a unit going in or out of a house. No such action exists
// before the houses' entrance ADR, which fills this row.
World::InteractionResult World::waitDoorway(InteractionContext& /*context*/) {
    return InteractionResult::Pass;
}
```

Row table `unit_interaction.cpp:207-220`; the context has `opponent`, `opponentWalk`, `target`
(`:226-238`); rows 0a-0c at `:248-292`.

Remake rule, `ref:src/units/actions/KM_UnitActionWalkTo.pas:1054-1059`: the opponent on the next tile has
`TKMUnitActionGoInOut` -> exit `DoUnitInteraction` as unsolved (`Result` False), before the push row, and the wait is
not counted (`Inc(fInteractionCount)` at 1079 is not reached). It sits after the animal row (1046) and after
`highestInteractionCount` is computed (1050-1052), which has no effect since nothing counts.

How our sim represents a unit going in or out (verified):

- Going in: `World::enterHouse` (`src/sim/src/world_houses.cpp:190-209`): `unit->action = AbandonWalkAction{}`,
  `unit->insideOf = houseId`, a straight step N from the door tile onto the entrance tile.
- Going out: `World::leaveHouse` (`world_houses.cpp:269-328`): `unit->tile = entrance`, `insideOf = {}`,
  `action = AbandonWalkAction{}`, `startStep` to the street tile S/SW/SE (the street tile is the tile a blocked
  walker wants, held by this unit).
- `AbandonWalkAction` is also used for a stopped walk, house attack and storm orders (`group_order.cpp:645, 666`;
  `unit_walk.cpp:333-338`), and is an empty POD (`unit.hpp:275-280`), so it cannot tell the cases apart.

Detection without a save change (proposal, not run): opponent holds `AbandonWalkAction` and `isStepping()` and
(`!opponent.insideOf.empty()` for going in, or `!houseAt(opponent.tile).empty()` for going out: the unit's `tile` is the
house's entrance tile while stepping out; `World::houseAt`, `world.hpp:317`). Alternative with a save change: a field
on `AbandonWalkAction` (changes the schema fingerprint, `world_save.cpp:57-73`, a save version bump). Recommendation:
derive, no new state. The going-in case is mostly unreachable (the street tile is freed at `startStep`,
`unit_walk.cpp:513-525`), so a unit on the target tile is almost always a unit going out; the derived test covers both.

Effect: the blocked citizen waits uncounted while the door unit steps out (10 or 14 ticks), so it no longer reaches the
count-1 push or the count-10 side step during the door step, as in Remake. Not checked: whether Remake's `GoInOut`
phase after the step (the unit already on the street tile but still `GoInOut`) lasts longer than our
`AbandonWalkAction` (ends at arrival, `unit_walk.cpp:333-338`); read `ref:KM_UnitActionGoInOut.pas:285-350`
(`WalkIn/WalkOut/Execute`) to decide; it is the one unresolved fact.

## 2. Passability of the push-aside tile

Excerpts:

- Ours, `unit_interaction.cpp:704-717`: `const Passability passability = passabilityOf(unit.type);` ... `!m_passability.passable(tile.x, tile.y, passability)`.
- `passabilityOf`, `src/sim/src/unit_walk.cpp:246-250`: the type table's `passability` (`UnitPassability`, Walk/Wolf/Fish/Crab order).
- Data: every citizen and warrior is `"passability": "walk"` (`assets_src/units/units.json:3-22`), so no unit has `WalkRoad` as its type passability.
- Remake, `ref:src/units/actions/KM_UnitActionWalkTo.pas:734-736`: `opponentPass := aOpponent.DesiredPassability; if opponentPass = tpWalkRoad then opponentPass := tpWalk;` then `gTerrain.GetOutOfTheWay(... opponentPass ...)` (`ref:src/terrain/KM_Terrain.pas:3963-4048`, test `aPass in Land^[ty,tx].Passability` at 4000).
- Remake `DesiredPassability`: `ref:src/res/KM_ResUnits.pas:353-359`: citizens except the builder -> `tpWalkRoad`, everything else its allowed passability (walk).

Finding: no difference. Remake maps `tpWalkRoad` to `tpWalk` before the call, so a pushed citizen is offered every
walkable tile (not only roads); ours uses `Walk` for every citizen from the table. The recon's worry ("fewer tiles")
does not apply: no fix needed for the mapping. Add nothing; a test is not required (a table copy, CLAUDE.md).

Extra differences found while reading `GetOutOfTheWay` (not in the brief, for the owner):

| Difference | Remake | Ours |
|---|---|---|
| Builder (`TKMUnitWorker`) avoids tiles in enemy tower range | `KM_Terrain.pas:3968-3975, 4001` | not at `unit_interaction.cpp:704-734` (towers may not exist yet; check before adding) |
| `isOffroad` term | always 0 (`:4007`, commented) | none; same |
| `exchWithPushedPusher` marks `IncJamMeter(50)` on own tile | `:4044-4047` | returns `badExchange`; confirm the caller jams (`push_test.cpp:155-172` cover) |

## 3. Scenarios: clear time of a column and of a troop jam

Existing: `tests/data/scenarios/march_column_pass.json` (12 militia, two columns, one-wide pass, `stallTicks` 30, expect
group on slots by tick 260, marked `knownBug`: units stand 50+ ticks, on slots after tick 300; backlog B-002). So the
column measurement exists as a known bug, with the owner's tolerance values.

Vocabulary in place (verified): group orders `walk`, `halt`, `formation`; group expectations `orderDone`, `onSlots`,
`inside`, `movedSince` (`scenario_expect_table.cpp:199-206, 494-514`), checks `stallTicks`/`stall`
(`scenario_file.hpp:553-556`); `by`, `at`, `during` times. A clear time = the `by` tick of `orderDone`/`onSlots`; two
runs (`knownBug` or not) pin it. Nothing missing for a column through a pass, a head-on column swap, or a troop walking
onto slots held by an idle troop (two groups, orders at different ticks).

Possibly missing (decide when writing): a per-unit "longest wait" read-out. `stallTicks` fails when any unit stands
longer than N ticks, so the clear-time bound is found by bisecting N; no new key needed. A doorway scenario needs a
unit that goes out of a house at a chosen tick: use a house with a worker and `setClosedForWorker`/work cycle as in
`woodcutter_door_blocked.json` (one line in the file, description not read in full) and a second unit/group walking past
the door; observe with `onTile` at tick (`ScenarioUnitExpect.onTile`). If the second citizen needs a scripted walk,
there is no unit walk order (only group orders): use a one-man militia group (`groups`, `count` 1) as the walker.

Reference expectations: Remake is never run, so "what Remake would do" is derived from the rows (§5.2 of the comparison)
plus reasoning, and the scenarios record this sim's measured clear times as regression anchors; the owner decides the
thresholds in `movement.json` (`assets_src/units/movement.json:4-11`) afterwards (status row text). The existing C++
interaction tests (`tests/sim/interaction_test.cpp`, `push_test.cpp`) are hand-built worlds; new tests here are scenarios.

Scenarios to add:

1. `door_exit_blocks_wait_uncounted.json`: a worker steps out of a hut, a one-man group walks the street tile it exits to;
   expect the walker at its tile on a fixed tick and not side-stepped (`onTile`), pinning row 0d (needs measure).
2. `march_column_head_on.json` or a troop-onto-slots jam scenario (two groups), with `stallTicks` and `by` bounds measured.
3. Update `march_column_pass.json` only if the owner changes thresholds (not this slice).

## 4. Tests to change

Row 0d changes timing only where a unit stands next to a house door while another steps out; tests that pin such a wait
count: `tests/sim/interaction_test.cpp` (cases at 225-316 wait rows, 499-560 push) use plain streets and should not
move. Run `tests/sim` interaction/push/house/work suites and `tests/data/scenarios` (woodcutter_*, barracks_*, school_*:
units leave houses). Mission determinism hashes (`tests/content/mission_determinism_test.cpp`) may change.

## 5. Size and fit

| | lines |
|---|---|
| Read beyond the excerpts | `unit_interaction.cpp:200-300` (100), `world_houses.cpp:190-330` (140), `ref` GoInOut `:285-350` + `:515-520` (80), `woodcutter_door_blocked.json` and `march_column_pass.json` (60), scenario test runner glue (50), the two existing groups of interaction tests for shape (80) = about 510 |
| Write | `waitDoorway` ~12, two scenarios ~120, comment/doc ~15 = about 150 |

Size `510/150`. Tokens ~7k read + ~3k write + overhead ~15k: ~143k of 150k with the fixed ~88k + ~40k. Fits, with the same
tight margin as F4. The risk is not lines but measure-and-rewrite cycles for the scenarios (each needs a build/run
for the tick values), so propose a split:

- M1a (opus, small): fill `waitDoorway` (derived detection) + scenario 1 + run the suites; passability needs nothing.
- M1b (sonnet or opus, scenario only, no sim code): column head-on and troop-onto-slots scenarios with measured
  anchors, as records for the owner's threshold decision.

## 6. Open questions

1. Remake `GoInOut` covers the in/out step and possibly longer than our `AbandonWalkAction`; read
   `ref:KM_UnitActionGoInOut.pas:285-350` first (one unresolved fact for the row's exact length).
2. Derived detection vs a new `AbandonWalkAction` field (save bump). Recommendation: derive.
3. Builder tower-range rule in push-aside tiles: out of scope here; owner to say whether it is wanted (no towers rule in
   our code found: not verified).
