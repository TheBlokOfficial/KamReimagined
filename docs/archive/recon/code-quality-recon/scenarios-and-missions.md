# Code quality: scenarios and missions

Read-only recon. Line numbers are from the current tree. **Not verified:** `git log --oneline -- <file>` counts (this agent has no shell). Sizes: scenario_file.cpp ~1860, scenario.cpp 1064+, scenario_expect.cpp ~940. Mission loader proper is `original_map.cpp` (284 lines) plus mission_terrain/mission_units.

## 1. Responsibilities per file

**`src/data/src/scenario_file.cpp`** (JSON text to `ScenarioFile` structs, only `json_fields.hpp` included, no sim dependency; good)
- 16-200 Parser class decl and helpers (path, errors, key checks, ints).
- 201-345 ref/point/legend/terrain readers; 345-425 player, group.
- **425-967 `readOrder` (540 lines)**: one function, 27 order kinds.
- 967-1118 rect, distance, time.
- **1119-1625 `readExpect` (500 lines)**: 8 subject kinds, 66 condition keys.
- 1625-1799 checks, placements (house/unit/group), field setup, `run`.

**`scenario_file.hpp`** (437): one struct per vocabulary item (`ScenarioOrder`, `ScenarioGroupExpect`, `ScenarioUnitExpect`, `ScenarioHouseExpect`, `ScenarioTileExpect` ...), 24+ enums mirroring sim enums.

**`src/game/src/scenario.cpp`** (1064), four jobs in one file:
- 36-260 build a synthetic `MapFile` + `MissionScript` from the scenario (`buildMapFile`, `buildScript`).
- 262-430 and 663-850 name-to-id resolution of expectations and orders (`resolveExpect`, `resolveOrders`).
- 434-660 post-load world patching with direct World mutators (`setUpMarket`, `setUpTerms`, `addHouseWares`, `placeFields`, `applyConditions`).
- 755-850 `buildScenario` orchestration; 851-1090 `commandFor` / `handCommandFor` (order to `sim::Command`, ~15 copies of the same "house lookup + null check" at 905-1023); 1086+ `ScenarioRun`.

**`scenario_expect.cpp`** (942): evaluator. 17-95 helpers; 96-590 `checkGroup/Unit/House/Wares` (house alone 386-589); 589-850 area/count/hand/tile; 849 dispatch; 909+ `ScenarioEvaluator` state machine.

**`mission_terrain.cpp`** (787): one `MissionTerrain` class, KaM script order of fields/houses/roads/flattening (cohesive, a straight port of an ordered algorithm). **`mission_units.cpp`** (377): `MissionUnits` unit/group placement from script commands with passability scratch (cohesive).

## 2. Parser: cohesive or growing vocabulary?

A growing vocabulary, with keyword names repeated by hand. Evidence:
- `readOrder` lists the 27 order keys twice, 426-452 (`kKindKeys`) and 456-486 (allowed keys), plus `kFirstHandKind = 7` (453), an index into the array that breaks silently when one inserts a key before it.
- `readExpect` has seven per-subject condition arrays and a 66-entry `kAllConditions` (1120-1180+) that duplicate each other; the "unknown key for this subject" check depends on them agreeing.

**Places one new expectation condition touches (e.g. `woodcutterMode`, 51 files hit by grep, 18 in src/tests):**
1. `scenario_file.hpp` field (+ enum if any), 2. subject condition array and `kAllConditions` in `readExpect`, 3. the parse branch, 4. `scenario.cpp` `resolveExpect` if it holds a name (ware, type, house id), 5. `scenario_expect.cpp` check function (+ track state if time based), 6. a unit test in `tests/data/scenario_file_test.cpp` (5 hits), 7. scenario JSON. Measured on `noTakeOut`: header 2, parser 7, resolver 7, checker 4, tests 2. A new order kind adds: enum value, both key lists, parse branch, `commandFor`/`handCommandFor` branch, possibly `resolveOrders` = 6-7 places in 3 files across 2 modules.

Severity: **medium-high** (not a correctness bug; cost is tokens and silent-drift risk). Size alone (1800 lines) is lower severity than the two 500-line functions, which a reader must load whole to add one key.

## 3. Placement of test harness in production

