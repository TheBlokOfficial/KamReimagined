# Generator: the river

Design of 2026-12-26, not yet run in the game. Marks: **[O]** owner decision ([direction.md](../direction.md),
[strategy.md](strategy.md); river scarps: 2026-12-26), **[E]** evidence (hand maps, code, picture samples), **[A]** my
assumption. Unmarked text is the design. Before code: the owner's yes to the samples.

## What it has to do

- **[O]** Starts come first; a freely winding river then runs through the gaps between them.
- **[O]** The river is continuous and good looking, usually divides enemies, and is crossed over green shallows. Crossings
  are counted per border, fairly many. In a free-for-all it may shield only some players.
- **[O]** Shapes: across the map, ending in a lake, forked, two separate rivers. No river only together with mountains.
  The design holds all four; code begins with the first two.
- **[O]** The river is a separate, replaceable component: rebuilding it does not rebuild the rest of the generator.
- **[O]** Only start resources and building room are about equal; ground per player or bank need not be.
- **[O]** A river scarp is part of the river, or of the height difference between the ground and the river.

## The seam

The river is one instance of "something that claims ground between the seats". The generator knows nothing more of it.

| Direction | What | Notes |
|---|---|---|
| in | map edge; seats (tiles) with a team each, 0 = no team; room each seat needs, in tiles; its random key; its numbers | room is the meadow's calm size |
| out: `closed` | per tile: nothing may be planted, built or repainted here | water, the shore tiles touching it, crossings and their approaches, scarp rock |
| out: `uneven` | per tile: not gentle ground; includes `closed` | the whole valley and the raised ground behind scarps |
| out: lay | a function that writes the map, given the stroke | it holds the plan privately |

```
Border planRiver(const ElementInput&, failures);   // Border = { closed, uneven, lay(in, stroke) }
```

Two phases are forced: calm ground is spread before the relief is written and must already avoid the valley, while the
valley is cut into the finished relief **[E]** (`meadow.cpp`, `generate.cpp`). So: `starts → plan river → meadow → lay
river → start place → grove`. `ElementInput` gains `teams`, `seatRoom`, `closed`, `uneven` (empty when nothing claims).

| Reader | Change, made once |
|---|---|
| meadow | `meadowCalm` passes `uneven` to `spreadCalm` as `blocked` (the parameter exists) |
| grove | a tree and a repainted floor vertex need tiles outside `closed`; without this the floor repaints a crossing's grass specks and shuts it |
| start place | none: water refuses houses and units by itself |
| rock, later | keeps off `closed`. It gets nothing else until its own design asks **[A]** |
| `generate()` | plans before the meadow, lays after it; checks that all storehouse entrances share one walk area (the map check only asks that each player reaches another **[E]** `validate.cpp:147-190`) |

### Starts

Starts know no river. They get properties any border can use, in their own file:

- the ring of today at `size / 6`, turned by the seed, each seat pushed about 4 % of the side **[A]**;
- spacing 1 between allies and 2 between teams; without teams, two seeded gaps about opposite weigh 2 and the rest 1;
- the ring is turned again (up to 16 turns) until every seat's nearest enemy is, in a straight line, at least 1.2 times as
  far as its nearest ally; failing that, the best turn is kept.

Spacing is 2 and not 1.5 because round a square the corners eat a 1.5 gap: in 28-49 % of team maps somebody's nearest
start was then an enemy **[E]** (scripts). Equal teams, 2v1 and 3v2 come from today's settings; 5v1 needs a team per
player in them.

### Three changes, walked through

River files are `src/river/*`, its header, and the `river` section of `generator.json`. Its numbers are declared and
parsed there; `numbers.cpp` only hands the section over. The scarp tool (below) is a shared file beside them, not theirs.

