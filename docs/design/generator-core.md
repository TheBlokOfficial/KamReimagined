# Map generator: a new core

Design of the plan: a map as named things with a role, a cause and a character, made before any terrain. Follows the
[guiding idea](generator-idea.md); scope in [pencil plan](generator-slices.md#pencil-plan) and
[plan into terrain](generator-slices.md#plan-into-terrain). Numbers are starting values to tune on sketches; lengths are
in tiles.

## 1. Variants

- A, lines first and places in the areas between: composes well, but an area may not take the tactics it needs, and 2-3
  lines do not give 12 fair areas.
- B, graph first and barriers routed between: ways and narrows are chosen, nothing is erased, every player count works;
  lines tend to zigzag between given nodes.
- C, things drawn by rank and measured after: simplest to write, but it can only reject, and is the hardest to tune.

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
| `Intent` | lead `River`, `Range` or `Both`; lines 1..3; manner `Tight` or `Broad`; gapWidth; calm; mountain manner; marsh (yes or no); road kind | the map's one idea | read by every stage |
| `Node` | kind `Settlement` or `Place`, centre (a settlement's is its storehouse), player, team, growthCells, character of its region | place: `Hold`, `Forward`, `Growth`, `Passage` | borders, ways, deposits |
| `Line` | kind `River` or `Range`; reach; points; width per point; ends (below) | `Part`, `Shield`, `Feed`, `Carry` (mines) | parts nodes; joins a line; crossings |
| `Border` | nodes a, b; cells; state `Line`, `Narrow`, `Broad` and open width, both measured | | what pinches it |
| `Crossing` | border, point, axis, width, kind `Bridge`, `Ford`, `Marsh`, `Pass`, `Break`, `Gap` | `Front`, `Flank`, `Link`, `Rear` | line or bodies; ways through |
| `Quarter` | kind `Industrial`, `Stone`, `Wood`, `Fields`; settlement; centre; cells | a part of a start | its deposits or wood |
| `Way` | from, to (node or map edge), points, kind `Road`, `Path`, `Open`; long road flag | `Front`, `Flank`, `Link`, `Rear` | crossings in walking order |
| `Mass` | kind `Mountain`, `Lake`, `Wood`, `Outcrop` (rock), `Marsh`; cells | `Carry`, `Pinch`, `Hide`, `Feed` | crossing it pinches or hides; settlements |
| `Relation` | kind `feeds`, `drainsInto`, `springsFrom`, `endsAt`, `hides`, `guards`, `leadsTo`; from, to; course of a brook or none | cause | any two things |
| `Deposit` | kind `Iron`, `Gold`, `Coal`, `Stone`; player; foot, or centre and shape | a settlement's start | carrier: `Line` or `Mass` |
| `Plan` | the vectors above, walks, measures, draw indices, failures (empty: passed), notes | | |

Entry: `Plan composePlan(const Settings&, const Numbers&)`; numbers default in code until the data file.

**Line ends.** Past the map's edge (the most common, and a good reason in itself), on another line, in a lake (a disc of
radius 8 that the line closes), in a marsh (closes nothing), at a range, in open ground (a range tapering), or dry: a
river gives out in sand short of the water it was heading for, its dry bed going on as hollows.

A river that begins or ends at a range stops at its foot and never cuts into it, in one of three ways: it meets the rock
with no ground between (the common case, any direction), comes out of a cave mouth in a face looking down the screen
(rare), or falls beside the rock (from the waterfall slice on). No range makes a river look for another end.

**Line tasks.** Several rivers or ranges on one map are welcome, each with a task of its own: parts the teams, shields a
flank, feeds a lake in the middle, carries mines. A line whose task repeats another's is dropped, not drawn.

**Rock limits.** No rock is more than 11 across (range, mountain or outcrop), and rock takes at most 15 % of the map. Past
that share the mountains lose wings, spurs and sharing, then the latest later range and all lines after it go, then the
first is thinned down to 6, then the attempt fails. Spare land becomes places and ways (stage 4).

## 3. Algorithm

Below, A = width x height, P = players. A thing marked *required* that finds no place after its 32 draws fails the stage
(section 4). An optional one is left out.

**1. Intent.** Lead, first line: river or range 400 of 1000 each, both 200. Manner even; one `gapWidth` per map, 6..8 if
`Tight`, 8..10 if `Broad`. Later barriers and bodies take the lead's kind (water or rock) with 700, else the other for a
line or wood for a body. 1..3 lines, more on larger maps, at least 2 with `Both` or P >= 8. One mountain manner for ranges
and own mountains: reach 4..28, bend -10..12 (64ths, negative north), arms 0..700, split 1 in 8. Marsh (with a river):
400 of 1000 if `Broad`, 200 if `Tight`. Road kind: section 6.

**2. First line's course, then settlements** (required together). A line runs across the map, from an edge inward, or ends
inside at both ends; half of the ranges run about east-west. A course never meets itself; a long one has stretches that can
take a crossing. River width 5..11, growing downstream; range thickness 7..11. Settlements stand
s = 0.9 isqrt(A / P) apart (at least 50, relaxed on misses), 16 from the edges and 20 from the line's edge. Each needs
ground for mines: a range foot passing 20..44 north of it, about east-west, or a box 36 x 14 (46 with split mountains),
its near side 16..28 north and offset -20..20, 6 clear of the line and other boxes, 10 from other settlements. An across line gives
each side a count in advance, so each team stands whole on one side or half on each. Within that, the seed
draws among the seatings where every team is connected (allies joined through neighbouring settlements, two being
neighbours when no third stands in the circle over the line between them) and the teams are spread alike: the mean
distance between allies of the most spread team is at most 5/4 of the least spread one's. The border between teams may be
straight or bent, such as one team along the bottom and up the left, the other along the top and down the right.

**3. Later lines, mines' ground.** Later lines keep 20 from settlements and boxes; at most 1 runs across (2 with P >= 8);
a third of the others rest squarely on an earlier one, else they keep 16 apart. No line may leave a team split unevenly. A
later range first aims north of a settlement without mines. An unplaced line is left out, except the second with `Both`.

Mines take a range in reach, else an own mountain in the box: straight south feet
([why](../recon/generator-recon/rivers-ridges.md#2-terrain-facts-the-plan-rests-on)), 20 for iron and 14 for gold, an
uneven back, wings and at times a spur. Neighbours with feet side by side may share one (allies 600 of 1000, others 300).
Coal (8..25 from the settlement, north tried first) and stone (10..25) get reserved ground in the same open area, sized
from `generator.json`, none nearer to another settlement; stage 9 says how the quarters change this.

**4. Places** (required up to the minimum). Count clamp(A / 3000 - P, max(2, (P + 1) / 2), 2P + 6), apart from each
other, settlements, lines, edge and boxes; closer when the minimum does not fit. Open land far from everything gets more
up to 2P + 6. An open area no node reaches gets a place beyond that cap, or, if tiny, joins the rock or water round it.

**5. Regions.** Simultaneous flood from all node centres (cost 10 straight, 14 diagonal; settlements' cost x 3/4), never
through closed cells nor diagonally between two of them; ties by node index. A border across a line is found by its banks,
so two regions may share an open border (round its end) and a line border; ways may use either.

**6. Line tasks, ways and their crossings** (required). Every line gets its task (section 2), and a repeating one is
dropped. Ways are shortest routes on the region graph, edge cost the distance between nodes. A line border is passable
only where its course can take a crossing, at an added cost of 40 (`Tight`) or 15 (`Broad`). Enemies are neighbours when their route passes no third settlement's region. Each such pair
gets a `Front` and a `Flank` sharing no crossing, the flank never using one within 56 of the front's bridge (32 of its
pass) and paying 50 % more for the front's places. Neighbouring allies get a `Link`; each settlement without one gets a
`Rear` way, on no shortest route. A crossing sits at the point of the border nearest the straight join of the two nodes;
two closer than 56 (bridges) or 32 are merged unless they are a front and its flank. Where a small map has room for one
crossing only, a pair has the front alone: through a range it is a `Break` whatever the manner, a river there must end inside the map. No crossing stands within 38 of a settlement, or within a third of the walk between the two enemies where that is less. A flank and a link take a leg that ways already walk at 2/3 of its cost. Then every place is put on at least 2 ways.

| Kind | The plan chooses it | Width | In the measures |
|---|---|---|---|
| Bridge | a river on a `Front` way or a road | deck 4 | a narrow |
| Ford | a river on any other `Flank`, `Link` or `Rear` way | 2 walked, the river there at most 4 across | a narrow |
| Marsh | the intent has one: at most one per map | 16..28 along the river | never a narrow |
| Pass | a range, any way | 6..10 | a narrow |
| Break | a range, `Broad` only | 16..28 | by its open width |
| Gap | a narrow off the lines (stage 8) | `gapWidth` | a narrow |

A **marsh** is a shallow stretch, best downstream, where a river spreads into several winding arms that troops walk
through. One troop cannot hold it, so it is never the crossing of a `Front` or `Flank`: it takes a `Link` or `Rear`
crossing, or is an extra way between enemies on a river that runs across, 32 or more from other crossings. Only paths and
open ways go through it. The border becomes `Broad` with its width, which counts in *Closing cost*; it is a way for
*Reach* and *Way round* and is never shut by *Hold* or *Way round*.

**Long road** (required): a chain of ways, 0.7 of the shorter side or more, from an edge or a mountain through 2 or more
places; it closes nothing. Up to 2 further road chains of 40 or more; other ways are paths or open contact.

**One kind of road per map**, drawn in the intent with the climate and named in the legend: a broad earth road that cuts a
wood in two, a thinner one with bridge cobbles down its middle and earth at the rims, or sand; on a snow map, bare earth.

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

**9. Quarters and hiding woods.** Each start is four quarters round its storehouse, placed where they meet.

| Quarter | What and where | Ground |
|---|---|---|
| `Industrial` (required) | iron, gold and coal together: the mine feet to the north, coal within 12 of a foot | gravel, bare earth |
| `Stone` (required) | stone close to the storehouse | rocky dirt |
| `Wood` (required) | a wood of 150..300 tiles within 25 | dense trees |
| `Fields` | 400 tiles or more of open even ground, without wood or rock | grass |

Iron is for all or none. Mines face down the screen, so industry lies north; the sides of the other three are drawn per
settlement, and no two starts of a map share an arrangement while another fits.

Coal lies in 1 to 4 patches, the full amount between them, each with a shape of its own: a bean, a lens, or a strip
hugging a rock's foot, never a round blob. A start's own mountain stands up to 34 east or west of its storehouse, far
aside even level with it, and each draws its own thickness and the length and bend of each end. **No deposit is ever
clipped:** the ground below that stays free is known first; coal and stone go where their whole shape lies outside it,
rock and water, and grow to their full amount there; one that fits nowhere moves to another side of the start.

**No round clearing surrounds a storehouse.** Only about 3 tiles round the storehouse, its door and the starting troops
stay free of rock, deposits and water, and the start has its growth land (section 5) in any shape and direction. A
mountain, stone or coal may stand right beside the storehouse, and on some starts (400 of 1000) one does, 3..4 tiles off;
how close and on which side varies. Stage 3 reserves ground by these rules, with coal by the mine feet.

Where a way turns behind a crossing, a wood of 80..200 tiles in the inner bend within 20 hides it (optional). All woods
take at most 25 % of A.

**10. Measures** (section 5), and place tasks from the ways: 3 or more meet: `Hold`; else nearer one team by 15 or more:
`Forward`; else within 38 of a settlement: `Growth`; else `Passage`.

**11. Causes and characters.** Runs once on the returned plan, after the measures. It only adds, never fails and causes
no retry.

Each kind needs and gives; a `Relation` records a met need:

| Kind | Needs | Gives |
|---|---|---|
| River | its two ends (section 2), met in stages 2-3; at a range this stage picks which of the three | water for a brook's end; a bridge or ford where a road meets it |
| Range, mountain | nothing | mine rock, a guard to a settlement, a spring |
| Outcrop | a range within 24, as its spur; else it is a landmark | a pinch |
| Lake | an inflow: a spring, or a marsh. An outlet if one is in reach | a pinch, water, a brook's end |
| Marsh | free ground | a brook to a lake |
| Wood | water or rock within 24; else none | cover |
| Settlement, place | a way | a way's end, a meeting |
| Road | two ends: settlement, mine, place or edge | leads to them; a crossing over blocking water |
| Bridge, ford, pass, break, gap | a way and what it gets through | a guard to what lies behind |

A water need is met by (1) a planned thing within 32, (2) a new marsh of 60..200 tiles, (3) the edge within 32, else the
thing has no such cause. A new marsh lies over 38 from settlements, 8 from every way and shortest walk, 16 from other
closed things and off reserved ground. A brook of this stage is decorative (up to 32 long, never two water vertices in a
row, 3 off deposits and crossings), so no measure changes.

A *scene* is a chain that draws a brook: at most 3 relations and 1 new thing. A map has 1, or 2 (48 apart) with
A >= 30000. Lakes are tried first, then springs of mountains and ranges with water in reach, nearest to a way first.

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

The table is for green maps (a climate may restate grounds and plants). A quarter keeps its own ground, and a character
changes nothing that deposits, room and ways need.

## 4. Determinism, failure and retry

- Integers only, integer square root, vectors in index order, no hashed containers, ties by index. Own RNG: domain
  `MapGen`, `Pass::Plan`, subject = stage and thing index, nonce = the draw index of its own stage.
- Each stage has its own draw index. A failure in stage k raises the index of the stage that owns the cause (k itself; for
  stages 5-9 and every rejecting measure, stage 4) and resets those after it. After every 4 failures at one stage the index of the stage
  before it rises. At most 48 attempts, each rebuilt from empty. The indices are the attempt's record and enough to
  rebuild it.
- With P >= 8, a plan that left a wanted line out for lack of room is drawn once more from stage 2, as a further
  attempt; that second result stands whether or not the line then fits.
- Otherwise the first passing attempt is returned, with no scoring between passing plans. After 48, the one that reached
  the latest stage, then had the fewest rejecting measures, then came first, is returned with `failures` filled.
- Settings with A / P under 3500 are refused.

## 5. Measures

On the grid; walks in tiles.

| Measure | Definition | Verdict |
|---|---|---|
| Reach | every settlement walks to every other | **rejects** |
| Hold | per narrow of a `Front` or `Flank` way: growth of its enemy pair's walk with it shut | **rejects** unless each pair of neighbouring enemies has 2 such narrows on different ways, each with growth of 12..100 % (a pair with the front alone: 1 narrow, or none if that crossing is `Broad`) |
| Way round | shutting any one narrow crossing leaves every enemy pair a way; where a small map has room for one crossing only, its line ends inside the map or that crossing is wide (marsh or broad pass) | **rejects** at every size |
| Closing cost | on the region graph, a border's open width its capacity. *Home*: the sum over the settlement's own borders. *Outer*: the smallest cut between it and all enemies using none of them | **rejects** unless home is at least 5/4 of outer |
| Growth land | room for a town: spread from the storehouse over ground that can be built on or walked, round rock, water and deposits, to a walk of 38, only where it is 4 or more tiles wide; counted: the buildable tiles (no wood) reached and nearer to this storehouse than to another. The fields quarter counts in it and is reported apart | **rejects** under 1300, or if the poorest has under 80 % of the mean, no town counting above 2000 in the two (more room gives no edge) |
| Deposits | all of stage 9 placed | **rejects** |
| Dead ground | per mille of open cells outside all growth land and over 8 from a way | reported; over 250 with the places at their cap: note „mapa za duża na P graczy” |
| Frontier | where walks from the two nearest teams differ by under 8: forward places per team within 15, crossings on it | reported |

How many entrances a settlement has is for the tactical measures alone. The cut of *Closing cost* runs on a few dozen
nodes, so a plain augmenting-path search does. The bounds of *Growth land*, *Hold* and *Closing cost* are tuned on K2b's
first sheets.

## 6. Sketch output

`tools/mapgen` gets `--plan` with `--width` and `--height`; `plan_svg.cpp` writes one SVG per plan. Map at 4 px per tile
in true proportions, a legend column beside it, and a caption opening with the intent in Polish („rzeka dzieli mapę, mało
wąskich przejść”), then seed, players, teams, size, attempt, failures and notes.

Drawn: rivers and lakes blue at width; ranges, mountains and outcrops grey with the mine foot line; woods green; roads
solid, paths dashed, open contact as faint wide strokes; bridges, passes, breaks and gaps marked with their width;
settlements as numbered discs in player colour with the growth land tinted; quarters outlined and named; deposits in
their shape; marshes hatched, brooks thin dashed blue; each region's character as a word at its node. Things carry
letters. Each legend line is Polish text saying why the thing is there: its role from the task, then its cause from the
relations (K2 has the role alone):

| Thing and task | Legend pattern |
|---|---|
| Line `Part` | „rzeka A: dzieli graczy 1, 2 od 3, 4; płynie z gór do jeziora, przejścia B, C” |
| Range `Carry` and `Part` | „góra D: kopalnie gracza 1, strzeże go od północy; jej źródło spływa do stawu G” |
| Crossing `Front` / `Flank` | „most B: główna droga 1–3 przez rzekę A” / „wąskie obejście z boku 1–3, dłuższe o 60 %” |
| Place `Hold` | „plac E, wydeptany: zbiegają się tu 3 drogi; trzymając go, zamykasz B” |
| Mass `Pinch` / `Hide` | „staw G: tworzy przesmyk H; zasila go bagno M” / „las I: rośnie nad wodą, kryje, dokąd prowadzi przełęcz J” |
| Marsh crossing | „rozlewisko N na rzece A: szerokie przejście w bród, jeden oddział go nie utrzyma” |
| Quarters | „start gracza 1: przemysł na północy, kamień przy magazynie, las na zachodzie, pola na południu” |
| Roads (once per map) | „drogi: ziemne z kamienną kostką pośrodku” |

Sheets, seeds 1-6 each: 2 players at 96x96, 128x128 and 192x112; 3 at 144x144; 4 (2v2) at 192x144; 5 at 160x160; 8 (free
for all) at 256x160; 8 (4v4) at 192x192; 12 at 256x256. One thumbnail sheet of 4 players at 192x192, seeds 1-24, to judge
repetition. Beside each sketch stands the present generator's minimap for the same seed and players: the terrain PNG
written by the tool built from `main`, given by `--beside <dir>`. The present tool makes square maps only, so an unequal
size stands beside the square of the nearest area.

**Tests** (`tests/mapgen/pencil_plan_test.cpp`): a recorded digest of all plan fields for 3 settings, and equal plans from
equal settings; about 40 seeds at 2, 8 and 12 players pass within the limit and have their first line; a plain flood on
the cell grid, not through the graph, reaches every settlement, also with any one narrow crossing filled in; no
cell has two closed owners and no way passes a closed cell; every start has all its deposits in their full amount, iron
for all or none, and none touches the free tiles round the storehouse; 256x96 and 96x256 stay inside the map; a setting
that fails returns `failures` filled and ends; stage 11 keeps measures and failures unchanged.

## 7. What goes and what stays

The new generator replaces the present one on `main` with the first version that plays in the game, before its look is
finished; the rest follows there. The two are never kept side by side, so that version deletes what it replaces. Files under `src/mapgen/src/`.

| Part | Fate |
|---|---|
| `sketch.*`, `layout.cpp`, `chains.cpp`, `barriers.cpp` | removed at T1; `course`, `stampSegment`, `stampPath` stay, `rasterise` rewritten |
| `generate.cpp`, `plan.hpp`, `work.hpp`, `numbers.*`, `generator.json`, tool | old plan and sketch types, values and pictures replaced |
| `ground.cpp` | `buildGround` replaced at T3, ending its straight earth edges; `buildGroves` kept |
| `homes.cpp` | deposit and mountain rules kept; sites come from the plan |
| `relief.cpp`, `scenery.cpp`, `tiles.cpp`, `water.cpp`, `document.cpp` | kept; their visible seams survive the change |
| `crossings.cpp`, `accept.cpp` | kept; crossings only at planned spots, else the map fails; the leak test compares walks |
| [Prototype](../recon/generator-recon/core-prototype.md) branch `feat/mapgen-core-prototype` | layout code not carried over; massifs with ore in slopes, composed coasts, mask feeding and sheets are taken at T1-T3 |

Old tests on border chains, bridges, homes and `sketch_test.cpp` are rewritten or dropped with their subject; those on
coal, water, earth, transitions, trees, quarries, mine feet and save-load must pass on the new core before the merge.

## 8. Slices

On one branch up to the first version that plays, then each merges to `main`. A slice that draws a thing uses the pattern book ([how](generator-slices.md)).

| # | Slice | Done when | Lines written |
|---|---|---|---|
| K1 | Stages 1-5 | done | |
| K2a | Stages 6-7: line tasks, ways, crossing kinds with the marsh, long road, lines' final course | crossings and ways on the sheets at all sizes | 700 |
| K2b | Stages 8 and 10, retry with the second try for 8 and more players, plain Polish legend, tests | narrows, tasks, measures; 8 and 12 players pass within the retry limit | 700 |
| K3a | Stage 9: quarters, coal shape, whole deposits, no round clearing (stage 3 too), hiding woods; test: full amounts, no deposit on the free tiles | every sheet shows four quarters per start | 600 |
| K3b | Stage 11: causes, characters, ends of rivers (at ranges, dry), marshes, brooks, road kind; full legend; sheets beside `main`'s minimaps | the owner has labelled sheets to judge | 700 |
| T1 | One simple map: plan to masks, lines with crossings, deposit search, walk comparison (no enemy walk over 10 % shorter than planned, open and with each crossing shut); old plan code deleted | same settings, same map | 750 |
| T2 | Outlines by rank, each cell one owner; mountains with mine slopes, coal and stone | a test catches an overwrite; a legal mine at each foot | 600 |
| T3 | Tiles, heights, ground along one lie of the land; woods and bodies dressed; marshes, brooks and the five characters | the finished map matches the plan | 1100 |
| T4 | All sizes and counts, result tests carried over; choice of width and height on the generator's page | the owner, comparing with pictures from `main` at the same sizes and player counts, accepts | 350 |

Scenes that need terrain means the generator lacks come as later slices, each adding its kind and relation to stage 11:
scarps, then waterfalls with their pools (`fallsOver`), then craters.

Not in the first version: a sea ([its slice](generator-slices.md#sea)), the #90 barrier beyond the Frontier row, rises, filling woods, lakes at river ends, lines
crossing or running beside each other, winding of ways as a setting, and measures of depth, empty stretch and balance.
Each is added when a sheet shows the fault it cures.
