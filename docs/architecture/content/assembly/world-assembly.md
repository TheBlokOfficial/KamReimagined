# World assembly

Part of the [content architecture](../README.md). Code: `world_assembly.hpp/.cpp`. Callers: `startup_assets.cpp`
(`loadSimData`, `loadImportData`), `match_assembly.cpp`, `save_file.cpp` (`makeRulesWorld`), `scenario_build.cpp`.
How a match request becomes a world is in [match-assembly.md](match-assembly.md).

## State

Two plain records, read once at startup and then immutable:

- `SimData`: every rule table a `sim::World` is built from (terrain kinds, deposits, map elements, house types,
  build menu, house and unit defines, wares, market, ware distribution, work plans, derived `houseEconomy`,
  `UnitDefinitions`, tree rules, field stages, goal sets) plus `aiTactics`, which only the AI controllers use. Each
  member names its source file in the header; none is optional.
- `ImportData`: what the map import adds, namely terrain transitions, KaM tile definitions, object rules, player
  colour lists (single player and the menu's multiplayer choices), the palette, and the two per-mission directories
  `<dataDir>/unlocks` and `<dataDir>/events` (kept as paths, read per mission).

Both come with a result type (`data` or `error`, plus `warnings`). Nothing here is simulation state; the world copies
what it needs.

## Mechanisms

- **`loadSimData(dataDir, packDir)`** reads our JSON files from `dataDir` (the `assets_src` layout) and map
  elements, house defines and unit defines from `packDir/defines.krpk` (entries `mapelem`, `houses`, `units`). The
  first failure stops the load and the error names the file and the reason. Order: terrain, deposits, map elements,
  houses, build menu, units and movement, combat, step sounds, wares, market, houses sound triggers, work plans, object
  rules, goal sets, AI tactics.
- **Cross-checks** make a mismatch a load error instead of a silent wrong world: `wares.json` must hold exactly
  `sim::kWareCount` wares; the key order of `market_ratios.json` and `market.json` must equal `wares.json`; unit,
  house, ware-distribution and work-plan references are resolved against the other tables
  (`check*References`, `resolveWareDistribution`); sound files may only name known units and houses.
- **Unit stat patches** (`applyStatPatches` over `unit.dat`) return warnings, not errors; they land in
  `SimDataResult::warnings`.
- **Derived values**: house max health and sight are computed here. Sight is the `houses.json` global radius when set,
  else the `houses.dat` record, and the marketplace takes `market.json`'s sight unless a global radius is set.
- **`loadImportData`** needs `SimData` for the terrain-kind count: the packed `tiles` must name kinds below it, so a
  pack built from another `terrain_kinds.json` is rejected. A missing pack or entry is an error because packs are
  build products ([ADR-0035](../../../decisions/0035-runtime-packs-and-provenance-manifest.md)). The palette is `optional` in the record only;
  the loader requires it.
- **`makeMissionRules`** bundles pointers into both records for `loadOriginalMap`; both must outlive it.
- **`makeRulesWorld(data, seed)`** is a 1 x 1 world with the rules and nothing else, the template `sim::loadWorld`
  fills. `makeWorld` (private) is the single place rules reach a `World`, so a fresh match and a loaded save share them.
- **`buildWorld(map, data, matchSeed, ids, fog)`** takes the map's terrain (moved out) and runs in this order:
  1. hands with an AI setup become `HandController::Ai`;
  2. `populateWorld`: houses first, then units and groups in mission order; failures are counted and reported on
     stderr as one warning;
  3. goals: the map's goals plus default goals, converted to `sim::Goal` instances;
  4. events through `toSimEvents`, groups resolved once by the ids just placed;
  5. chart period: `kFightChartPeriod` (30 ticks) for fight maps, `kBuildChartPeriod` (150) otherwise;
  6. `startFog(fog)`, then `setFogKnowsAll` for every AI hand (Remake's AI never consults fog), then the `!CLEAR_UP`
     reveals (`exploreFogAll` or a disc at `at + 1`).

## Rules and invariants

- **Placed hands.** A hand is "placed" when it has a house, site or unit after populating. Goals of or about any other
  hand are skipped, otherwise they would decide the match at once.
- **Default goals** (`DefaultGoals::Build` uses goal-set key 3 "all buildings", `Fight` key 4 "all troops"): for each
  placed hand a survive goal on itself and a victory goal on every placed enemy; allies are never targets.
- **Goal conversion** follows [ADR-0025](../../../decisions/0025-mission-goals.md): victory on `t` is
  `any[count(t) == 0, outcome(t) == lost]`, survive is `count(t) >= 1`. A goal whose set is missing, or lists a type
  past `sim::kMaxGoalTypes`, is dropped with a stderr warning; a hand whose goal list `setGoals` rejects gets a warning.
- **Invalid events** drop all events with a warning; the match still starts.
- The start order (stamps, `!CLEAR_UP`, mission actions) is fixed by [ADR-0029](../../../decisions/0029-fog-of-war.md);
  `buildWorld` has no hook for mission start actions yet.
- Same `OriginalMap`, `SimData`, seed and fog mode give the same world; nothing here reads a clock or the filesystem
  after the loaders.

## Deviations from Remake

- Data tables are our JSON files and `.krpk` packs, not Remake's `.dat` and Pascal tables read at runtime; Remake has
  no equivalent of cross-checks between tables.
- Goals are data-driven instances over goal sets, not Remake's fixed condition code; default goals follow Remake's
  `AddDefaultGoals`. No deviation number in `deviations.md` covers this.

## Gaps

- Warnings from `buildWorld` go to stderr, not into `MatchSetup::notes`.
- No unit test builds `SimData` from synthetic tables; every load test needs the real data files and packs.
- Mission start actions have no code site in `buildWorld` (comment only).
- `SimDataResult::warnings` is filled but the caller's handling is outside this document.

## Tests

`tests/content/world_assembly_test.cpp`: sim data and import data load from real files; missing import files and a
missing defines pack name the file; a world holds the map's entities; default goals give each placed hand survive and
per-enemy victory goals; missing game files are an error. Fight and build chart periods, `!CLEAR_UP` and AI fog flags
have no dedicated test here (`match_assembly_test.cpp` covers AI hands and events indirectly).
