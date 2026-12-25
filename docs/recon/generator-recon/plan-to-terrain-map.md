# Pencil plan to a playable map: slice map

Pinned to `dc1fe602`. Paths are under `src/mapgen/` unless given from the root. "Verified" means read in the code;
items marked (unverified) must be checked by the implementer.

## Q1. Stages after the plan: what they read and how the pencil plan feeds them

Order: `src/generate.cpp:126-162`.

| Stage | Reads from the old plan | Pencil plan feeds it |
|---|---|---|
| `drawPlan` (sketch, layout, chains, closeBorders) | - | replaced by `pencil::composePlan` |
| `rasterise` (`barriers.cpp:512-579`) | borders, closed stretches, openings, homes | **rewrite**, small: lines and masses to the barrier mask |
| `stampElement` | `sketch.element` | drop |
| `layCrossings` (`crossings.cpp:570-767`) | borders, openings, chains | **rewrite the search loop** (~120 lines); `measure`, `alignRiver`, `bridgeFits`, `layBridge`, `layStrip` kept |
| `buildRelief` (`relief.cpp:207-357`) | homes, `sketch.element` (245-257, 296-305), `reliefScale` (269) | thin: homes; delete element blocks, constant relief scale |
| `limitSlopes`, `buildBarriers` (`homes.cpp:114-132`) | masks only | unchanged |
| `Depositor::massif` (`homes.cpp:254-384`) | homes; *searches* a spot (291-298) | thin: spot fixed from `Deposit::at/end` |
| `coalFloors`, `stonePatch` | homes, `regionOf` (192, 488, 740, 789, 810) | unchanged search; `regionOf` from `Plan::towns` |
| `routeWays` (`barriers.cpp:363-431`) | regions, openings | drop: stamp `Plan::ways[].points` |
| `buildGround` (`ground.cpp:59-114`) | openings, `dirtBias`, region kind, homes | thin: strips, constant bias, `regionOf[i] == 255` for "not a home" |
| `shapeWater`, `separateKinds`, `settleShores`, `raiseStone`, `settleMountains` | content and masks only | unchanged |
| `paveCrossings` (`crossings.cpp:769-949`) | `borders[].openings[].crossing` (776-778) | thin: loop over a strip vector |
| `buildGroves` (`ground.cpp:116-309`) | homes, `woodBias`, `strayPercent` | thin: constants, plus bias on wood cells |
| `accept` (`accept.cpp:429-547`) | homes, `regionOf` (301), openings (489-495), plug test (497-545) | thin; **delete the plug test** (open contact between regions is legal in a pencil plan) |
| `placeScenery` (`scenery.cpp:81,107,296`) | homes, openings | thin: homes and strips |
| `toDocument` / `flowTurns` (`document.cpp:46,79`, `crossings.cpp:951-977`) | homes, chains via `course()` | thin: river lines' points and widths |

The pencil types hold all of this (`include/kr/mapgen/pencil_plan.hpp:65-241`). `teams` numbering matches
(`p * teams / players`: `pencil_work.hpp:81`, `src/work.hpp:61-63`).

**Non-square maps.** The page has one size slider (`src/game/src/editor/generator_view.cpp:95-96,151-153`) and
`GeneratorSettings` one edge (`include/kr/mapgen/generate.hpp:22`), so only squares reach the generator.
`mapdoc::EditorDocument::flat(width, height)` takes both (`src/mapdoc/include/kr/mapdoc/editor_document.hpp:30`), but the
kept passes assume one `context.size` throughout (161 uses of size in 10 files). Keep squares (`width = height = size`)
until T4.

**Sizes.** The plan refuses `A < 3500 * P` (`pencil_plan.cpp:77`): 12 players need an edge of 205 or more. Its range is
96..256 (`pencil_plan.hpp:23`). Whether `recommendedEdge` and `numbers.minEdge/maxEdge` respect both is (unverified).

## Q2. Cut into slices

