# ADR-0022: Content module: mission import and scenario vocabulary

- **Status:** Accepted
- **Date:** 2026-11-20
- **Decided by:** orchestrator (see [contract](../../.claude/heliotrop/contract.md), section User decisions)

## Context
Mission import, the scenario runner and the scenario vocabulary live in `game`. The recon in
[scenarios-and-missions.md](../archive/recon/code-quality-recon/scenarios-and-missions.md) found four problems:

- `scenario_file.cpp` (in `data`) has two 500-line functions that repeat the order and condition keys in parallel
  arrays. A new keyword touches 6 to 7 places in 3 files.
- The scenario evaluator and the scenario build ship in the game binary, and `GameSession` holds scenario types
  even in normal play.
- `scenario.cpp` mixes four jobs: build, name resolution, post-load setup, and order translation with the run.
- The mission loader (`original_map`, `mission_terrain`, `mission_units`, `world_assembly`) needs only data and sim,
  apart from one render type, but sits in `game`. That type is `render::SavedTerrainLook` (`original_map.hpp`,
  `scenario.hpp`), a plain record of the map file's tile looks and terrain kinds that the renderer later reads.

[ADR-0016](0016-scenario-tests-game-speed.md) and [ADR-0017](0017-scenario-expectations.md) fix the scenario format,
the translation of orders and the expectations. This ADR does not change them. The proposal in
[game-map.md](../architecture/game-map.md) names a `content` module for this code.

## Decision
- New module `content`, namespace `kr::content`, with dependencies `core`, `data` and `sim` only. It does not depend
  on `platform`, `render`, `ui` or `audio`.
- `SavedTerrainLook` moves from `render` to `data`, because it is map-file data with plain fields. Its `fits()` check
  needs `sim::TerrainView`, which `data` cannot see, so it becomes a free function in `render`. This comes first,
  before any file moves to `content`.
- Moves from `game` to `content`: `original_map`, `mission_terrain`, `mission_units`, `world_assembly`, `scenario`
  and `scenario_expect`. Public headers go to `src/content/include/kr/content/`. Private headers (`mission_terrain`,
  `mission_units`) go to `src/content/src/`.
- Moves from `data` to `content`: `scenario_file.hpp` and `scenario_file.cpp`. The parser moves with the vocabulary
  it defines. `data` keeps asset and game-data formats only. Its types move from `kr::data` to `kr::content` with it,
  as the namespace follows the module.
- `world_assembly` stays the file-reading front of world construction. When the planned `sim::WorldBuilder`
  ([sim.md](../architecture/sim.md)) exists, `world_assembly` calls it instead of the `World` constructor and setup
  mutators; there is no clash, and that change is outside this ADR.
- `game` depends on `content`. `--scenario` stays a player-reachable debug and demo run in every build, with no
  compile-out option.
- `GameSession` stops owning scenario types. It gets a narrow driver interface (orders for a tick, verdict). This ADR
  sets the direction only. The interface is designed in a later slice.
- The scenario vocabulary is tables, one descriptor per keyword:
  - order: key, kind, hand-only flag, parse function, function to a `sim::Command`;
  - expectation condition: key, allowed subjects, parse function, check function.

  Allowed-key lists and the "wrong subject" error derive from the tables. The duplicated key arrays and
  `kFirstHandKind` go. Error wording and accepted keys stay identical.
- No change to the simulation: state, save format and hash stay as they are. `mission_terrain` and `mission_units`
  move unchanged. Their size comes from an ordered algorithm, not from sprawl.
- Tests whose subject moves go to `tests/content/` with a `kr_add_tests(content ...)` block in
  `tests/CMakeLists.txt` that carries the compile definitions those tests use today (the asset and scenario
  directories). The helper headers `scenario_support.hpp`, `scenario_checks.hpp` and `populate_failures_string.hpp`
  move with their users, and `tests/data/scenario_file_test.cpp` moves with the parser. `unit_sprites_test` and
  `original_map_gpu_test` stay in `tests/game/`, since they test game and render code.

## Alternatives considered
- A narrow `scenario` library on top of a separate `mission` library → two small modules, each with one consumer.
  This adds CMake edges and gives no isolation gain.
- Keep the code in `game` and split only the files → the evaluator and the scenario types still ship in `GameSession`,
  and the vocabulary stays spread over two modules (`data` and `game`).

## Consequences
- [overview.md](../architecture/overview.md) lists `content` with its dependencies. The `game` row covers it.
  [game-map.md](../architecture/game-map.md) marks `content` as decided by this ADR.
- Parse-error tests in `tests/data/scenario_file_test.cpp` and the scenario suite guard the table refactor. Error
  wording and key order in the scenario files must not change.
- Slices, in order. Each builds and passes the quick suite, with the scenario suite and the parse-error tests
  unchanged, before the next starts.
  - S0: `SavedTerrainLook` to `data`, `fits()` as a `render` free function.
  - S1a: the `content` module (CMake, `kr_add_module`, `game` DEPS) and the mission import (`original_map`,
    `mission_terrain`, `mission_units`, `world_assembly`) with its tests. No logic change.
  - S1b: `scenario`, `scenario_expect` and `scenario_file` with their tests and helper headers. No logic change;
    `GameSession` stays as it is until S5.
  - S2: split `scenario.cpp` by job (build, resolve, setup, orders, run). Split `scenario_file.cpp` into order,
    expectation and world parsers with one shared parser.
  - S3: order table, and one helper for the repeated house-lookup guard in the order translation.
  - S4: expectation table.
  - S5: `GameSession` scenario driver interface.
- The evaluator and the scenario build still ship in the game binary, because `--scenario` stays. What changes is
  the coupling: `GameSession` no longer holds scenario types.