| Change | Files touched | Outside the river |
|---|---|---|
| A wholly different way of making the course | course file in `src/river/`, the `river` section | none. Limit: the plan runs before the meadow, so a course that follows the relief would break the seam |
| Adding forks (or a second river) | shape, course and crossing files, the section (weights), river tests | none, if the seats already have enough usable gaps |
| Leaving the river out | `without: river`: no file | none. Deleting the code also removes one line each in `generate.cpp`, `CMakeLists.txt`, `numbers.cpp`, `numbers.hpp`, `generate.hpp` (names) |

Couplings that stay:

- **Height.** The river rewrites the meadow's heights in its valley and reads them to blend. It relies on the meadow
  having run; without the meadow it cuts into flat ground.
- **Picture tiles.** Shallows open only through a saved tile base, which is lost when a corner's kind changes **[E]**
  (`document.cpp:150-201`). Whoever lays later must honour `closed`; the editor's brush does not (a trap to note).
- **Others.** The walk check is generic but judges the river: it refuses a map and never asks for another. Starts that
  crowd together make the river fall back. The scarp tool stays when the river is deleted.

## The river inside

**Joints and stretches.** A joint is a point with an end kind: map edge, lake, or fork. A stretch runs between two joints
and is a list of course points with widths. Shallows, relief and shores work on stretches and do not know the shape.

| Shape | Joints | Stretches | Usable gaps needed | Slice |
|---|---|---|---|---|
| across | edge, edge | 1 | 2 | 1 |
| lake | edge, lake | 1 | 1 | 1 |
| forked | three ends and one fork | 3 | 3 | 2 |
| two rivers | two of the above, not forked | 2 | 4, and map edge about 200+ **[A]** | 2 |

A gap is two seats that are neighbours round the centre; it is usable if they are at least 60 tiles apart **[A]**. Water
stays at least 22 tiles from every seat **[E]** (scripts: every case tried found such seats within 16 turns).

**Choosing the shape.** Only a shape that fits the seats is picked; none is forced and then failed. A weighted draw from
the seed over the shapes the gaps and size allow; if no course is found for the drawn one, it leaves the draw and the
rest are drawn again. Weights are data: in slice 1 across 55, lake 45; with all four about 40 / 30 / 20 / 10 **[A]**, so
the real mix differs by setting. Of long hand rivers only one in five runs edge to edge **[E]**.

Seeds of 50 with no course, seats on the ring, 26 tiles from seat to centre line and no ally cut off required, a fork or
second river retrying the first river up to 4 times **[E]** (samples):

| Setting (map side) | across | lake | fork | two | across parts some seats |
|---|---|---|---|---|---|
| 1v1 (128) | 0 | 0 | 0 | 0 | 43 of 50 |
| 2v2 (141) | 0 | 0 | 0 | 21 | 46 of 50 |
| 3v1 (141) | 0 | 0 | 0 | 16 | 43 of 50 |
| 4v4 (200) | 0 | 0 | 0 | 27 | 46 of 50 |
| 2v2v2 (173) | 0 | 0 | 0 | 5 | 49 of 50 |
| free-for-all 5 (158) | 0 | 0 | 0 | 0 | 50 of 50 |
| free-for-all 8 (200) | 1 | 0 | 0 | 13 | 48 of 49 |
| free-for-all 12 (245) | 30 | 1 | 11 | 22 | 8 of 20 |

