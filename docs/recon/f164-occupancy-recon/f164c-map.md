# F-164c map: logistics-pass scenario for a hungry free serf inside a house

Slice: F-164c (the last open part of F-164, see `fix-handover.md`). Goal: a scenario in `tests/data/scenarios/` that
fails when the F-164 fix is reverted and passes with it, written per ADR-0017. Mapped from code reading only: this
agent had no shell, so no build, probe or check run was made. Every timing below is a derivation to be measured.

## 1. Is the fix on main

Yes. Verified in the working tree (branch `main`, snapshot 7c73d1bc):

- The fix is in place: `src/sim/src/world_houses.cpp:294-299` passes `m_advancing == id` as the enterVertex flag of
  `startStep` in `leaveHouse`; `src/sim/src/unit_walk.cpp:305-310` sets `m_advancing = id` after the step-0 rule, and
  `unit_walk.cpp:369` clears it.
- `.git/logs/HEAD` lines 1197-1200 show `fix(sim): enter a house-exit step's vertex once (F-164)` (e62ffddb), the
  starve scenario commit, and `merge fix/sim-f164-diagnose` into `main`. The handover's "branch" state is stale.
- The starve scenario `tests/data/scenarios/starvation_diagonal_exit.json` is on main.

So the new scenario should **pass** on main. The handover's "To do" is still open.

## 2. What the scenario must set up and expect

Mechanism (from `docs/recon/f164-occupancy-recon/diagnosis.md`, logistics path, lines 30-38): a free serf inside a
house with a free carrier state (`isFreeCarrier`, `src/sim/src/world.cpp:677-681`) turns hungry. The logistics pass
(`World::updateLogistics`, run from `world.cpp:1033-1035` when `logisticsDue()`) calls `sendToEat` (`logistics.cpp:93`)
-> `startEat` (`inn.cpp:199-208` via `inn.cpp:186-195`) -> `leaveHouse` (`world_houses.cpp:245`). With the south tile
blocked, the exit is diagonal. Before the fix, `leaveHouse` entered the vertex at once (`startStep(..., true)`) while
the unit's update had already passed its `++step`, so the tick ends with a step-0 diagonal holding the vertex, which
`VertexOccupancy::rebuild` does not count. The per-tick check (`tests/content/scenario_checks.hpp:157-160`, README
"zajętość" row) reports the divergence on that tick.

**Why the handover's three-blocker design can be simpler.** The handover (`fix-handover.md` lines 25-30) proposes
blockers on S, SW and SE so the serf's own update fails first. Reading the code, a single blocker on S is enough,
because `leaveHouse` takes SW or SE on its own when S is not free (`world_houses.cpp:261-276`), and a free serf
with no home has no own-update exit path: `startHungryWalk` needs `!unit.home.empty()` (`inn.cpp:211`). To verify in
the implementer's run (not read in full): the idle `NoTask` branch of `updateUnit` does not call `leaveIfInside`.

**Setup (draft, to measure):**

