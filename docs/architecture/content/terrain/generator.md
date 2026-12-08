# Terrain generator

Part of the [content architecture](../README.md). Code: `src/sim/include/kr/sim/terrain_generator.hpp`,
`src/sim/src/terrain_generator.cpp` (`sim::generateTerrain`), `RngDomain::MapGen` in `rng_domain.hpp`; caller
`src/content/src/match_assembly.cpp`. Output type: [model.md](model.md).

## What exists today

The generator is **terrain-only**. `generateTerrain(TerrainGenParams{width, height, seed})` returns a `Terrain` with
heights and two kinds, Grass and Stone. It places no objects, deposits, overlays, locks, base overrides or mine-site bits,
no houses or units, no start locations and no mission script. A map generator in the full sense, one a player could
start a game on, does not exist; the checklist at the end lists what it needs.

`assembleMatch` ([../assembly/match-assembly.md](../assembly/match-assembly.md)) uses it when `MatchRequest::mapPath` is
empty: it wraps the terrain into an `OriginalMap` whose houses, units, groups, goals, alliances and AI setups are all
empty, with the default player colours, no saved look and the request's fight mode. The world then starts with no mission.
The defaults are 128 x 128 tiles and terrain seed 1 (`kDefaultGeneratedEdge`, `kDefaultGeneratedSeed`), so a plain start
shows the same map; `--map-seed` and `--map-size` change them. The terrain seed is separate from the match seed
(`MatchRequest::seed`, the simulation's streams).

## Rules

- **Pure function of the parameters.** Integer and `core::Fixed` arithmetic only, no `float`, no clock, no container whose
  order matters; the same parameters give the same terrain on every machine.
- **Seed rule.** Each lattice value is drawn from a fresh `core::RandomStream` keyed by
  `{seed, domain MapGen, salt, subject, nonce 0}`: `salt = channel << 8 | octave index` (so each channel and octave has its
  own lattice), `subject = lattice row << 16 | lattice column`. The value depends only on the seed and the lattice point,
  never on the map size, so a larger map with the same seed extends the smaller one over the common area.
- **Height.** Four channels of value noise (a lattice of random 0..255 values, smoothstep interpolation, octaves summed by
  weight): elevation (broad regions), ridge (folded noise, a crease becomes a ridge, only on high ground), detail (the hills)
  and rock. Heights are mixed in percent of the range, stretched around the midpoint and passed through smoothstep, so
  valley floors and plateaus flatten and slopes steepen. Output covers the whole byte 0..255.
- **Kind.** A vertex is Stone when height plus a rock bias reaches a level (mountains), or when the rock channel is strong
  above the valley floor (outcrops); otherwise Grass. The constants carry their tuning in `terrain_generator.cpp`: tuned on
  128 x 128 maps for roughly 10-25 % stone, about a quarter of the vertices above half height, and nearly all grass tiles
  walkable under Remake's corner spread.
- **Order of writes.** Row by row, `setVertexHeight` then `setVertexKind` per vertex; each vertex depends only on the noise,
  not on earlier writes.
- **No saved look.** Every tile's look is computed from its corners ([look-data.md](look-data.md)).

## Invariants

- Edges 1..1024 (`Terrain` precondition); the lattice subject packs each coordinate into 16 bits, which the smallest cell
  size (4 vertices) keeps far below its limit on a 1024 map.
- Same `TerrainGenParams`, same terrain hash. Changing a constant, the noise, the RNG or the terrain's hash layout changes
  the output: update the pinned test only on purpose.

## Deviations

None from Remake: the generator is new content, not a copy of a Remake behaviour. Deviation #11 (Polish, in
[deviations.md](../../../design/deviations.md)) records the direction of a map editor built on a non-destructive stack of
generators with manual finishing and an own map format; neither exists.

## Gaps

- The tuning constants are in code, not in a data file, against the convention that numbers live in data. Moving them out is
  open.
- Generated terrain has no objects, so no trees, and no deposits or mine-site bits, so no stone quarry on it and no mine can
  be placed (placement reads the bits and deposit table, not the kind).
- The kind set is Grass and Stone. Water, sand, snow and the kind-transition graph ADR-0004 leaves open are not built.
- An own map format does not exist: `.map` with its `.dat` is read at run time (deviation #11 names the format as a
  direction). A generated map cannot be saved as a map file, only as a save of a running match
  ([../save-file.md](../save-file.md)).

## What a full map generator will need (proposed, not built)

A checklist, not a design. Each item is something `sim`, `content` or `data` does not do today.

- [ ] **Terrain layers:** kinds beyond Grass and Stone with a legal neighbour rule (the transition graph, ADR-0004), water
  and shore, and a look for them without a saved look.
- [ ] **Objects:** trees and other map objects by Remake object id, respecting the blocking and KillByRoad rules of
  [map-objects.md](../import/map-objects.md); no object on a start area.
- [ ] **Deposits:** stone, coal, iron and gold as deposit bytes with stages, plus the mine-site bits of mountain-edge tiles
  that the import computes from the original tile id today (a generator has no original tile).
- [ ] **Start locations:** one per player, with a buildable flat area around it, equal resources within reach (fairness) and
  a walk connection between all of them ([walk areas](../../movement/grid/walk-areas.md)).
- [ ] **Players and start state:** the hand count and controllers, colours, each hand's starting houses, wares and units,
  expressed the way the import hands them to `buildWorld` ([../assembly/world-assembly.md](../assembly/world-assembly.md)).
- [ ] **Script and goals:** default goals for the mode, unlocks of houses and the AI setups of computer hands
  ([mission-extras.md](../import/mission-extras.md)).
- [ ] **Where it runs:** a pure function in `sim` for terrain only (as today), the rest in `content`, which owns the
  assembly of a world from a map; the output must feed the same `OriginalMap` path as an imported map.
- [ ] **Parameters and seed:** a seed that does not move other streams, a size, a player count and an option set the menu can
  fill in; stable across map sizes where possible.
- [ ] **Own map format:** a file the generator or an editor can write and the game read, with an ADR; today only `.map` +
  `.dat` is read.
- [ ] **Tests:** determinism (same seed, same state hash), pinned output, a scenario that starts on a generated map, and
  checks of the fairness and connectivity rules above.

## Tests

`tests/sim/terrain_generator_test.cpp`: vertex grid sized from the tile size; same seed gives the same arrays and hash;
a pinned hash for 16 x 16, seed 42; different seeds differ; heights vary over several seeds; 128 x 128 is mostly grass
with some stone, stone 5-20 % of vertices, a height spread of at least 100, a share of sloped vertices; the default map
(seed 1) is hilly with plains to build on; a larger map extends the same landscape. A hidden `[.preview]` case prints an
ASCII view for tuning. `tests/content/match_assembly_test.cpp`: the same request and seed give the same world (skipped
unless `KR_KAM_REMAKE_DIR` is set). No dedicated test of the empty mission of a generated match.