**Which gaps carry water.** Gaps between neighbouring seats, then a free course: water that follows the lines farthest
from every seat would read as a ruled border **[A]**. It assumes seats surround the middle. Age of Empires II likewise
places players first **[E]** ([RMS reference](https://docs.racket-lang.org/aoe2-rms/sections.html)).
Gaps between teams come first, then wide ones; an ally gap only when a shape needs more. Whether the river is to part
teams is settled with the gaps, before the course search, and a course that does not do it is rejected: otherwise easy
corner cuts win **[E]** (samples). The entry is a seeded point of the map edge within the gap's sector, not its middle; a
lake lies 40-75 % of the way towards another gap, radius 8-14 **[A]**.

**Sameness that is left.** Across 1v1 maps (a band through the middle) and 4v4 maps (one divider) still looked alike
**[E]** (samples): two teams on a ring have two team boundaries. The river can vary the shape, entry points, side and
depth of the bow, lake place and size, width, crossings and, from slice 2, scarps. The seat ring, the bare meadow and the
single water look need other elements: seat layouts, woods, mountains.

**Course.** From end to end as a run of bends, each with its own length (about 15-70) and swing, mostly alternating, one
in four a calm stretch **[A]**: no repeating phase, so no regular wave. The heading never turns more than about 80 degrees
from the line between the ends, so a stretch cannot cross itself. The middle bows to a seeded side by at least 0.15 of
the map side where seats allow. No ground per bank is aimed at, so the river need not pass the centre. An offset along a
straight chord gave long straight runs and 45-degree stairs; a swinging heading looked better **[E]** (samples).

**Width.** Base 7, varying about 4-12, narrower at crossings; never under 2 vertices (a diagonal line of water leaks).
The owner's models are wide rivers; the hand median is 5 **[E]**.

**Valley.** The river owns the relief up to 11 tiles from the water (farther behind a scarp). In original height units
(33 are one tile on screen), on a meadow near 36: water uneven, which its shimmer needs, about 16 falling to 8 along the
course; bank 11 / 20 / 24 / 25 above it at 1-4 tiles, blended into the meadow from 3.5 to 11.5. A drop of 16 showed no
valley; this one is still shallower to the eye than hand maps **[E]** (samples).

**Shores and water.** Each bank ragged on its own by about a vertex, with bays; deep water with green patches; a few
grass islands and dirt patches. A clean-up removes land-water diagonals and tiles of three kinds. No sand beach **[E]**.

### Scarps

The river decides where a bank is high; where the ground lies well above the water (about 40 units **[A]**), a rock scarp
stands instead of the gentle slope. A bare meadow is not that high, so the river raises the land behind such a stretch.

**The tool.** A small shared routine lays a rock step along a line, given the line and its high side. It knows nothing of
rivers, so scarps on dry land can use it later. A scarp is a narrow band of ordinary mountain rock where the ground steps
between levels and **the high side stays high**; rock with ground falling behind it is a mountain **[E]**.

| On hand-made rivers ([study](../recon/generator-recon/river-banks.md)) **[E]**, medians (middle half) | Value |
|---|---|
| Length of a stretch | 12 (8-21) vertices |
| Width of the rock | 4 (3-5) vertices |
| Drop, foot to top | 61 (49-72) units |
| Ground behind, above the foot | 46 at 2-4 tiles past the rock, 35 at 8, 24 at 14 |
| Rivers with a scarp | 38 %, on very roughly 5 % of the bank length (low certainty) |

At the water the rock touches it in three of four, on the game's own cliff tiles **[E]**. The river uses stretches of 8-20 with 3-5 rock vertices from the bank landward, one rock kind each (grey gold mount or
yellow-brown iron mount, the commonest, without ore **[A]**), fading out over about 4 at an open end **[E]**. Either bank,
south-facing preferred (42 % face south, 28 % north) **[E]**. About two rivers in five get one to three stretches
**[A]**. They are chosen in the plan, after the crossings:

- off crossings, shallows and their approaches;
- rock and raised ground farther from every seat than `seatRoom`, so the starts' calm ground is untouched;
- rock cannot be walked, so everything reachable without the scarp stays reachable.

**Crossings: green shallows.** A band straight across the whole width, plus the shortest way over, turns to green water
with grass specks until every tile has one to three grass corners, no deep water and no diagonal pair; then each tile
gets a walkable tile base through `Stroke::setTile`, after the last `setKind` near it. Picking tiles by distance along
the course left deep water at bends. No look table or `mapdoc` change is needed **[E]** (samples: every crossing joined,
banks parted without the bases). Outline: 6-14 tiles along the river, each edge drawn on its own, with humps of grass
that never join the banks. `closed` also takes about 6 tiles of approach on both banks **[A]**.

Count per stretch, which is the border of a river until something defines borders **[A]**: `max(2, round(length / 28))`,
one under 40 tiles, evenly spread with jitter, at least 10 closed tiles between two, none within 8 of a joint. Hand rivers
with two or more crossings space them about 26 apart; over all rivers it is one per 95 tiles **[E]**. Ours is denser
because of the fog.

**When a shape does not fit.** A plan must keep the 22 tiles, leave all seats joined through shallows, and leave each
piece of gentle ground at least 1.3 times the room of the seats on it **[A]**. That no seat is cut off is checked by
flooding the land, not inferred from the geometry: a leak at the map edge can pass every course **[E]** (samples). Per
shape: other courses (about 12), other gaps, then the draw over the other shapes, the last resort being a short lake.
Only if all fail is a failure reported, which refuses the map, because a riverless map without mountains is not allowed.
That should not be reachable.

## Look requirements

Each is judged in a close picture beside the rivers of Across the Desert and Golden Cliffs **[O]** (the models).

| In the picture | Fails when |
|---|---|
| Course and shores wander | a straight run longer than about 5 tiles **[A]**, or a right angle |
| The lake is irregular and clearly a lake | a boxy outline, straight edges, or so small it reads as a bent river end |
| Shallows and green patches have irregular outlines | a rectangle or a ruled edge |
| Reeds (slice 4) stand in uneven clumps and rings (objects 60-62) | rows or square blocks |
| Banks really drop to the water, in layers | the water looks level with the meadow |
| Every tile of a crossing is walkable by its tile base (shown with the walk overlay) | one tile is not, or deep water or a land bridge crosses the band |

## Determinism

The mapgen rule: `double` with `+ - * /` and `sqrt` only, so the heading is a unit vector turned by adding a share of its
perpendicular and normalising, never `sin` or `atan`. Draws are taken one statement at a time. River and starts each have
their own `Element` number; each part (shape, ends, course, width, shores, crossings) its own salt, and an attempt its
number in the subject. Gap scores tie by seat number. The plan reads no hashed container.

## Slices

| # | Visible in the game | Contents |
|---|---|---|
| 1 | Seeded starts and a river, across or into a lake, with gentle banks and shallows | starts, the seam, joints and stretches, two shapes, fallback, walk check, tests |
| 2 | Scarps along stretches of the river | the shared tool, high banks in the river |
| 3 | Forks and two rivers | the two shapes and their weights |
| 4 | The river looks like a hand map's | reeds, pebbles, water turned along the flow, crossing outline |

Rock and woods at the bank are what the samples miss most **[E]**; much of the richness of the best close views was
copied from hand-made maps, not generated. Stone bridges come later and need the tile looks written **[E]**.

**Critical tests** (slice 1, on top of those that exist): equal settings give an equal map; for 2, 3, 5 and 12 players,
teams and none, several seeds and both shapes, all entrances share one walk area after save and load; with the tile bases
removed, an across river parts the banks (catches diagonal leaks and lost bases); every share of calm ground is full
size with the river; `[slow]`, many seeds and settings give no river failure.

## What would prove this wrong

- With scarps and woods, maps of one setting still look like one map turned round, or a close view loses clearly to
  Golden Cliffs: then the seat ring or the course needs another idea, such as scenes cut from hand maps.
- The valley reads as a trench across the meadow, or the course must follow low ground: the seam's order is then wrong.
- The fallback to a lake or shrunken calm ground happens often: the clearances or the ring do not leave room.
- In play, every crossing is held and the match stalls, or enemies still walk in unseen.
- Raised ground behind scarps often leaves too little room, or rock or dry scarps need more than `closed`, `uneven` and
  the seats: then the seam needs a second, named output.

## Open for the owner

- **Does the river go into code on a bare meadow, or be judged only with scarps?** Recommendation: code slice 1, judge
  again after slice 2.
- **May an arm or a second river part allies?** Recommendation: yes, with the usual crossings.
- **Without teams, two gaps are wider, so other neighbours sit a little closer. Acceptable?** Recommendation: yes.
- **One team (all players against nobody)?** Recommendation: leave it out until play against computer players needs it.
