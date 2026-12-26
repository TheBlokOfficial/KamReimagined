# Generator: the river
Technical half of the design, draft of 2026-12-26. The look belongs to the study of hand-made maps in
`docs/recon/generator-recon/rivers.md`; numbers here are placeholders. The river sets the players' borders, so it comes
before grove and mountains ([direction.md](../direction.md)).

**What the river is.** In the map it is nothing new: water vertex kinds, heights, and land where one crosses, written
through the stroke. In the generator it is one element, `river`, with two moments: the *course* before the meadow, the
*painting* after it. The game and network see the same flat map as today.

**Variants.**

| Variant | For | Against |
|---|---|---|
| A. One element in two moments; course handed on as reserved ground and crossings | follows [the structure](generator-structure.md); formats unchanged | one new field of `ElementInput` |
| B. A river layer in the map document | could be hidden or redrawn alone | game gains nothing; water is a ground kind, with no channel to keep like the mountain's `cover`; mountains have channels inside every layer, not a layer of their own ([editor-layers.md](editor-layers.md)) |
| C. A border plan first, read by river, mountains and roads | one place shapes the whole map | designed for two elements that do not exist |

**Recommendation: A**, with C's useful part, borders, as a small function; runner-up C. Deciding: others need only borders
and taken ground. When the generator writes [ADR-0060](../decisions/0060-editor-layers.md) slots, these writes go to `water`.

**Where it lives.** `src/mapgen/src/river.hpp/.cpp`: `planRiver(in)` returns `Reserved{taken, crossings}` and the course
points; `layRiver(in, plan, stroke)` paints them. `generate()` calls plan, meadow, river, start place, later mountains and
groves. `ElementInput` gains `const Reserved&`; later elements read the mask and the crossings, never the course. This is
the field the structure foresaw for an element that needs to know another beforehand. Recomputing inside each reader, as
the grove draft does for rock, would need the river's random stream inside the meadow.

**Borders without a river.** `borders(size, starts, price)`: every start floods the map by cheapest way over a noisy price
(as `spreadCalm` without a quota); where two floods meet is their border. It depends on starts and seed alone, so a map
without a river, and mountains later, read the same lines.

**Finding the course.**

| Method | Fit | Arithmetic |
|---|---|---|
| Noisy shortest path on the vertex grid, edge to edge along the border | keeps clear of starts by price, never crosses itself; alone it wanders little and shows grid directions | `+ *`, ties by index |
| The Voronoi (flood) border with midpoint displacement | exactly between players; jagged, and large offsets can self-cross or come near a start | `+ - * / sqrt` |
| Meander curve (sine-generated or Kinoshita) on a baseline | the best bends; ignores borders and starts | needs `sin`; replace by stepwise rotation renormalised with `sqrt` |

**Recommendation:** shortest path, priced to hug the border, then smoothed and pushed sideways by smooth noise for the
bends; runner-up displacement of the flood border. `smoothNoise` moves out of `meadow.cpp` to be shared.

**Calm ground.** The plan's `taken` (bed, banks, the band where heights are lowered, crossings and approaches) goes to
`spreadCalm` as `blocked`, so shares flow round and stay equal, and the river never changes a calm height. The trap: one
walled-in share cuts **every** share to its size (`calm_ground.cpp:68-77`), and starts are taken even on blocked tiles. So
the path keeps a clearance from each start (about 24 tiles; a 1200-tile disc has radius 20), and `generate()` checks every
share is full, else replans with fewer bends, then drops that stretch. Twelve players on a small chosen size are the tight
case: at edge 128 neighbours stand about 29 apart (`generate.cpp:21-36`), 46 at the smallest edge that gives each player
room (205). Room beyond calm ground may differ between banks; report it.

**Starts.** They are the same for every seed: evenly round a square at `size / 6`. Two players are always in opposite
corners, so their border is always the other diagonal, the worst case for a crossing (a bridge stands only along a row or
column, [bridges.md](../recon/generator-recon/bridges.md)). Slice 1 lives with it. Slice 2 should slide the ring by a
seeded offset (about 10 lines; team mates stay neighbours).

