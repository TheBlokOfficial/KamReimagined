# Generator: the grove
The design of the second element of [generator-structure.md](generator-structure.md). The look follows the "Second
samples" of [groves.md](../recon/generator-recon/groves.md).

**Decided by the owner (2026-12-26).** Every player has a grove at the start, with a similar number of trees as the
others: about 40 grown trees, 32-48. Hand-made maps are the model, and the groves of one map differ:

- A wood is broadleaf or conifer, never mixed, drawn for every player on their own.
- Trees match the ground: conifers stand on earth about 90% of the time, broadleaves on grass whose colour shifts
  softly. Earth never has a stair-stepped or square edge.
- A loose wood is really loose: trees apart, air between the crowns, at uneven distances, never in rows.
- A wood is long and irregular, not round or square.
- A wood may fall into two groups. This is wanted, not a fault: keep it when the outline changes.
- Mushrooms, stumps, logs and a few single bushes lie in it and beside it.
- Its density varies, from a closed wood to a loose one.

**Built:** one such wood at every start. Everything below describes it, except "Later slices".

## What the element does
**Order:** meadow (1), start place (`start`, 2), grove (`grove`, 3). An element laid before the grove, such as a river,
needs no change here: the grove chooses its site from the ground that is free when it runs.

`layGrove(in, calm, map, failures)` in `src/mapgen/src/grove.cpp` and `.hpp`.

| | |
|---|---|
| Reads | `ElementInput` (unchanged), its stream and `numbers.grove`; `calm`, which `generate()` takes from `meadowCalm` with the meadow's input; from the stroke the terrain, houses and units |
| Writes | vertex kinds and tile styles of the ground, full-grown trees and small objects; no heights or deposits |
| Returns | in `failures`, one line for each player left without a wood |

It builds one `mapdoc::DisplayWorld` from `map.data()` before writing anything, for houses, units, locks, passability
and walk areas. A wood changes none of these, so one world serves all players.

A player's **entrance** is that of their storehouse (`data::entranceTile`). Their **walk area** is
`walkConnectAt(..., Walk)` of the tile below it. A player with no storehouse (`start` switched off or not placed) has
`in.starts[p]` for both. Distances are straight lines between tiles, compared squared in integers.

## A tree tile
A wood may put a tree on a tile only when all of these hold:

- `mapdoc::treeFits(stroke, display, pos)`: the checks now inside `treeFor` (walkable soil, nothing on the tile, no
  tree or stump beside it, no road, house or lock on it or to its west, north and north west), made a public function
  of `brush.hpp` that `treeFor` calls, so there is one rule.
- **Walking stays open:** (x-1, y-1), (x, y-1), (x-1, y) and (x, y) are walkable. A tree forbids only the diagonal step
  across its top-left corner, so every such step keeps a way round in two straight steps and no walk area changes.
- The tile is in the player's walk area, nearer to their entrance than to any other, at least `clearRadius` from every
  entrance and at least 4 tiles from the map's edge.

`treeFits` refuses a neighbouring tree only for what is already written; how the trees of one wood stand to each other
is under "Laying the floor and the trees".

A woodcutter fells from one of the four tiles round the tree's vertex, the tree's own among them. Trees and stumps
close no tile, only the diagonal step across one corner, so every tree of a dense wood stays reachable while its
neighbours go.
## Choosing the site
Players are served in player order, each from their own stream (`subject` = player).

1. Draw 64 centres 12-26 tiles from the entrance, each with its own direction for the frame below.
2. Rank them by (tiles within 10 of the centre that fail the first three conditions of "A tree tile", then calm tiles
   there, then draw number). Calm ground is avoided, not forbidden.
3. In that order, lay the wood in memory (next section) with scale `k` = 1. If the count is outside 32-48, multiply `k`
   by `sqrt(startTrees / count)` and lay it again, at most 4 layings.
4. Take the first centre whose wood counts 32-48 and has its nearest tree at most 16 tiles from the entrance. Write it.

## What a wood is
Each player's wood draws, from a stream of its own and before any site is tried: its kind (by the kinds' weights),
whether its ground is cleared (`earthPercent`), its density `q` within the kind's range, and three or four of the
kind's species, the first listed three times and the second twice. A wood with `q` below 0.45 is **loose**.
## Laying the trees
`N(w)` is value noise in [-1, 1] on a lattice of spacing `w` tiles, a layer of its own for each term.

**Outline.** Each player's wood draws its own, in the frame (u along the centre's direction, v across) at scale 1:
a bent spine through four points at u = -11, -4, 4, 11 (each +-1.5) and v in [-3.5, 3.5], reaching to each side 1.5-3
at its ends and 2-5 between, and a tongue from one of the middle points, 2.5 wide at its root and 1-2.5 at its tip,
running 6-9 to one side and up to 5 along. The limbs taper evenly; the bays lie between them.

**Depth** `d` of a tile, in tiles, above 0 inside: the point is warped by 2.5 N(8), turned into the frame and divided by
`k`; `d` is the largest over the limbs of (width there - distance to the limb), times `k`, plus 1.6 N(5) + N(3.2).
Tiles are visited in an order drawn per tile; a tree goes where the chance is met, the spacing holds and "A tree tile"
holds.

**Loose wood.** Chance 1 where d > 0.2 and 0.35 in the fringe (-1 < d <= 0.2), no gaps. Each tile draws the square
distance a tree on it keeps to those laid before it: 2, 4, 8 or 10 with chances 0.2, 0.25, 0.3 and 0.25, and where
`q` < 0.2 one of 4, 6, 10, 10. So no two share a side, pairs and threes stand close and others well apart. A tree has
at most two others within a square distance of 5.

