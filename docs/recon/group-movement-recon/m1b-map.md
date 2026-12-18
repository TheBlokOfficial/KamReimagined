# M1b map: baseline scenarios for squad movement

Mapping slice at commit `815b3a01` (main, clean). Paths relative to `D:\Projekty\KamReimagined`. Nothing was built or
run (no shell in the mapping session), so every number below that is a tick count is a plan to be measured, not a
result. Sources: `docs/recon/group-movement-recon/research.md` §1, §7; `docs/decisions/0017-scenario-expectations.md`;
`tests/data/scenarios/README.md`.

## 1. What the runner can already say

The common checks run on every file (`tests/data/scenarios/README.md:434-444`): replay hash, save/load hash
(mid-run and mid-tick), terrain, stall, occupancy. So "same seed twice, same hash" (research §7 preamble) costs nothing.

| Metric (research §7) | Today | How |
|---|---|---|
| Clear time (orderDone + onSlots) | pin only, no read-out | `by: T` passes at the first tick it holds, fails at T (`README.md:276`); the exact tick needs a bisect or a dump |
| Longest stand of a walker | pin only | `checks.stallTicks` = threshold, a stall is reported once the walker's tile, next tile and step stay equal (`tests/content/scenario_checks.hpp:134-154`) |
| Number of stalls (>=10, >=30 ticks) | **missing** | `UnitWatch` reports each walker once, at the first crossing of one threshold, and stops counting |
| Start spread | pin only | `{ "by": t+N, "group": g, "movedSince": t }` (`README.md:297`) |
| Peak members starting a step in one tick | **missing** | dump only |
| Pushbacks used | **missing** | `Group::pushbackCount` (`src/sim/include/kr/sim/group.hpp:55`) is state, not readable from JSON |
| Pushes, exchanges, side steps, re-routes | **missing, and not worth it** | no event types verified; research §8 leaves it open. Dropped from M1b: stall episodes and pushbacks show the same jam from the outside |
| Path overhead, reversals | **missing** | derivable in the dump from per-tick tile changes (a step back onto the previous tile) |

Verified: there are no serf orders in the vocabulary (`scenario_file.hpp:173-206`, only group and hand orders), so
"a stream of serfs on a road" (research §7.3) cannot be written; see question Q3.

## 2. Verbatim excerpts the scenarios rely on

Time kinds and group conditions (`src/content/include/kr/content/scenario_file.hpp`):

```
468:    enum class ScenarioTimeKind : std::uint8_t {
469:        At,    // the condition holds at tick `tick`
470:        By,    // it holds at some tick <= `tick` (a deadline)
471:        During // it holds at every tick of [tick, lastTick]
472:    };
302:        std::optional<bool> orderDone; // the group has no order running
303:        std::optional<bool> onSlots;   // every member stands on its formation slot and is idle
308:        std::optional<std::uint32_t> movedSince;
```

Checks struct and its parser (the place a new check goes):

```
src/content/include/kr/content/scenario_file.hpp:559
    struct ScenarioChecks {
        std::optional<std::uint32_t> stallTicks; // > 0; none: the evaluator's default
        bool stall = true;                       // false: the stall check is off (excludes stallTicks)
    };
src/content/src/scenario_parse_world.cpp:424
        if (!isObject(value, path) || !keys(value, path, {"stallTicks", "stall"}) ||
            !optionalInteger(value, "stallTicks", path, checks.stallTicks, std::uint32_t{1},
                             std::numeric_limits<std::uint32_t>::max()) ||
            !optionalBool(value, "stall", path, stall)) {
```

Group orders and `orderDone`/`onSlots` meaning (`src/content/src/scenario_expect_table.cpp`):

```
941:            {"orderDone", kGroup, parseBool<g, &GE::orderDone>,
943:                 flag(c, "orderDone", c.entry.group.orderDone,
944-                      c.group == nullptr || c.group->order == sim::GroupOrder::None);
946:            {"onSlots", kGroup, parseBool<g, &GE::onSlots>, groupOnSlots},
558:            const auto on = [&](std::size_t slot, const sim::Unit& unit) {
559:                return unit.tile == slotTile(slot) && !unit.isStepping() &&
560:                       std::holds_alternative<sim::NoTask>(unit.task) && unit.direction == c.group->direction;
```

Note `onSlots: false` means every member is off its slot (line 563 `on(...) != *want` per member), not "not yet all on
slots". A floor "not before tick T" is therefore written `{ "at": T, "group": g, "orderDone": false }`.

