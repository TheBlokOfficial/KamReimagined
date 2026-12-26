# Generator: the river

Design of 2026-12-26, not yet run in the game. Marks: **[O]** owner decision ([direction.md](../direction.md),
[strategy.md](strategy.md), or dated here), **[E]** evidence (hand maps, code, picture samples), **[A]** assumption.
Unmarked text is the design.

## What it has to do

- **[O]** Starts come first; a freely winding river then runs through the gaps between them.
- **[O]** The river is continuous and good looking, usually divides enemies, and is crossed over green shallows. Crossings
  are counted per border, fairly many. In a free-for-all it may shield only some players.
- **[O]** Shapes: across the map, ending in a lake, forked, two separate rivers. No river only together with mountains.
  The design holds all four; code begins with the first two.
- **[O]** The river is a separate, replaceable component: rebuilding it does not rebuild the rest of the generator.
- **[O]** Only start resources and building room are about equal; ground per player or bank need not be.
- **[O]** A river scarp is part of the river, or of the height difference between the ground and the river. About two
  rivers in five have scarps, 1-3 stretches each. They come right after the first river (2026-12-26).
- **[O]** The river enters the code on a bare meadow (2026-12-26).
- **[O]** Until mountains exist a river only rarely parts nobody. **[A]** "Rarely" is at most about 1 map in 8 for a
  river across; a river into a lake counts as parting when it lies between enemies.
- **[O]** An arm or a second river may part allies. In a free-for-all some neighbours may sit closer so that the river
  fits (2026-12-26).

## The seam

The river is one instance of "something that claims ground between the seats". The generator knows nothing more of it.

| Direction | What | Notes |
|---|---|---|
| in | map edge; seats (tiles) with a team each, 0 = no team; area each seat needs, in tiles; its random key; its numbers | area is the meadow's calm size, `seatRoom` |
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
| meadow | `meadowCalm` passes `uneven` to `spreadCalm` as `blocked` (the parameter exists). Both calls of `meadowCalm` get it, through `inputOf` |
| grove | `Ground::reachable` (trees and small objects) and the `free` test of `layGround` refuse `closed` tiles. `Ground` also floods, 4-connected, from the doorstep over walkable tiles outside `closed` and opens only tiles reached, so no wood lies across the river |
| start place | none: water refuses houses and units by itself |
| rock, later | keeps off `closed`. It gets nothing else until its own design asks **[A]** |
| `generate()` | plans before the meadow, lays after it; checks that all storehouse entrances (starts when `start` is left out) share one walk area (the map check only asks that each player reaches another **[E]** `validate.cpp`) |

### Starts

Starts know no river. They get properties any border can use, in `src/starts.*` (paths here are under `src/mapgen/`),
with their own `Element` number:

- the square ring of today, inset `size / 6`; players keep their order round it, so teammates are neighbours;
- a turn is a seeded position of the first seat along the ring's perimeter, then each seat pushed away from the centre
  by a seeded -3 % to +5 % of the map's edge **[E]** (samples);
- arc length between neighbours in proportion to 1 between allies and 2 between teams. Without teams (also a team per
  player) two gaps weigh 2 and the rest 1: gap `i` (seeded) and gap `i + players / 2`;
- up to 16 turns are drawn (turn number as the subject). The first is taken where **both** hold, in straight lines:
  every seat's nearest enemy is at least 1.2 times as far as its nearest ally (no ally: holds), and the two widest gaps
  between ring neighbours are each at least 60 tiles (two players: both gaps are the same pair). Failing all, the turn
  whose narrower of those two gaps is widest; ties to the lower turn. Compare squared integers.

Spacing is 2 and not 1.5 because round a square the corners eat a 1.5 gap: in 28-49 % of team maps somebody's nearest
start was then an enemy **[E]** (scripts). One turn meets both rules in about two cases of three; without the 60-tile
rule up to 28 % of seeds with 8-12 players at the panel's smallest edge had no gap for any shape **[E]** (scripts).
Equal teams, 2v1 and 3v2 come from today's settings; 5v1 needs a team per player in them.

