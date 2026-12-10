# Scenario build and run

Part of the [content architecture](../README.md). `buildScenario` turns a parsed [`ScenarioFile`](format-and-parse.md)
into a `Scenario`: a `sim::World` plus the orders, expectations and id map kept beside it. A scenario is built by the
same importer and `buildWorld` as a mission map, so terrain, passability, house entrances, road at the door, flattening
and formation layout follow the mission rules ([ADR-0016](../../../decisions/0016-scenario-tests-game-speed.md) point 3).
Sources: `scenario_build.cpp`, `scenario_resolve.cpp`, `scenario_orders.cpp`, `scenario_setup.cpp`,
`scenario_run.cpp`, `scenario_expect.cpp`; public headers `scenario.hpp`, `scenario_expect.hpp`.

## Build order (`buildScenario`)

1. `buildMapFile`: the grid becomes an in-memory `.map` (`MapFormat::Remake`, revision 16000), `(width+1) x
   (height+1)` vertices, the last row and column copying their neighbour as in the file format. A legend tile is a
   palette name (`assets_src/scenarios/palette.json`) or a number below the installation's tile count; the vertex
   kind comes from the palette entry or from the tile's first corner. Height defaults to 0 (flat). `roads` set the
   road overlay on tiles.
2. `buildScript`: an in-memory mission script in this order: per player `SET_ALLIANCE`, goals (`ADD_GOAL`,
   `ADD_LOST_GOAL`), house locks (`BLOCK_HOUSE`, `RELEASE_HOUSE`, `RELEASE_ALL_HOUSES`); then `SET_HOUSE` for every
   house, `SET_UNIT` for units, `SET_GROUP` for groups. Houses precede units so units step aside from them. Each
   placement is preceded by its owner's `SET_CURR_PLAYER`; the owner must be a declared player and the place inside
   the grid. A single unit may not be a warrior; a group must be a warrior; `fishCount` is only for the fish type.
3. `resolveExpect` and `resolveOrders` fill ids on copies of the file's lists (see Resolve).
4. `loadOriginalMap` imports the map with the script (`makeMissionRules`), then `checkImport`: any import warning,
   a rejected house or unit, or a placed count differing from the file's is an error, never a silent loss.