Formation layout (`src/sim/src/placement.cpp:89-95`): the leader (index 0) is at the order tile, the others fill rows of
`unitsPerRow` with the leader in the middle of the front row (`half = perRow / 2`, members up to `half` shift left).
Group of 20 with `columns: 5` is 4 rows of 5; the scenario's `at` is the leader's tile.

Stall check and default (`tests/content/scenario_checks.hpp:27, 134-154`): default `kDefaultStallTicks = 100`; only a
unit whose `action` is `sim::WalkAction` counts; a standing mate with a task or no walk is never a stall.

Run and report (`tests/content/scenario_files_test.cpp:106-119, 150-164, 258-267`): the run ends at the last `expect`
tick (or last order) plus one stall threshold; `checkOneFile` sends a nonempty `knownBug` file to `WARN` and fails with
"passes now: remove knownBug" when it passes; a file without `knownBug` is a `CHECK(report.empty())`.

Existing anchors, unchanged by M1b (`tests/data/scenarios/`): `march_column_pass.json` (12 militia, 2 columns, 8-tile
one-wide pass, `stallTicks 30`, `by 260` onSlots, `knownBug` B-002) and `march_mountain_detour.json` (9 swordsmen
round a 5x11 mountain, `stallTicks 30`, `at 41` inside, `knownBug`).

Registration: scenario files are globbed (`tests/CMakeLists.txt:274`), a new `.json` needs no CMake edit; a new test
`.cpp` goes in the list at `tests/CMakeLists.txt:243-246`.

## 3. Scenarios to write

All `format 1`, `explored: "all"`, `players` hands 0 and 1, group `type: "militia"`, `count: 20`, `columns: 5`,
`owner: 0` (two squads of one hand never fight), distinct seeds. Maps are grass `.` with mountain `M`, 40 wide unless
stated. Squad start: leader at `at`, formation rows extend behind it (facing E: rows go west). Leave 4 tiles of grass
around the squad so the start is not itself a chokepoint.

| File | Map (width x height) | Squad and order | Measures (research §7 id) |
|---|---|---|---|
| `squad_corner.json` | 40x30. L-lane 7 tiles wide: horizontal lane y 12-18 from x 0 to 33, vertical lane x 27-33 from y 0 to 18, everything else `M` | leader (10,15) facing E; walk to (30,3) facing N, slots out of sight at start | 1, the 90 degree corner in a lane the squad nearly fills |
| `squad_detour.json` | 40x30. `M` block x 16-24, y 8-20, open all round | leader (9,14) E; walk to (33,14) E | 1, corner in open ground (the 4x5 version of `march_mountain_detour`, where C1 funnels routes onto one corner tile) |
| `squad_gap2.json` | 40x20. wall `M` x 18-19, y 0-19 with a gap y 9-10 | leader (9,10) E; walk to (30,10) E | 2 |
| `squad_gap1.json` | as gap2 with a gap of y 10 only | same | 2, true chokepoint, a queue is expected, stall limit set to the measured longest wait |
| `squad_crowd.json` | 40x20, open ground | squad A as `squad` (id `mover`) at leader (8,10) E, walk to (32,10); idle squad `block` (20 militia, columns 5, owner 0) with leader at (20,10) facing E, no order | 3, the mover crosses the standing squad |
| `squad_head_on.json` | 40x20. corridor 3 wide y 9-11 from x 12 to 27 between `M`; open ground at both ends | squad `west` leader (7,10) E walks to (32,10); squad `east` leader (32,10) W walks to (7,10), both at tick 0 | 4 |
| `squad_reform90.json` | 24x16, open | leader (12,8) facing E, order `formation {turn: 2}` at tick 0 | 5, slot rule alone (turn is 45 degree steps, so 2 is 90 clockwise) |
| `squad_reform180.json` | as above | `formation {turn: 4}` | 5 |

Dropped from the research list: "a stream of serfs on a road" (Q3). `squad_head_on` and the reforms may be cut if the
second slice runs out of room (section 7).

## 4. Expectations to pin, and how they stay a baseline

ADR-0017 reserves `knownBug` for a scenario that reproduces an open bug (`0017-scenario-expectations.md:18`). These
scenarios measure a behaviour, they do not claim it is wrong, so they are **plain passing scenarios whose numbers are
today's numbers**, not `knownBug`. Only the two anchors keep `knownBug`, because their numbers are the target, not the
baseline.