**[E]** (slice 1a, 50 seeds for each player count, team count and both edges of the panel): no map refused, both rules
held in every one, the narrower wide gap was at least 60.0 tiles and calm ground was full. Below the panel's edges (the
`mapgen` tool) both can fail while the map is still accepted: at 128, 12 players never had the two gaps and calm ground
shrank to 617 tiles at worst; 8 players in 2 or 3 teams had it short in 5 seeds of 100.

### Three changes, walked through

River files are `src/river/*`, its header, and the `river` section of `generator.json`. `RiverNumbers` is declared in
`include/kr/mapgen/river_numbers.hpp`, is a member of `GeneratorNumbers`, and is filled by
`RiverNumbers readRiverNumbers(const data::JsonValue&, std::string& error)` in `src/river/`; `numbers.cpp` only hands the
section over. A weight may be 0, not all of them (the other sections' reader refuses anything under 1). The scarp tool
(below) is a shared file beside the river's, not theirs.

The section holds `acrossWeight` 55, `lakeWeight` 45, `tries` 200 and `partPercent` 88. Every other number here is a
constant in the code.

| Change | Files touched | Outside the river |
|---|---|---|
| Another way of making the course | course file, the `river` section | none, unless it follows the relief: the plan runs before the meadow |
| Forks or a second river | shape, course, crossing files, weights, tests | none, if the seats have enough usable gaps |
| Leaving the river out | none (`without: river`) | none. Deleting the code removes one line each in `generate.cpp`, `CMakeLists.txt`, `numbers.cpp`, `numbers.hpp`, `generate.hpp`, its `Element` number and tests |

Couplings that stay: the river rewrites and reads the meadow's heights, so without the meadow it cuts flat ground.
Shallows open only through a saved tile base, lost when a corner's kind changes **[E]** (`document.cpp:150-201`), so
whoever lays later must honour `closed`; the editor's brush does not. The walk check refuses a map and never asks for
another. The wide gaps of the starts and the scarp tool stay when the river is deleted.

## The river inside

**Joints and stretches.** A joint is a point with an end kind. A stretch runs between two joints and is a list of
course points with widths. Shallows, relief and shores work on stretches and do not know the shape. Slice 1b codes a
list of stretches with ends `edge` and `lake` only.

| Shape | Joints | Stretches | Usable gaps needed | Slice |
|---|---|---|---|---|
| across | edge, edge | 1 | 2 | 1b |
| lake | edge, lake | 1 | 1 | 1b |
| forked | three ends and one fork | 3 | 3 | 3 |
| two rivers | two of the above, not forked | 2 | 4, and map edge about 200+ **[A]** | 3 |

A gap is two seats that are neighbours round the centre; it is usable if they are at least 60 tiles apart **[A]**, and
an enemy gap if their teams differ (no teams: every gap). The outline of the water, not the centre line, stays at least
22 tiles from every seat.

**Choosing the shape.** One seeded draw per map sets the **parting wish**, true in `partPercent` of maps. Then a weighted
draw over the shapes the usable gaps allow; a shape with no plan leaves the draw and the rest are drawn again. With all
four shapes the weights are about 40 / 30 / 20 / 10 **[A]**, so the real mix differs by setting. Of long hand rivers
only one in five runs edge to edge **[E]**.

- With the wish, a river across must part enemies: without its crossings some two enemy seats cannot reach each other.
  A lake river, always walked round, must take an enemy gap.
- Without the wish, any course that passes is taken. No fallback drops the wish.

**Tries and fallback.** A shape gets `tries` attempts. Each draws its gaps and course anew (attempt number as the
subject), and the first that passes every rule is taken, never the best of several by a score. When every shape is out,
a **short lake** gets `tries` more attempts **[A]**: enemy gap, radius 8, centre 40 % of the way, no bow, course rule
(e) not applied. If that fails too, a failure is reported ("no river fits these seats"), which refuses the map, because
a riverless map without mountains is not allowed. Below the panel's smallest edge (the `mapgen` tool accepts 12 players
at 128) a refusal is the right answer.

