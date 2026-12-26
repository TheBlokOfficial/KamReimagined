# Generator: the river

Design of 2026-12-26, not yet run in the game. Marks: **[O]** owner decision ([direction.md](../direction.md),
[strategy.md](strategy.md)), **[E]** evidence (hand maps, code, picture samples), **[A]** my assumption. Unmarked text is
the design. Before code: the owner's yes to the samples.

## What it has to do

- **[O]** Starts come first; a freely winding river then runs through the gaps between them.
- **[O]** The river is continuous and good looking, usually divides enemies, and is crossed over green shallows. Crossings
  are counted per border, fairly many. In a free-for-all it may shield only some players.
- **[O]** Shapes: across the map, ending in a lake, forked, two separate rivers. No river only together with mountains.
  The design holds all four; code begins with the first two.
- **[O]** The river is a separate, replaceable component: rebuilding it does not rebuild the rest of the generator.
- **[O]** Only start resources and building room are about equal; ground per player or bank need not be.

## The seam

The river is one instance of "something that claims ground between the seats". The generator knows nothing more of it.

| Direction | What | Notes |
|---|---|---|
| in | map edge; seats (tiles) with a team each, 0 = no team; room each seat needs, in tiles; its random key; its numbers | room is the meadow's calm size |
| out: `closed` | per tile: nothing may be planted, built or repainted here | water, the shore tiles touching it, crossings and their approaches |
| out: `uneven` | per tile: not gentle ground; includes `closed` | the whole valley |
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

No areas, borders, border kinds, course or widths leave the river: nothing reads them yet.

### Starts

Starts know no river. They get properties any border can use, in their own file:

- the ring of today at `size / 6`, turned by the seed, each seat pushed about 4 % of the side **[A]**;
- spacing 1 between allies and 2 between teams; without teams, two seeded gaps about opposite weigh 2 and the rest 1;
- the ring is turned again (up to 16 turns) until every seat's nearest enemy is, in a straight line, at least 1.2 times as
  far as its nearest ally; failing that, the best turn is kept.

Round a square, corners eat a 1.5 gap **[E]** (worked through with scripts: in 28-49 % of team maps somebody's nearest
start was then an enemy). Equal teams, 2v1 and 3v2 come from today's settings; 5v1 needs a team per player in them.

### Three changes, walked through

River files are `src/river/*`, its header, and the `river` section of `generator.json`. Its numbers are declared and
parsed there; `numbers.cpp` only hands the section over.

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
- **Walk check.** It is generic, but judges the river. It refuses a map and never asks for another river.
- **Room.** The river needs seats far enough apart; starts that crowd together make it fall back.

### Room for river scarps

**[O]** Hand-made rivers have scarps: steep faces that follow the bank for a while and look like a scarp, not like a
mountain. How they are made and when they are built is open, and they are in no slice. The seam allows all three ways:

| Way | What it needs from this design |
|---|---|
| Part of the river's banks | nothing outside the river: its valley profile gets a second form, inside `uneven` |
| An element of its own, laid after the river | finds water from the vertex kinds in the finished terrain, never from the plan; keeps off `closed` |
| Code shared with rock | the same input and output; the shared part is a painting routine either side calls |

The valley leaves room: `closed` stops at the shore tiles, so the slope from about 1 to 11 tiles may be repainted and
reshaped, and a scarp may replace part of the bank slope. Calm ground never reaches the valley, so no player loses
building room; crossings and approaches stay closed, and the walk check covers the rest. The river has nothing more to
leave behind for it.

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

**Choosing the shape.** A weighted draw from the seed, over the shapes the gaps and size allow. Weights are data: in
slice 1 across 55, lake 45; with all four about 40 / 30 / 20 / 10 **[A]**. Of long hand rivers only one in five runs edge
to edge **[E]**.

**Which gaps carry water.**

| | A. Gaps between neighbouring seats, then a free course | B. Water follows the lines farthest from every seat |
|---|---|---|
| Winding | the course's own; gaps only say where it enters and leaves | follows the seat layout; reads as a ruled border **[A]** |
| Variety | entry anywhere in the gap, seeded pair | one answer per seat layout, varied only by noise |
| Teams | picks enemy gaps directly | needs a filter over the lines |
| Any seat layout | assumes seats surround the middle | yes |