- `game` links `core platform data sim render ui` (`src/game/CMakeLists.txt:2`); `scenario.cpp`, `scenario_expect.cpp` (lines 18-24) are compiled into the game library and exe. Consumers: `application.cpp:28,456` (`--scenario` flag, genuine player-side feature: debug/demo run), `game_session.hpp:10-11,124-128` (session holds `ScenarioIds`, `ScenarioEvaluator`, scenario orders), tests.
- So the evaluator (940 lines, 34 `world.` calls) ships and `GameSession` carries scenario members even for normal play. **Severity: medium.** Real costs: ~3000 lines in the shipped binary, `GameSession` knows scenario types, and `scenario_expect` reads sim internals widely (includes `sim/house_cells.hpp`, `placement.hpp`, `snapshot.hpp`). Binary size is not a stated concern; the coupling and context cost are.
- `data/scenario_file.*` in `data` is fine as a format parser (no sim deps), but 24 mirrored enums and expectation structs there are test vocabulary living next to real asset parsers.
- Orders already go through `world.enqueue(...)` commands (`scenario.cpp:1048-1081`): good, scenario input is not hand-mutated during the run. Setup, however, mutates directly (`world.setMarketTrade`, `addStoreWares`, `addInputWares`, `addOutputWares`, `setBeastAges`, `placeRecruit`, `placeField`, `setHouseTerms`: `scenario.cpp:451-582`). These are post-load world patches that bypass the mission path; acceptable for test fixtures, but this is where scenario setup and mission load diverge.

**Mission loader.** Not hand-built in `game` from scratch: the pipeline is `MissionScript` -> `loadOriginalMap` (`original_map.cpp`, includes only data/sim headers) -> `buildWorld`, with `mission_terrain`/`mission_units` working on `sim::Terrain` and plain data (they include no `World`; `mission_units` only `sim/placement.hpp`, `unit.hpp`). This is a sound shape. Placement in `game` is the questionable part: it depends only on data+sim, so it could sit in a `mission` library below `game`. **Severity: low.**

**Duplication scenario vs mission:** low. `buildScenario` (`scenario.cpp:755-805`) synthesises a `MapFile` and `MissionScript` and calls the same `loadOriginalMap` + `buildWorld`; real duplication is only the post-load patch step. Positive finding: scenarios exercise the real mission path.

## 4. Target shape (direction)

- New static library `kr_scenario` (deps: core, data, sim, and mission loader), holding scenario build/resolve (`scenario.cpp`), the order translator, and the evaluator. `game` depends on it only for `--scenario`; `GameSession` gets scenarios through a small interface (orders provider + verdict) instead of owning `ScenarioIds`/`ScenarioEvaluator`. Tests link it. Optionally compile it out of the release exe (option, not required).
- Split by job: `scenario_build.cpp` (map/script synthesis), `scenario_resolve.cpp` (name to id), `scenario_setup.cpp` (post-load patches), `scenario_orders.cpp` (order to command), `scenario_run.cpp`; evaluator split `expect_group/unit/house/tile/area/hand.cpp` with a dispatch file.
- Parser: split `scenario_file.cpp` into `scenario_parse_order.cpp`, `scenario_parse_expect.cpp`, `scenario_parse_world.cpp`; keep one shared `Parser`.
- **Table-driven vocabulary** for orders and conditions: one descriptor per keyword (`name`, subject kinds allowed, parse function, check function pointer). Allowed-key lists and the "wrong subject" error are derived from the table, so the two parallel arrays and `kFirstHandKind` disappear; a new condition becomes a struct field + one table row + one check function (3 places instead of 6-7). For orders: a table row `{key, kind, hand-only, parse, toCommand}` collapses the 27-entry lists and the `commandFor`/`handCommandFor` branches; also factor the repeated house-lookup guard (`scenario.cpp:905-1023`) into one helper.
- **Cost:** medium (about 2-3 slices: first mechanical file split, then tables for orders, then for expectations). **Risk:** low for the split (pure moves; scenario suite and `scenario_file_test` catch regressions); medium for tables (error-message wording and key order in 100+ scenario files must stay identical; keep parse-error tests as guard). The library extraction is low-risk but touches CMake and `GameSession`.
- Do not touch `mission_terrain.cpp` / `mission_units.cpp` except optionally moving them with the loader; their size reflects an ordered algorithm, not sprawl.

## Summary table

| Finding | Severity |
|---|---|
| Duplicated keyword lists, 500-line `readOrder`/`readExpect`, 6-7 edit places per keyword | medium-high |
| Evaluator + scenario build ship in `game`; `GameSession` holds scenario members | medium |
| `scenario.cpp` mixes four jobs; setup bypasses commands with direct mutators | medium |
| Mission loader in `game` though it needs only data+sim | low |
| Scenario/mission duplication, mission files size | not a problem |