**Other woods.** The chance is that of the table times `0.45 + 0.55q`, and a tenth of it where N(3) > 0.55: a gap.

| Part | Depth | Chance | Neighbours of the same wood |
|---|---|---|---|
| Heart | d > 1.5 | 0.55 | side by side or by corners, but no square of four and no run of three |
| Body | 0.2 < d <= 1.5 | 0.4 | by corners only |
| Fringe | -1 < d <= 0.2 | 0.12 | none |

**Species.** The kind's `others` take `otherPercent` of the trees: those where N(4.5) plus a draw in [-0.6, 0.6] is
highest, so they gather loosely (cypresses in a broadleaf wood).
## Ground and small objects
**Earth.** In a cleared wood a vertex's `reach` is 3 + 2 N(7) + 2 N(3.2) minus its distance to the nearest tree.
Vertices with `reach` > 0 are earth; then, twice, one with five or more earth vertices among its eight joins and one
with two or fewer leaves, so the patch has no holes or crumbs.
Earth is `GrassDirt`. Outside it, a vertex touching it is `GrassDirt` with chance 0.35, and else one with `reach` > -2
is `PaleGrass` with chance 0.45: the frayed, graded edge.

**Grass.** With `r` the distance from a vertex to the nearest tree, `cover` = (5 + 2.5 N(3.2) - r) / 3.5, kept in [0, 1].
Any vertex the earth did not take is, with chance `cover` x (0.55 + 0.6 N(4.5), kept in [0.1, 0.9]), `PaleGrass`, or
`Moss` where N(4) > 0.4. A vertex is changed only if it is still `Grass` and none of the four tiles round it has a house
or a road or field overlay, so a bank, a rock's foot or a road laid earlier stays.

**Small objects.** `litterPercent` per hundred trees, on tiles within 4 of a tree and not behind a crown (up to 3 tiles
north of a trunk and one to either side), in a drawn order, no two on neighbouring tiles. Each is drawn from the kind's
`litter` list: logs, stumps, red mushrooms, bushes and stones. A tile takes one under the conditions of "A tree tile"
except those about neighbouring trees, and never on calm ground. Every listed object must be one a house can be planned
over and a unit can stand on, else `failures` says so. Stumps forbid one diagonal step, as trees do.
## Numbers and space
Section `grove` in `generator.json`: `startTrees` 40, `clearRadius` 9 and `kinds`. The band is `startTrees` x 4/5 to
x 6/5.

| Kind | Weight | Species | Others | On earth | Density |
|---|---|---|---|---|---|
| Broadleaf | 45 | five broadleaves | 8% cypresses | 4% | 0-90 |
| Conifer | 30 | five dark conifers | none | 90% | 10-100 |

40 grown trees are 80 timber, which builds one each of 19 house types, beside 50 in store. Hand-made starts have a
median of 33 full-grown trees within 30 tiles (quartiles 20 and 43); their nearest tree is at a median of 9.5 tiles.

**Guaranteed:** on an accepted map every player has 32-48 grown trees of their own that their people can walk to, the
nearest 9 to 16 tiles from the entrance.

**When space is short** a wood is never written in part and no other player's wood is trimmed. A player for whom no
centre serves gets none, `failures` says so and the map is not accepted.

## The element list and `--without`
`generate()` turns its calls into a table of name, number and function: `meadow` 1, `start` 2, `grove` 3; numbers are
never reused. The table's function is `(in, map, failures)`; `generate()` wraps each element to that. `GeneratorSettings`
carries the names switched off; `mapgen --without <name>` (repeatable) fills it, and an unknown name is an error. The
game's panel does not offer it.

## Determinism
Arithmetic is `double` with `+ - * /` and `sqrt` only; a direction is a unit vector drawn by rejection, as in
`meadow.cpp`, never an angle. Every draw comes from `in.random` with a salt per purpose, one draw per statement. Ties
in every sort are broken by draw number or tile index. No iteration over hashed containers.

## Critical tests
In `tests/mapgen/generate_test.cpp`. Determinism and save and load are covered by the existing cases.

- 2, 8 and 12 players, seeds 1-3: the map is accepted; for each player the trees nearer to their entrance than to any
  other number 32-48, all in their walk area, none within 9 tiles of any entrance, the nearest at most 16 from theirs.
- With and without the grove: every tile has the same `Walk` area id and every vertex the same height.

## Done
- The tests above and the existing `mapgen` cases pass.
- `mapgen` reports no failure on seeds 1-20 at 12 players on the smallest map.
- A sheet shows generated woods beside the owner's model and a hand-made conifer wood; the look is the owner's to
  accept.

## Later slices
- A wood with lanes; a lane is checked for being passable and the wood drawn again when it fails.
- Small clumps, each on ground of its own.
- Woods far from the starts.
- Young trees, dead trees in woods on earth, flowers.

## What would prove it wrong
- Beside hand-made woods, the generated ones read as alike, as even carpets, or as round or square.
- At 12 players on the smallest map more than one start in a hundred finds no centre, so groves need a place before the
  river.
- A woodcutter in a match cannot reach trees the map counted.

## Open for the owner
- **Trees side by side.** The hearts of generated woods have them, as hand maps do; the brush and woodcutter planting
  still refuse a neighbour, so a felled dense wood does not grow back as dense. Judged on the sheet.- **May far woods be much larger than start woods?** Recommendation: yes, a reason to expand.
