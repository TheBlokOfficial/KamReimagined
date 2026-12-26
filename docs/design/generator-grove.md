# Generator: the grove
Draft of 2026-12-26 for the second element of [generator-structure.md](generator-structure.md). Numbers of the look
(outline, densities, floor, extras, species mix) are in [groves.md](../recon/generator-recon/groves.md), "Second samples".
**Decided by the owner (2026-12-26).** One element in three varieties (dense wood; open wood with lanes and glades; small
clumps with loose trees), all possible on one map. Trees stand on an irregular patch of forest floor wider than the wood.
Every player has a grove near the start, of a similar number of trees. Hand-made maps are the model.

## What the element does
Order: meadow, start place, grove (`src/mapgen/src/generate.cpp`). The grove writes kinds, styles and objects, never heights.

1. **Keep-off mask:** other players' starts, the start place with a margin, a clear radius round each storehouse for
   building, the map's edge, and the places reserved for rock.
2. **Near each start:** one wood of the whole quota, or two of about 60 and 40 per cent. Several dozen centres are drawn
   12-24 tiles out; the best holds the quota within the reach, takes little calm ground and lies in the player's own part of the map
   (nearer to this start than to any other). Variety and direction are each player's own draws.
3. **Elsewhere:** centres spaced over the map, one per so many tiles, farther than the reach from every start, so that no
   player gets bonus timber. Size and variety are free.
4. **Each wood:** an irregular outline of the area quota / variety density (lanes and glades cut out), then the floor, a few
   tiles wider than the outline, then the trees, then loose trees and small objects.

## How trees are distributed
| Variant | Exact count | Look | Arithmetic |
|---|---|---|---|
| A. Chance per tile, as `TreeBrush` and the first samples | no; trim or retry | as sampled | integer |
| B. Weighted random order: visit tiles in order of `draw / weight`, take a tree if no neighbour has one, stop at the quota (sequential random addition; a relative of the density map with self-pruning in Unreal PCG) | yes | weight carries rim, core, patches; same family as A | integer or `+ - * /` |
| C. Poisson-disk sampling (Bridson) with a radius that varies by depth, or a jittered grid | no; count follows radius | even spacing, weak rows and gaps, which the study finds matter | annulus draws need rejection sampling; `sqrt` suffices |

**Recommendation: B**; runner-up A with trimming. The quota decides it, and B keeps the sampled look: its weight is A's
chance. One wood has one look (broadleaf, conifer or cypress) mixed from 2-5 species.

**Capacity.** Without touching, random filling jams near 0.19 trees per tile (a known result for 2x2 squares on a lattice,
not re-measured here; the study saw about 0.2). Hand medians are 0.16, so a quota of 60 needs about 350-450 tiles.

## Quota
**What counts:** full-grown trees of the player's own woods, since only those are felled (`World::fellingStand`). Young
trees, stumps and other players' woods do not count. All lie within the **reach** of the storehouse (30 tiles, straight
line; calm ground is nearly flat), the nearest no farther than about 16. A woodcutter's own range is 10 tiles from the hut.

**Exact, or equal when short.** A wood that jams grows by a ring of tiles; then the next best centre is tried. If a player
still cannot reach the quota, every player is trimmed to the smallest count, last placed first, as calm ground does. Below
80 per cent of the quota the generator reports a failure.

## Calm ground and building room
**Woods are not building room.** Trees about 2 tiles apart leave no house footprint clear. Whether a house may be planned
*over* a tree (`canBeRemoved` of the tree objects) was not verified; slice 1 prints it and nothing here relies on it.

**At most 250 calm tiles a player** (of 1200) lie under the floor, preferring ground outside calm; the calm circle has a
radius of about 20, so a wood centred 16-24 tiles out straddles its edge. Everyone keeps at least 950. Calm ground itself is
unchanged: the meadow ran before and its heights stay.

**Rock.** The site choice takes a mask of reserved tiles, the same one `spreadCalm` takes as `blocked`. When rock is designed
it gives that mask from a pure function of `ElementInput`, which meadow and grove both call, as `generate()` already
recomputes `meadowCalm`. Until then the mask is empty.

