# Map generator: the first, basic version

Design of queue row 11.6, decided in [ADR-0061](../decisions/0061-map-generator.md). Direction: [editor-generator.md,
"Generator"](editor-generator.md#generator). Code facts: [recon](../recon/generator-recon/foundations.md). The layer
stack and hand work: [editor-layers.md](editor-layers.md).

## Goal and scope

One button in the editor gives a different, natural looking, playable map each time. The composition is built properly
from the start, because later components stand on it; the components are few.

**In.** Players and teams, movement space, barriers (rivers with gaps, ridges), homes with a full set of deposits,
ground and groves, a start location per player on ground fit for a town, the check of the conditions of play.
**Out.** Houses, wares and units: the map's author places them afterwards ([the generated map in the
editor](#8-the-generated-map-in-the-editor)). No map types, no whole-map templates, no richer deposits in contested
zones.

## Principle

The [guiding idea](generator-idea.md) holds for every pass. In this design it means:

- **Conditions of play**: room to build, a full set of deposits within reach, legal mine sites, everybody reachable, no
  leak through what the plan closes.
- **Qualities** have broad tolerances that reject clearly bad plans; the seed chooses among the acceptable.
- **Numbers of things** (entrances, crossings, ways) are not prescribed: they follow from the layout and the terrain.
- **Character** comes from continuous parameters drawn by the seed.

## Shape of a run

The **plan** divides the map into regions. Their borders are where barriers may stand, with openings in them; ground is
open unless a border closes it. **Components** turn a mask into terrain. **Acceptance** on the real passability rules
decides whether the map is good. Players are separated by construction, so a leak is a bug, not bad luck.

| Pass | Does | Generated layer slot |
|---|---|---|
| 0 [Sketch](generator-sketch.md) (proposed) | places, their values, one dominant element | none (the plan) |
| 1 Layout | homes, regions, borders, openings, start locations | none (the plan) |
| 1b Relief | low-frequency base height, high and wet value per region | ground (heights as constants) |
| 2 Movement space | ways with a protected width, scenery budget | none (masks) |
| 3 Barriers | rivers and ridges along the closed stretches | water; mountains and deposits |
| 4 Homes and deposits | mine massifs, coal, stone | mountains and deposits |
| 5 Climate and ground | plain kinds only | ground |
| 6 Groves | trees | forests |

The output is the generated set of [editor-layers.md](editor-layers.md#generator-interface): one content per landscape
slot, players with starts and teams, seed and settings, and no start entities. Mountains are written as cover plus
surface height, so the ground under them needs no guess. A pass reads only the plan and earlier passes' output.

The relief is flat in home cores and along mine feet, and it feeds the choice between river and ridge. Pass 5 writes no
heights, and inside a home only grass, grass-dirt and dirt. Mine sites are proved on the terrain after pass 5.

## 1. The plan

Variants: **A** typed regions, borders, openings and ways (relations can be checked, components get named areas); B an
annotated coarse grid (blocky); C a role raster only (loses "separates" and "opening"). **A**, because the generator has
to know what each thing is for.

- **Region**: home, field or middle; owning player or team; seed points; vertices.
- **Border**: the ordered vertex path shared by two regions, its closed stretches and their material.
- **Opening**: a stretch of a border left open, with its width.
- **Way**: a polyline from a region's centre to an opening, with a protected width.

**Partition.** Home centres are sought on all free ground round the [sketch](generator-sketch.md)'s element, teams grouped by nearness.
Every vertex then goes to a region by a multi-source integer Dijkstra with noisy step cost: one home per player (capped
by walking cost), a field for each team grown from the free places nearest its homes, and a shared middle when the character draws one.
The element's area is left out of the partition, and no border runs against it.

**Closing the borders.** One rule for every border: how much of it is closed depends on whether enemies or allies meet
there, on the distance to the nearest home (more closed near homes) and on the map's openness. Openings are cut at
seeded places along the arc, with widths and gaps drawn from the character, never closer than the minimum spacing.
Borders end at the map edge or at a junction, so a closed stretch ends only at an opening, the edge or another barrier.
Each piece is bent between those fixed points by low-frequency noise inside a narrow band, and the barrier core is swept
along it, through the first or last vertex row or column at the map edge. Ways are routed last.

**No visible cells.** Equal seeds and costs give a mosaic of similar cells, so step cost varies by noise at about the
size of a region and is cheaper along the tile grain (NW-SE); each region starts with its own cost offset and budget; a
field may grow from several seeds, which gives lobes and side valleys; open stretches leave no trace; neighbouring
pieces differ in material and width; scenery eats into open ground unevenly. A contact sheet on which regions read as
cells fails.

## 2. Character

The seed draws continuous values, each with its range in the data file:

| Value | Shapes |
|---|---|
| openness | closed share of borders, width and frequency of openings, width of open ground |
| wetness | how much of the blocking area is water rather than rock |
| ruggedness | amount and breadth of blocking terrain, bend of borders |
| unevenness | difference in region sizes and home spacing |
| middle | size of a shared middle, down to none |

**Consistency.** The values do not set sizes independently; they divide one budget. Walkable share is chosen inside its
range from openness and ruggedness; what remains is the blocking area, which barriers take first and scenery fills;
wetness splits it between water and rock. Every width is clamped to the technical limits, and spread between teams
limits unevenness. The slow test also runs the extremes of the ranges together.

**Variety.** Character and candidates are drawn before anything is judged. The first 5 of 8 attempts keep the character,
so that a demanding one does not quietly vanish. Reports and contact sheets print it.

## 3. Measures of a plan

All are computed the same way for any players and teams, from walking distances and widths on the plan grid. "Enemy" and
"ally" are the only relations; a measure about allies is empty, and passes, for a player without one.

| Measure | Definition | Rejects when |
|---|---|---|
| Exposure | total width an enemy must be stopped at to keep them out of a home, against an army's front | a home lies in open ground |
| Warning | walking time from the last opening to the home's core | enemies are in the core as soon as they are seen |
| Watch | largest share of the openings between enemies that one spot reaches within the reaction time | one army watches them all |
| Manoeuvre | walking time between openings, against the time from an opening to the nearest home it threatens | no army can profit from switching openings |
| Solitude | walking time to the nearest ally against that to the nearest enemy; whether the way there passes nearer an enemy home than one's own | a player stands alone among enemies |
| Dependence | whether closing any one opening cuts enemies off from each other | one opening decides a map that is not tight |
| Balance | spread of the measures and of home room between teams, not players | one team is clearly worse off |

The tolerances are broad and live in the data file. Among plans that pass, the composer draws uniformly. Variants: a
weighted score picking the best (pulls every map to one shape, needs weights that mean nothing); hard counts per mode
(a case table); **tolerances and a seeded draw**, chosen.

**Scale.** Every size belongs to one class:

| Class | What | With a larger map |
|---|---|---|
| Fixed by play | opening width, home, deposit distances, tile detail, edge noise | unchanged |
| Large elements | rivers, massifs, openings | number follows the plan, length and extent follow the map |
| Widths | river, ridge, open ground on a way | grow by about the square root of `edge / recommendedEdge(players)`, capped |

Extra area goes into more scenes, not larger ones, and calm ground. A middle level between plan and detail (groups of groves with
meadow between them, side valleys, spurs of a ridge) keeps it from becoming an even scatter: its noise wavelength scales
with the region size and its groups are counted per region. A larger map plays slower, so size may be chosen, preset
from the player count. Outside the recommended range the editor warns and generates within 128..256. When
`edge^2 / players` is under about 3,000, the page says before the run that the map is too small.

## 4. Movement space

Variants: M1 ways stamped into rock as variable-width fields (little is left open, larger maps get ever more rock); M2
zone growth with borders as barriers (natural, little control of corridors); M3 noisy Voronoi (cell-shaped). **M2 for
the regions, M1 for the ways.**

- A way's stamp is a **protected minimum width**: nothing blocking is written inside it.
- Scenery (rising ground, rock, water) fills open ground outside the stamps up to the blocking budget.
- The same scenery narrows the ground towards homes, and a way bends before entering one.

## 5. Barriers

Variants: **B1** rivers and ridges along the borders of the plan; B2 noise fills the rest (rivers come from nowhere); B3
blobs grown from seeds (gaps between blobs leak). **B1**; B3 later for lakes.

The composer chooses path, width and material and rasterises the band; the component makes the cross-section, bank, bed,
heights and ragged edge from the distance to the mask's edge. The material follows from relief, grain, wetness and the
enabled components: a stretch across the grain becomes a river, not a jagged ridge. The ridge cannot be switched off.

- **River**: reads as one when it enters at a map edge or a ridge, bends at a scale of tens of tiles, narrows at its
  openings and does not break into ponds. Water lies at any height; the shore steps down.
- **River crossings**: stone bridges are the rule, a causeway of bare land a marginal exception (at most about one
  crossing in twenty). A bridge runs along a row or a column, 5-6 walkable tiles wide, parapets included, over at most
  11 water vertices. Where none fits on the planned border, the generator looks along the same river on borders with the
  same relation, then draws the river in square to the axis near the crossing, easing back to its own banks, and only
  then lays a causeway. A bridge is saved tile looks over corner kinds, with the tiles' own walk and road flags; water
  is sunk only near it, so that the faces show; north-south bridges have both faces, west-east ones a south face with
  piers by length and a slightly higher south side. Paving runs 1-4 tiles past each end, then a worn track.
- **Ridge**: reads as one when its height rises to a crest line and its width varies by at least a third. Within mine
  reach of a home it is Stone kind without a deposit, because a south foot of IronMount or GoldMount offers a mine with
  no ore. Farther out it is barren mountain with uneven south edges.
- **Width.** A diagonal step is refused only by an object. A tile with two water corners is closed, one with two rock
  corners beside grass stays open: N vertices of water close about N+1 tiles, N of rock N-1. So the core of a barrier is
  a disc at least 3 vertices across swept along a connected path, noise only adds to it, and every width of a way is
  given in walkable tiles measured on `PassabilityCache` and converted per material when rasterising.
- Only water, barren rock and steep faces close a line. Deposits are mined away and trees are cut.

**Components.** One interface, taking an area, a seed and the terrain below, never the plan:

```cpp
void fill(const VertexMask& area, const VertexMask& keepOpen, Climate climate, std::uint64_t seed,
          const TerrainBelow& below, Content& out) const;
```

`VertexMask` is 0-255 per vertex and each component says what `area` means: barrier, 192 and above closed, below 64
untouched, edge noise between; grove, density; ground, strength. `keepOpen` is absolute, one vertex wider than the way it
protects, and empty for a hand mask. `Content` is a plain `mapgen` struct of arrays. A hand-painted wood or river then
works from a mask and a seed alone.

**Soft field (metaballs)** makes the masks of barriers, ways, lakes and groves: each point or segment adds an integer
falloff and one threshold gives a smooth outline. Parts of one element add (saturating); different elements combine by
maximum, so two ways do not merge into an unplanned one. Mine feet and home cores are precise stamps.

## 6. Homes and deposits

After pass 4, nothing changes heights in a home or writes anything blocking there. Barriers stay outside it.

- **Region**: enough tiles to build a town, massifs included, within a short walk of the start location.
- **Start location**: on a flat core of plain soil with room for a storehouse, school and inn; reachable soil for fields.
- **Deposits**, all inside the region: stone nearest, then coal and gold, iron farthest. A recipe is stamped; blobs
  searched for sites afterwards rarely yield mine sites.
- **Mine massif**: a south side that is a straight horizontal foot facing walkable ground, long enough for several mines
  to stand together with a gap; the first mountain row under the mine's slope limit; free rows in front, joined to the
  core. Ore lies in the middle of the mine's reach. The massif joins a neighbouring ridge when one is near. A site is
  what `checkHousePlan` accepts.
- **Coal** flat on dirt; **stone** as an outcrop on grass or dirt; a grove of grown trees near the start as first timber.
- A little scenery ore lies in ridges away from homes.

## 7. Ground, groves and acceptance

**Ground** (temperate only, the components take a climate argument): grass, grass-dirt and dirt by broad noise; coast
sand along parts of the water; dirt round coal and worn at openings; noisy boundaries, tiny patches absorbed. **Groves**:
mostly single trees and small groves, larger woods against ridges; species by corner kinds; none on ways, in openings,
in home cores or in the first column and row. A tree that splits a walk area is removed, because the woodcutter's
stricter placement rule does not prove that no path is closed.

**Acceptance** checks the conditions of play from the start locations, without any house or unit on the map:

1. All start locations lie in one walk area, trees included.
2. With every opening closed, the walk areas are those the plan predicts: no leak.
3. Per player: legal places for a storehouse, school and inn, buildable area and soil, every deposit in its quota, mine
   sites per metal that stand together with the ore in reach, first timber.
4. `validateMap` passes and `checkMap` reports nothing but players who own nothing.

Variants: repair until it passes (may never converge); reject and take the next candidate (wastes work on small faults);
**a bounded ladder of both**, chosen:

- A map is rejected early on a bare `sim::PassabilityCache` and `mineSiteOfTile`. The `DisplayWorld` (about 0.3 s at
  256, scaled from the editor's measure) is built once, for the map that is returned.
- At most 8 maps are built. Each gets one repair round (thicken a leak, widen a choked way, remove a tree) and one
  re-check, then the next candidate or attempt follows.
- When none passes, the map with the fewest failed conditions is loaded, marked as not accepted, with them listed.
- When no plan passes the measures, nothing is loaded and the page says why.

## 8. The generated map in the editor

The result has start locations and no houses or units. The author places the storehouse, its wares and the people with
the editor's tools; the game adds nothing. The start core guarantees that a storehouse fits.

| Until the author does | Today | With this design |
|---|---|---|
| Map check | a warning "owns nothing" for every player; not an error, so the map saves | kept; its text says what to do: place a storehouse and people at this start |
| Reach in the map check | counts houses and units only, so says nothing | unchanged; the generator's acceptance has its own |
| Try-out | reveals the whole map to a player who owns nothing; nothing to command and no goals | unchanged, useful for looking at the terrain; the page says so after a run |
| Editor minimap | a player who owns nothing has no marker | a marker at the start location |

## 9. The module

`src/mapgen`, DEPS `core data sim content mapdoc`; used by `game` and `tools/mapgen`. No GL, UI or platform. The ADR
adds it to [overview.md](../architecture/overview.md). Plan and components fill plain `mapgen` structs; one file converts
them to `mapdoc`. A mask layer is run by `game`, because `mapdoc` must not know `mapgen`.

```cpp
GenerateResult generate(const GeneratorSettings&, const GeneratorRules&);  // settings include the seeds
// GenerateResult: optional map (slots, players, start locations), accepted flag, report (measures, failures)
```

- **Pure function** of settings, rules and numbers. No global state.
- **Integers and `Fixed`** only, so that "same seed, same map" holds across builds. No result depends on hashed order.
- **Random keys**: `RngDomain::MapGen`, salt = pass, subject = element, nonce = `attempt * 256 + candidate`. Settings
  hold a seed per pass, derived from the main one; the winning attempt and candidate are stored with them, so one pass can
  be rebuilt alone. The value noise moves from `sim` to `core`.
- **Time**: target under 2 s at 256 (proposed, not measured). When the headless report shows a run at 256 over 200 ms,
  it moves to a `std::jthread` worker: the document takes no edits meanwhile, the result is applied on the UI thread as
  one step, and leaving the editor drops it.
- **Headless**: `tools/mapgen --seed a..b --players n --teams t --size s --out <dir>` writes `.krmap`, a report, a plan
  picture and a terrain picture per seed (one colour per kind and deposit, height shading, start locations marked,
  `stb_image_write`), and contact sheets of 20 over several player counts and sizes. This is how quality is judged and
  numbers are tuned. Beside each picture: seed, players, teams, size, the character values, the measures of section 3 per
  team, walkable, buildable and water share, openings and their widths, and failed conditions. All measures start at the
  start locations. The measures of `tools/map_stats` move under `src/`.

- **Blind comparison** with hand-made maps judges the look before the owner does. Pictures of both, taken in the game in the
  same way and size, are mixed and numbered; an agent that does not know their origin says which are generated and what
  gives them away, and those tells are the next fixes. It runs on whole maps and on single elements (mountains, rivers,
  ponds, waterfalls, coal, woods), against the pattern book in `screenshots/inspiration/` (kept out of git).

## 10. In the editor

**A "Generator" sub-tab of the Terrain tab**: the fourth, at x 120, after Painting, Height and Objects, in a row that
holds five. It is a page, not a brush: with it open, a click on the map selects. It takes the place of the tab foreseen
in [editor.md](editor.md) and [editor-panel.md](editor-panel.md). Icon: an existing GUI sprite (`TODO`: pick).

**Page** (title "Generator"): players 2-12; teams (free for all, 2, 3, 4); map size, preset from the player count; seed,
editable, a new one on each press unless pinned; button "Generuj"; below, the result and warnings.

**A run on an existing map.** Until layers exist it replaces the map as one undo step, after a confirmation
(`replaceMap`, on the before and after mechanism of resize). It recomputes teams on do, undo and redo, puts the camera on
the first start and keeps title, author and description. With generated layers the run goes through
`replaceGenerated`, and [editor-layers.md](editor-layers.md#generator-interface) settles what it keeps.

## Walkthrough

| Case | What the same rules give |
|---|---|
| 1v1 | two homes, two fields, one enemy border: closed stretches with openings no closer than the spacing; Watch drops a single mouth; ally measures are empty |
| 2v2 | allies' homes border one field, their own border mostly open; the enemy border is longer, so it holds more openings |
| 4v4 | a long enemy border; its openings follow its length and openness; Solitude drops a home cut off behind a teammate; size keeps homes apart |
| Free for all | every player is a team: each border is an enemy border, a middle may appear; Balance compares players, ally measures are empty |

## Tests

- Same settings give byte-identical map files.
- Closing: barriers straight, along both diagonals and at 1:2, in water and in IronMount, with a flood on both sides; the
  clear width of an opening.
- Mine feet are accepted by `checkHousePlan`.
- The conditions of play over a few seeds and team splits in the quick suite; hundreds over player counts, sizes and
  character extremes under `[slow]`, which reports how often each measure rejects and attempts run out.

## Numbers

Technical sizes, tolerances and character ranges are in `assets_src/mapgen/generator.json`. All are starting values to
tune on picture sheets; **M** is measured on hand-made maps or fixed by the game's code.

| Quantity | Value |
|---|---|
| Recommended edge; range; width growth cap | `200 * sqrt(n / 8)` (hand-made 8-player maps are 190; homes with all their deposits need more ground), 128..256; 0.85-1.25, from 1.0 above 8 players; 1.3 |
| Walkable / buildable / water / trees | about 75 / 65 / 7 / 1.5 % (M) |
| Home region; walking cost; core radius; field soil | 2000 tiles; 28; 8; 500 tiles |
| Buildable in the home region; home spacing | 1300; at least 50 |
| Deposit walk: stone, coal, gold, iron | 10, 15, 15, 20, each +/- 4 (measured 9, 13, 16, 20) |
| Deposit tiles per player: stone, coal, iron, gold | 86, 370, 77, 82 (M; coal for one use per gold ore and two per iron ore, with a small reserve; a coal field holds what so many tiles hold in a mix of stages, fades out by at most one stage between tiles sharing a side, and spreads over more where it thins out) |
| Relief: noise of 13 / 4 / 1 vertices; least strength on dry ground; rise at the rock's foot; step between neighbours | 30, 30, 18; 100; 0; at most 16 (open ground steps median/p90 3/11, hand-made 4/11) |
| Earth at ore mountains | every outline touching iron or gold is dirt; apron 0..5 vertices wide, wandering and vanishing in places, none within 12 of a start |
| Mine sites per metal standing together; foot iron, gold | 3; 11, 8 (M: footprints) |
| River, ridge, barrier core | 3-6; 6+; at least 3 vertices |
| Opening width, walkable tiles; minimum spacing; bend band | 4-8; 25; 8 |
| Candidates; maps built; attempts keeping the character | 12; 8; 5 |

## Risks

- Maps look alike, regions show as cells, or large maps turn into scatter: judged on contact sheets.
- Measures too loose let bad maps through, too strict exhaust the attempts: the report shows both.
- Stamped mine massifs look like stamps; barrier rock and shores may show the known tiling of painted terrain.
- The cost of writing and composing a 256x256 map is not measured.

## Slices

Each leaves `main` green; sizes are lines read / written.

| # | Slice | Read / write |
|---|---|---|
| 1 | Module, plan, layout, partition, relief, plain river and ridge with openings, deposits with legal mine feet, start locations, plain ground, some trees, cheap check with at most 8 maps; headless tool with pictures and report | 1300 / 1500 |
| 2 | Button: `replaceMap`, confirmation, sub-tab, result text, map check text, minimap marker; the first playable prototype once the author places storehouses | 800 / 500 |
| 3 | Contact sheets, moved measures, full acceptance and repairs | 800 / 600 |
| 4 | Character values and the measures of section 3 | 400 / 500 |
| 5 | Ways: protected widths, narrowing towards homes, scenery budget, middle-level groups, scale classes | 500 / 500 |
| 6 | `fill` interface; river and ridge that hold up on a sheet | 600 / 700 |
| 7 | Homes that look grown (massifs from ridges), ground and groves | 700 / 600 |
| 8 | Output to generated layers, together with the layers note's slice for `replaceGenerated` | 600 / 300 |

Slices 1 and 2 follow each other at once and neither waits for the layers. If slice 1 grows past its size, trees and
relief variation are cut, not the plan or the pictures. The worker thread joins the slice in which the time passes the
limit.

## Left for later

- Building templates that the author places at a start, a feature of the editor of its own.
- Roads, waterfalls, ruins, lakes, fords, swamps, scarps; snow and desert climates.
- Rebuilding single passes, and a list of passes on the generator's page. The mask of a pass is drawn only while that
  pass is selected there, so the overlays panel needs no switch for it.
- Mask layers by hand: a painted mask and a seed run through `fill`.
- Components offering to fill a role with a weight, once there is a third barrier component.
- The player's settings ([list](editor-generator.md#players-settings)), with the mirrored or rotated plan of symmetric
  balance.
