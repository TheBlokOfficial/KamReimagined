# Map generator: a new core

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

1. **Intent.** The main form's task and material, and one **manner** for all mountains: length, breadth and direction,
   from long thick ranges to shorter slighter ones. They run within about 55 degrees of east by west, because a mountain
   that runs north has hardly any southern slope.
2. **Towns** first, on empty ground: sides far apart, allies together, each with room north of it for its mines.
3. **Main form**, placed by its task towards the towns. It **parts** the sides along the line halfway between them,
   **guards the flanks** of an open middle, or **leads** the ways round a lake or massif in the middle. Without a task
   there is none and the shared ground carries the map. The middle never holds deposits: towns grow only locally.
4. **Mountains, then ore.** Each town has one or two mountains in the map's manner that bound its ground, along a river
   where one is near. Ore is then sought in the southern slopes within 37 tiles: a stretch of slope long enough for the
   mines, following its run in straight steps. One mountain may carry both metals and several towns; its rock is of the
   metal mined nearest.
5. **Ways through.** A body is cut only where it shuts a town off, and a parting form once more far from the first. Cuts
   are at least 44 tiles apart.
6. **No dead ground.** Used land is the ground nearest to each town, as much for each as the poorest has (up to 38 tiles
   walked), the ways between any two towns and the ground before mines. The rest goes to massifs and seas that come in
   from the map's edge, and what is left inland to woods.
7. **Outline.** Seas, lakes and edge massifs share one: broadest at one place, long and even to one side, a headland with
   a smaller bay behind it on the other.
8. **Routes and stations** (later slice): for each pair of neighbouring enemy teams a wide, direct **front** and a
   narrower, hidden **flank**, 1.3 to 2 times as long; every way carries ordered stations: it **narrows**, **opens**, shows
   a **sight** or offers a **choice**, with no stretch over 45 tiles without one.

**Apart or together.** Rock and water have at least 6 tiles of land between them; two mountains join well or stay clear.
A river runs from the map's edge or a lake to another, never up against rock. Noise
only roughens the last few tiles of an edge.

**Earth** is the main ground of a region, the floor of coal, or a road: a clear band of one kind along the ways between
towns, crossings and passes. Never a ring round rock, never patches in a meadow.

**Many players.** The form does not multiply with players, and no player gets a border. Width and height are separate
inputs throughout.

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

**Redraw:** at most 20 layouts with the same intent, so easy shapes do not win by rejection; up to 12 town placements in
each. When none passes, the one with the fewest failures is returned, marked, with reasons.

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

A sample tool that composes layouts and builds them with the kept terrain stages. The present generator is not changed.

**Files.** Under `src/mapgen/`: `include/kr/mapgen/compose.hpp` (types and the three calls), `src/compose_work.hpp`
(walking grid and shared steps), `compose_towns.cpp`, `compose_form.cpp` (form, mountains, cuts, roads, dead ground),
`compose_covers.cpp` (the masks), `compose_terrain.cpp` (masks to a map). `tools/mapgen/layout_picture.cpp`: the sheets of
`mapgen --layout`. `tests/mapgen/compose_test.cpp`: the pins.

**Calls**, in `kr::mapgen::compose`: `composeLayout(Settings, Numbers)` gives the `Layout`: intent, homes, masses (strokes
with a radius per spine point), cuts, mine feet, woods, roads and unmet conditions. `paintCovers(Layout)` gives one
`Cover` per vertex: meadow, earth, wood, water, ford, rock and ore of either metal, coal, stone.
`buildMap(Layout, Covers, GeneratorRules)` gives a map through the kept crossings, relief, water, tile and grove stages;
`buildGround` is left out, because its aprons and patches are what earth must not be.

**Choices.**

- **Grid:** one node per 4 tiles, 8 neighbours. A step is blocked when its segment comes within a mass's radius of its
  spine, so thin bodies do not leak through diagonals; a blocked step costs six times its length in a walk.
- **Crossings:** a cut draws a river in to what a bridge spans; `layCrossings` seeks the bridge within 13 tiles of it.
- **Non-square maps** are built in the north west corner of a square one and cropped in the picture.
- **Random keys:** `Pass::Compose`; the subject is the step, the nonce the attempt.

**Picture.** The menu's own minimap of the finished map (`content::renderMapPreview`), a numbered disc in the side's
colour on every start. The maps are saved beside the sheets and open in the editor.

**Cases:** 4 players in 2 teams, 192x192, seeds 1-12; two seeds each of 2 players 128x128 and 192x112, 3 free for all
144x144, 5 free for all 160x160, 8 (4v4) 160x256, 12 free for all 256x256; and the present generator beside the new one.

**Test pins:** equal settings give an equal layout and covers, also after a run with others; every town has iron, gold,
coal and stone within 45 tiles and a walkable way to every other. No test of looks or shares.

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
