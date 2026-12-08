# Scenario vocabulary tables

Part of the [content architecture](../README.md). The scenario's order and expectation keywords live in two private
tables, one row per keyword. Parser, resolver, order issue and evaluator all read the tables, so a keyword is added in
one place. The data structs are in `kr/content/scenario_file.hpp`; the envelope that reads a whole order or
`expect` entry is in [format-and-parse.md](format-and-parse.md). The tables hold no game numbers; bounds in a parse
function are format limits (a count 1..6, a slot 0..5), the rules are in `sim` and its data files. Expectations are
defined in [ADR-0017](../../../decisions/0017-scenario-expectations.md); the agent-facing key list is
`tests/data/scenarios/README.md`.

## Order table (`scenario_order_table.*`)

`orderTable()` returns one `OrderDescriptor` per `ScenarioOrderKind`, in enum order (a `static_assert` checks that each
row's index is its kind and that the count matches). Fields:

| Field | Role |
|---|---|
| `key` | the JSON key that carries the order body (`walk`, `halt`, `housePlan`, `setMarketWares`, ...) |
| `kind`, `handOnly` | the enum value; a hand order (plans, house, school, market, accept, mode) is given with `hand`, a group order (the first seven kinds, `split`, `link`) with `group` |
| `parse` | reads the body into the `ScenarioOrder` and sets the parser error |
| `command` | builds the `sim::Command` from the world, the order, the group and the id map; nothing when the group or target is gone |
| `resolve` | optional: names to ids on the load copy (house type, unit type, ware, distribution row and slot) |
| `second` | optional: a second command for one order (`setMarketWares` sends the To side as a second command) |

Groups of keywords: movement and combat (`walk`, `halt`, `formation`, `attackUnit`, `attackHouse`, `storm`, `feed`,
`split`, `link`), construction (`housePlan`, `fieldPlan`, `removeHousePlan`, `removeFieldPlan`, `repair`, `demolish`),
school and barracks (`schoolEnqueue`, `schoolRemove`, `schoolMove`, `equip`, `rallyPoint`), market and house terms
(`setMarketWares`, `setMarketAmount`, `setDeliveryMode`, `setHouseAccept`, `setRecruitAccept`, `setWareDistribution`,
`setClosedForWorker`, `setHouseTakeOut`, `setWoodcutterMode`). `facing` is allowed beside `walk` only.

## Expectation table (`scenario_expect_table.*`)

`expectTable()` returns `ExpectCondition` rows (about a hundred), grouped by subject in the order failures are listed.

| Field | Role |
|---|---|
| `key` | the condition keyword (`alive`, `outputMin`, `treesMax`, `visible`, `statsHouses`, ...) |
| `subjects` | a bit set of `ScenarioSubjectKind`; a key used by several subjects has one row per subject |
| `parse` | reads the key into the entry; mostly a template over a member of the subject struct (`parseInt`, `parseBool`, `parseName`, `parseWares`, `parseRect`, `parseList`) |
| `check` | adds the failure text to the `ExpectContext`; null for a row that only narrows another one |
| `partner` | on a `Max` row, the `Min` key it must not be below; the generic `parseMax` rejects a crossed pair |

The `ExpectContext` is resolved once per entry per observation: the world, the subject (group with its living members,
unit, house, the house on a tile, field, tree counts, a unit or group count) and the accumulated failures.

Subjects and what they cover: `group` (members: count, order, formation slots, area, distance, movement since a tick,
projectiles, condition, food, walkability, attack target), `unit` (alive, thought, condition, tile, inside a house,
home, fish, inn seat, carried ware), `house` (state, worker, work state, damage, wares by slot, beasts, school queue,
barracks recruits and rally point, inn eaters, market stock, delivery and woodcutter modes, exhaustion), `area`
(trees and saplings in a rectangle), `tile` (deposit, terrain kind, overlay, lock, field, object, build stage and
progress, plan, fog: explored, visible, remembered looks and vertices), `units` and `groups` (counts by type, owner,
area, condition, thought), `hand` (outcome, result counters, chart samples, message log, troop-hungry events, per-type
statistics, house unlocks).

## Organisation rules

- Enum-valued conditions name their values in a `std::array<std::string_view, N>` indexed by the enum, and
  `static_assert`s tie each scenario enum to its `sim` counterpart; the sim enums are cast by value, so adding a sim
  enum value without the scenario name breaks the build.
- Order of rows is the order of failure lines in a message; it is stable output, tests may match it.
- A key valid for several subjects keeps one meaning (`condition`, `inside`, `marketIn`).
- Ware and unit-type keys are strings in the struct and ids after resolve; see
  [build-and-run.md](build-and-run.md).
- Counters compare exactly unless a `Min`/`Max` pair exists; distances are Euclidean in hundredths of a tile compared
  in squares, in the units of the combat rules.

## How to add a keyword

1. Add the field to the struct in `scenario_file.hpp` (a new subject kind also changes `ScenarioSubjectKind`).
2. Add the row: an order row in `kOrders` at the enum position (and the enum value), an expectation row in `kTable`
   under its subject. Write `parse`; for an expectation write `check`.
3. If it names a type, ware or kind, add the id field and the lookup in `scenario_resolve.cpp` (expectations) or the
   row's `resolve` hook (orders); if it sets start state, add it to `scenario_setup.cpp`.
4. If the evaluator must remember across ticks, extend `ScenarioTrack` and the `track*` functions in
   `scenario_expect.cpp`.
5. Add a parse case to `tests/content/scenario_file_test.cpp` and a scenario under `tests/data/scenarios/`
   ([ADR-0017](../../../decisions/0017-scenario-expectations.md): vocabulary first, then the scenario); update
   `tests/data/scenarios/README.md`.

## Invariants

- One row per keyword and subject; the parser, evaluator and README key list must agree with the table.
- A condition the simulation cannot express yet is an error ("unsupported"), not a no-op.
- A `check` reads the world only; it never mutates it, so the game may use it.

## Gaps

- The agent-facing key list (`tests/data/scenarios/README.md`) is hand-written and Polish; nothing checks it against
  the tables. Proposed, not built: a test that every table key appears in the README.
- There is no schema file; the keys exist only in the two tables, so a tool cannot list them without the code.

## Tests

No dedicated test of the tables as such. Parse and error behaviour per area is in
`tests/content/scenario_file_test.cpp` (cases named `scenario file: ... vocabulary parses`, `expectation errors name the
JSON path`); order-to-command behaviour and condition checks run through the scenario files in
`tests/data/scenarios/` (`scenario_files_test.cpp`).
