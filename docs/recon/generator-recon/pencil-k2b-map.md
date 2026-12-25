# K2b slice map: stages 8 and 10, measures, retry, legend (commit 2780756b)

Read from `.claude/slots/slot2` (branch `feat/mapgen-pencil-plan`). K3a (stage 9, `pencil_quarters.cpp`) is not in this
tree; it merges first and will shift `pencil_plan.cpp`, the header and the test digests. Design:
`docs/design/generator-core.md` sections 3-5. Paths below are under `src/mapgen/` unless rooted.

## Goal

Narrows off the lines, place tasks, the measures of section 5 with failure and retry, a plain Polish legend; the four
faults below cured. Done when: narrows, tasks and measures are on the sheets; 8 and 12 players pass within 48 attempts;
no single narrow crossing shuts every enemy pair's way at any size.

## Size and cut

Whole slice: about 1100 written lines, so cut in two (read/write are lines).

| Part | Holds | Read/write | Green because |
|---|---|---|---|
| K2b-1 | walks, retry, four faults, Reach, Way round, Deposits, Growth land, Closing cost, their tests | 1600/550 | every measure here works with lines and crossings only |
| K2b-2 | stage 8, Hold, place tasks, Dead ground, Frontier, second try for 8+, legend, tests | 1800/600 | Hold needs the gaps; the rest only adds |

Both run after K3a: Growth land and Deposits read what stage 9 places.

## Faults on the sheets: cause and cure

Seen on `screenshots/generator/pencil-k2a-4p-2v2-192x144.png`.

1. **Allies with an enemy between.** `src/pencil_settlements.cpp:250-280` (`seatSides`): each side of the line is in
   angular order (`sortRound`, :207) and team t takes the next homes of both lists. With a line about east-west the two
   lists run opposite ways, so allies sit on a diagonal. Visible on seeds 3 and 6; seed 1 (named in the brief) looks
   consecutive there, not confirmed. The angular order fails also without a line: a settlement near the middle has no meaningful
   angle, so one team gets the middle and the other is strung along the edges (common with 12 players). Cure (K2b-1): one
   rule replaces `runsRound` and the order in `seatSides`. Start from a straight cut in a drawn direction (within
   each side when a line sets the counts), then try a few drawn swaps of two players of different teams, keeping a swap
   only when the seating stays valid by stage 2 of generator-core.md (each team connected, spreads within 5/4). No valid
   seating: empty result, so the next restart (:319) draws again. Integers, fixed scan order.
2. **Start at a pass** (seed 3: player 2 about 28 tiles from a pass, read off the sheet). `Planner::Site::takes`
   (`src/pencil_ways.cpp:65-117`) never looks at settlements; only `marsh()` does (:681-686). Later lines keep 20 from
   homes (`src/pencil_lines.cpp:109`), so a crossing can be that near. Cure: in `takes` reject a sample within
   `kCrossingOffHome = 38` tiles (+ room / 2) of any settlement node; 38 is the growth-land walk (my number, to tune).
   `fits` (`src/pencil_courses.cpp:116-120`) then needs no change: a bridge moves its crossing by under a tile or two.
3. **"no flank".** `Planner::enemies` (`src/pencil_ways.cpp:392-476`). (a) A flank needs a second line crossing 56
   (river) or 32 (range) from the front's (:442-446); a map often offers one spot (seed 4: one bridge; the marsh is
   added later, :931, and may not be a flank). (b) `mustHave` (:415) is an area rule, not "room for one crossing".
   (c) Nothing retries. Cure: retry (below) does most. Keep the failure; where it is not `mustHave`, a pair left with a
   front alone over a range makes that crossing a `Break` (width 16..28) whatever the manner; over a river the Way
   round measure rejects and a later attempt draws a line that ends inside. See decision D2.
4. **Too many paths at 8 players.** Front and flank for every neighbouring pair (:400-472), then `allies`,
   `everyPlace` (at least 2 legs, :546), `roundEnds`, `joinAll`; no cost term favours a leg that already exists.
   **No design step removes this (D5).** Cure: multiply a step by 2/3 in the flank cost (:450) and in `shortest` calls
   of `allies` when `m_plan.ways` already joins `edge.a` and `edge.b` over the same line (or none). Do not discount
   the front search: it defines who are neighbours.

## Signatures to add

`include/kr/mapgen/pencil_plan.hpp`:

```cpp
enum class CrossingKind : std::uint8_t { Bridge, Ford, Marsh, Pass, Break, Gap };   // :148
// Crossing::line == -1 for Gap; its cells are the open strip that closing shuts.
enum class PlaceTask : std::uint8_t { None, Hold, Forward, Growth, Passage };
// Node: PlaceTask task = PlaceTask::None;                                           // :66
// Mass: std::int32_t gap = -1;   // crossing it pinches                             // :111
struct NarrowHold { std::int32_t crossing, front /*route*/, growth /*per cent; -1: no way left*/; };
struct Measures {
    std::vector<NarrowHold> holds{};
    std::vector<std::int32_t> growthLand{};        // tiles, by player
    std::vector<std::int32_t> home{}, outer{};     // tiles of open width, by player
    std::int32_t deadGround = 0;                   // per mille
    std::array<std::int32_t, 2> forward{};         // forward places of the two nearest teams
};
// Plan: Measures measures{}; std::int32_t attempt = 0;                             // :194
```