Rule for every baseline file:
- `description` states the measured values and the commit they were measured at, in words (clear tick, longest stand,
  stall count, pushbacks), and says "baseline of the movement before MV1/MV2; a movement slice lowers these
  deliberately".
- Ceilings, not exact values: clear time `{ "by": ceil(measured * 1.1), orderDone + onSlots + alive 20 + inside }`;
  `checks.stallTicks` = measured longest stand + 10 (so a regression to a longer stand fails); start spread
  `{ "by": t + ceil(measured * 1.1), "movedSince": t }`; and, once the vocabulary exists, `checks.maxStalls` (below)
  and `pushbacksMax`.
- Not pinned: peak simultaneous starts and path overhead (they are for the owner to judge the robotic look and the
  slice to compare; they live in the baseline table only).
- Update rule: a movement slice (MV1 slot claim, MV2 lanes) runs the metrics dump, edits the ceilings to the new
  numbers in the same commit and refreshes the baseline table. Ceilings alone do not flag an improvement; the slice
  briefs must say so (Q1 offers a floor).
- A scenario that fails today because the plan misjudged the jam (for example a stall above 100 ticks in
  `squad_gap1`) is fixed by raising its own `stallTicks` to the measured value, never by `knownBug`.

The measured table (one row per scenario: clear tick, longest stand, stalls >=10 and >=30, pushbacks, start spread,
peak starts, steps vs route length) goes into `docs/recon/group-movement-recon/m1b-baseline.md` (a recon diagnosis,
`docs/documents.md` Recon row); it is deleted with the directory when MV closes.

## 5. Vocabulary and tooling to add

All in `content` and `tests/content`; nothing in `sim`.

| # | Addition | Where | Size (lines) | Needed because |
|---|---|---|---|---|
| V1 | `checks.maxStalls: { "ticks": n, "count": m }`: at most `m` walker stand episodes of `>= n` ticks in the whole run (an episode ends when the walker changes tile, next tile or step) | `ScenarioChecks` field and parse (`scenario_file.hpp:559`, `scenario_parse_world.cpp:420-436`), episode counting in `UnitWatch` (`scenario_checks.hpp:134-154`), failure line in `checkFile` (`scenario_files_test.cpp:159-161`), README row | ~70 (content ~30, tests ~40) | counts stalls (research §7), which `stallTicks` cannot |
| V2 | group condition `pushbacksMax: n`: `Group::pushbackCount <= n` at the check tick | `ScenarioGroupExpect` field, one row in the table at `scenario_expect_table.cpp:941-946`, README row | ~25 | caps shoving (C3); `pushbackCount` saturates and resets per order, so read it at a fixed tick (use `at`) |
| V3 | hidden dump `tests/content/scenario_metrics_test.cpp` (`[.][metrics]`) with `MovementMeter` in `tests/content/scenario_metrics.hpp`: runs files by name, prints clear tick (first tick orderDone and onSlots), longest stand, stalls >=10 and >=30, pushbacks at the end, start spread, peak starts in one tick, step count and reversals per squad | new files, one line in `tests/CMakeLists.txt:243` | ~170 | measuring with one run instead of 5-10 bisects per scenario; not part of the quick suite |

V3 uses `loadScenarioFile`, `ScenarioRun::advance` and `World::units().forEachAlive` exactly as `UnitWatch::observe` does
(`scenario_checks.hpp:45-62`). Per-unit tile changes give steps, reversals (tile equals the tile before the previous
one) and starts (a tile or step change from standing).

Optional, not needed for the pins: parse tests for V1/V2 in `tests/content/scenario_file_test.cpp` (one case each,
~25 lines, the parser is a data format and CLAUDE.md asks for parser tests).

## 6. Size and fit

Fixed cost ~88k plus ~40k build gives 128k of the 150k implementer budget, leaving **~22k tokens (~550 lines of
reading, writing and run output) for the work itself**. One slice would need about 300 lines of code, 400 lines of
JSON, a 40-line table, ~450 lines of reading beyond the excerpts and 10-20 run outputs: ~38-45k. It does not fit, so
**split into two slices**.