- Terrain: all grass, 20 x 20 (as `starvation_diagonal_exit.json`).
- `players`: `[ { "hand": 0 } ]`.
- House "store" of type `store` (the first draft's geometry: store at [5,10], entrance (4,10), S tile (4,11)). The
  serf is inside it but it is **not its home** (`home` empty), so the own hungry walk does not fire.
- Inn "inn" type `inn` at [15,10] with `"wares": { "bread": 1 }`, road row y=11 x 4..14 (as the first draft; the inn
  must be reachable by road from the store's door, verify in the run).
- Blocker: one `sword_fighter` group "blocker" at [4,11] (S tile), `count 1`, `columns 1`, facing `N`, no orders.
  It stands there from tick 0, so S is never free.
- Serf: `units[]` `{ "id": "serf", "type": "serf", "owner": 0, "at": [4,10]?, "insideHouse": "store", "condition": 360 }`
  (condition = `hungryBelow` = 360, from `assets_src/units/units.json:62`; the first decrement to 359 =
  `hungryBelow - 1` marks the pass dirty, `unit_walk.cpp:403-404`). The `at` field is required by the parser but
  is not used for an inside unit: use the store's door tile, to be decided by the implementer.
- `"checks"`: none (default stall check, default per-tick occupancy check).

**Expect (proposed, ticks to measure):**

```json
{ "during": [1, 5], "unit": "serf", "insideHouse": true },
{ "by": 15, "unit": "serf", "insideHouse": false, "conditionMax": 359 },
{ "by": 80, "unit": "serf", "eatingIn": "inn" }
```

The hunger tick is `m_tick % period == conditionPhase` (`unit_walk.cpp:399`), with `period` and `conditionPhase` set
by the unit's start; `units.json` gives `"decayTicks": 10` (`units.json:62`), which bounds the first decrement to about
10 ticks. Measure the decrement tick with a probe run, then tighten `by`. Keep `by` loose enough for the draw.

**Exact state that shows the bug if the fix is reverted.** On the decrement tick T (serf out, diagonal):

- After tick T, `World::occupancy()` / `vertexOccupancy()` differ from `rebuild`, because the serf has step 0 on a
  diagonal (SW or SE) holding the vertex (entrance (4,10) to (3,11) or (5,11)). The per-tick check reports
  `zajętość` at tick T.
- The expected failure line is `<file>: ...` with the occupancy row name (`scenario_checks.hpp`, the `zajętość` row
  of README "Wspólne kontrole"). Exact text is produced by the harness; record it in the implementer's report.

**How to confirm it fails without the fix.** Change `world_houses.cpp:299` from `m_advancing == id` to `true`
(the pre-fix behaviour: every `leaveHouse` takes the vertex at once; `diagnosis.md` lines 30-38). Run the scenario
test (`tools/check.ps1 -Filter`, the scenario test name is `scenario files` / `scenario`, to confirm in
`tests/content/scenario_files_test.cpp`). Expect the zajętość failure at T. Then restore the line in a separate
command (`tools/check.ps1` throws on red; handover line 29-30).

## 3. Vocabulary to add: `units[].insideHouse`

Missing today. Confirmed: `ScenarioUnit` has `fishCount` and `condition` only (`scenario_file.hpp:151-158`); the
`insideHouse` key exists only as an **expect** condition (`scenario_file.hpp:335`, `scenario_expect_table.cpp:962-965`).

### Parser and loader (verbatim excerpts)

`src/content/include/kr/content/scenario_file.hpp:151-158`:

```cpp
    struct ScenarioUnit : ScenarioPlacement {
        // Fish only (the translation in `game` rejects it on another type): the shoal size, 1..255; none: the
        // type's default, as for SET_UNIT without a fourth parameter.
        std::optional<std::uint8_t> fishCount;
        // Start condition (ticks until hunger), >= 0; the translation in `game` rejects one above the type's
        // maximum. none: the drawn default of a placed unit.
        std::optional<std::int32_t> condition;
    };
```

Add `std::string insideHouse;` (or `std::optional<std::string>`) with the house id, resolved like `houses[].id`
(`scenario_resolve.cpp`, the `ids` table).

`src/content/src/scenario_parse_world.cpp:503-511`:

```cpp
        ScenarioUnit item;
        if (!keys(value, path, {"id", "type", "owner", "at", "fishCount", "condition"}) ||
            !placement(value, path, kind, item) ||
            !optionalInteger(value, "fishCount", path, item.fishCount, std::uint8_t{1}, std::uint8_t{255}) ||
            !optionalInteger(value, "condition", path, item.condition, std::int32_t{0},
                             std::numeric_limits<std::int32_t>::max())) {
            return false;
        }
        m_file.units.push_back(std::move(item));
```

Add `"insideHouse"` to the `keys` list and read it with the string reader used for `houses`/`groups` ids
(not read yet: the helper names for an optional string, to check in the same file).

### Build (translation) and placement

`src/content/src/scenario_build.cpp:205-230` (SET_UNIT per unit, then house-before-unit order from
`scenario_parse.cpp:244`). The unit is placed by a script command before tick 0; an inside unit needs a placement
after populate, like the recruits precedent:

`src/content/src/scenario_setup.cpp:136-143`:

```cpp
            if (file.houses[i].recruits) {
                for (std::uint8_t n = 0; n < *file.houses[i].recruits; ++n) {
                    if (!world.placeRecruit(houses[i])) {
                        return fail(source, indexed("houses", i, "recruits"),
```

`src/sim/include/kr/sim/world.hpp:397` declares `bool placeRecruit(EntityId<House> house);`; the implementation is
`src/sim/src/barracks.cpp:125`. A new `World` method (say `placeInside(EntityId<Unit>, EntityId<House>)`) must:

- set `insideHouse = true`, `insideOf = house`, clear the unit's tile (as `finishEntry` does, `world_houses.cpp:226-227`),
  set `action = StayAction{}` and call `stand(unit)` (`world_houses.cpp:232-233`),
- be a `sim` API, so the slice is an **opus** agent per the contract (`sim` slices use opus).

Validation to add in `scenario_build.cpp` (fail with `indexed("units", i, "insideHouse")`): house exists and has the
unit's owner (`owner(...)` pattern at `scenario_build.cpp:216-218`); the house is not a barracks-with-recruit and is
finished; the unit is a free serf type (`type->kind`, `scriptUnitId` pattern at `scenario_build.cpp:211-215`).
Reject a unit that also has `fishCount`.

### Save, hash and validation implications

- `Unit::insideHouse` and `insideOf` are saved and hashed (`src/sim/include/kr/sim/unit.hpp:855-856`). The save
  invariant `src/sim/src/world_save.cpp:380-381` is `!unit.insideHouse || unit.home.empty() || unit.insideOf == unit.home
  || (eat != nullptr && unit.insideOf == eat->inn)`: a free serf with empty `home` passes it, so the scenario
  save-and-load check is valid without changes.
- `m_advancing` is scratch and not saved (handover lines 13-15), so placeInside does not touch it.
- The mid-run save check (`scenario_checks`, "zapis i wczytanie") loads the inside state from the save: no new
  field, so no version change.
- No save format change; no `sim` state field added.

## 4. Existing scenario to model on

`tests/data/scenarios/starvation_diagonal_exit.json` (lines 31-43): a store-like house, a unit with `condition`, a
`blocker` group with `walk` order, `checks.stall: false`, and `expect` with `during`, `at`, `by`. Use it as the
file skeleton. The inn/bread and hunger wiring: `tests/data/scenarios/idle_serf_turns_hungry.json` (inn at [10,8],
`wares: {bread: 1}`, serf condition 365, `expect at 1`).

## 5. Lines to read and to write

**Read (for the implementer), per file:**

| File | Lines | Why |
|---|---|---|
| `src/content/include/kr/content/scenario_file.hpp` | 151-158, 330-340 | `ScenarioUnit`; `insideHouse` expect condition |
| `src/content/src/scenario_parse_world.cpp` | 480-512 | units parser (key list at 504) |
| `src/content/src/scenario_build.cpp` | 205-230 | units placement and owner checks |
| `src/content/src/scenario_setup.cpp` | 100-150 | unit ids and the recruit precedent (136-143) |
| `src/content/src/scenario_resolve.cpp` | 26-100 | how house ids resolve to ids |
| `src/content/src/scenario_parse.cpp` | 240-250 | unit `each` order |
| `src/sim/include/kr/sim/world.hpp` | 395-400 | placeRecruit declaration pattern |
| `src/sim/src/barracks.cpp` | 120-150 | placeRecruit body |
| `src/sim/src/world_houses.cpp` | 190-234 | enterHouse / finishEntry pattern for placeInside |
| `src/sim/src/unit_walk.cpp` | 395-405 | hunger decrement, `period`, `conditionPhase` |
| `src/sim/src/inn.cpp` | 186-212 | startEat, sendToEat, startHungryWalk |
| `tests/content/scenario_file_test.cpp` | 230-270, 760-790 | vocabulary test pattern |
| `docs/design/scenario-tests.md` | E7 section | expect vocabulary decision (read only if needed) |
| `tests/data/scenarios/README.md` | 125-126 | `units[]` row to extend |

Approximately 430 lines read.

**Write:**

| File | Lines | What |
|---|---|---|
| `src/content/include/kr/content/scenario_file.hpp` | ~3 | `insideHouse` field |
| `src/content/src/scenario_parse_world.cpp` | ~6 | key and reader |
| `src/content/src/scenario_resolve.cpp` | ~10 | house id resolve |
| `src/content/src/scenario_build.cpp` | ~15 | checks |
| `src/content/src/scenario_setup.cpp` | ~12 | call placeInside after populate |
| `src/sim/include/kr/sim/world.hpp` | ~3 | placeInside declaration |
| `src/sim/src/world_houses.cpp` | ~20 | placeInside body |
| `tests/data/scenarios/f164_logistics_inside_serf.json` | ~45 | the scenario (name proposed) |
| `tests/data/scenarios/README.md` | ~2 | units row + expect text |
| `tests/content/scenario_file_test.cpp` | ~20 | parse test for the new key and its errors |

Approximately 136 lines written, plus the scenario.

## 6. Size and split

- Read: about 430 lines, about 7k tokens. Write: about 140 lines, about 3k tokens.
- Fixed ~88k plus ~40k build/test/fix plus ~10k reading and writing: about 140k, **inside the 150k budget**. No split
  needed. If the implementer does exceed it, the seam that keeps `main` green is:
  1. vocabulary (`insideHouse` parse, resolve, build, `placeInside`, parse test), with no scenario file;
  2. the scenario file and the README row.

## 7. Open points (to measure in the run, not verified here)

- The decrement tick and its range (`period`, `conditionPhase`): probe, then set the `by` bounds.
- Whether `startEat` checks the hunger gate (condition < `hungryBelow`) before `leaveHouse`: read `inn.cpp:150-200`.
- Whether the idle `NoTask` free serf inside has any own-update leave path: read `unit_walk.cpp` idle branch.
- The store's door tile and entrance offset for the draft geometry (entrance (4,10) in the first draft).
- The `scenario` test filter name for `-Filter`.