## Walking stays open
A tree's tile stays walkable; its object only forbids the diagonal step across its top-left corner (`canStepDiagonal`,
`src/sim/include/kr/sim/walk_connect.hpp`; straight steps always pass). So the rule is local and exact: **a tree at (x, y)
needs (x-1, y-1), (x, y-1), (x-1, y) and (x, y) walkable.** Every forbidden diagonal then has a way round in two straight
steps, and no walk area changes. `treeFor` does not check this (`World::canPlantAt` checks part of it), so the wood operation
does. Small objects must not be `allBlocked`; a `diagonalBlocked` one follows the same rule. Test: `sim::labelWalkConnect`
gives the same areas with and without the grove.

**Touching trees.** Kept forbidden, as the brush and planting do. The rule is not what keeps walking open, so it can be lifted
for dense woods alone if they look thin: hand maps have side by side shares of 0.14-0.55 and reach 0.3 trees per tile.

## The operation and `treeFor`
**Operation in mapdoc**, for a later brush: `plantWood(stroke, display, area tiles, {variety, trees, seed})`, returning the
tiles planted. The caller owns the outline and the quota: a brush passes its tiles, the element its outline. The floor and
lanes are part of the shape and move with it.

**`treeFor` is not split.** It reads houses, units, locks and passability rules from a world. The element builds one
`mapdoc::DisplayWorld` from `stroke.data()` and `stroke.rules().sim` after the start place; woods add no house or unit, so it
stays valid. A tree is placed by `paint()` with a one-tile `TreeBrush` with `sapling` set, which takes its tile at any density.
`ElementInput` does not change. Unverified: that the world sees houses added earlier in the same open stroke (slice 2 checks).

## Numbers, the element list, `--without`
Section `grove` in `generator.json`: `startTrees` 60, `reach` 30, `clearRadius` 9, `calmTiles` 250, `tilesPerFarWood` 2500,
and `looks` (species indices per look; `map_objects.json` does not say which species is which, so slice 2 pictures them).
Variety densities and outline shapes stay in the code.

**List.** `generate()` turns its calls into a table of name, number and function: `meadow`, `start`, `grove`, each number
never reused. `GeneratorSettings` carries the switched-off set; `mapgen --without <name>` (repeatable) fills it, an unknown
name is an error. The game's panel does not offer it. `--without grove` leaves every height unchanged.

## Critical tests
- Equal settings give equal maps (existing test).
- 2, 8 and 12 players: equal full-grown counts within the reach, quota met, at most `calmTiles` of calm ground under floor.
- Walk areas equal with and without the grove; no tree inside a clear radius, on a reserved tile or beside another tree.
- `--without grove` leaves heights unchanged.

## What would prove it wrong
- Lit beside g2, g5 and g7, the dense wood reads thin under the no-touch rule.
- At 12 players on the smallest map the quota is regularly trimmed or the 250 calm tiles force woods out of reach.
- A woodcutter in a match cannot reach trees the map counted.
- The rock needs the groves placed first, so that a mask alone does not serve.

## Slices
| # | Result | Read / write (lines) |
|---|---|---|
| 1 | Element table, `--without`, print of the tree objects' `allBlocked`, `diagonalBlocked`, `canBeRemoved` | 600 / 120 |
| 2 | `plantWood` with variant B and the walk rule; species pictured; one dense wood per start, quota, numbers, tests | 1100 / 350 |
| 3 | Floor, open and clump varieties, two-wood starts, extras; one sheet beside hand-made places | 700 / 250 |
| 4 | Far woods; tuning against pictures | 500 / 150 |

Slices 1 and 2 follow the start place, which edits the same `generate.cpp`.

## Open for the owner
- **Dense wood without touching trees?** Recommendation: yes first, judged on the slice 3 sheet.
- **How much timber at the start?** Recommendation: 60 full-grown trees (the samples have 50-69), then judged in play.
- **May far woods be much larger than start woods?** Recommendation: yes, a reason to expand.