| Cut | Slices to first playable map | Verdict |
|---|---|---|
| Design T1-T3 (`generator-core.md` section 8) | T1 750 + T2 600 (mines, coal, stone are in T2) + tiles from T3 | playable only after about 1350+ lines; new outline and ownership machinery first |
| Thin end to end | S1 450 + S2 650 | old kept stages fed directly; playable after S2; looks and ownership checks come after |

**Recommended: thin.** Runner-up: the design cut. Deciding reason: every kept pass already produces working mines,
coal, stone, bridges and woods; only their inputs change.

| Slice | Content | read/write (lines) | Branch |
|---|---|---|---|
| S1 | `Layout` from the pencil plan, barrier mask, passes, planned bridges and fords; not wired in | 1600/450 | green, old generator still plays |
| S2 | switch `generate` to it, mines at planned feet, accept, tool, delete old plan code and dead tests. **Playable** | 4200/650 | green |
| S3 | result tests back on the new core (coal, mines, stone, bridges, water, save-load, seed sweep), unused numbers out of `generator.json` | 2500/500 | green; merge after the owner plays |
| later | T2 outlines and cell ownership, T3 looks, walk comparison, T4 width and height | as design | |

Not needed: stage 8 bodies, stage 11 causes and characters. `Mass`, `Relation` of those are ignored if absent.

## Q3. Removing the old code (all in S2)

- Delete: `src/sketch.cpp`, `include/kr/mapgen/sketch.hpp`, `src/layout.cpp`, `src/chains.cpp`, `src/barriers.cpp`
  (move `stampSegment`, `stampPath`, lines 10-41, into a new `src/mask.cpp`; `VertexMask` and both declarations stay).
- `include/kr/mapgen/plan.hpp`: keep `Crossing` (strip, 49-58), `VertexMask`, the two stamp functions; delete the rest.
- `src/work.hpp:206-233,257`: drop sketch functions, `stampElement`, `layoutHomes`, `partition`, `chooseChains`,
  `closeBorders`, old `rasterise`, `routeWays`.
- `CMakeLists.txt:4-28` follows.
- `tools/mapgen/main.cpp:185-445`: `planPicture`, `sketchPicture` and the old parts of `reportText` go; keep the terrain
  picture and `--plan` (already on the pencil plan, 447-455).
- Tests: delete `tests/mapgen/sketch_test.cpp` (`tests/CMakeLists.txt:484`). In `generate_test.cpp` keep the swept
  barrier (153), equal settings (173), save-load (673) and mines/conditions (1289) cases; drop 1357 (main feature);
  comment-free removal of the rest that reads `plan.borders`, `plan.chains` or `plan.sketch` and restore them in S3.
  Which cases read those fields is (unverified): the compiler lists them.
- The old generator stays until S2; S2 removes it in the same commit series, so `main` never holds both.

## Q4. S1: layout, masks, crossings (full)

Goal: from a `pencil::Plan`, the masks the old passes take, with a bridge or ford at every planned crossing.

New `src/town_layout.hpp`, `src/town_layout.cpp` (add to `CMakeLists.txt`; link nothing new):

```cpp
namespace kr::mapgen::detail {
    inline constexpr std::uint8_t kNoTown = 255;
    struct River { std::vector<Point> points; std::int32_t radius; };  // for flowTurns; mean half width, sub-units
    struct MineFoot { std::int32_t player; bool iron; Point west; Point east; }; // vertex aligned, sub-units
    struct Layout {
        std::vector<Point> homes;            // by player, vertex aligned
        std::vector<std::uint8_t> regionOf;  // (size + 1) per row: player whose town it is, or kNoTown
        std::vector<River> rivers;
        std::vector<MineFoot> feet;          // in Plan::deposits order, iron and gold only
        VertexMask wood;                     // 1 on wood masses and wood quarters
        std::vector<Crossing> strips;        // filled by rasterise
        std::int32_t lost = 0;               // planned river crossings that got no strip
    };
    [[nodiscard]] Layout layoutOf(const Context&, const pencil::Plan&);
    void rasterise(const Context&, const pencil::Plan&, Layout&, Masks&);   // overload; old one stays until S2
    void layCrossings(const Context&, const pencil::Plan&, Layout&, Masks&); // in crossings.cpp
}
```

