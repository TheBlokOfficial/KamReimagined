# Rivers and ridges: long barriers that come from somewhere

Pinned to `3ec9bf33`. Paths are under `src/mapgen/` unless given in full. "Inference" marks what was not measured or
seen; no map was generated for this note. Requirements: [editor-generator.md, "Look"](../../design/editor-generator.md#look)
(Rivers, Sea, Barriers of rock, Enclosed ground); [map-generator.md](../../design/map-generator.md#5-barriers). The
two-kinds-per-tile rule, woods and the animated water tiles are not covered here, apart from what these plans owe them.

## 1. How it works today

- `partition` cuts region boundaries into `Border` paths ending at a junction or the map edge (`src/layout.cpp:99-117`,
  `:182-209`); `closeBorders` bends them with ends fixed (`src/barriers.cpp:333-341`).
- `chooseMaterials` (`src/barriers.cpp:120-194`): everything is rock; a length budget (non-ally length times wetness)
  is spent on water. Ally borders and borders under 12 tiles can never be water (`:132-134`). The walk grows from one end
  only, by the straightest next border with no turn limit (`:158-192`), and stops at a dead end or an empty budget.
- Width is drawn per border (`:344-357`). Each non-ally border long enough gets dry gaps (`:222-251`).
- `rasterise` sweeps rock, then water, then clears `keepOpen` (`:371-416`); deposits avoid barrier vertices
  (`src/homes.cpp:266`, `:443`).
- Acceptance: players walk to each other; with openings plugged, no enemies connect (`src/accept.cpp:252-256`, `:283-331`).

| Weakness | Cause |
|---|---|
| Short pieces | Chains cannot pass ally borders, short links or other rivers; the budget ends them mid-map; every border breaks the water with a dry gap; width jumps at each junction |
| From nowhere | Only one end is extended; the map-edge bonus is a preference, not a rule (`:144-146`) |
| Water 1-6 % against 7 % | No area target; openings are subtracted; width 4..6 vertices |
| Lost, no dominant feature | No main element; deposits take 572 tiles a player (`assets_src/mapgen/generator.json:14-17`), more than the water |

## 2. Terrain facts the plan rests on

- Walkable: a mixed tile with 3 walkable corners, or 2 when its lowest-order kind is walkable
  (`src/sim/src/passability.cpp:25-64`). All water kinds are unwalkable and lowest, so 2 water + 2 land is closed: even
  a one-vertex line of water blocks. Swamp is unwalkable but above grass, so 2 swamp + 2 grass is walkable.
- There is no walkable shallow water. A ford is land (`CoastSand`) with single water vertices never adjacent,
  diagonals included, so no tile holds two. It takes no roads (`noRoadCorner`). Its look is not verified.
- Transitions exist for Water over Grass, CoastSand, IronMount, GoldMount, for IronMount over GoldMount, and for Swamp
  only over Grass (`assets_src/terrain/terrain_transitions.json:22`, `:52`, `:93-102`).
- A mine site is a tile whose two top corners are one metal's ore **or barren mount** and whose bottom corners take a
  road (`src/content/src/mine_sites.cpp:18-28`), with slope under 25 (`src/sim/src/build_query.cpp:93-101`). The iron
  mine covers 3 such tiles in a row, the gold mine 2 (`assets_src/houses/houses.json:8-9`).
- Slope limits per tile: walk 25 (`passability.cpp:15`), house 18, field 25, mine 25 (`build_query.cpp:12-14`).

## 3. Base: chains over the whole border graph

Choose long chains across all borders first, then give material and width per chain. Rejected: repairing the greedy walk
(no dominant feature) and drawing a free river before `partition` (rewrites the layout, risks a whole-map template).

### Data

```cpp
// plan.hpp
enum class Source : std::uint8_t { None, Edge, Mountains, Split };
enum class Mouth : std::uint8_t { None, Sea, Swamp, Streams, River };
struct Chain {
    std::vector<std::int32_t> borders;  // from source to mouth
    std::vector<std::uint8_t> reversed; // per border: its path runs against the flow
    Material material = Material::Rock;
    Source source = Source::None;       // rivers only, as is mouth
    Mouth mouth = Mouth::None;
    bool main = false;
};
// Plan gains: std::vector<Chain> chains;
// ClosedStretch gains: std::int32_t endRadius;   (`radius` at `first`, `endRadius` at `last`)
// Opening gains: bool ford;
// Points of a chain from source to mouth: the flow direction for whoever orients water tiles.
[[nodiscard]] std::vector<Point> course(const Plan& plan, const Chain& chain);

// work.hpp
[[nodiscard]] std::vector<Chain> chooseChains(const Context& context, const Plan& plan);
```

### Choice (new `src/chains.cpp`)

1. Graph: nodes are border end points, edges the borders, short ones included, loops skipped.
2. Cheapest paths by Dijkstra over directed borders: length plus a turn penalty from the path tangents, turns past the
   limit refused, ally borders costlier.
3. Main river: among paths between edge nodes with cost at most 1.6 times the end-to-end distance, those within 85 % of
   the longest; the seed draws one. Fewer than two edge nodes: any two nodes.
4. Main ridge: the same over the remaining borders. Branch rivers: from a ridge node or the edge down to the main river,
   until the water target is met. Other borders are rock.
5. Water target: `wetness` mapped to a share of tiles; width of the main river = area / length, clamped.

Ties break by border index, integers only, draws from `context.random(Pass::Barriers, 0)`; openings keep subject `b + 1`.
Chains are taken whole. At junctions other barriers end against the chain (water cuts rock already). A source on a ridge
overlaps the rock, which keeps the joint closed. Only the main chain may cross an ally border, with wide openings.

### Changes

| Place | Change |
|---|---|
| `src/barriers.cpp:120-194`, `:342-359` | `chooseMaterials` replaced; widths computed per chain by arc length (narrow at source, wide at mouth, narrower at openings) |
| `src/barriers.cpp:202-257` | `cutBorder(context, plan, border, material, fromRadius, toRadius, random)`; margin uses the larger radius |
| `src/barriers.cpp:381-388` | interpolate `radius`..`endRadius`; the minimum still applies |
| `tools/mapgen/main.cpp:207-221` | draw chains, flow arrows, fords |
| `generator.json`, `numbers.hpp:39-43`, `src/numbers.cpp:78-81` | start values: main river 7..11 vertices, main ridge 9..14, water 30..100 per mille, turn cosine limit -300, detour 160 %, ally cost 200 % |

Fords (later slice): `buildFords(context, plan, content)` at the start of `buildGround` (`src/ground.cpp:31`) writes
sand and water specks across river openings; heights untouched.

## 4. Source and end of every river; sea and mountain belt

Slice 4 (sea and edge mountain belt) is replaced by [the composition sketch](../../design/generator-sketch.md#slices).

**Rule.** A river chain's source is an edge node (in a mountain belt where there is one) or a ridge node. Its mouth is
the sea, a swamp, a spread into streams, or another river. Leaving over the bare edge is not a mouth.

- **Swamp.** A patch round the last node. No tile may hold swamp and water, so a grass rim of one vertex lies between;
  that rim is walkable, so closure must rest on the river itself (the leak check verifies it).
- **Streams.** Two or three tails of water vertices never adjacent, as in a ford: they look like water and block nothing.
  A continuous thin line would close ways.
- **Split.** A distributary or a side arm is a chain with `source = Split`, its order giving its flow.

**Edge features.** The plan gains, before the homes are placed:

```cpp
enum class EdgeKind : std::uint8_t { Sea, Mountains };
struct EdgeFeature { std::int32_t side; std::int32_t from, to; EdgeKind kind; std::int32_t depth; }; // tiles
// Plan gains: std::vector<EdgeFeature> edges;   (a corner is two features on adjacent sides)
```

- **Draw.** By character: a sea more often the wetter the map (depth 12..24), a belt the more rugged (10..18); never
  both on one side. Start: a sea from wetness 400, a belt from ruggedness 500, each with a seeded chance.
- **Room.** `layoutHomes` and `partition` work on the playable rectangle, the map less the features' depth:
  `onOutline` becomes rectangular, and the clamps and the map centre come from the rectangle (`src/layout.cpp:11-25`,
  `:40-72`, `:229-263`). With an automatic size the edge grows by the depth, up to 256. With a chosen size a feature is
  drawn only if the playable edge stays at least `recommendedEdge(players)`. If home spacing fails, the depth is
  reduced, then the feature dropped, before the candidate is rejected. At 12 players (recommended 245) there is room
  for little or none.
- **Raster.** `rasterise` stamps the strip, with a noisy inner line, into `masks.barrier` as water or rock. Deposits and
  ways then avoid it with no change in `homes.cpp`. Borders reaching it are closed by it; `cutBorder` places openings
  only on the part of a path outside the strips. Path ends on a sea or belt side are the preferred mouths and sources.
- **Shares.** The sea counts in the reported water share; the river target is set separately.
- **Leaks and reach.** Features only add closure. An opening swallowed by a strip would cut players apart, hence the
  clipping; `accept` still checks both.

## 5. Barren rock near homes without empty mine sites

**Today.** `buildBarriers` paints Stone within `homeRadius + 12` of a home and IronMount farther out
(`src/homes.cpp:103-116`), because a south edge of barren mount over grass is a legal, oreless mine site.

**Change.** Paint barren mount everywhere (drop the Stone branch), then comb the south edges. New pass after all deposits
are laid, over `Content`, so that massif flanks (`src/homes.cpp:274`) are covered too:

```cpp
// Removes mine sites under which no ore lies.
void closeEmptyMineFeet(const Context& context, Content& content);
```

Scan rows top to bottom, left to right. Where `mineSiteOfTile` is non-zero, both top corners are barren mount, and the
mine's ore area (`assets_src/houses/work_plans.json:72-77`) holds no ore of that metal, turn the top right vertex into
grass (`kind`, `ground`, `height = under`). The bottom row of a ridge becomes a comb: no two adjacent mount vertices, so
no tile there is a site, and the row above has a mount corner below and takes no road. It only removes rock, so it
never narrows a way; a ridge is at least 4 vertices thick, and the leak check covers the rest. It reads as furrowed
rock (inference). That mount corners refuse a road is assumed from the rule, not read from the tile table.

**Verification.** A test on the real rule, extending `tests/mapgen/generate_test.cpp:224-238`: for every position within
45 tiles of a home where `sim::checkHousePlan` accepts an iron or gold mine, its ore area holds that ore. The same
condition counted in `accept` (through `Check::place`, `src/accept.cpp:36-69`) keeps the slow run honest.

**Stone** then exists only as the deposit patch, 86 tiles a player (`generator.json:14`). One metal per ridge; where
ridges of both meet beside grass a tile would hold three kinds, which the two-kinds pass must handle.

## 6. Enclosed ground

A `Way` cannot express it: ways are routed after barriers and deposits (`src/generate.cpp:116-119`). Borders and regions
can.

- **Pass between mountains = an opening with flanks.** `Opening` gains `std::int32_t flank` (tiles) and `rise` (height
  units). `rasterise` runs rock spurs along both sides of the passage, out from the ridge, `flank` 10..25 tiles each way.
  Skip a pass whose spurs would reach a home core or another opening.
- **Climb.** A function of its own after `routeWays` and before `buildGround`, adding to `height` and `under` a profile
  along the passage: up to the middle and down again, `rise` 16..32 with at most 6 units per tile, under the house limit
  of 18 even with some relief on top, so the floor stays walkable and buildable. It adds to whatever relief exists.
- **Valley = a small region ringed by rock.** `RegionKind::Valley`, grown from its own seed with a cost cap like a home
  (`src/layout.cpp:296-297`), team -1. All its borders close as rock, with one or two openings; one is forced, since
  short borders may give none. A valley with one way in is a place with no task; with two it is a way round.
- **Verification.** Rock only adds closure; `accept` keeps checking leaks and reach. Add: both sides of every opening lie
  in one walk area, on the final heights.

## 7. Slices

Each leaves `main` green and ends with a contact sheet or an editor picture. Lines read / written are estimates.

| # | Slice | R / W | On the picture | Needs |
|---|---|---|---|---|
| 1 | Chains: graph choice, main river and ridge, width and taper per chain, water target, flow order; tests | 900 / 450 | One long river and ridge | none |
| 2 | Barren rock everywhere, comb pass, mine-site test | 700 / 150 | No stone mountains | none; touches `homes.cpp`, so after the relief work |
| 3 | Causeways (instead of the fords described above) | 600 / 150 | A straight, even strip of land across the flow; the river keeps its width and direction on both sides | 1 |
| 4 | Edge features: layout rectangle, sea and belt, opening clipping, rivers end in the sea and start in the belt | 900 / 500 | Sea and mountain frame | 1, 2 |
| 5 | Mouths without a sea (swamp, streams), split arms, source and mouth rule enforced | 700 / 300 | No river stops nowhere | 1, 3 |
| 6 | Passes: opening flanks and climb | 800 / 300 | A way climbing between mountains | 1, 2 |
| 7 | Valleys | 700 / 250 | A ringed valley | 2 |

Order: 1, 2, 3, 4, 5, 6, 7. Slices 1 and 2 share no file. Turning water tiles along `course` can start after 1.

**Tests with slice 1** (`tests/mapgen/generate_test.cpp`): chains contiguous and equal for equal settings; a tapered
barrier at minimum radius separates on both diagonals (beside `:100`). Existing determinism (`:120`) and conditions of
play (`:203`) stay. Slice 3: a ford across a water band connects both sides. Slice 5: every river has a source and a
mouth. Run the `[slow]` case (`:162`) after slices 1 and 4; it does not cover the character extremes
(`docs/handoff.md:25`).

## 8. Risks

- **Room.** Wider water, seas, belts and spurs all take ground; crowded maps may fail buildable (1300) or deposit counts
  (`src/accept.cpp:160-173`) more often. Every feature needs a way to be shrunk or dropped on a retry.
- The same main river through the middle reads as a template: keep the seeded draw among several paths.
- The comb and the ford are judged only on pictures.
- Slices 4 and 6 change what relief and ground work see; `homes.cpp` is being reworked, so its line numbers will move.

## Questions for the owner

1. Decided: a crossing is a causeway, a straight strip of land across the flow, not a sand ford and not an irregular gap.
2. May the map grow past the recommended size to make room for a sea or mountains (recommended: yes, to 256)?
3. How often a sea or mountain frame (recommended: most maps have one, some neither)?
4. May the main river run between allies, with wide crossings (recommended: yes)?