Picture samples show that shapes can fit, **not this design's failure rates** **[E]**: they drew random ends and
splines, up to 1500 courses per river (3000 into a lake), on a ring with gap weight 1.8 and up to 400 turns, kept 26
tiles to the centre line (22 to the water only up to width 8) and cut off no ally. Of 50 seeds, across and lake failed
in at most 1 up to 8 players, but in 30 and 1 for free-for-all 12, where an across river parted seats in only 8 of 20.
Whether `tries` 200 is enough is **[A]** until slice 1b counts.

**Which gaps carry water.** Gaps between neighbouring seats, then a free course: water that follows the lines farthest
from every seat would read as a ruled border **[A]**. It assumes seats surround the middle. Age of Empires II likewise
places players first **[E]** ([RMS reference](https://docs.racket-lang.org/aoe2-rms/sections.html)). The plan takes
seats as tiles and orders them itself:

- **(a) Gaps.** Each seat is projected from the map's centre onto the map edge; the order along the edge gives the
  neighbours (ties by seat number). Usable gaps are drawn with weight 4 for an enemy gap and 1 otherwise, no gap twice
  in one attempt.
- **(b) Parting.** As the parting wish above.
- **(c) Entry and exit.** A seeded point of the stretch of map edge between the gap's two projections, within the middle
  half of that stretch.
- **Lake.** Its centre lies 40-75 % of the way from the entry to the midpoint between the seats of a second gap (any
  other, seeded); radius 8-14 **[A]**.

**Sameness that is left.** Across 1v1 maps (a band through the middle) and 4v4 maps (one divider) still looked alike
**[E]** (samples): two teams on a ring have two team boundaries. The river can vary the shape, entry points, side and
depth of the bow, lake place and size, width, crossings and, from slice 2, scarps. The seat ring, the bare meadow and the
single water look need other elements: seat layouts, woods, mountains.

**Course.** The walk goes from the entry towards the end (exit or lake centre) in steps of half a tile. With `d` the
unit vector between them and `p` its perpendicular, the heading is `normalise(d + k p)`, `|k|` at most 5.6 (80 degrees).
The walk ends when its progress along `d` reaches the distance between the ends. **[A]** for the numbers of `k`:

- a run of bends, each of seeded length 15-70; in a bend `k` is `peak * 4t(1-t)`, `t` the share of the bend walked;
- `peak` is 0.5-2.5, at most 0.2 in one bend in four (a calm stretch); its sign flips from bend to bend 3 times in 4;
- added to `k`, value noise along the course (wavelength 10, amplitude 0.4), so a calm stretch is not straight.

Then:

- **(d)** turn and scale the walk about its start (complex division, no angles) so that its last point meets the end;
  reject a scale outside 0.8-1.25. Bow it: add `n B 4u(1-u)`, `u` the share of length, `n` the perpendicular to a seeded
  side, `B` 0.15-0.3 of the map side in the first half of the tries and 0-0.15 after, "where seats allow".
- **(e)** reject a course with two points under 17 tiles apart that are over 30 apart along it; with more than a fifth
  of its length (the first and last 12 tiles not counted) within 10 tiles of the map edge; leaving the map between its
  ends; into a lake, coming within 1.5 radius of the centre earlier than `radius + 12` tiles from the end.
- An end on the map edge is carried on 7 tiles past it, so the water reaches the edge.

No ground per bank is aimed at, so the river need not pass the centre. An offset along a straight chord gave long
straight runs and 45-degree stairs; a swinging heading looked better **[E]** (samples).

**Width.** Base 7 (plain in 1b), in 1c varying about 4-12 and narrower at crossings; never under 2 vertices (a diagonal
line of water leaks). The owner's models are wide rivers; the hand median is 5 **[E]**.

**Valley.** The river owns the relief up to 17 tiles from the water on each side (farther behind a scarp). Original
height units (33 are one tile on screen), written through `sim::scaleMapHeight`; meadow near 36. `d` is tiles from the
water; "noise(w)" is value noise of wavelength `w` in -1..1, "noise(a, b)" one stretched along a map diagonal (`a`
along it, `b` across). From the picture samples **[E]**:

| What | Height |
|---|---|
| Water, base `L` | 15 falling smoothly to 9 along the course |
| Water vertex | `L + 9 noise(7, 2.6) + 5 noise(4, 1.8) + 3 noise(2.6) + 3 noise(5.5) + 2 noise(1.6)`: uneven, which its shimmer needs |
| Bank | `L + rise(d (1 + 0.3 noise(11))) + hills min(d / 3.5, 1)` |
| `rise` at 0, 1 ... 6 tiles | 0, 10, 18, 25, 30, 33, 35; 35 beyond |
| `hills` | `21 noise(13, 4.6) + 11 noise(6, 2.8) + 9 noise(12)` |
| Blend into the meadow | from 6 to 17 tiles (smoothstep), the meadow there raised by `0.5 hills (1 - smoothstep((d - 10) / 8))` |
| Crossing | water vertex `+ 3 + 4 noise(2.9)`, grass speck `L + 9 + 5 noise(2.9)`; on its banks `rise` less 35 %, `hills` less 30 % |

Clamp to 0..100. A tile whose corners differ by 25 cannot be walked, so on crossings and approaches `lay` then limits
the step between two corners of one such tile to 17 (22 on diagonals), in sweeps as `limitSteps` does in the meadow.
The room is there: calm ground of 1200 tiles stayed full in almost every setting, short in 7 of 20 seeds for 4 players
in 3 teams at 128 **[E]** (scripts); the 1.3 rule below refuses such a plan.

**Shores and water.** 1b: deep `Water`, `GrassyWater` shallows, and a clean-up until no tile has a land-water diagonal
(one of its land corners turns to water) or three kinds, land, deep and green (its water corners take one kind: green if
any is a crossing's, else the more frequent, ties deep). 1c, starting values **[E]** (samples): each bank ragged on its own by about a vertex, with bays; green
patches in the deep water; up to 3 grass islands of 3-6 vertices where the river is over 8 wide, off crossings; dirt
patches 1.5-4.5 tiles from the water; a lake of one long blob with 2-3 smaller ones grown onto it. No sand beach
**[E]**.

### Scarps

The river decides where a bank is high; where the ground lies well above the water (about 40 units **[A]**), a rock scarp
stands instead of the gentle slope. A bare meadow is not that high, so the river raises the land behind such a stretch.

**The tool.** A small shared routine lays a rock step along a line, given the line and its high side. It knows nothing of
rivers, so scarps on dry land can use it later. A scarp is a narrow band of ordinary mountain rock where the ground steps
between levels and **the high side stays high**; rock with ground falling behind it is a mountain **[E]**.

On hand-made rivers **[E]** ([study](../recon/generator-recon/river-banks.md), medians and middle half): a stretch is 12
(8-21) vertices long, its rock 4 (3-5) wide, its drop 61 (49-72) units; the ground behind stands above the foot by 46 at
2-4 tiles past the rock, 35 at 8, 24 at 14. At most 38 % of rivers have one, on very roughly 5 % of the bank length (low
certainty).

At the water the rock touches it in three of four, on the game's own cliff tiles **[E]**. The river uses stretches of 8-20 with 3-5 rock vertices from the bank landward, one rock kind each (grey gold mount or
yellow-brown iron mount, the commonest, without ore **[A]**), fading out over about 4 at an open end **[E]**. Either bank,
south-facing preferred (42 % face south, 28 % north) **[E]**. About two rivers in five get one to three stretches
**[O]**. They are chosen in the plan, after the crossings:

- off crossings, shallows and their approaches;
- rock and raised ground at least 20 tiles from every seat (the radius of a disk of `seatRoom` tiles,
  `sqrt(seatRoom / 3.14)`), and the 1.3 rule below is checked with them included;
- rock cannot be walked, so everything reachable without the scarp stays reachable.

**Crossings: green shallows.** A band 6-14 tiles long straight across the whole width, plus the shortest way over where
a bend leaves a bank out of reach. Picking tiles by distance along the course left deep water at bends **[E]**. In it:

1. every water vertex becomes `GrassyWater`;
2. while a tile has no grass corner (it would draw as open water), one of its corners, seeded, turns to `Grass`,
   preferring the one that completes the fewest all-grass tiles;
3. while a tile has a diagonal pair, one of its water corners, seeded, turns to `Grass`.

No tile then has deep water. Humps of grass are welcome but must not make a dry way across. Each tile of the crossing
with a `GrassyWater` corner gets `encodeTileBase({false, kKindWalkable})` through `Stroke::setTile`, after the last
`setKind` near it. No look table or `mapdoc` change is needed **[E]** (samples: every crossing joined, banks parted
without the bases). `closed` also takes approaches as wide as the crossing, 6 tiles inland on both banks **[A]**.

Count per stretch, which is the border of a river until something defines borders **[A]**: `max(2, round(length / 28))`,
one under 40 tiles, evenly spread with up to 6 tiles of jitter, at least 10 tiles between two, none within 8 of a
joint (of a lake's shore). Hand rivers with two or more crossings space them about 26 apart; over all rivers it is one
per 95 tiles **[E]**. Ours is denser because of the fog.

**When a plan passes.** It keeps the 22 tiles; meets the parting rule; with its crossings joins all seats; without them
parts the two banks of every crossing of an across river; and leaves each piece of gentle ground (tiles outside
`uneven`, 4-connected) at least 1.3 times `seatRoom` per seat on it **[A]**. Joined and parted are checked by flooding
tiles (land has no water corner, or is a crossing tile; 4-connected), not inferred from the geometry: a leak at the map
edge can pass every course **[E]** (samples).

## Look requirements

Each is judged in a close picture beside the rivers of Across the Desert and Golden Cliffs **[O]** (the models).

| In the picture | Fails when | Slice |
|---|---|---|
| Course and shores wander | a straight run longer than about 5 tiles **[A]**, or a right angle | course 1b, shores 1c |
| The lake is irregular and clearly a lake | a boxy outline, straight edges, or so small it reads as a bent river end | 1c (1b: a disk) |
| Shallows and green patches have irregular outlines | a rectangle or a ruled edge | 1c |
| Reeds stand in uneven clumps and rings (objects 60-62) | rows or square blocks | 4 |
| Banks really drop to the water, in layers | the water looks level with the meadow | 1b |
| Every tile of a crossing is walkable by its tile base (shown with the walk overlay) | one tile is not, or deep water or a land bridge crosses the band | 1b |

## Determinism

The mapgen rule: `double` with `+ - * /` and `sqrt` only, never `sin` or `atan`. Draws are taken one statement at a
time. Starts and river each have a new `Element` number (4 and 5); each part (wish, shape, gaps, course, width, shores,
crossings) its own salt, and a turn or an attempt its number in the subject. A plan is accepted by order of attempts,
never by comparing doubles that could tie; other ties go to the lower seat or attempt number. The plan reads no hashed
container. No version of a save or map format changes: the tile base is a saved layer already.

## Slices

| # | Visible in the game | Size, lines read / written **[A]** |
|---|---|---|
| 1a | Starts that follow the seed and leave gaps | 900 / 200 |
| 1b | A working river, across or into a lake, with banks and shallows | 1500 / 850 |
| 1c | Shore and water that look right | 700 / 300 |
| 2 | Scarps along stretches of the river | not sized |
| 3 | A fork and a second river | not sized |
| 4 | Reeds, pebbles, water turned along the flow | not sized |

Each leaves `main` green.

### 1a: starts

- **Scope:** "Starts" above; `ElementInput` gains `teams`. Nothing knows of a river.
- **Files:** new `src/starts.*`; `src/generate.cpp`, `src/element.hpp`, `CMakeLists.txt`, `CLAUDE.md`;
  `tests/mapgen/generate_test.cpp`.
- **Critical tests:** equal settings give an equal map; players 2, 3, 5, 8, 12, teams 0, 2, 3, 4, both edges, many seeds:
  the map is accepted, the 1.2 rule and the two 60-tile gaps hold.
- **Done when:** these and the existing tests are green. A setting where no turn meets both rules is reported, not hidden
  by weakening the test.

### 1b: a river that works

- **Scope:** the seam with all its readers, the joined-entrances check, both shapes, course, plain width, valley,
  crossings, clean-up, fallback. `Report` gains `river` (`across`, `lake`, `short lake`, empty) and `riverParts` (the
  parting test holds, wished or not), handed over in `Border` and printed by the `mapgen` tool. Both shapes together,
  because across alone often fails for 12 players.
- **Files:** new `src/river/` (`river.hpp` and `.cpp` with `Border` and `planRiver`, `course.cpp`, `crossings.cpp`,
  `lay.cpp`, `numbers.cpp`), `include/kr/mapgen/river_numbers.hpp`; `numbers.hpp`, `src/numbers.cpp`, `generate.hpp`
  (also `without: river`), `src/generate.cpp`, `src/element.hpp`, `src/meadow.cpp` and `.hpp`, `src/grove.cpp` and
  `.hpp`, `CMakeLists.txt`, `CLAUDE.md` (note: the editor's brush does not honour `closed`),
  `assets_src/mapgen/generator.json`, `tools/mapgen/main.cpp`, `tests/mapgen/`, `tests/CMakeLists.txt`.
- **Critical tests**, besides the existing ones, at both edges:
  - equal settings give an equal map;
  - players 2, 3, 5, 8, 12, teams 0, 2, 3, 4, many seeds: **the map is accepted**;
  - one shape at a time (the other weight 0): all entrances share one walk area after save and load;
  - with the tile bases removed, an across river leaves at least two large walk areas (diagonal leaks, lost bases);
  - every crossing and approach tile of the finished map is walkable;
  - every share of calm ground is full size with the river;
  - "A wood changes no walk area and no height" stays as it is (it compares every tile, so it guards the shallows), with
    team settings added;
  - the `river` section: a weight of 0 loads, all weights 0 fails;
  - `[slow]`, many seeds: at most about 1 across river in 8 parts nobody.
- **Done when:** tests green; a picture sheet of 12 maps; a count, per setting of the table above and at both edges, of
  how often each shape and the short lake occur.

### 1c: a river that looks right

- **Scope:** ragged shores and bays, varying width, green patches, islands, dirt, lake and crossing outlines. The plan's
  rules (22 tiles, flood checks) run on the ragged water.
- **Files:** `src/river/` only.
- **Critical tests:** those of 1b, unchanged and green.
- **Done when:** close pictures pass the 1b and 1c rows of the look table, beside Across the Desert and Golden Cliffs.

### Later

| # | Scope | Files | Done when |
|---|---|---|---|
| 2 | "Scarps": the shared tool and high banks | new `src/scarp.*`, `src/river/`, `CMakeLists.txt` | 1b's tests green with scarps; close pictures beside the hand maps |
| 3 | Fork and two rivers, their joints and weights | `src/river/`, the `river` section, river tests | 1b's tests green for all four shapes; a sheet and the counts again |

Rock and woods at the bank are what the samples miss most **[E]**; much of the richness of the best close views was
copied from hand-made maps, not generated. Stone bridges come later and need the tile looks written **[E]**.

## What would prove this wrong

- With scarps and woods, maps of one setting still look like one map turned round, or a close view loses clearly to
  Golden Cliffs: then the seat ring or the course needs another idea, such as scenes cut from hand maps.
- The valley reads as a trench across the meadow, or the course must follow low ground: the seam's order is then wrong.
- The fallback to a lake or shrunken calm ground happens often: the clearances or the ring do not leave room.
- In play, every crossing is held and the match stalls, or enemies still walk in unseen.
- Raised ground behind scarps often leaves too little room, or rock or dry scarps need more than `closed`, `uneven` and
  the seats: then the seam needs a second, named output.

## Open for the owner

- **One team (all players against nobody)?** Recommendation: leave it out until play against computer players needs it.
