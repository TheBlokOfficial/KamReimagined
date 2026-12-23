# Rivers and ridges: long barriers that come from somewhere

Pinned to `3ec9bf33`. Paths are under `src/mapgen/` unless given in full. "Inference" marks what was not measured or
seen; no map was generated for this note. Intent: [editor-generator.md](../../design/editor-generator.md#look),
[map-generator.md](../../design/map-generator.md#5-barriers).

## 1. How it works today

### Borders

- `partition` floods regions, then `Tracer` cuts the region boundaries into `Border` paths that end at a node: a
  junction, a change of region pair, or the map edge (`src/layout.cpp:99-117`, `:152-166`, `:182-209`). Loops round a
  region with one neighbour are borders with `front() == back()` (`:109-116`).
- `closeBorders` sets `relation` (enemy, ally, neutral) and bends each path with both ends fixed
  (`src/barriers.cpp:333-341`, `:76-111`), so borders still meet exactly at nodes.

### Material and chains (`chooseMaterials`, `src/barriers.cpp:120-194`)

- Everything starts as rock. The budget is a **length**: non-ally border length times `wetness` (`:123-130`,
  wetness 150..650, `assets_src/mapgen/generator.json:5`).
- A border can be water only if it is rock, not between allies (its `size` stays 0) and at least 12 tiles (`:132-134`).
- Seed: random 1..1000, +1200 if an end is on the map edge, +600 if it runs across the grain (`:144-146`).
- The walk goes from **one** end only, taking the straightest next usable border, whatever the angle (`:158-192`). It
  stops at the edge, when no usable border continues, or when the budget runs out. A leftover budget starts another
  chain elsewhere (`:135`).

### Width, openings, raster

- Width is drawn per border, not per chain: river 4..6, ridge 6..11 vertices (ridge top scaled by `ruggedness`), times
  `widening` 1.0..1.3 on oversize maps (`:344-357`, `generator.json:11`).
- Every non-ally border long enough gets at least one opening (`:222-231`), 4..8 tiles wide, one per 30..75 tiles. An
  opening is a stretch with no barrier at all, half-length `radius + (width + 2) / 2` tiles for water (`:244-251`).
  Ally borders are open except sometimes a rock spur (`:210-219`).
- `rasterise` sweeps rock, then water (water cuts rock), adds noise and clears everything in `keepOpen`: openings and
  home cores (`:371-416`). Deposits are placed afterwards and avoid barrier vertices (`src/homes.cpp:266`, `:443`).
- Acceptance: all players walk to each other (`src/accept.cpp:252-256`); with every opening plugged by water no two
  enemies may connect (`:283-331`). Water share counts fish-passable tiles (`:268`, `:275`).

### Causes of each weakness

| Weakness | Cause |
|---|---|
| Short pieces | A chain cannot continue over an ally border, a border under 12 tiles (the short links between two nearby junctions) or an existing river (`barriers.cpp:132-134`, `:167`). Short links stay rock and interrupt the river. |
| Pieces | The length budget ends a chain mid-map (`:161`); the remainder starts another chain (`:135`). |
| Pieces | Every border breaks the water with at least one dry gap (`:230-251`); nothing shows the river going on. |
| Pieces | Width is redrawn at every junction (`:350-357`). |
| From nowhere | Only one end of the seed border is extended (`:158-192`); the other may stop at a junction. The edge bonus is a preference, not a condition. |
| Sharp turns | "Straightest" has no limit, and uses chords of whole borders (`:171-182`). |
| Water 1-6 % against 7 % | No area target: budget is length, openings are subtracted from it, river width is 4..6 vertices (about one tile less is counted as water). Inference: 7 % of a 200 map is 2,800 tiles, about 560 tiles of a 5-wide river, near three map widths. |
| Lost between deposits | A player's deposits are 572 tiles (`generator.json:14-17`), about 11 % of a 200 map with 8 players: more than the water. Nothing makes one barrier larger than the others. |
| No dominant feature | There is no notion of a main element: seeds are chosen by random score and widths per border. |

## 2. Which terrain a river opening can be

Tile rule (`src/sim/src/passability.cpp:25-64`, `:178`): a mixed tile is walkable with 3 or more walkable corners, or
with 2 when its lowest-order kind is walkable. Kinds (`assets_src/terrain/terrain_kinds.json`):

- `Water`, `FastWater`, `GrassyWater` are water and **not walkable**; their order is the lowest, so a 2 water + 2 land
  tile is closed. There is no walkable shallow-water kind.
- `Swamp` is not walkable. `Ice` is walkable but belongs to snow. `Lava`, `Abyss` close a tile with one corner.
- `CoastSand`, `Sand`, `Dirt`, `Gravel` are walkable.

So a ford can only be **land**. A tile with at most one water corner stays walkable, so a ford can be a coast-sand neck
with single water vertices at least 2 apart (never adjacent, diagonals included) scattered in it. It takes no roads
(a `noRoadCorner` kind refuses them), which matters for stage 2 roads over fords. How it looks is not verified.

## 3. Options

| | B: repair the greedy walk | A: chains over the whole graph | C: river first, regions follow |
|---|---|---|---|
| What | Extend both ends, pass short links, turn limit, budget never cuts a chain, one width per chain | Pick a main river and main ridge as paths over all borders, then branches; material, width and taper per chain | Draw a free spline edge to edge before `partition`; crossing it costs extra, so borders lie along it |
| Look | Fewer breaks; still no main element | Long river and ridge with sources and mouths, one clearly dominant | Best curves, independent of region shapes |
| Leaks | Same as now | Same: closure still comes from borders, radius minima and openings | New: borders that only roughly follow the river need checking |
| Reachability | Unchanged | Unchanged openings; wider water takes home ground, so more rejected maps | Homes can be split unevenly; more rejections (inference) |
| Read / write lines | 500 / 120 | 900 / 450 | 1200 / 500 |

**Recommendation: A.** Only A answers all the weaknesses without touching the partition or the plan's guarantees.
**Runner-up: B**, a part of A that could ship alone. The deciding reason is the dominant feature, which B cannot give and
C gives at the price of a layout rewrite and a risk of a whole-map template.

### How A treats the hard places

- **Junction.** A chain passes through; other borders' barriers end against it. Rock into water is already cut by the
  water pass. Width never changes abruptly inside a chain.
- **Ends.** A river chain must start at the edge or on a ridge node and end at the edge or in another river. A source on a
  ridge overlaps the rock (water carves into it), which also keeps the junction closed. A border not in a water chain is
  rock. Chains are taken whole; the water target decides how many and how wide, never where one stops.
- **Openings.** Same positions and widths as now. In a river the opening becomes a ford (section 2), the banks narrowing
  towards it. Ridge openings stay dry passes. A first step may keep dry gaps and add fords second.
- **Ally borders.** A main chain may run over one at a cost penalty, with wide openings. Small chains never do.

## 4. Steps for A

### Chain choice (new `src/chains.cpp`, add to the module's CMake sources)

```cpp
// plan.hpp
struct Chain {
    std::vector<std::int32_t> borders; // in order from source to mouth
    std::vector<std::uint8_t> reversed; // per border: its path runs against the chain
    Material material = Material::Rock;
    bool main = false;
};
// Plan gains: std::vector<Chain> chains;
// ClosedStretch gains: std::int32_t endRadius;   (radius at `last`; `radius` at `first`)
// Opening gains: bool ford;

// work.hpp
[[nodiscard]] std::vector<Chain> chooseChains(const Context& context, const Plan& plan);
```

1. Graph: nodes are the distinct end points of `plan.borders`, edges the borders; skip loops. Short borders included.
2. Cheapest paths between edge nodes by Dijkstra over **directed borders**, cost = length + turn penalty from the path
   tangents at the node, turns beyond the limit refused, ally borders multiplied.
3. Main river: among paths with cost at most about 1.6 times their end-to-end distance, those within 85 % of the longest
   distance; the seed draws one. With fewer than two edge nodes, use any two nodes.
4. Main ridge: the same over the remaining borders.
5. Branch rivers: from a main-ridge node (else the edge) down to the main river, longest first, until the water target is
   reached or none is left. Everything else is rock.
6. Water target: `wetness` mapped to a share of tiles; main river width = target area / chain length, clamped.

Ties break by border index; integers only; draws from `context.random(Pass::Barriers, 0)`, keeping subject `b + 1` for
each border's openings, so openings do not shift with the chain draw.

### Changes and call sites

| Place | Change |
|---|---|
| `src/barriers.cpp:120-194` | delete `chooseMaterials` |
| `src/barriers.cpp:342-359` | `closeBorders` calls `chooseChains`, then walks chains computing a radius at each border end by arc length (narrow at source, wide at mouth, narrower at fords) |
| `src/barriers.cpp:202-257` | `cutBorder(context, plan, border, material, std::int32_t fromRadius, std::int32_t toRadius, random)`; `margin` uses the larger radius; marks `Opening::ford` for water |
| `src/barriers.cpp:381-388` | interpolate `radius`..`endRadius` along the stretch; `least` still applies |
| `src/ground.cpp:31` | new `buildFords(context, plan, content)` at the start of `buildGround`: coast sand across ford openings, single water vertices 2 apart, `kind` and `ground`, heights untouched. No change to `homes.cpp` or `generate.cpp` |
| `tools/mapgen/main.cpp:207-221` | picture: chains and fords distinct |

### Numbers (`assets_src/mapgen/generator.json`, `numbers.hpp:39-43`, `src/numbers.cpp:78-81`)

All starting values, to tune on sheets: `barrier.mainRiverWidth` [7, 11] vertices (branches keep `riverWidth`),
`barrier.mainRidgeWidth` [9, 14], `barrier.waterShare` [30, 100] per mille (mapped from `wetness`),
`chain.minTurnCosine` -300, `chain.turnPenalty` 20 tiles at a right angle, `chain.allyCostPercent` 200,
`chain.detourPercent` 160, `ford.waterSpacing` 2.

### Tests (`tests/mapgen/generate_test.cpp`)

- Existing: equal settings give identical bytes (`:120`), sweep closes (`:100`), conditions of play including leaks on
  three settings (`:203`).
- Add, over a few seeds from `result.plan`: each chain is contiguous; each water chain ends at the edge or on a node with
  another chain or a closed stretch; equal chains for equal settings.
- Add: a ford pattern stamped across a water band of 64 tiles connects both sides (next to `separates`, `:75`).
- Add: a tapered barrier at minimum radius on both diagonals separates.
- Run the `[slow]` case once (`:162`), and the character extremes by hand with the tool (the slow test does not cover
  them, `docs/handoff.md:25`).

### Risks

- **Main one:** more and wider water takes home ground and deposit room on crowded maps, so more attempts fail (buildable
  1300, deposit tiles at three quarters, `src/accept.cpp:160-173`). Mitigate: cap main width by crowding and drop the
  water target on retries after the character is redrawn.
- A main river through the middle of most maps would read as a template: keep the seeded draw among several paths.
- A river over an ally border hinders help between teammates.
- The ford may not read as shallows: judge a picture before building on it.
- Relief is being reworked separately and is painted after barriers are planned; "rivers in valleys" must then read the
  chains from the plan, not the other way round. This note assumes nothing about that code.

### Size

About 900 lines read, 450 written (`chains.cpp` 200, `barriers.cpp` 90, fords 50, numbers 30, tool 10, tests 70).

## Decisions for the owner

1. Ford look: sand shallows with scattered water (recommended), or a dry gap as now.
2. May a river run between allies (recommended: only the main one, with wide crossings)?
3. How dominant the main river or ridge is (recommended: about twice the width of the others), and whether every map
   has a river as its main feature or a ridge may take that place (recommended: by `wetness`).