All new fields get `operator==` and go into `digest` (`tests/mapgen/pencil_plan_test.cpp:14-127`).

`src/pencil_work.hpp` (new files `pencil_walks.cpp`, `pencil_measures.cpp`, `pencil_bodies.cpp`, listed in
`src/mapgen/CMakeLists.txt:14-22`):

```cpp
// Walk in tiles from a cell to every cell, -1 where none leads; `shut` cells count as closed.
[[nodiscard]] std::vector<std::int32_t> walkFrom(const Plan&, std::int32_t from,
                                                 std::span<const std::int32_t> shut = {});
// Open width in tiles between each pair of regions on the final grid, crossings included; a < b, sorted.
struct Opening { std::int32_t a, b, tiles; std::vector<std::int32_t> cells; };
[[nodiscard]] std::vector<Opening> openings(const Plan&);
[[nodiscard]] bool placeBodies(Work&);             // 8
[[nodiscard]] std::int32_t measurePlan(Work&);     // 10: rejecting measures failed, each in `failures`
void givePlaceTasks(Plan&);                        // 10
```

## Call sites and retry

`composePlan`, `src/pencil_plan.cpp:47-79`, is the only entry (tool `tools/mapgen/main.cpp:455`, tests). Keep the
refusals (:54-62). Move :63-77 into `composeOnce(settings, numbers, draws)` and loop up to 48 times over it, each with
a fresh `Work`. Order: 1-5, `giveLineTasks`, `planWays`, `finishCourses`, `layWays`, `placeBodies`, K3a's stage 9,
`measurePlan`, `givePlaceTasks`.

- Stages 6 and 7 are `void` and push to `failures` while going on: note the first stage after which `failures` grew.
- Randomness: `stream(plan, stage, thing)` (`src/pencil_geometry.cpp:30`) takes `draws[stage - 1]` as nonce;
  `kStages = 10`. Stage 8 uses `stream(plan, 8, i)`.
- Owner of a failure: stage k itself, except 5, 6, 7 and rejecting measures, which raise stage 4 (D3). After 4 in a
  row at one owner raise the stage before (not below 2). Raise: `++draws[s - 1]`, zero everything after.
- After 48: return the attempt with the latest failing stage, then fewest rejecting measures, then first.
- Second try (8+ players, K2b-2): a passing plan with the note "a line left out: no room"
  (`src/pencil_mines.cpp:59`) raises stage 2 once; the next passing result stands (D4). Keep the first as fallback.

## Measures (`measurePlan`)

Walks: `forNeighbours` (`pencil_work.hpp:93`) with cost 10 / 14 per 2-tile cell, so tiles = cost / 5. A narrow is a
crossing of kind Bridge, Ford, Pass or Gap; Break counts if width <= 12; Marsh never. Shut = `Crossing::cells`.
Enemy pairs = `plan.routes` with role `Front` (`from`, `to`); node i is player i.

- **Reach**: `walkFrom` settlement 0 reaches all settlement cells.
- **Way round**: for each narrow, shut it; every enemy pair still walks.
- **Hold** (K2b-2): narrows on the `ways[].crossings` of a pair's Front and Flank routes; growth = shut walk over open
  walk. Each pair needs 2 on different ways with 12..100 %; a pair without a Flank needs 1, or 0 if it is a Break or
  Marsh. A front-only pair is one with no `Flank` route of the same `from`, `to`.
- **Closing cost**: capacity from `openings`. home = sum at the settlement node; outer = max flow (augmenting paths)
  from it to all enemy nodes with its own openings made unlimited. Reject unless `home * 4 >= outer * 5`.
- **Growth land**: from the storehouse over open cells without rock, water, deposits, to walk 38, only through
  ground at least 4 tiles wide (with 2-tile cells: a 2x2 open block contains the cell). Count buildable tiles (no
  wood) nearer this storehouse than another. Reject under 1300 or poorest under 80 % of the mean. No growth-land
  code exists at this commit; the lake discs of `LineEnd::Lake`/`Marsh` (radius `kLakeRadius`) close no cell, so
  subtract them by distance.
- **Deposits**: per player iron, gold, coal, stone present (iron for all or none). Stage 3 already fails otherwise,
  so take K3a's full-amount check.
- **Dead ground**: per mille of open cells outside all growth land and over 8 from every `Way::points` segment;
  over 250 with places at `2P + 6`: note. **Frontier**: cells where the walks from the two nearest teams differ by
  under 8; forward places per team within 15, crossings on it. Both never reject.

Place tasks (first rule): 3+ ways with that `from`/`to`: Hold; nearest settlements of one team nearer by 15+ than of
any other: Forward; within 38 of a settlement: Growth; else Passage.

## Stage 8 (`placeBodies`, K2b-2)