Steps, in order:

1. `layoutOf`. Homes from `nodes[0..players)` (settlements come first, `pencil_plan.hpp:65`), rounded to a vertex.
   `regionOf` from `towns[p].cells`: cell index `c` covers tiles `(c % cellsWide)*2..+2`, `(c / cellsWide)*2..+2`
   (assumes town cells index `Plan::cells`, unverified). Rivers from `lines` of kind `River`. Feet from deposits of kind
   Iron/Gold (`at`, `end`; planned lengths 20 and 14, `pencil_work.hpp:20-21`). Wood from `masses` of kind `Wood` and
   `quarters` of kind `Wood`.
2. `rasterise`: create `barrier`, `keepOpen`, `stamped` as `barriers.cpp:513-516`.
   - Rock first, then water (a river cuts a ridge, `barriers.cpp:520`). Per line segment `stampSegment` with radius
     `(widths[i] + widths[i+1]) * kSub / 4`, floor `kSub*3/2` for water and `kSub*9/4` for rock; copy the ragged fringe
     (`barriers.cpp:517-553`).
   - `Mass` cells: `Mountain`, `Outcrop` to `kRock`; `Lake` to `kWater` (all four... every vertex of the 2x2 tile cell,
     3x3 vertices). A river end of `LineEnd::Lake`: disc of `kLakeRadius` tiles (`pencil_plan.hpp:19`).
     `LineEnd::Marsh` closes nothing.
   - `Pass`, `Break`: `stampSegment(keepOpen, at - axis*h, at + axis*h, (width + 1) * kSub / 2, 1)`, `h` = half the
     line width there plus 3 tiles. `Marsh` crossing: same stamp (bare ground through the river; looks later).
   - Home cores as `barriers.cpp:568-570`; then clear `barrier` where `keepOpen` (571-575).
   - `layCrossings`, then `drainSpecks` (move it out of the `barriers.cpp:478` anonymous namespace).
   - After crossings only: stamp each `Way::points` with radius `2*kSub` into `keepOpen` **only where barrier is none**.
     Stamping before would bite holes in river banks.
3. `layCrossings` overload, per `Crossing` of kind `Bridge` or `Ford` (`pencil_plan.hpp:177-187`):
   - candidate points: the river's course within 8 tiles of `at`, nearest first, stepping about a tile;
   - per point, both orientations and the shape table of `crossings.cpp:659-703` unchanged (`across`, `width`,
     `waterNear`, `alignRiver`, `measure`, `bridgeFits`, cost without the `away` crowding terms);
   - fallback `crossings.cpp:706-724` with width 3, then `layBridge` or `layStrip` (758-762) and push to
     `layout.strips`; no fit at all: `++layout.lost`.
   - The planned `kind` only picks the fallback; water width decides bridge or ford, as today.

Traps: `stamped` must be `kWalked` round a crossing (`layBridge`/`layStrip` do it, 320-324); noise for the ragged bank
is `context.noise(Pass::Barriers, 3, 2)` (592).

Tests (`tests/mapgen/town_layout_test.cpp`, includes `work.hpp` as `generate_test.cpp:1`): for seeds 1..20 with 2 and 8
players, a flood over non-barrier vertices joins all homes, and `lost == 0` (if not, report the seeds; do not loosen
silently). Same input gives equal masks and strips.

Done when: formatted, warning-free, `^mapgen\.` green, game unchanged.

### S2: switch over (briefer)

