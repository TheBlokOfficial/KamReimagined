# Map generation: architectures, stages, fairness

Research ahead of phase 11, 2026-12-22. Input: [owner's decisions](../../design/editor-generator.md#generator),
[game.md](../../design/game.md), [strategy.md](../../design/strategy.md), [ADR-0054](../../decisions/0054-scope-of-1-0.md).
Marks: **V** verified in the cited source, **I** inference or proposal of this note, **U** not verified.

## 0. Facts of our game that shape the generator

- **V** Iron and gold mines fit only mountain edges facing one way: a minable base tile with rotation 0, or the two
  top corners of the tile are ore mountain and the two bottom corners roadable
  (`kam_remake_ref/src/terrain/KM_Terrain.pas:1226-1270`; our copy `src/sim/include/kr/sim/terrain.hpp:64-70`).
  A usable mine site is a **south-facing** foot of a mountain. Mine sites are independent of the deposit.
- **V** The ore area of a mine is lopsided: iron 7 left, 5 right, 11 up, 2 down; gold 7/6/11/2; coal 4/5/5/2
  (`assets_src/houses/work_plans.json:69-77`). Work ranges: woodcutter, farm, vineyard 10, fisher 14, quarry 16 (ibid).
- **V** Slope limits are not mirror-symmetric: one tile diagonal allows L, the other 2L; L = 18 houses, 25 walking and
  mines (`docs/research/kam-remake/terrain-tiles.md:37-38`).
- **I** So rotating or mirroring one player's sector top-to-bottom does **not** give an equal position: mines,
  house entrances and slopes keep their direction. Only a left-right mirror comes close, and not exactly.
- **V** Deposits have stages 1..5 (`terrain.hpp:83`), so quotas are countable in units. Stone and ore are finite;
  trees are replanted by woodcutters ([game.md](../../design/game.md)).
- **V** A field needs a `Soil` tile; houses need roadable, flat ground (`terrain-tiles.md:11,38`).
- **V** `RandomStream` is Philox keyed by (seed, domain, salt, subject, nonce), independent of draw order
  (`src/core/include/kr/core/random.hpp:43-59`). `generateTerrain` already is integer value noise under
  `RngDomain::MapGen` (`src/sim/include/kr/sim/terrain_generator.hpp:15-20`).
- **V** Strategy: unseen enemy positions force the army to split over several approaches; guards at passes matter; with
  peace time one battle decides (`docs/design/strategy.md:8-13`). **I** A map wants at least two approaches per enemy.

## 1. Whole-generator architectures

### What others do

| Source | Method | Fairness means |
|---|---|---|
| AoE2 random map scripts ([RMS reference](https://docs.racket-lang.org/aoe2-rms/attributes.html)) **V** | declarative script: player lands first, then terrain, then objects with distance constraints; land that finds no position falls back to the map centre | per-player placement rules; no global score |
| 0 A.D. rmgen ([library](https://docs.wildfiregames.com/javascript/rmgen/rmgen_library.js.html), [player.js](https://raw.githubusercontent.com/0ad/0ad/master/binaries/data/mods/public/maps/random/rmgen-common/player.js), read 2026-12) **V** | players on circle, lines or team clusters; base resources at fixed radius (mines 12 tiles, trees 11-13); constraint-checked random tries | same rules per player; a placement that fails after its retries is only logged or silently short |
| HoMM3 / VCMI templates ([format](https://vcmi.eu/modders/Random_Map_Template), [algorithm](https://sources.debian.org/src/vcmi/1.6.5%2Bdfsg-2/docs/developers/RMG_Description.md), VCMI 1.6.5) **V** | zone graph (start, treasure, junction, sealed) with typed connections (guarded, wide, repulsive); zones placed by force-directed annealing, irregular borders, then objects; no placement may split a zone | per-zone quotas of mines, treasure, towns; `minesLikeZone` copies a zone's settings |
| StarCraft search-based ([Togelius et al. 2010](https://www.um.edu.mt/library/oar/handle/123456789/29280), [2013](https://um.edu.mt/library/oar/bitstream/123456789/22906/3/ControllableProceduralMapGeneration.pdf)) **V** abstract only | multi-objective evolution of a compact map genome, Pareto front of trade-offs | fitness functions (their formulas **U**) |
| PSMAGE ([Uriarte, Ontañón, CIG 2013](https://researchdiscovery.drexel.edu/esploro/outputs/conferenceProceeding/PSMAGE-Balanced-map-generation-for-StarCraft/991019173893304721)) **V** abstract only | Voronoi regions given roles, mirrored | symmetry plus balance metrics (details **U**) |
| Civilization VI `AssignStartingPlots` ([forum](https://forums.civfanatics.com/threads/assignstartingplots-defaults-for-vp.662444/page-9)) **U**, secondary | terrain first, then start regions cut by fertility | equal fertility, then tweaks to poor starts |
| Red Blob Games ([polygon maps](https://www.redblobgames.com/x/2022-voronoi-maps-tutorial/)) **V** | jittered or Poisson points, Voronoi regions, noise for elevation and moisture | none; a shaping technique |
| Remake RMG (`terrain-tiles.md` section 6) **V** | player locations, resources, 24 biomes, heights, objects; lobby asks sizes 128..256, resource amounts, obstacles ([lobby](../../recon/mp-menu-recon/lobby-rmg.md)) | protected radius, fixed amounts, a "mine fix" pass |

Wave function collapse solves local adjacency only; connectivity and counts need extra global constraints and
backtracking ([Karth and Smith, course slides](https://creativecoding.soe.ucsc.edu/courses/cmpm202_w20/slides/W2_Tues_Karth_WaveFunctionCollapse.pdf),
**V** via search excerpt). **I** Not a generator for us; our transition rules are small enough for plain propagation.

### Comparison

- **A. Zone graph, constructive** (VCMI + AoE2): build a player graph, rasterise it into zones, fill each zone to its
  quotas, validate, retry on failure.
- **B. Search over a layout genome** (Togelius): evolve zone positions, edges and placements against metric fitness.
- **C. Terrain first** (noise, then pick starts and top up resources; Civilization, the current `generateTerrain`).
- **D. Symmetric sector** (PSMAGE, tournament maps): generate one wedge, mirror or rotate it.

| Need (all **I**) | A zone graph | B search | C terrain first | D symmetry |
|---|---|---|---|---|
| Fairness | good: quotas by construction, checked | best on measured terms only | weak, repairs show | exact geometry, unequal here (section 0) |
| Variety | high | high | highest | low, visibly repeated |
| Control by parameters and hand | direct: graph and quotas | indirect: weights | weak | medium |
| Determinism from seed | simple | holds with integer fitness; fragile to any tweak | simple | simple |
| Testability | invariants per stage | only end scores | weak guarantees | mirror check |
| Locked editor layers | natural: stage = layer | poor: one genome, everything coupled | starts depend on terrain | wedge edits must be copied |
| Cost per map | one pass, few retries | hundreds to thousands of passes | one pass | one pass |

**Recommendation: A.** Its guarantees hold by construction and its stages are the editor layers the owner asked for.
**Runner-up: B** restricted to the layout stage. Deciding reason: exact symmetry is not available in this game, so
fairness must come from per-player quotas and measurement, and A gives that with inspectable stages. **I** From B take
one cheap thing: build K = 8 layouts, score their graphs, keep the best.

## 2. Stages of the recommended generator (all I)

Rules for all stages: integers and `Fixed` only; each stage draws from `RngDomain::MapGen` with `salt` = stage and
`subject` = zone or edge index, and has its own user-adjustable sub-seed, so rerolling one layer leaves the others'
numbers unchanged. Ties in priority queues break by tile index. No hashed-container iteration. N = tiles (16k at
128x128, 65k at 256x256). All of it is integer-feasible; no trigonometry is needed if starts are placed by arc length
on an inset rectangle.

| # | Stage | Algorithm | Parameters (start values) | 256x256 |
|---|---|---|---|---|
| 1 | Layout graph | Starts at equal arc steps along an inset rectangle, random phase, small jitter; teammates consecutive. Neutral nodes: centre plus one between neighbours. Edges: ring plus spokes; each edge typed open, pass, ford or barrier by openness, keeping at least 2 routes between enemies. K candidates, keep best score | size, players, teams, openness, inset 15-20 %, jitter 5 %, K 8 | < 1 ms |
| 2 | Zones | Multi-source Dijkstra growth from node seeds, step cost 10/14 plus low-frequency noise, until each zone reaches its area target; start zones get equal targets | start area share, noise amplitude | ~10 ms |
| 3 | Borders and passes | Boundary of two zones becomes a band (mountain or water) per edge type; a pass is a gap of fixed width carved around a point of the boundary; reserve pass tiles | band 4-10, pass width 4-12, passes per edge 1-3 | ~5 ms |
| 4 | Reserve core | Around each start: flat grass disc, then a farming area of Soil tiles inside work distance; nothing later may write there | core radius 8 (Remake offers 5..10), farm area 500-800 tiles | ~1 ms |
| 5 | Macro fields | Value-noise elevation, moisture, temperature, biased per zone (starts temperate and moist) | climate, two octaves | ~10 ms |
| 6 | Water | Lakes grown from low, wet tiles of neutral zones and barrier edges to a tile budget; a river follows barrier edges with fords at reserved passes; shore band | water share 0-15 %, ford width | ~5 ms |
| 7 | Mountains and deposits | Per start, in a path-distance band: stamp a ridge with a **south-facing foot** of guaranteed mine sites, iron and gold inside the mine area above the foot; coal patches and stone outcrops as blobs grown to a unit quota; extra richer deposits in neutral zones | units per player by richness, distance band per resource, sites >= 3 per metal | ~10 ms |
| 8 | Forests, soil, decoration | Forest blobs to a quota near each start and by moisture elsewhere (jittered-grid points); objects never on reserved tiles or passes | forest share, trees per start | ~10 ms |
| 9 | Kind transitions | Worklist over vertex kinds: a forbidden neighbour pair gets the intermediate kind from the transition graph; reserved tiles have priority | graph from calibration | ~5 ms |
| 10 | Heights | Target from zone role and elevation; then relaxation until every tile meant passable satisfies the exact slope predicate (both diagonals), flat core and fields, mountains above | height amplitude, iterations <= 64 | 20-50 ms |
| 11 | Validate and score | Real derived passability and placement rules, metrics of section 3; on failure reroll the failed stage, then the seed | retries <= 8 per stage, 4 seeds | 20-50 ms |

**Run time (I, not measured):** about 0.1-0.2 s per attempt at 256x256, a quarter of that at 128x128; under 1-2 s
with retries. The map is fit to generate on demand in the lobby.

**Why stage 4 precedes noise:** later stages can then never destroy a start. **Why stage 7 stamps templates:** noise
mountains rarely give enough south-facing sites, and Remake needs a repair pass for this ("mine fix").

**Determinism across machines:** either the host sends the finished map (recommended: simple, survives generator
changes) or all peers generate from seed and parameters, which needs a generator version in the match setup.

**Editor layers:** stages 1, 3, 6, 7, 8, 10 are user-visible layers; each stores its output; hand edits are a per-cell
mask applied on top. Stages 9 and 11 always rerun. A locked layer is kept as is; if a regenerated lower layer conflicts
with it, validation reports the tiles instead of moving them.

## 3. Fairness

### Metrics per player (I)

Distances are walking distances on derived passability, never straight lines.

| Metric | Computation | Proposed limit (to calibrate) |
|---|---|---|
| Buildable area | tiles that pass the house rule, reachable within path distance 25 and 50 | spread <= 10 % |
| Field area | reachable Soil tiles within 25; same test for vineyards | spread <= 10 %, at least farm target |
| Largest clear block | largest connected buildable region of the start | floor, e.g. 600 tiles |
| Distance to resource | to nearest usable point of stone, forest, coal, iron site, gold site | difference <= 15 % or 8 tiles |
| Resource units | units within 40, per resource; iron and gold counted only if a legal mine site covers them | spread <= 10 % |
| Mine sites | count of legal, buildable sites per metal | floor 3, spread <= 2 |
| Resource safety | contested deposit: enemy distance / (own + enemy distance), summed per player | spread <= 10 % |
| Approaches | number of separate passes: min-cut (max flow) between own start disc and each enemy's, then count the connected parts of the cut | at least 2; equal within 1 |
| Approach width | sizes of those parts | each 4..14 tiles; total spread <= 25 % |
| Enemy distance | path length to the nearest enemy start, and mean over enemies | difference <= 10 %; floor |
| Ally distance | teams: path between allies against path to enemies | ally < nearest enemy |

Spread = (max - min) / mean over players. In teams compare per team sums for resources and per player for space. In a
free for all a ring makes neighbours equal; the centre must be equidistant.

### Thresholds used elsewhere

No source read gives transferable numeric limits (**U** for the full texts of Togelius and PSMAGE, unreadable here).
What exists: fixed start distances (0 A.D. above), protected radius 5..10 and absolute resource amounts (Remake lobby:
stone 200-3000, gold and iron 0-1000), "resource safety" by nearness to one base against the others
([Sentient Sketchbook, commentary](https://gamedeveloper.com/design/the-saturday-paper---that-but-bigger), **V** as a
definition). Approach detection in StarCraft tools uses Voronoi or region decomposition
([Perkins 2010](https://ojs.aaai.org/index.php/AIIDE/article/view/12405)); a min-cut is simpler on our grid (**I**). The
limits above are therefore starting proposals, to be replaced by the spread found in good hand-made maps.

### Enforcement

| Way | Good | Bad |
|---|---|---|
| Symmetry | provable, trusted by players | not exact here; repetitive; awkward for 3, 5, 7 |
| By construction | always yields the quotas and passes, fast | guarantees only what a stage models |
| Reject and retry | catches everything measured | alone it may never converge |

**Recommendation: construction plus validation with bounded retry**, no geometric symmetry. A failed final attempt
returns the best-scoring map with its report, never a silently short one (unlike rmgen). Tests: many seeds and all
player counts must pass validation; same seed gives the same map hash.

## 4. Calibration from hand-made maps, in priority order (I)

Measure per installed multiplayer map, grouped by player count; report median and 10th/90th percentile, not means.

1. Per start, within path distance 15/25/40/60: buildable tiles, Soil tiles, stone, coal, iron, gold units, legal mine
   sites per metal, tree count. These become the quotas.
2. Path distance from each start to the nearest of each resource, and to nearest ally and enemy start.
3. Spread of 1 and 2 between players of the same map: the real fairness tolerance that players accept.
4. Passes between enemies: count and width (min-cut), and path length against straight-line distance (openness).
5. Map size against player count; share of water, mountain, forest, buildable ground.
6. Vertex kind adjacency counts (the transition graph of stage 9), including which pairs never touch.
7. Mountain shape: ridge thickness, length of south-facing feet, deposit cluster size, stage distribution, how deposits
   sit behind the foot.
8. Heights: slope distribution by kind, height of mountains, heights around water; how often walkable ground is steep.
9. Forest blob size and density; decoration object frequency by kind.

Items 1-5 are needed for the first playable generator; 6-9 for its look. Maps made for one scripted mission or with
unequal starts should be excluded by hand or by their large spread.

## 5. Owner decisions

| # | Question | Recommendation |
|---|---|---|
| 1 | Architecture | A: zone graph with validation |
| 2 | Symmetric maps? | No geometric symmetry in v1; equal quotas and distances with different shapes. A left-right mirror option can be judged later |
| 3 | How strict is fairness, and who sees it? | Hard floors and spread limits; lobby only shows accepted maps, the editor shows the per-player report |
| 4 | Where are the resources? | A guaranteed, equal, modest supply at each start; richer deposits, above all gold, in contested zones |
| 5 | Approaches between enemies | At least 2 passes per enemy pair by default; an openness setting from "two narrow passes" to "open land" |
| 6 | First version's content | One temperate climate, lakes and rivers with fords, no islands (there are no boats); snow and desert later |
| 7 | Sizes and players | 128-256, 2-8 players; default size proposed from the player count |
| 8 | Lobby or editor only? | Both on one module: lobby offers size, players/teams, richness, openness, water, seed with a preview; all parameters and layers in the editor |
| 9 | Teams | Allies adjacent with an open connection by default; "mixed" as an option |

## Open points

- The measuring tool being written in parallel was not found in the tree; section 4 was not checked against it.
- PDF bodies of the StarCraft and Sentient Sketchbook papers could not be read here; their formulas are unverified.
- Run times and all limits are estimates until the first prototype and the calibration.
