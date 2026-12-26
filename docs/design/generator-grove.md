# Generator: the grove
The design of the second element of [generator-structure.md](generator-structure.md). The look follows the "Second
samples" of [groves.md](../recon/generator-recon/groves.md).

**Decided by the owner (2026-12-26).** One element in three varieties (dense wood, loose wood, small clumps) on an
irregular patch of forest floor wider than the wood. Every player has a grove at the start, with a similar number of
trees as the others: about 40 grown trees, 32-48. Hand-made maps are the model.

**First slice:** one dense wood with its floor at every start. Everything below describes that slice, except "Later
slices".

## What the element does
**Order:** meadow (1), start place (`start`, 2), grove (`grove`, 3). An element laid before the grove, such as a river,
needs no change here: the grove chooses its site from the ground that is free when it runs.

`layGrove(in, calm, map, failures)` in `src/mapgen/src/grove.cpp` and `.hpp`.

| | |
|---|---|
| Reads | `ElementInput` (unchanged), its stream and `numbers.grove`; `calm`, which `generate()` takes from `meadowCalm` with the meadow's input; from the stroke the terrain, houses and units |
| Writes | vertex kinds of the floor and full-grown tree objects; no heights, styles, deposits or small objects |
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

## Laying the floor and the trees
`N(w)` is value noise in [-1, 1] on a lattice of spacing `w` tiles, a layer of its own for each term: `core::ValueNoise`
over coordinates in tenths of a tile, with a salt per layer below `0x2000`. Vertices are read at (x, y), tiles at their
middle.

**Outline depth** `f0` (tiles, above 0 inside). Turn the point, warped by 2.5 N(8), into the frame (u along the
centre's direction, v across). With `a` = 9k and `b` = 6.5k take three ellipses: main semi-axes (0.8a, 0.9b) at (0, 0);
lobes (0.48a, 0.62b) at (0.55a, 0.45b) and (0.5a, 0.6b) at (-0.55a, -0.45b). Each has depth `(1-d)*sqrt(AB)`, `d` its
normalised radius and A, B its semi-axes. `f0` is the largest.

**Trees.** A tile's depth is `d` = `f0` + 1.6 N(5). Its chance and how close another tree may come:

| Part | Depth | Chance | Neighbours of the same wood |
|---|---|---|---|
| Heart | d > 1.5 | 0.55 | side by side or by corners, but no square of four and no run of three |
| Body | 0.2 < d <= 1.5 | 0.4 | by corners only |
| Fringe | -1 < d <= 0.2 | 0.12 | none |

Where N(4) > 0.55 the chance is a tenth: a gap. No tree stands outside the fringe. Give each tile one stream
(`subject` = tile index); visit tiles sorted by (first draw, tile index); a tree goes where the chance is met, the
spacing holds and "A tree tile" holds. Objects are `mapdoc::treeStageObject(..., TreeStage::Full)`.

The result against hand maps, over 240 woods (seeds 1-20, 12 players): .53 of the trees have a tree on a side
neighbour and .63 on a corner neighbour, the nearest tree is 1.36 tiles away on average, and there are .22 trees per
tile of the wood's area (tiles within 2 of a tree, eroded by 1; before the denser rules .13 and 2.3 tiles). Hand-made
dense woods measure .17-.22 per tile, side .18-.55 (.83 in one belt), diagonal .41-.54.

**Floor**, one patch per wood. With `r` the distance from the vertex to the nearest tree,
`f` = max(3 - r, `f0` - 1.5) + 1.1 N(3.2) + 0.6 N(1.6).

| Kind | Where |
|---|---|
| `GrassDirt` | f > 0 |
| `Dirt` | f > 1.4 and, at a point warped by 1.8 N(3), N(4.5) + 0.45 N(1.8) > -0.25 |

A vertex is repainted only if it is still `Grass` and none of the four tiles round it has a house or a road or field
overlay. So a bank, a rock's foot or a road laid earlier stays.

**Species.** The five dark conifers of `generator.json`, which look alike; a species of another look reads as dropped
in by chance. The wood draws one as its main species; a tree takes it with 70%, else any of the five.
## Numbers and space
Section `grove` in `generator.json`: `startTrees` 40, `clearRadius` 9, `species` (sapling objects of the wood's trees).
The band is `startTrees` x 4/5 to x 6/5. All other numbers above define the shape and stay in the code.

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
- The tests above, the existing `mapgen` cases and the `mapdoc` brush cases pass.
- `mapgen` reports no failure on seeds 1-20 at 12 players on the smallest map.
- `tools/element.ps1` sheets show the wood beside the hand-made places g2 and g6, to compare with sample A too; the
  look is the owner's to accept.
- `src/mapgen/CLAUDE.md` describes adding an element through the table.

## Later slices
- Loose wood with lanes and glades; a lane is checked for being passable and the wood drawn again when it fails.
- Small clumps, each on a floor of its own.
- Woods far from the starts.
- Small objects and young trees; of the stones, objects 8 and 9 block walking and are left out.

## What would prove it wrong
- Lit beside g2, g6 and sample A, the dense wood reads as an even carpet or thinner than on hand maps.
- At 12 players on the smallest map more than one start in a hundred finds no centre, so groves need a place before the
  river.
- A woodcutter in a match cannot reach trees the map counted.

## Slices
| # | Result | Read / write (lines) |
|---|---|---|
| 1 | Element table and `--without`; `treeFits`; one dense wood with its floor per start, numbers, tests | 1100 / 450 |

The table and `--without` make a commit of their own.

## Open for the owner
- **Trees side by side.** The hearts of generated woods have them, as hand maps do; the brush and woodcutter planting
  still refuse a neighbour, so a felled dense wood does not grow back as dense. Judged on the sheet.- **May far woods be much larger than start woods?** Recommendation: yes, a reason to expand.
