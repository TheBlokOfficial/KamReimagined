# Scenario file format and parser

Part of the [content architecture](../README.md). A scenario is a small world written as JSON in
`tests/data/scenarios/<name>.json`: terrain as a character grid, players, houses, units, groups, timed orders and pass
conditions ([ADR-0016](../../../decisions/0016-scenario-tests-game-speed.md),
[ADR-0017](../../../decisions/0017-scenario-expectations.md)). The parser reads the text into the structs of
`kr/content/scenario_file.hpp`; it resolves no names and touches no `sim` state. Translation is in
[build-and-run.md](build-and-run.md); the keyword tables are in [vocabulary-tables.md](vocabulary-tables.md). The
agent-facing key reference is `tests/data/scenarios/README.md` (Polish); the design background is
[scenario-tests.md](../../../design/scenario-tests.md).

## Entry points

- `parseScenario(json)` returns a `ScenarioResult`: the `ScenarioFile`, or a `data::JsonError`.
- `readScenario(path)` reads the file and parses it; on failure it sets the error's `file`.

Sources: `scenario_parse.cpp` (root, ids, shared helpers), `scenario_parse_world.cpp` (terrain, players, houses, units,
groups, fields, checks), `scenario_parse_orders.cpp` (the order envelope), `scenario_parse_expect.cpp` (the
expectation envelope), `scenario_parse_internal.hpp` (the `Parser` class). The per-keyword bodies live in the two
tables.

## Root keys

`format` (required, must be `kScenarioFormat` = 1), `description`, `seed` (required), `localHand`, `defaultGoals`
(`none`, `build`, `fight`), `fog` (`classic`, `dynamic`), `explored` (only `"all"`), `terrain` (required), `roads`,
`fields`, `players`, `houses`, `units`, `groups`, `events`, `orders`, `expect`, `checks`, `slow`, `knownBug`, `saveAt`. Any other
key is an error. `events` is the mission-events rule list, read by `data::readMissionEventList`
(see [mission-events.md](../../../design/mission-events.md)).

## Rules

- **Strict.** Every object checks its key set (`keys`); an unknown key, a wrong type, an out-of-range integer or a
  duplicate is an error. Keys the format reserves but `sim` cannot hold (`construction` on a house, `controller` on a
  player) fail as "unsupported" instead of being ignored.
- **Terrain.** `legend` maps one visible ASCII character to a tile (a palette name or a number 0..255), optionally with
  `height` and `object`; a bare name or number is a tile-only entry. `rows` are strings of one length, every character
  in the legend, at most 65535 on a side. All coordinates are 0-based tiles.
- **Ids.** Houses, units and groups share one namespace; `id` is optional and unique. Read order is fixed: players,
  houses, units, groups first, then `orders`, then `expect`, so every id a later entry names exists and has the kind
  the key needs (`checkId`: "unknown id" or "is a house, which does not fit here").
- **Orders in time.** `tick` must not decrease between entries; an order has exactly one of `group` or `hand`, and
  exactly one keyword key. The keyword decides which of the two it takes.
- **Expectations.** Each entry has exactly one time key (`at`, `by`, `during`: `[first, last]`), exactly one subject
  key (`group`, `unit`, `house`, `area`, `tile`, `units`, `groups`, `hand`) and at least one condition valid for that
  subject. A condition of another subject fails ("is not a condition of a group"); `forHand` is a tile key only.
  `Min`/`Max` pairs must not cross; `alive` and `aliveMin`/`aliveMax`, and a unit's `condition` and its bounds, exclude
  each other. A `units` or `groups` entry needs `min` or `max`.
- **Placement.** A house `at` is the entrance tile (as `SET_HOUSE`), a unit `at` its tile, a group `at` the leader's flag
  tile (as `SET_GROUP`). Warriors go in groups only; that is checked at build time.
- **Start state keys** (house `wares`, `beastAges` of 5 values 0..3, `recruits`, `market*`, `deliveryMode`, `refuse`,
  `refuseRecruits`; unit `fishCount`, `condition`; group `condition` or per-member `conditions`) are shape-checked
  here; which house type may carry them is checked in build.
- **Names are not resolved.** House, unit, ware and terrain-kind keys stay strings; id fields (`houseTypeId`,
  `unitTypeId`, `fromWareId`, `kindId`, ...) stay 0 until [build-and-run.md](build-and-run.md) fills them.
- **Coordinates are not checked against the grid.** `point` accepts 0..65535; the build step rejects what lies outside.
- **`checks`.** `stallTicks` (>= 1) or `stall: false`; both together is an error.
- **`slow`, `knownBug`.** Flags for the test runner, kept on the `Scenario`.
- **`saveAt`.** An array of ticks (each >= 1, strictly increasing) where the test runner saves and reloads; kept on the
  `Scenario`.

## Errors

A failure carries the file, JSON line and column, and in the message the JSON path (`groups[2].type`,
`terrain.rows[1]`, `expect[3].alive`) or, for the grid, the row and column. The first failure stops the parse; there
is no error list. Helper failures that do not name a place are prefixed with the path (`located`).

## Invariants

- The parser holds no game data, so it is deterministic and independent of `SimData`.
- Every id the parser accepts exists in the file and has the right kind; later stages may assume it.
- File order is kept for orders, expectations, players' locks, rules and goals (a later lock wins).

## Gaps

- No whole-file error list: one error per run.
- Type-key and ware-key typos surface only at build time, after the whole file parsed.
- Header comments in `scenario_file.hpp` and `scenario.hpp` still say the translation is "in `game`"; it is in
  `content` (`scenario_build.cpp`). ADR-0016 names `kr/data/scenario_file.hpp` and `kr/game/scenario.hpp` for the same
  reason (the module split moved them). Proposed, not built: correct the comments.
- The format has no version path beyond `format: 1`; a second version is not designed.

## Tests

`tests/content/scenario_file_test.cpp` (31 cases, tag `[data][scenario]`): the design-note example, minimal file
defaults, malformed terrain, roads, errors naming the JSON path (`scenario file: errors name the JSON path`,
`expectation errors name the JSON path`), group/hand order mixing, and one case per vocabulary area (school, inn,
barracks, market, delivery mode, woodcutter mode, accept flags, take-out, hand statistics, locks and unlock rules,
goals, AI blocks, `forHand`). `tests/data/scenario_palette_test.cpp` covers the palette file. The parser's whole-file
behaviour is exercised again by every file in `tests/data/scenarios/` through
[build-and-run.md](build-and-run.md).