**Water and walking** (from `src/sim/src/passability.cpp:25-64` and `terrain_kinds.json`). A tile with two water corners
is closed, so a river bars walking with no extra flag. But a water line one vertex wide **on a diagonal leaks**: the
tiles beside it have three land corners, and a diagonal step looks only at objects (`walk_connect.hpp:21-31`). Derived,
not run. So the bed is at least two vertices across everywhere. Banks take no road or house. The sim has no notion of
ford or bridge: both are walkable ground. Fish are shoal units (`mapdoc::placeAnimal`) on tiles with mostly water.

**Crossings.**

| Form | Made of | Today |
|---|---|---|
| Earth causeway | land vertices across the flow, raised deck, steep faces | writable; walkable, takes roads |
| Ford | sand with single water vertices never adjacent | writable; no road (`noRoadCorner`); look unverified |
| Stone bridge | tile pictures (`tileBase`, saved look) and heights | **not writable**: the generator's flat document has no look table (`document.cpp:158,671-685`) and the editor has no bridge tool |

Slice 1 uses the causeway. A bridge later needs one `mapdoc` writer that creates the look table and stamps pictures after
all kinds (`setKind` clears them); the map format already holds them. Places: the plan picks stretches where the flow is
near a row or column and clear of starts and junctions.

**Connection.** The map check reports a player only when they reach **nobody** (`validate.cpp:147-190`), so a 2v2 cut in
half passes. After painting, `generate()` builds the display world and demands that all storehouse entrances share one
walk area (`walkConnectAt`). Repair: a causeway at the shortest straight water span between two areas, until one; else fail.

**Changes.** New `river.cpp/.hpp` and a noise header; `element.hpp`, `generate.cpp` (`Element::River = 3`, order, check),
`meadow.cpp` (passes `blocked`); section `river` in the numbers files; `CMakeLists.txt`, `tools/mapgen`, the mapgen page,
tests. Unchanged: `calm_ground`, `start_place`, `mapdoc` (until bridges), sim and formats. The grove's mask adds `taken`.

**Editor brush.** Possible later: keep the painter as `paintRiver(stroke, points with width, crossings)`, free of
`ElementInput`, and move it to `mapdoc` when a brush with a drawn line is asked for.

**Critical tests.** Equal settings give equal maps (exists). With 2, 8 and 12 players, several seeds and team counts, all
storehouses share one walk area. Without its crossings painted the river separates the sides (catches diagonal leaks).
Every player has the full calm count, and calm tiles still pass the house rule.

**What would prove it wrong.**
- Mountains or groves need more of the river than `taken` and crossings (flow direction, bank side).
- Lit pictures show a ribbon ruled down the middle between starts, the same on every seed.
- On the meadow's relief the lowered river reads as a trench, so the course has to follow low ground (then the meadow's
  swells must be known to the plan).
- With 8-12 players the clearance regularly drops the river, or the owner wants to redraw it as one thing (then B).

**Slices** (lines read / written, estimates).

| # | Result | R / W |
|---|---|---|
| 1 | Two players: plan, reserved field, thin river (3 vertices) with lowered banks, one causeway, connection check, tests | 900 / 400 |
| 2 | `borders` for any count, choice of borders, several crossings, repair, start offset | 700 / 350 |
| 3 | Look from the study: width, banks, bed, water turned along the flow, causeway shape | 900 / 350 |
| 4 | Stone bridge: picture writer in `mapdoc`, stamp, test of save and walking | 1000 / 300 |
| 5 | Fish shoals | 300 / 80 |

**Open for the owner.**
- **Between whom does a river run?** Recommendation: between enemies; free for all: between some neighbours, not all.
- **How many crossings between two enemy neighbours?** Recommendation: two, so one blocked crossing is no stalemate.
- **First crossing: earth causeway or stone bridge?** Recommendation: causeway first, bridge as slice 4.
- **May start places differ from seed to seed?** Recommendation: yes, from slice 2.
- **How often has a map a river?** Recommendation: most maps, not all.