1. `generate.hpp:69`: `pencil::Plan plan;`. `generate.cpp:107-163`: for `attempt` in `0..numbers.maps-1`: plan seed
   `attempt == 0 ? seed : seed ^ (attempt * 0x9E3779B97F4A7C15)`; `composePlan({planSeed, size, size, players, teams},
   {coalTiles, stoneTiles from numbers.deposits})`. Skip a plan lacking any settlement or deposit; build one that only
   fails measures and copy its `failures` into the log, not into `accepted`. No buildable plan at all: return without a
   map (the page shows "none", `generator_view.cpp:277-285`). A refused size must say so.
2. Stage order: `layoutOf`, `rasterise`, `buildHomes`, `buildGround`, `shapeWater`, `paveCrossings`, `separateKinds`,
   `settleShores`, `buildGroves`, `accept`, then `placeScenery`, `toDocument`. Change every `const Plan&` to
   `const Layout&` (`work.hpp:242-299`); `homes`, `regionOf` keep names, so most bodies compile unchanged.
3. `homes.cpp`, `massif`: take a `MineFoot`; replace 291-301 with a fixed spot: `y` = larger of the two ends' rows,
   `x` = centre of the planned segment minus `foot/2` (`numbers.ironFoot` 11, `goldFoot` 8, `generator.json:40-41`; three
   mine sites are asked, `generator.json:39`, checked `accept.cpp:382`). **Before painting, set `barrier` to none and
   `stamped` to 0 on the massif box** (`x-wider..x+foot+wider`, `y-rows..y+kFootRoom+1`, only rock): painting skips rock
   vertices (331), so a foot inside the range would get no ore. Clamp the box inside the map. Do all iron, then all gold,
   as 1665-1670. `joinRidges` then gives the whole range one metal (388-404); two metals on one range is (unverified),
   watch `separateKinds`. If the accept check fails on ore tiles, raise `foot` towards the planned 20/14.
4. `accept.cpp`: delete 488-545 (strip check becomes `layout.lost > 0` -> failure); keep the walk check 440-448.
5. `buildGround` 67-71 and `placeScenery`, `paveCrossings` 776: loop `layout.strips`. `flowTurns`: loop
   `layout.rivers` (points run from source to mouth, `pencil_plan.hpp:86`).
6. Sketch biases: replace `reliefScale`, `dirtBias`, `woodBias`, `strayPercent` (`sketch.cpp:394-424`, not read) with
   named constants at their neutral values; add +80 wood density on `layout.wood` (`ground.cpp:208-212`, tune).
7. `src/game`: no change expected (`generator_view.cpp:199-224` uses `map`, `report`, `accepted` only).
8. Removal per Q3.

Done when: `^mapgen\.` green; `tools/mapgen` writes terrain pictures for 2, 4, 8 players, seeds 1..6; the page generates
a map that passes `mapdoc::checkMap` (`generate.cpp:92`) and starts a skirmish with a store, school, iron and gold
mines and a quarry buildable for every player.

## Risks

1. Planned feet may not take three legal mines (fixed spot replaces a search with fallbacks). Cure: longer foot, then a
   small search along the planned segment.
2. Diagonal or wide rivers where no straight bridge fits: `lost > 0`. Cure: wider search radius, then another attempt.
3. Fixed massifs or raggedness closing a planned way or pass; caught only by the walk check.
4. Coal or stone short where the plan's town and the old search radius `kNearby` 45 disagree
   (`homes.cpp:189,535`); pencil's reserved coal and stone cells are ignored in this cut.
5. `composePlan` is being changed by slice K2b-1; time per call and failure strings are (unverified).
6. The town minimums `buildableTiles` 1300 are now counted on `towns[p]`; a shortfall only flags the map as flawed.

## Decisions

Accepted: the enemy-walk and leak checks stay out of the first version (everybody walking to everybody stays in); a plan that fails
only quality measures is built and logged; a marsh is a plain dry gap for now. Coal and stone use the old placement, aimed at the
plan's quarter of that deposit, so that a start still looks like the town its plan drew.