5. Direct map edits: `applyConditions` (start condition above the type's maximum is an error), `applyUnlockRules`
   (no `.dat` command carries a rule), `applyAiSetups` (computer hands; positions must lie on the grid), then `events`
   with `checkEventConditions` and `checkEventGroups`, `defaultGoals`/`fightMode`, and `explored: "all"` as a
   whole-map clear-up for every listed player.
6. `buildWorld(map, sim, seed, &placed, fog)` makes the world; an entity that failed to insert is an error.
7. `addHouseWares` and `placeFields` apply the start state (Setup).
8. The `Scenario` is assembled with the id map (`id` -> house, unit or group entity).

`loadScenario(path, ..., seed)` is `readScenario` plus `buildScenario`; a given seed replaces the file's before the
build, since the seed is world state. An error string is `<source>: <where>: <what>`, empty on success.

## Resolve

Names become ids on copies, never on the parsed file. Ware keys use `wares.json`, terrain kinds
`terrain_kinds.json`, unit and house keys `units.json` and `houses.json`. For a house expectation each ware must be a
slot the type really has (a store accepts any ware); market conditions need a market type; a `groups` count needs a
warrior type. A hand order needs a declared player. An order's own name-to-id step is the `resolve` hook of its table
row ([vocabulary-tables.md](vocabulary-tables.md)).

## Setup (state placed before tick 1)

- `wares`: a store or barracks takes them into stock, any other house into an input slot, else an output slot.
- `beastAges`, `recruits` (placed one by one; the pool may be full), a marketplace's trade and In/Out stock set as plain
  state (no exchange runs), delivery mode and `refuse` flags through `World::setHouseTerms` (a barracks refuses arms
  wares only; an armor workshop its own inputs only).
- `fields` through `World::placeField` with the age and stubble flag; a refused field is an error.

Every refusal by the world is an error naming the file path, so a scenario cannot ask for something the simulation
cannot hold.

## Run

- `issueDueOrders(world, orders, ids, cursor)` queues every order whose tick equals `tickCount()`, in file order,
  through `World::enqueue(owner, command)`: a group order with the owner of its group, a hand order with its `hand`.
  The path and gate are those of a player's click. An order whose group, target or house is gone is skipped without
  an error; an order already past is skipped.
- `firstDueOrder(orders, tickCount)` gives the cursor for a world loaded at a tick. The schedule is scenario data, not
  world state, so it is not saved and the save format does not change.
- `ScenarioRun` holds the cursor. `start()` runs the controllers' start (a new run only, never after a load);
  `advance(n)` repeats: due orders, command log, `World::tick()`, observer, controllers, through `runCommandTick`.
  `issueDue(world)` serves a caller that owns its world (the game's scenario driver, `content_scenario_driver.cpp`).
- Computer hands (`aiSetups`) are scenario data, not world state; `makeControllers()` runs them.

## Verdict (`ScenarioEvaluator`)

Read-only and integer-only over the world. Call `observe(world)` at tick 0 and after every tick.

| Time key | Passes | Fails |
|---|---|---|
| `at` | at its tick, when it holds | at its tick, when it does not |
| `by` | at the first tick it holds | at its tick if it never did |
| `during` | at its last tick, after holding throughout | at the first tick of the interval where it fails |

An entry whose ticks pass without an observation fails as "not observed in its ticks". `lastTick()` is the last tick at
which any entry can be decided; `passed()` needs every entry decided and none failed. A failure message is
`expect[i] at <tick> (by|during ...): <subject> <what> = x, expected y`, with several failed conditions joined by
`; `. Entries with memory (`movedSince`, `projectilesMin`, `troopHungryCount`) are tracked at every observation in
`ScenarioTrack`, so they are not true by a late look alone. Per-condition checks are in
[vocabulary-tables.md](vocabulary-tables.md).

## Shared checks (test side)

Every file in `tests/data/scenarios/` also passes the checks of `tests/content/scenario_files_test.cpp` and
`scenario_checks.hpp`: no unit on an impassable tile, no stall beyond `stallTicks` (default 100 ticks, overridable by
`checks`), no occupancy conflict, a hash-series replay from the start snapshot and the command log, a save and load
mid-run (and at every tick of the file's `saveAt`, each checked for the loaded hash, identical re-saved bytes and the
continuous run's end hash), and a save with the queued orders before a tick applies them. `knownBug` turns a failure into a warning, and a
pass into a failure ("remove knownBug"). `slow` files get the `[slow]` tag and their own case; the quick files are dealt
into shards. The whole group skips without `KR_KAM_REMAKE_DIR`.

## Invariants

- A scenario is built by the mission importer; no field of `OriginalMap` or `Terrain` is filled directly except the
  listed edits (conditions, unlock rules, AI, events, goals, clear-ups).
- The seed is fixed before the world is built; the schedule is never saved.
- Order issue is deterministic: file order within a tick, owner from the group.

## Gaps

- Orders of a missing group are skipped silently; a scenario that expects them cannot tell from the verdict.
  Proposed, not built: a counter of skipped orders in the run.
- The game's `--scenario` shows the evaluator's verdict; a shared pass or fail report format outside the test target
  is not defined.

## Tests

`tests/content/scenario_load_test.cpp` (8 cases: entities under ids, unknown palette name, undefined tile, place outside
the map, bad house wares, distribution rows, market state and ids, importer-rejected house),
`tests/content/scenario_run_test.cpp` (4: tick-0 orders, file order within a tick, resume at the first due order,
controller log and replay), `tests/content/scenario_files_test.cpp` (the shared checks over every scenario file).
The evaluator has no dedicated unit test; every `expect` in the 228 scenario files exercises it.