**Recommendation: A**; runner-up B. The owner's "freely winding" decides it. Confidence moderate, about two in three: no
sheet of whole maps yet. Age of Empires II likewise places players first and cuts crossings afterwards **[E]**
([RMS reference](https://docs.racket-lang.org/aoe2-rms/sections.html)).

A prefers gaps between teams, then wide ones; an ally gap only when a shape needs more. The entry is a seeded point of
the map edge within the gap's sector, not its middle; a lake lies 40-75 % of the way towards another gap, radius 8-14
**[A]**.

**Course.** From end to end as a run of bends, each with its own length (about 15-70) and swing, mostly alternating, one
in four a calm stretch **[A]**: no repeating phase, so no regular wave. The heading never turns more than about 80 degrees
from the line between the ends, so a stretch cannot cross itself. The middle bows to a seeded side by at least 0.15 of
the map side where seats allow. No ground per bank is aimed at, so the river need not pass the centre. An offset along a
straight chord gave long straight runs and 45-degree stairs; a swinging heading looked better **[E]** (samples).

**Width.** Base 7, varying about 4-12, narrower at crossings; never under 2 vertices (a diagonal line of water leaks).
The owner's models are wide rivers; the hand median is 5 **[E]**.

**Valley.** The river owns the relief up to 11 tiles from the water. In original height units, on a meadow near 36: water
uneven, about 16 falling to 8 along the course; bank 11 / 20 / 24 / 25 above it at 1-4 tiles, blended into the meadow
from 3.5 to 11.5. A drop of 16 showed no valley; this one is still shallower to the eye than hand maps **[E]** (samples).

**Shores and water.** Each bank ragged on its own by about a vertex, with bays; deep water with green patches; a few
grass islands and dirt patches. A clean-up removes land-water diagonals and tiles of three kinds. No sand beach **[E]**.

**Crossings: green shallows.** The whole width turns to green water with grass specks until every tile has one to three
grass corners, no deep water and no diagonal pair; then each tile gets a walkable tile base through `Stroke::setTile`,
after the last `setKind` near it. No look table or `mapdoc` change is needed **[E]** (samples: 9 of 9 crossings joined,
parted without the bases). Outline: 6-14 tiles along the river, each edge drawn on its own, with humps of grass, not a
rectangle. `closed` also takes about 6 tiles of approach on both banks **[A]**. Reeds wait for the look slice.

Count per stretch, which is the border of a river until something defines borders **[A]**: `max(2, round(length / 28))`,
one under 40 tiles, evenly spread with jitter, at least 10 closed tiles between two, none within 8 of a joint. Hand rivers
with two or more crossings space them about 26 apart; over all rivers it is one per 95 tiles **[E]**. Ours is denser
because of the fog.

**When a shape does not fit.** A plan must keep the 22 tiles, leave all seats joined through shallows, and leave each
piece of gentle ground at least 1.3 times the room of the seats on it **[A]**. Order: other courses (about 12), other
gaps, then a simpler shape (two or forked → across → lake → short lake). Only if all fail is a failure reported, which
refuses the map, because a riverless map without mountains is not allowed. That should not be reachable.

## Determinism

The mapgen rule: `double` with `+ - * /` and `sqrt` only, so the heading is a unit vector turned by adding a share of its
perpendicular and normalising, never `sin` or `atan`. Draws are taken one statement at a time. River and starts each have
their own `Element` number; each part (shape, ends, course, width, shores, crossings) its own salt, and an attempt its
number in the subject. Gap scores tie by seat number. The plan reads no hashed container.

## Slices

| # | Visible in the game | Contents |
|---|---|---|
| 0 | Nothing; a sheet of samples | 12 whole maps over seats and gaps (1v1, 2v1, 4v4, three teams, free-for-all 5 and 12), and one close view with rock and trees on the bank and a better crossing |
| 1 | Seeded starts and a river, across or into a lake, with valley and shallows | starts, the seam, joints and stretches, two shapes, fallback, walk check, tests |
| 2 | Forks and two rivers | the two shapes and their weights |
| 3 | The river looks like a hand map's | reeds, pebbles, water turned along the flow, crossing outline |

Rock and woods at the bank are what the samples miss most **[E]**, so rock may be taken before slice 2. Stone bridges come
later and need the tile looks written **[E]**.

**Critical tests** (slice 1, on top of those that exist):

- equal settings give an equal map;
- 2, 3, 5 and 12 players, teams and none, several seeds, both shapes: all entrances share one walk area after save and
  load;
- with the tile bases removed, an across river parts the banks (catches diagonal leaks and lost bases);
- every share of calm ground is full size with the river;
- `[slow]`: many seeds and settings, no river failure.

## What would prove this wrong

- The twelve maps look like one map turned round, or the close view loses clearly to Golden Cliffs: then the course needs
  another idea, such as scenes cut from hand maps.
- The valley reads as a trench across the meadow, or the course must follow low ground: the seam's order is then wrong.
- The fallback to a lake or shrunken calm ground happens often: the clearances or the ring do not leave room.
- In play, every crossing is held and the match stalls, or enemies still walk in unseen.
- Rock or scarps cannot be built from the terrain, `closed` and the seats: then the seam needs a second, named output.

## Open for the owner

- **Code on a bare meadow, or judge only with rock?** Recommendation: code after sample slice 0, judge again with rock.
- **May an arm or a second river part allies?** Recommendation: yes, with the usual crossings.
- **Without teams, two gaps are wider, so other neighbours sit a little closer. Acceptable?** Recommendation: yes.
- **One team (all players against nobody)?** Recommendation: leave it out until play against computer players needs it.
