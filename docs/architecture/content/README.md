# Content and map architecture (`kr::content`, terrain in `kr::sim`)

**Status.** How a map, a mission, a scenario and a save become a world today, and how the terrain they fill is modelled.
Each file below holds one mechanism with its rules, inputs and outputs, invariants, deviations from Remake, gaps and test
coverage; there is no global gap list. Behaviour is bound by [ADR-0022](../../decisions/0022-content-module.md) (the module),
[ADR-0004](../../decisions/0004-terrain.md) and [ADR-0006](../../decisions/0006-terrain-appearance.md) (terrain),
[ADR-0025](../../decisions/0025-mission-goals.md) (goals), [ADR-0031](../../decisions/0031-mission-events.md) (events) and
[ADR-0035](../../decisions/0035-runtime-packs-and-provenance-manifest.md) (packs). Tick order, state ownership and saves
are in [sim.md](../sim.md) and [saves.md](../saves.md), not repeated.

**Scope.** In: everything that turns files into a `sim::World` before the first tick: the `.map` and `.dat` import, the
mission terrain, units and extras, world and match assembly, the map and campaign catalogues, the scenario test format, the
content side of save files, the runtime packs and their data files; plus the terrain model and the terrain generator.
Out: fog ([../../design/fog-of-war.md](../../design/fog-of-war.md), [ADR-0029](../../decisions/0029-fog-of-war.md)); the
semantics of mission events ([../../design/mission-events.md](../../design/mission-events.md)) and goals
([../../design/mission-goals-end.md](../../design/mission-goals-end.md)); the minimap
([../../design/minimap.md](../../design/minimap.md), [ADR-0032](../../decisions/0032-minimap.md)); computer players
([ADR-0030](../../decisions/0030-enemy-ai.md)); passability and walk areas ([../movement/README.md](../movement/README.md));
the save container ([../saves.md](../saves.md)); menus and rendering in `menu`, `game`, `render`. Numbers (map lists,
palettes, goal sets, terrain tables) live in the data files of [data-files.md](data-files.md), never here. Deviation
numbers refer to [deviations.md](../../design/deviations.md) (Polish).

**Words.** *Import*: reading an original `.map` and `.dat` into an `OriginalMap`. *Mission*: the `.dat` command list applied
over the terrain. *Assembly*: building a `sim::World` and its presentation data from an `OriginalMap` or a generated
terrain. *Match*: one running game assembled from a `MatchRequest`. *Scenario*: a JSON test file that builds a world and
states what must hold ([ADR-0016](../../decisions/0016-scenario-tests-game-speed.md),
[ADR-0017](../../decisions/0017-scenario-expectations.md)). *Look*: the drawn appearance of a tile, not simulation state.

## Contents

| File | Holds |
|---|---|
| [terrain/model.md](terrain/model.md) | `Terrain` layers, kinds, overlays, locks, deposits, mine sites, `kMaxEdge`, dirty flags, flatten, hash and save |
| [terrain/look-data.md](terrain/look-data.md) | kinds, transitions, tile looks, tile definitions, overlay data, `SavedTerrainLook`, which look is drawn |
| [terrain/generator.md](terrain/generator.md) | `generateTerrain`, seed rule, `MapGen` domain, today's limits, checklist of a full generator |
| [import/map-file.md](import/map-file.md) | `.map` read: header, tiles, heights, objects; the `.dat` info pass |
| [import/map-objects.md](import/map-objects.md) | map elements and object rules (blocking, KillByRoad, trees, deposits) |
| [import/mission-script.md](import/mission-script.md) | `.dat` command list, parse, errors, unlocks, goal sets |
| [import/mission-terrain.md](import/mission-terrain.md) | `applyMissionTerrain` order: fields, houses, units, roads, flatten; `MissionTerrainRules` |
| [import/mission-units.md](import/mission-units.md) | units, groups, group orders, populate order, failures |
| [import/mission-extras.md](import/mission-extras.md) | goals, alliances, house locks, clear-ups, event conversion, `mission_ai` setups |
| [assembly/world-assembly.md](assembly/world-assembly.md) | `SimData`, `ImportData`, `buildWorld`, `makeRulesWorld`, fog start, errors |
| [assembly/match-assembly.md](assembly/match-assembly.md) | `MatchRequest`, `assembleMatch`, `chooseLocalHand`, `controller_set`, `command_loop` |
| [catalog/map-catalog.md](catalog/map-catalog.md) | `MapCatalog`, `MapEntry`, size class, texts, `LocationInfo`, colours, sort order |
| [catalog/campaign-catalog.md](catalog/campaign-catalog.md) | campaign catalogue, campaign info, progress file |
| [scenario/format-and-parse.md](scenario/format-and-parse.md) | scenario JSON, parser layers, error wording |
| [scenario/build-and-run.md](scenario/build-and-run.md) | build, resolve, setup, orders, run, verdict |
| [scenario/vocabulary-tables.md](scenario/vocabulary-tables.md) | order and expectation tables, how to add a keyword |
| [save-file.md](save-file.md) | content side of saves: `rulesInputs`, load and save glue, bounds |
| [packs.md](packs.md) | KRPK reader side, locales, provenance classes, rules fingerprint |
| [data-files.md](data-files.md) | `maps.json`, `campaigns.json`, palette, goal sets, terrain tables: what reads each |

## Where content runs

Content has no phase in the tick: it runs before the first tick, between ticks and at load.

| When | What | Entry |
|---|---|---|
| Start-up | read the data files and packs into `SimData` (rules for `sim`) and `ImportData` (what the import needs) | `world_assembly` |
| Match start, from a map | `.map` + `.dat` -> `OriginalMap` -> `buildWorld` -> `MatchSetup` | `assembleMatch` -> `loadMapFile` |
| Match start, plain start | `generateTerrain` -> an `OriginalMap` with no mission -> `buildWorld` | `assembleMatch` ([terrain/generator.md](terrain/generator.md)) |
| Between ticks | an AI controller's commands go into the command loop | `controller_set`, `command_loop` |
| Test | scenario JSON -> world -> orders -> expectations | `scenario_*` |
| Load and save | the content part of a save: rules inputs, look, map name | `save_file` |

## Module dependencies

`src/content/CMakeLists.txt` declares `DEPS core data sim ai`, and that is what the code links: `ai` is there for the
controller adapter (`controller_set`, `command_loop`). [overview.md](../overview.md) lists the same four. ADR-0022 says
`core`, `data` and `sim` only; the CMake file wins. The direction is one way: `game` and
`menu` depend on `content`, `content` knows no renderer, UI or platform code.

## What is not here

- **An own map format.** Only today's `.map` + `.dat` is read, at run time, from the Remake installation; the data
  assets come from the packs. An own format, with an ADR, is a gap named in [overview.md](../overview.md) and in deviation #11
  (the editor direction). The generator checklist in [terrain/generator.md](terrain/generator.md) says what it must carry.
- **A full map generator.** `generateTerrain` makes heights and Grass or Stone only; objects, deposits, start locations,
  players and script are proposed, not built.
- **Multiplayer and a network match.** The module `net` does not exist; a `MatchRequest` describes a single-player match.

## Reading order

For a mission: [import/map-file.md](import/map-file.md), then [import/mission-terrain.md](import/mission-terrain.md), then
[assembly/world-assembly.md](assembly/world-assembly.md). For a change to terrain: [terrain/model.md](terrain/model.md)
first. For a new scenario keyword: [scenario/vocabulary-tables.md](scenario/vocabulary-tables.md).
