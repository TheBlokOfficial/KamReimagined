# Map generator: a new core

Design of the plan: a map as named things with a role, a cause and a character, made before any terrain. Follows the
[guiding idea](generator-idea.md); scope in [pencil plan](generator-slices.md#pencil-plan) and
[plan into terrain](generator-slices.md#plan-into-terrain). Numbers are starting values to tune on sketches; lengths are
in tiles.

## 1. Variants

| | A: lines first, places in the areas between | B: graph first, barriers routed between | C: things drawn by rank, measured after |
|---|---|---|---|
| Composition | strong: the lines carry it | weak: lines zigzag between given nodes | by luck |
| Guaranteed tactics | weak: an area may not take what it needs | strong: ways and narrows are chosen | none, only rejection |
| No erasing | good | good: crossings precede barriers | poor: a late thing finds the ground taken |
| 2 to 12 players | poor: 2-3 lines do not give 12 fair areas | good | fair |
| Simplicity | medium | medium; routing long lines is hard | simplest to write, hardest to tune |
| Testability | medium | good | poor: a fault shows only in figures |

**Recommended: B with the course of the first long line drawn before the settlements, and places and ways after them.**
This departs from the scope's order of rank because a line keeps 20 from every settlement, settlements stand as little as
50 apart, and so on maps for 5 or more players a line drawn after them seldom fits.

## 2. The plan's data

**Geometry.** A grid of 2-tile cells. Each open cell belongs to one node (its *region*); lines, mountains and bodies
close cells, and a cell has one closed owner. The graph is the adjacency of regions, planar by construction. A border
between regions never draws anything: a narrow is the ground between two bodies, or between a body and a line, a mountain
or the map's edge, so a way round comes with it.

Unit `src/mapgen` (`include/kr/mapgen/pencil_plan.hpp`, `src/pencil_*.cpp`), namespace `kr::mapgen::pencil`. It includes
core, `RngDomain`, and `Point` and `Pass` (moved to headers of their own), and nothing of terrain, content or the old
passes. Things are stored in vectors and referred to by index.

| Thing | Fields | Task | Relations |
|---|---|---|---|
| `Settings` | seed, width, height (96..256), players (2..12), teams | | |
| `Intent` | lead `River`, `Range` or `Both`; lines 1..3; manner `Tight` or `Broad`; mountain manner; gapWidth; calm (0..1000) | the map's one idea | read by every stage |
| `Node` | kind `Settlement` or `Place`, centre, player, team, growthCells, character of its region | place: `Hold`, `Forward`, `Growth`, `Passage` | borders, ways, deposits |
| `Line` | kind `River` or `Range`; reach; points; width per point; ends (below) | `Part`, `Shield`, `Feed`, `Carry` (mines) | parts nodes; joins a line; crossings |
| `Border` | nodes a, b; cells; state `Line`, `Narrow`, `Broad` and open width, both measured | | what pinches it |
| `Crossing` | border, point, axis, width, kind `Bridge`, `Ford`, `Pass`, `Break`, `Gap` (narrow off the lines) | `Front`, `Flank`, `Link`, `Rear` | line or bodies; ways through |
| `Way` | from, to (node or map edge), points, kind `Road`, `Path`, `Open`; long road flag | `Front`, `Flank`, `Link`, `Rear` | crossings in walking order |
| `Mass` | kind `Mountain`, `Lake`, `Wood`, `Outcrop` (rock), `Marsh`; cells | `Carry`, `Pinch`, `Hide`, `Feed` | crossing it pinches or hides; settlements |
| `Relation` | kind `feeds`, `drainsInto`, `springsFrom`, `endsAt`, `hides`, `guards`, `leadsTo`; from, to; course of a brook or none | cause | any two things |
| `Deposit` | kind `Iron`, `Gold`, `Coal`, `Stone`; player; foot or centre | a settlement's start | carrier: `Line` or `Mass` |
| `Plan` | the vectors above, walks, measures, draw indices, failures (empty: passed), notes | | |

**Entry:** `Plan composePlan(const Settings&, const Numbers&)`. Numbers have defaults in code until the data file.

**Line ends.** Past the map's edge (the most common, and a good reason in itself), on another line, in a lake (a disc of
radius 8 that the line closes), in a marsh (closes nothing), at a range (a river rising there), in open ground (a range
tapering), or dry: a river gives out in sand short of the water it was heading for, its dry bed going on as hollows.

**Line tasks.** Several rivers or ranges on one map are welcome, each with a task of its own: parts the teams, shields a
flank, feeds a lake in the middle, carries mines. A line whose task repeats another's is dropped, not drawn.

**Rock limits.** No rock is more than 11 across (range, mountain or outcrop), and rock takes at most 15 % of the map. Past
that share the latest later range and all lines after it go, then the first is thinned down to 6, then the attempt fails.
Spare land becomes places and ways (stage 4).

## 3. Algorithm

Below, A = width x height, P = players. A thing marked *required* that finds no place after its 32 draws fails the stage
(section 4). An optional one is left out.

**1. Intent.** `lead`: river 400, range 400, both 200 of 1000 (then the first line's kind is an even draw). `manner`: even.
`gapWidth`: one per map, 6..8 if `Tight`, 8..10 if `Broad`. `calm`: even. Later barriers and bodies take the lead's kind
(water or rock) with 700 of 1000, else rock or water for a line, wood for a body; with `Both` the second line takes the
other kind with 700. Lines, by A under 20000, under 36000, else: 1, 2 or 3 with 50/40/10, 25/50/25, 10/40/50 %; at least
2 with `Both` or P >= 8. Mountains share one manner, ranges and own mountains alike.

**2. First line's course, then settlements** (required together; up to 32 tries). Reach: across the map 333 of 1000, from
an edge to an end inside 500, both ends inside 167. A line ending inside is 35..75 % of the shorter side long, such ends 12
or more from the edge; an across first line runs through a point in the middle two thirds. Step 12, heading drifts at most
2 of 64 per step and 12 of 64 from the first (integer direction table), so a course never meets itself. An across line has
2 stretches 56 apart that can take a crossing, a shorter river 1, a shorter range needs none; a river stretch can when
within 4 of 64 of a row or column. Range thickness is drawn once per map, 7..11; river width 5..11, growing downstream.

Settlements: spacing s = 0.9 isqrt(A / P), at least 50; take the first draw s from all others and 20 from the line's edge,
after each 64 misses s x 9/10. Centre 16 from the edges. Each draw needs ground for its mines: a range passing 28..40
north of it, within 30 degrees of east-west for 34, or a box 36 wide and 14 deep, its near side 16 north of the centre,
offset -12..12 east or west, in the map, 6 clear of the line and of other boxes. Order positions by angle round the map
centre; each team takes a consecutive run, starting where most enemy pairs end up across the line (their straight join
crosses it). Only an across line requires settlements on both sides, and its sides hold counts that keep every team
together (2v2: two and two); no across line splits a team unevenly.

**3. Later lines, mines' ground.** The other lines of stage 1 keep 20 from settlements and boxes and end as in section 2.
At most 1 line runs across (2 with P >= 8). A third of those not across rest on an earlier line, leaving it squarely. Lines
never cross or run beside each other: unjoined ones keep 16 between edges, joined ones draw apart until 16. A line that
finds no place is left out, except the second with `Both`.

Then each settlement's mines get a carrier: a long range within reach of its north side (as in stage 2), which need not
keep 20 from its box, else own rock in the box. Own mountains vary in length, thickness, offset, bend and arms; one may be
split into an iron and a gold one, or shared by two neighbours. Feet face south
([why](../recon/generator-recon/rivers-ridges.md#2-terrain-facts-the-plan-rests-on)): 20 for iron, 14 for gold. Their
cells are closed here, and coal (at least 8 from the settlement, patch middle within 25, north tried first) and stone (10..25) get reserved
ground, sized from `generator.json`, none nearer to another settlement.

**4. Places** (required up to the minimum). Count clamp(A / 3000 - P, max(2, (P + 1) / 2), 2P + 6), 28 apart,
max(28, 3s/5) from settlements, 10 off lines and the edge, 6 off boxes. Then, while open land further than 38 from every
settlement and further than 32 from every place or line remains and the count is under 2P + 6, add a place on a random
such cell. Every open pocket that no settlement or place reaches (between lines, behind a corner range) gets a place, or
where none fits joins its neighbour.

**5. Regions.** Simultaneous flood from all node centres (cost 10 straight, 14 diagonal; settlements' cost x 3/4), never
through closed cells nor diagonally between two of them; ties by node index. A border across a line is found by its banks,
so two regions may share an open border (round its end) and a line border; ways may use either.

**6. Line tasks, ways and their crossings** (required). Every line gets its task (section 2), and a repeating one is
dropped. Ways are shortest routes on the region graph, edge cost the
distance between nodes. A line border is passable only where its course can take a crossing, at an added cost of 40
(`Tight`) or 15 (`Broad`). Enemies are neighbours when their route passes no third settlement's region. Each such pair
gets a `Front` and a `Flank` sharing no crossing, the flank never using one within 56 of the front's bridge (32 of its
pass) and paying 50 % more for the front's places. Neighbouring allies get a `Link`; each settlement without one gets a
`Rear` way, on no shortest route. A crossing sits at the point of the border nearest the straight join of the two nodes;
two closer than 56 (bridges) or 32 are merged unless they are a front and its flank. With A / P up to 5000 a pair may have
the front alone. Bridge 4 wide, pass 6..10, break (`Broad` only) 16..28. Then every place is put on at least 2 ways.
**Long road** (required): a chain of ways, 0.7 of the shorter side or more, from an edge or a mountain through 2 or more
places; it closes nothing. Up to 2 further road chains of 40 or more; other ways are paths or open contact.

**Water on a road.** A road over any water that blocks marching gets a crossing. A pool or stream that a planned road must
cross is made wide enough to block, so it gets its bridge or ford, and is planned by stage 8, so the measures count it. A
decorative brook ends beside the road.

**7. Lines' final course.** Each bridge gets 10 tiles of river exactly along its row or column, blended over 24, water at
most 11 across. Widths are set, then the regions are flooded again.

**8. Bodies.** Narrows off the lines are chosen from borders that a `Front` or `Flank` way uses: at least max(1, P / 2);
more while bodies are under (1000 - calm) / 1000 of the cap, (places + 1) / 2. A chosen border has a junction (three
regions meet, or a border meets a line) at each end. If one end is a line, mountain or edge, one body grows from the
other junction until `gapWidth` stays open; else one body grows from each, and the border is at most 70 (one body: 45).
A body is a lake, wood or outcrop of 200..450 tiles, at most twice as long as broad, 28 or more from a settlement, 3 off
every way; its other borders keep 16 open; it touches at most one other closed thing.

**9. Deposits and hiding woods.** Deposits on the ground reserved in stage 3, iron for all or none. Where a way turns
behind a crossing, a wood of 80..200 tiles in the inner bend within 20 hides it (optional). Woods take at most 25 % of A.

**10. Measures** (section 5), and place tasks from the ways: 3 or more meet: `Hold`; else nearer one team by 15 or more:
`Forward`; else within 38 of a settlement: `Growth`; else `Passage`.

**11. Causes and characters.** Runs once on the returned plan, after the measures. It only adds, never fails and causes
no retry.

Each kind needs and gives; a `Relation` records a met need:

| Kind | Needs | Gives |
|---|---|---|
| River | its two ends (section 2), met in stages 2-3 | water for a brook's end; a bridge or ford where a road meets it |
| Range, mountain | nothing | mine rock, a guard to a settlement, a spring |
| Outcrop | a range within 24, as its spur; else it is a landmark | a pinch |
| Lake | an inflow: a spring, or a marsh. An outlet if one is in reach | a pinch, water, a brook's end |
| Marsh | free ground | a brook to a lake |
| Wood | water or rock within 24; else none | cover |
| Settlement, place | a way | a way's end, a meeting |
| Road | two ends: settlement, mine, place or edge | leads to them; a crossing over blocking water |
| Bridge, ford, pass, break, gap | a way and what it gets through | a guard to what lies behind |

A water need is met by (1) a planned thing within 32, (2) a new marsh of 60..200 tiles, (3) the edge within 32. If none
works the thing keeps its role and has no such cause. A marsh lies over 38 from settlements, 8 from every way and
shortest walk, 16 from other closed things and off reserved ground. A brook of this stage is decorative: up to 32 long,
never two water vertices in a row, so it blocks nothing, and 3 off deposits and crossings. So no measure changes.

A *scene* is a chain that draws a brook. A map has 1, or 2 (48 apart) with A >= 30000; the rest stays calm, its relations
only naming what the plan already holds. A chain has at most 3 relations and 1 new thing. Lakes are tried first, then
springs of mountains and ranges with water in reach, nearest to a way first.

**Character** of a region, by the first rule that fits: a settlement is `Calm`; a place where 3 ways or 2 roads meet is
`Trodden`; 12 or more cells of contact with water or marsh make `Wet`, with rock `High` (both: `Wet` if lead is `River`,
`High` if `Range`, else the longer contact), with wood `Shaded`; else `Calm`. The map's manner follows the lead: of `Wet`
and `High` the one against it holds at most a quarter of the regions, those with the longest contact.

| Character | Shore | Ground | Relief | Plants | Accents |
|---|---|---|---|---|---|
| `Calm` | smooth grass bank | grass | gentle | lone broadleaf | none |
| `Wet` | ragged, water specks | swamp and moss patches | low, flat | bushes, dense at water | deadwood |
| `High` | stony bank | gravel and grass-dirt | stronger ridges and hollows | sparse pine | stones |
| `Shaded` | overgrown | dirt under trees | gentle | dense wood, ragged edge | fallen trunks, stumps |
| `Trodden` | sand landings | earth patches, wide road | flat | cleared 4 off the way | stumps |

The table is for green maps; the climate setting may restate grounds and plants. Deposits, room and ways come first: a
character changes nothing they need.

## 4. Determinism, failure and retry

- Integers only, integer square root, vectors in index order, no hashed containers, ties by index. Own RNG: domain
  `MapGen`, `Pass::Plan`, subject = stage and thing index, nonce = the draw index of its own stage.
- Each stage has its own draw index. A failure in stage k raises the index of the stage that owns the cause (k itself; for
  a rejecting measure, stage 4) and resets those after it. After 4 failures in a row at one stage the index of the stage
  before it rises. At most 48 attempts, each rebuilt from empty. The indices are the attempt's record and enough to
  rebuild it.
- The first passing attempt is returned; no scoring picks between passing plans. After 48, the one that reached the latest
  stage, then with the fewest rejecting measures, then the earliest, is returned with `failures` filled; the tool draws it
  with its reasons.
- Settings with A / P under 3500 are refused.

## 5. Measures

On the grid; walks in tiles.

| Measure | Definition | Verdict |
|---|---|---|
| Reach | every settlement walks to every other | **rejects** |
| Hold | per narrow of a `Front` or `Flank` way: growth of its enemy pair's walk with it shut | **rejects** unless each pair of neighbouring enemies has 2 such narrows on different ways, each with growth of 12..100 % (A / P up to 5000: 1 narrow) |
| Way round | shutting any one crossing leaves every enemy pair a way | **rejects** with A / P over 5000, else reported |
| Closing cost | on the region graph, a border's open width its capacity. *Home*: the sum over the settlement's own borders. *Outer*: the smallest cut between it and all enemies using none of them | **rejects** unless home is at least 5/4 of outer |
| Growth land | open cells without wood, nearest to the settlement, within a walk of 38; in tiles | **rejects** under 1300, or if the poorest has under 80 % of the mean |
| Deposits | all of stage 9 placed | **rejects** |
| Dead ground | per mille of open cells outside all growth land and over 8 from a way | reported; over 250 with the places at their cap: note „mapa za duża na P graczy” |
| Frontier | where walks from the two nearest teams differ by under 8: forward places per team within 15, crossings on it | reported |

The cut of *Closing cost* runs on a few dozen nodes, so a plain augmenting-path search does. The bounds of *Hold* and
*Closing cost* are tuned on K2's first sheets.

## 6. Sketch output

`tools/mapgen` gets `--plan` with `--width` and `--height`; `plan_svg.cpp` writes one SVG per plan. Map at 4 px per tile
in true proportions, a legend column beside it, and a caption opening with the intent in Polish („rzeka dzieli mapę, mało
wąskich przejść”), then seed, players, teams, size, attempt, failures and notes.

Drawn: rivers and lakes blue at width; ranges, mountains and outcrops grey with the mine foot line; woods green; roads
solid, paths dashed, open contact as faint wide strokes; bridges, passes, breaks and gaps marked with their width;
settlements as numbered discs in player colour with the growth land tinted; deposits as small symbols; marshes hatched,
brooks thin dashed blue; each region's character as a word at its node. Things carry letters. Each legend line is Polish
text saying why the thing is there: its role from the task, then its cause from the relations (K2 has the role alone):

| Thing and task | Legend pattern |
|---|---|
| Line `Part` | „rzeka A: dzieli graczy 1, 2 od 3, 4; płynie z gór do jeziora, przejścia B, C” |
| Line `Shield` / `Feed` | „pasmo K: osłania bok gracza 2” / „rzeka L: zasila staw na środku” |
| Range `Carry` and `Part` | „góra D: kopalnie gracza 1, strzeże go od północy; jej źródło spływa do stawu G” |
| Crossing `Front` / `Flank` | „most B: główna droga 1–3 przez rzekę A” / „wąskie obejście z boku 1–3, dłuższe o 60 %” |
| Crossing `Rear` / `Link` | „wejście do gracza 2 od tyłu” / „łączy sojuszników 1 i 2” |
| Place `Hold` | „plac E, wydeptany: zbiegają się tu 3 drogi; trzymając go, zamykasz B” |
| Place `Forward`, `Growth`, `Passage` | „wysunięte miejsce drużyny 1”, „miejsce na rozbudowę gracza 2”, „droga przez plac E do F” |
| Mass `Pinch` / `Hide` | „staw G: tworzy przesmyk H; zasila go bagno M” / „las I: rośnie nad wodą, kryje, dokąd prowadzi przełęcz J” |
| Marsh `Feed` | „bagno M: dzikie i mokre, zasila staw G” |

Sheets, seeds 1-6 each: 2 players at 96x96, 128x128 and 192x112; 3 at 144x144; 4 (2v2) at 192x144; 5 at 160x160; 8 (free
for all) at 256x160; 8 (4v4) at 192x192; 12 at 256x256. One thumbnail sheet of 4 players at 192x192, seeds 1-24, to judge
repetition. Beside each sketch stands the present generator's minimap for the same seed and players: the terrain PNG
written by the tool built from `main`, given by `--beside <dir>`. The present tool makes square maps only, so an unequal
size stands beside the square of the nearest area.

**Tests** (`tests/mapgen/pencil_plan_test.cpp`): a recorded digest of all plan fields for 3 settings, and equal plans from
equal settings; about 40 seeds at 2, 8 and 12 players pass within the limit and have their first line; a plain flood on
the cell grid, not through the graph, reaches every settlement, also with any one crossing filled in (A / P over 5000); no
cell has two closed owners and no way passes a closed cell; every settlement has all its deposits on reserved ground, iron
for all or none; 256x96 and 96x256 stay inside the map; a setting that fails returns `failures` filled and ends; stage 11
leaves measures and failures as they were and keeps to its scene limit.

## 7. What goes and what stays

The new generator replaces the present one on a branch; the two are never kept side by side, so each terrain slice deletes
what it replaces. Files under `src/mapgen/src/`.

| Part | Fate |
|---|---|
| `sketch.*`, `layout.cpp`, `chains.cpp` | removed at T1; `course` stays for water flow |
| `barriers.cpp` | `stampSegment`, `stampPath` kept; `rasterise` rewritten; the rest removed at T1 |
| `generate.cpp`, `plan.hpp`, `work.hpp` | old plan types replaced at T1 |
| `ground.cpp` | `buildGround` replaced at T3, ending its straight earth edges; `buildGroves` kept |
| `homes.cpp` | deposit and mountain rules kept; sites come from the plan |
| `relief.cpp`, `scenery.cpp`, `tiles.cpp`, `water.cpp`, `document.cpp` | kept; their visible seams survive the change |
| `crossings.cpp` | kept; builds only at planned spots, else the map fails |
| `accept.cpp` | kept; the leak test compares walks |
| `numbers.*`, `generator.json`, tool | old plan and sketch values and pictures replaced |
| [Prototype](../recon/generator-recon/core-prototype.md) branch `feat/mapgen-core-prototype` | layout code not carried over; massifs with ore in slopes, composed coasts, mask feeding and sheets are taken at T1-T3 |

Old tests on border chains, bridges, homes and `sketch_test.cpp` are rewritten or dropped with their subject; those on
coal, water, earth, transitions, trees, quarries, mine feet and save-load must pass on the new core before the merge.

## 8. Slices

All on one branch. A slice that draws a thing uses the pattern book ([how](generator-slices.md)).

| # | Slice | Done when | Lines written |
|---|---|---|---|
| K1 | Stages 1-5; built except team sides, edge margin, line clearance, mine box, pockets and own mountains, being coded | bare sheets show lines, settlements, places, regions at all sizes; internal | 650 |
| K2 | Stages 6-8 and 10, line tasks, retry (8 and more players too), plain Polish legend, tests | narrows, ways, tasks, measures; 8 and 12 players pass within the retry limit | 800 |
| K3 | Stages 9 and 11, dry river ends, marshes, brooks and characters drawn, causes in the legend, sheets beside `main`'s minimaps | the owner has labelled sheets to judge | 650 |
| T1 | One simple map: plan to masks, lines with crossings, deposit search, walk comparison (no enemy walk over 10 % shorter than planned, open and with each crossing shut); old plan code deleted | same settings, same map | 750 |
| T2 | Outlines by rank, each cell one owner; mountains with mine slopes, coal and stone | a test catches an overwrite; a legal mine at each foot | 600 |
| T3 | Tiles, heights, ground along one lie of the land; woods and bodies dressed; marshes, brooks and the five characters | the finished map matches the plan | 1100 |
| T4 | All sizes and counts, result tests carried over | the owner, comparing with pictures from `main` at the same sizes and player counts, accepts; the branch merges | 350 |

Scenes that need terrain means the generator lacks come as later slices, each adding its kind and relation to stage 11:
scarps, then waterfalls with their pools (`fallsOver`), then craters.

Not in the first version: the #90 barrier beyond the Frontier row, rises, filling woods, lakes at river ends, lines
crossing or running beside each other, winding of ways as a setting, and measures of depth, empty stretch and balance. Each is added when a sheet shows the fault it cures.

## 9. Question for the owner

May a small map (A / P up to 5000) have one crossing that shuts everything between two enemies? Recommended: yes,
reported; larger maps never.