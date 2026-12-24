# Map generator: a new core

To be reworked by the [pencil plan](generator-slices.md#pencil-plan): roads, crossings and places come before the large form.

Design note for queue row 11.6m. Follows the [guiding idea](generator-idea.md). Numbers are starting values to tune by
eye; line counts are estimates. A "cut" is an opening through a barrier.

## 1. The present core

**Order** (`src/mapgen/src/generate.cpp:38-76`, `:125-138`): character values; a sketch of blended places and one
element; homes; a partition into regions; barriers along region borders with openings; deposits; ways from region
centres to the openings; ground; groves; acceptance.

**Why there is nothing to meet.** Barriers are borders of ownership (`plan.hpp:103-112`), so every player is ringed and
more players make a finer mosaic. Openings are seeded places on an arc, with no task. Ways come last and only connect
what exists (`barriers.cpp:363`). The sketch is a smooth field of stone and roughness, not places. The measures judge
homes and nothing between them.

## 2. Variants

**Shared.** An intent drawn once, then a coarse layout judged before any terrain. Integers only, own `RngDomain::MapGen`
keys, ties broken by index. **A mine constraint:** only the south foot of rock carries mines
([terrain facts](../recon/generator-recon/rivers-ridges.md#2-terrain-facts-the-plan-rests-on)), so a town lies south of
its mountain.

**Outside practice.** Age of Empires II scripts cut connections after terrain
([RMS](https://docs.racket-lang.org/aoe2-rms/sections.html)): reach without designed encounters. Heroes III generators
place a template's zone graph ([VCMI](https://vcmi.eu/developers/RMG_Description/)); templates are excluded here.
Mission-first generation draws what happens before the space, with two routes of different character between the same
points ([Unexplored](https://gamedeveloper.com/design/unexplored-s-secret-cyclic-dungeon-generation-), search summary).

**A. Form and itinerary.** One large body of rock or water is drawn and divides the map; ways between players cross or
round it, and each way carries an ordered list of stations. It takes from the strongest hand-made maps the one form that
reads from afar and the ways that lead the eye
([compositions](../recon/generator-recon/map-character.md#strongest-compositions)). Risk: a band and small bits on
every seed.

**B. Journey first.** A graph of towns, fields, necks and crossings is placed in the rectangle by forces, and land fills
its faces. Encounters and pacing are direct, but the main form is a leftover, many players make a mosaic of faces, and
embedding without crossing edges is the hardest code.

**C. Carved clearings** out of wild land would flatten most of it again (hand-made maps are about 75 % walkable,
[numbers](map-generator.md#numbers)), with no form to lead the eye. Rejected.

### How A works

1. **Intent.** Material, crossing manner, climate, and the form's **weight** (0 to 140 per mille of the map), **anchor**
   (edge to centre, no preference for the middle) and **heading**, all continuous and independent.
2. **Form.** A spine grows from the anchor by heading, steady curl, bend noise and zero to two forks: diagonal range,
   arc, horseshoe, ring, fork or short mass come out of the values. Its width is at least 5 tiles, so as the weight
   falls the body shortens until there is none.
3. **Sides and towns.** Flood the rest; a way round an end is legal, and so is one side. Towns are chosen by spread of
   walk to the nearest enemy and by home room, allies together, not by sides: with more teams than sides, the smaller
   side holds fewer teams.
4. **Mountains.** Where rock runs roughly east-west north of a town, the spine bends gently to carry its mine feet;
   otherwise the town gets its own mountain at its back, shared by neighbouring allies with separate feet. Sides are
   flooded again; a bend that moves a town to another side is refused.
5. **Routes, chosen explicitly.** For each pair of neighbouring enemy teams (their shortest walk passes no third team's
   town): a **front**, the shortest route by a cut, round an end or over open ground, meant to be wide and direct; and a
   **flank**, narrower and hidden, 1.3 to 2 times as long and at least 30 tiles from the front's narrows. Between allies
   parted by the form, or whose way round is over 1.5 times a cut's, a **link**. A cut serving none is not made.
6. **Stations.** Every way carries ordered stations: it **narrows**, **opens**, shows a **sight** or offers a
   **choice**. A front and a flank have at least one narrows and one opens; no stretch exceeds 45 tiles without a
   station; a station shared by ways is one place. A way with no cut gets its narrows from a pair of echoes or a wood.
7. **Echoes.** Small masses of the form's material along its grain: first to make narrows and to part front from flank,
   then as answering groups on both banks. The rest stays calm.

**What reads at first sight.** With a heavy form, the form: the next largest mass may be at most as large as the body
at weight 40 and under, falling evenly to 35 % of it at 140. With a light form or none, the **meeting ground**: the
largest opening, where the main ways converge, with one sight in it and wood framing it. Its radius is
`12 + (140 - weight) * 21 / 140` tiles, so it grows as the form shrinks. It is one continuous rule, not a map type.

**Many players.** The body does not multiply with players, and no player gets a border: team towns are parted by open
ground. Length scales with the diagonal, and width and height are separate inputs throughout.

### Measures, redraw and bounds

Measured on the layout grid, by team; walks in tiles.

| Measure | Rejects when |
|---|---|
| Balance | a team's mean walk to the nearest enemy, or mean home room, is over 15 % from the mean of teams; any town has under 1300 buildable tiles within radius 33, counting what its mountain takes |
| Warning | a town core is under 25 tiles past the last narrows of an enemy way |
| Dependence | plugging one cut leaves an enemy pair with no way, on a map with over 5000 tiles a player |
| Solitude | a player's nearest ally is over 1.3 times as far as the nearest enemy, or the way there passes an enemy town |

Also rejected: towns under 50 tiles apart, or an enemy pair without a front. Dropped: **exposure** (towns are no longer
ringed; warning and stations cover it), **watch** (flank distance from the front) and **manoeuvre** (the flank's length
range).

**Redraw:** at most 8 layouts, the first 5 keeping the intent, as `generate.cpp:20-25` keeps the character, so easy
shapes do not win by rejection; up to 12 town placements in each. When none passes, the one with the fewest failures is
returned, marked, with reasons.

**Mass bound:** town mountains (about 300 tiles each, 500 shared) and echoes (at most 250 each) together take at most
10 % of the map, all rock and water masses at most 18 %. Echoes go first, then the form's weight is cut.

## 3. Recommendation

**A**, with B's itinerary. Runner-up **B**, drawn only if A's sheets fail to convince after one round of corrections.
Deciding reason: a readable form cannot be added to a graph afterwards, while stations can be added to a form.

## 4. What goes and what stays

Files under `src/mapgen/src/` unless given.

| File | Fate |
|---|---|
| `sketch.cpp`, `sketch.hpp`, `layout.cpp`, `chains.cpp` | thrown; a small spine-source-mouth chain and `course` stay for water flow |
| `barriers.cpp` | `stampSegment`, `stampPath` kept; `rasterise` rewritten; the rest thrown |
| `ground.cpp` | `buildGround` replaced; `buildGroves` kept |
| `generate.cpp`, `plan.hpp`, `work.hpp` | plan types and drawing replaced; attempt loop kept |
| `homes.cpp` | deposit and mountain rules kept; sites come from the layout |
| `relief.cpp` | kept; the great mountain or level lake comes from the body's area; roughness computed from places |
| `crossings.cpp` | kept; seeks only within 8 tiles of the planned cut, else the layout fails |
| `accept.cpp` | kept; the leak test is replaced by walk comparison |
| `tiles.cpp`, `water.cpp`, `document.cpp` | kept |
| `numbers.*`, `generator.json`, `tools/mapgen/main.cpp` | plan and sketch values and pictures replaced |

**Interface.** The `Layout` of section 5, plus `Masks` filled from it. `homeOf[i] == player` keeps the meaning of
`regionOf[i] == player` (`homes.cpp`, `accept.cpp:301`).

- **Cuts must hold.** `layCrossings` may now move a bridge far along the river, away from its stations. The layout
  therefore picks a cut where the spine runs within 20 degrees of a row or column and thins the body there (water at
  most 11 vertices across).
- **Leaks.** For each enemy pair, the walk on the finished terrain may not be over 10 % shorter than planned, open and
  with each cut plugged. This also works where a way goes round an end.

**Tests.** `generate_test.cpp` cases on border chains, bridges and homes off the main feature, and `sketch_test.cpp`,
rest on the old plan: rewrite for the new core, including the no-grid check of finished maps, or drop with their
subject. The cases on coal, water, earth, transitions and trees, quarries, mine feet and save-load read the result: run
them against the new core before T6; they are not deleted with the old one.

## 5. The prototype (A alone)

A sample tool that composes and draws layouts. No terrain, ore search, acceptance or editor; the present generator is
not changed.

**Files**, with lines. `src/mapgen/include/kr/mapgen/compose.hpp` (110): types, settings, numbers, `composeLayout`.
`src/mapgen/src/compose_form.cpp` (330): intent, stroke, grid, flood, sides, towns, mountains.
`src/mapgen/src/compose_ways.cpp` (390): routes, cuts, stations, echoes, meeting ground, measures, redraw.
`tools/mapgen/layout_picture.cpp`, `main.cpp`, CMake (280): pictures, strips, sheets, `mapgen --layout`.
`tests/mapgen/compose_test.cpp` (90): the pins below. About **1200 lines**, read about 900, in two slices: P1a form,
towns, pictures (600); P1b ways, stations, measures, strips (600).

**Types**, in `kr::mapgen::compose`, apart from the old `Place`. Points are `mapgen::Point`; lengths in tiles unless
a point.

```cpp
enum class Task : std::uint8_t { Front, Flank, Link };
enum class StationKind : std::uint8_t { Narrows, Opens, Sight, Choice };
enum class Role : std::uint8_t { Body, Echo, TownMountain, Pond };
struct Settings { std::uint64_t seed; std::int32_t width, height, players, teams; };  // edges 96..256
struct Intent { Material material; bool bridges; std::int32_t climate, weight, anchorX, anchorY, heading; };
struct Mass { Role role; Material material; std::vector<Point> spine; std::vector<std::int32_t> radius;  // sub-units
              std::int32_t player, joins; Source source; Mouth mouth; };   // -1 none; joins: river it flows into
struct Cut { std::int32_t mass, point, width; Task task; };
struct Station { StationKind kind; Point centre; std::int32_t radius, cut; };
struct Way { Task task; std::int32_t from, to, walk; std::vector<Point> points; std::vector<std::int32_t> width,
             stations; };                                  // players; stations in walking order
struct Wood { Point centre; std::int32_t radius; };
struct MineFoot { std::int32_t player, mass; Point west, east; };
struct PairWalk { std::int32_t a, b, open; std::vector<std::int32_t> plugged; };     // plugged: per cut
struct Layout { Settings settings; Intent intent; std::vector<Point> homes; std::vector<std::uint8_t> homeOf;
                std::vector<Mass> masses; std::vector<Cut> cuts; std::vector<Station> stations;
                std::vector<Way> ways; std::vector<Wood> woods; std::vector<MineFoot> feet;
                std::vector<PairWalk> walks; std::vector<std::string> failures; };    // empty: passed
[[nodiscard]] Layout composeLayout(const Settings&, const Numbers&);
```

`Numbers` holds every value of section 2 with these defaults in code; it moves to the data file at T1.

**Steps** follow "How A works", with these choices.

- **Grid:** one node per 4 tiles, 8 neighbours (at most 64x64). A *step* is blocked when its segment comes within a
  mass's radius of its spine, so thin bodies do not leak through diagonals.
- **Stroke:** headings from an integer table of 64 directions; steps of 4 tiles; curl and noise per step; a spine ends
  at the map edge, at its length (area / width) or before crossing itself, except to close a ring.
- **Routes:** one flood per town per round with all cuts shut. A cut candidate every 4 tiles of spine costs
  `walk(a, near bank) + span + walk(far bank, b)`; a way round is the plain flood; a detour with no barrier goes by a
  waypoint off the direct line. Front is the minimum, flank the cheapest candidate meeting step 5's range and distance.
  Teams facing along a long line get a further cut per 80 tiles. Every town gets a way to its team's front.
- **Cut widths:** passes 8 tiles for front and link, 5 for flank; bridges 5-6, a flank differing by its surroundings.
- **Random keys:** one new `Pass` value at the end of the enum; subject is the step, nonce the attempt and candidate.

**Picture**, without edge noise: map rectangle; water and rock masses at true width; town mountains as blobs with the
mine foot line at real size; woods green, meeting ground and fields pale; ways at width, front, flank and link told
apart; cuts marked; town discs of home size in team colour; station symbols. Caption: seed, players, teams, size,
weight, failures, measured time. **Under it**, one strip per front and flank of each enemy pair: stations in order with
walking distances.

**Cases**, seeds 1-6 each: 2 players 128x128 and 192x112 (narrow); 3 free for all 144x144; 4 (2v2) 192x144; 5 free for
all 160x160; 8 (4v4) 160x256; 12 free for all 256x256. **One more sheet:** 4 players, 192x192, seeds 1-24 as 96 px
thumbnails without ways or symbols, to judge repetition and reading at once.

**Test pins:** same settings give equal layouts in every field, also after a run with another seed or player count;
every enemy team pair that neighbours has a front; every cut has a task and is walkable; each way's stations are in
walking order; 192x112 and 112x192 keep everything inside the map. No test of looks or shares.

## 6. Slices and the visible seams

| # | Slice | Done when | Read / write |
|---|---|---|---|
| P1a, P1b | The prototype | the owner has A's sheets | 900 / 1200 |
| R | `width` and `height` through the kept parts; may run beside P1 | square maps byte-identical | 2500 / 350 |
| T1 | Thin path: layout to masks, rivers or ridges with cuts, present deposit search, plain ground, walk comparison; tool only | same settings, same map; walks hold; crossings stay within 8 tiles | 2200 / 750 |
| T2 | Deposits at the planned feet, coal and stone with them | a legal mine at each foot, iron for all or none | 1800 / 500 |
| T3 | Ground painted from stations and ways | calm land, leading ways | 900 / 400 |
| T4 | Stations and echoes dressed | things to meet | 1000 / 350 |
| T5 | Large maps tuned, result tests carried over; the editor's button switches | the owner prefers it | 1000 / 300 |
| T6 | Old pipeline removed | | 800 / 50 |

**Visible seams** (causes in
[rock-edges](../recon/generator-recon/rock-edges.md)):

| Point | With the new core | When |
|---|---|---|
| Green line, straight earth edges | split: strip and apron are in `buildGround`, wasted; rim kinds and coal earth survive | rim and coal now, the rest in T3 |
| Ore specks along a barren foot | survives (`tiles.cpp`) | now |
| Deposit rim round a neighbour, gap between deposits | survives: outlines and deposit rules kept | now |
| Coal cut by the mountain, too pale | survives: T2 only changes where coal is sought | now |
| Hard dark banks | survives (`tiles.cpp`, `water.cpp`) | now |
| Faint folds | survives (`relief.cpp`) | now |

Elsewhere in the queue, small objects survive, character slices wait for T3, and the fix for huge main mountains is
wasted.

## 7. Questions for the owner

Each with the recommended answer. May the main form leave a way round its end? Yes. How often a weak form or none? An
even draw of the weight, adjusted on the 24-seed sheet. Old generator in the editor until the new one wins? Yes, the
button switches at T5. Fix the surviving seams now? Yes.