| Slice | Content | read/write | Fit |
|---|---|---|---|
| **M1b1** vocabulary and meter | V1, V2, V3, parse tests, README rows (`tests/data/scenarios/README.md`, the check and condition tables) | read 450 (`scenario_parse_world.cpp:380-440`, `scenario_expect_table.cpp` bound/flag helpers and ~60 lines of the row table, `scenario_checks.hpp`, the unit action types `src/sim/include/kr/sim/unit.hpp` WalkAction, `group.hpp`), write 300 | ~16k of 22k, fits |
| **M1b2** scenarios and baseline | the eight files of section 3, measuring through V3, pins, `m1b-baseline.md` | read 120 (README sections on orders and expect, the two anchors), write 420 (8 x ~40 JSON, ~40 table, ~60 doc) | ~14k plus 8-10 dump and test outputs (~10k) = ~24k, tight; if it overruns cut `squad_reform180` and `squad_head_on` into M1b3 |

Dependency: M1b2 needs M1b1 merged (V1, V2, V3). Both slices are scenario and test-side, `main` stays green after each.
Scenario run time: 20 units, run to ~600-800 ticks, four whole runs per file; a file over ~1 s gets `"slow": true`
(`README.md:426`), decided from the first test run.

Model: **sonnet** for both. Nothing touches `sim` or the save format; the work is parser, test harness and JSON, which
the contract assigns to the default model (`.claude/heliotrop/contract.md:24`). Use opus only if M1b1's V1 meets an
unexpected `UnitWatch` interaction twice.

## 7. Traps for the implementer

- Order timing: `walk` at `tick: t` takes effect in tick `t+1`; `by` with `orderDone: true` alone passes at tick 0
  (`README.md:410-413`). Always combine `orderDone` with `onSlots` and `inside`.
- `knownBug` on an anchor goes red ("passes now") when a slice fixes it; the slice removes the key (that is the
  deliberate update for the anchors).
- A scenario with `checks.stall: false` must not be used to dodge a stall; set `stallTicks` instead.
- `walk` target must be a passable tile, outside the squad's own slots, inside the map; the translation does not check it
  (`README.md:248`).
- A group order to a tile that the formation cannot fill (slots on `M`) is accepted with odd results; keep goal slot
  rows (4 rows by 5 columns, 4 tiles deep) on grass: the vertical lane of `squad_corner` is 7 wide for that reason.
- Same hand for both squads in `squad_head_on`; hand 1 would be an enemy and attack.
- Measured numbers belong to the sim at `815b3a01`; A1-A4 refactors in the queue (`status.md`) may shift ticks by a few,
  so M1b should merge before them (research §6 already orders it so).

## 8. Open questions

| # | Question | Recommendation |
|---|---|---|
| Q1 | Pin only ceilings, or also a floor ("not done before tick T") so an improvement makes the test fail until updated? | Ceilings only in the files. Floors break on unrelated timing shifts (A1-A4). The MV1 and MV2 briefs carry the instruction "re-run the dump, tighten the ceilings, refresh `m1b-baseline.md`". |
| Q2 | V1 as a `checks` entry (new JSON vocabulary) or keep stall counts in the dump only? | Add V1: the stall count is the single measure that shows the C4/C5 queue effect, and it lets MV1/MV2 pin the gain. Cost ~70 lines. If M1b1 runs over, drop V1 and V2 and keep V3 plus `stallTicks`. |
| Q3 | "Crossing a stream of serfs on a road" cannot be written (no serf orders). | Drop it from M1b. Serfs are walkers like the squad; `squad_crowd` and `squad_head_on` already test crossing. A serf stream can be built later from a real economy scenario (`serf_sawmill_loop.json`) if the owner sees jams there. |
| Q4 | `squad_gap1` with 20 militia may need a stall limit above 100 ticks (23 units one tile). | Accept: set `stallTicks` to measured + 10 and write the reason in its description. |
| Q5 | Should the two anchors stay `knownBug` with their current numbers? | Yes, untouched. They are the target (260 ticks, 30 tick stand); M1b adds the 4x5 baselines next to them. |
| Q6 | Where do baseline numbers live between slices? | `m1b-baseline.md` in this recon directory plus the `description` of each file; the directory goes when MV closes. |

## 9. Not verified

- Every tick count, the stall counts and the run time of each scenario (nothing was run).
- Whether a unit waiting in `Waiting` has `WalkAction` set (the stall check says yes by its use on `march_column_pass`
  evidence: "stall at tick 122", `march_column_pass.json:34`); inferred, not read in `unit_walk.cpp`.
- That `formation {turn: 2}` is a 90 degree clockwise turn: from `README.md:192` (45 degree steps), not from code.
- The game's `--scenario` driver does not read `checks` (`src/game/src/content_scenario_driver*` has no match), so V1
  would not show in the game. Not needed for tests.