Runs after `layWays`, so ways are known and stay; do **not** call `floodRegions` or `settlePockets` afterwards
(`floodNodes` skips cells that already have a region, `src/pencil_regions.cpp:246`; `settlePockets` adds places no
way reaches). For cells a body closes set `closed = Mass`, `owner`, `region = -1`.

1. Candidates: openings with `line < 0` in `plan.borders` whose node pair is a leg of a way of a Front or Flank route
   (`Route::ways` -> `Way::from`, `to`).
2. Ends: the two border cells farthest apart. An end is bounded if a closed cell or the map's edge is within 1 cell,
   else a junction. One bounded end: one body from the junction, border at most 45 tiles. Both junctions: one body
   from each, at most 70. Grow until `intent.gapWidth` (6..10) stays open.
3. Body: 200..450 tiles (50..112 cells), length <= 2 x breadth, 28+ from a settlement, 3+ off every way segment,
   off deposits and crossing cells; other borders keep 16 open; touches at most one other closed thing. Rock is also
   <= 11 across and all rock <= 15 % of A (D1).
4. Kind: lead's kind (River: Lake; Range: Outcrop; Both: `intent.firstKind`) 700 of 1000, else Wood.
5. Count: at least `max(1, P / 2)` (required, else "stage 8: no room for the narrows"); more while bodies are under
   `(1000 - intent.calm) / 1000` of `(places + 1) / 2`.
6. Each chosen border appends a `Crossing{line = -1, kind = Gap, at, axis, width, cells}`, role of its route, and its
   index to `crossings` of the ways over it. Every `plan.lines[crossing.line]` user must skip Gap:
   `plan_svg.cpp:223` (the others run before stage 8).

## Legend and sheet (`tools/mapgen/plan_svg.cpp`, K2b-2)

- `things` :145-151 draws every mass rock grey: colour Lake blue, Wood green, Outcrop grey.
- `crossings` :220-271 and the key :400-405: add Gap ("przesmyk").
- Legend column beside each map (now captions only, :354-376; sheet width :387-396). Letters: places A.. (:168),
  lines a.. (:275); give crossings numbers or a second letter series next to the width label (:265).
- Role alone (causes are K3b): "rzeka a: dzieli graczy 1 i 2 od 3 i 4" (`taskText` :297); "most B: główna droga 1-3
  przez rzekę a"; "przełęcz C: obejście z boku 1-3, dłuższe o 60 %" (from `measures.holds`); "plac E: zbiegają się tu
  3 drogi; trzymając go, zamykasz B"; Forward "wysunięty plac", Growth "miejsce na rozrost", Passage "przejście";
  "staw G: tworzy przesmyk H".
- Caption `trouble` (:364-371) prints English `failures`/`notes`: map the known strings to Polish here; add attempt.

## Tests (`tests/mapgen/pencil_plan_test.cpp`)

- Re-record the 3 digests (:136-139) with the new fields; keep equal plans.
- `[slow]`, about 40 seeds at 2, 8 (FFA and 4v4) and 12 players (256x256): `failures` empty, `lines` not empty.
- Flood on `plan.cells` (not the graph): all settlements reached; then with each narrow's cells filled, every enemy
  pair still reached. Include a small map (2p 96x96).
- No way point on a `Closed::Mass` cell (extend :238-254, which checks lines only). One owner per mass cell exists.
- Teams: in 2v2, 4v4 and 6v6 every team is connected and the spreads are within 5/4, computed by the test itself.
- No crossing within 38 of a settlement. A setting that fails ends with `failures` filled (:259 is a refusal only;
  add one that runs out of attempts if one is found).

Check: `mapgen --plan --stats --seed 1..40 --players 8 --width 256 --height 160` prints passes and failure counts.

## Decisions

All recommendations below are accepted. D6 on small maps: 38 tiles, but never more than a third of the walk between the two
enemies the crossing parts. The slice that builds a decision records it in generator-core.md.

- **D1. Outcrop size.** 200..450 tiles at most 2:1, but rock at most 11 across: the largest is about 22 x 11 = 240.
  Recommend outcrops of 120..220 tiles; lakes and woods keep 200..450.
- **D2. One crossing on a small map.** It must be "wide (marsh or broad pass)", but a marsh is never a `Front` and a
  `Break` belongs to `Broad` maps. Recommend: a range takes a Break whatever the manner; a river must end inside the
  map (else rejected).
- **D3. Retry at stages 5-7.** "Raise stage k" changes nothing there: routing draws nothing. Recommend stage 4.
- **D4. Second try that fails.** "That second result stands" is silent on failure. Recommend: the next passing
  attempt stands; if none within 48, the first passing plan.
- **D5. Path density** has no step or measure. Recommend the reuse discount above; judge on sheets.
- **D6. Crossing distance from a start** has no number (bodies keep 28). Recommend 38.
- **Risk, not a contradiction.** Hold wants 2 narrows on every neighbouring enemy pair while bodies are capped at
  `(places + 1) / 2`; at 8-12 players it may never pass. If `--stats` shows that, ask before loosening it (the design
  lets the bounds be tuned, not the rule).
