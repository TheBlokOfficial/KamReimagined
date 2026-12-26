# Generator grove: direction and design review

2026-12-26, of [generator-grove.md](../generator-grove.md) ("note") against `direction.md`, the code and the installed game's maps.
Measured with throwaway scripts: 1025 storehouses on 141 multiplayer maps, and the calm ground's rules re-run with other draws.

## Verdict: build with changes, after the river is designed
One function that lays an outline, a floor and trees is right, and no finished code is thrown away. The machinery round it (exact quota,
trimming, two retries, calm budget, rock mask) solves cases that do not occur on our meadow. During this review the owner put the
river first and the grove's design on hold (`docs/direction.md`, order of elements), so nothing here starts before the river's design.

## Strongest alternative
**The second samples' recipe as it is, with a band instead of a quota.** Lay floor, bunches and trees as
[groves.md](../../recon/generator-recon/groves.md) "Second samples" records, count the trees, and if the count is outside the band
scale the outline by `sqrt(target / count)` and lay it again before writing. It keeps the look already tuned by eye. Cost: about 250 lines
and a few more passes over some 500 tiles; the count is similar, not equal. Choose it if finding 3 cannot be settled in a picture.
Age of Empires II takes the simple road too: its map scripts place a set number of objects for every player within a distance range
([attributes](https://docs.racket-lang.org/aoe2-rms/attributes.html)), with no balancing between players afterwards.
Pasting groves cut from hand-made maps would look right by construction, but needs a cutting tool, and it carries other authors' work.

## What the code says

| Question | Answer |
|---|---|
| Houses over trees | No. In `mapelem.dat` all 13 species, at every stage, have `canBeRemoved` 0, `allBlocked` 0, `diagonalBlocked` 1; `groundAllowsHouse` (`src/sim/src/build_query.cpp:144`) refuses them. Every stump is removable, so a felled wood becomes building land |
| Harm of 250 calm tiles | Small. `mapgen` reports 99.6-99.8% of the ground outside calm also passes the house rule, so on today's meadow a wood costs the same room wherever it stands |
| World in mid-stroke | Works. `Stroke::data()` is the live document, and `DisplayWorld` builds houses, units and roads from it; `src/mapgen/src/start_place.cpp` does so |
| Its cost | A whole generation takes 22 ms (141, 4 players) and 140 ms (256, 12), with at least two such builds in it, so one more is under 11 and 70 ms. Once per map is fine, once per wood is not |
| The four-tile rule | Sound for any number of trees. Trees never change which tiles are walkable, and each forbidden diagonal keeps both two-step ways round, which use straight steps no tree can block. 400 random maps with every allowed tree planted at once: no area changed |
| 60 trees in hand-made maps | High. Full-grown trees within 30 tiles, nearer to this storehouse than to another: median 33, quartiles 20 and 43; 7% of starts have 60 |
| Similarity in hand-made maps | Loose: on the median map the richest start has 2.2 times the trees of the poorest |

## Findings
1. **[major] `generator-grove.md:109` — 60 trees is not the hand-made start.** "The samples have 50-69" counts our own samples. One tree is
   one trunk, one trunk is two timber: 40 trees give 80 timber, which builds one each of 19 house types, beside 50 timber in store,
   and a planted tree is grown after 7800 ticks. *Fix:* `startTrees` 40 in lines 77 and 109, with the hand-made figures above as the reason.
2. **[major] `:39-41` — exact and trimmed to the poorest is more than "similar".** One cramped player would strip trees from everyone, leaving
   bare floor, and "smaller or larger" disappears. *Fix:* replace the paragraph: each player's wood aims at 40 and is accepted from 32
   to 48; below that the next centre is tried; when none serves, the generator reports a failure. No ring growth, no trimming.
3. **[major] `:28-32` — near the jam the weights stop working, so B does not keep the look.** Random filling jams at 0.189 (re-measured). With weights
   1 and 0.22, core and rim come out 0.16 / 0.07 at 60% of the jam, 0.19 / 0.15 at 90% and equal at 100%. The note's 0.16 is 85%:
   an even carpet, the fault already seen in sample A. *Fix:* size the wood for at most 0.12 trees per tile (about 350 tiles for
   40), make glades, lanes and empty bunches weight 0, which means never visited, and add the samples' rule against a third tree in line.
4. **[major] `:35-37` — a straight line counts trees across a river.** With the river laid first, a wood 20 tiles away can be out of reach.
   *Fix:* a tree counts only if its tile has the same `walkConnectAt(..., Walk)` area as the tile below the storehouse's entrance, read from the display
   world the element already builds; a centre on another area is refused.
5. **[major] `:13`, `:37`, `:77` — the distances contradict each other.** A wood of 350 tiles has a half-width of about 10. Centred at 12 it is cut by the
   clear radius of 9; centred at 24 its far side is at 34, past the reach of 30, so the quota fails there. *Fix:* drop `reach`; ask for the nearest
   tree 9 to 16 tiles from the storehouse (hand-made: median 9.5, three quarters within 13) and count the whole wood.
6. **[major] `:98-103` — two slices of plumbing come before the first picture that can be judged.** The floor, half of the owner's decision, arrives in slice 3.
   *Fix:* the first slice is one dense wood with its floor at every start, beside g2, g6 and sample A.
7. **[minor] `:47-49` — the 250-tile cap is a number without a job.** A floor of 370 tiles covers 0-11 calm tiles in the median case,
   143 in the worst one simulated. *Fix:* remove `calmTiles`; among centres that fit, take the one covering the least calm ground.
8. **[minor] `:12`, `:51-53` — the reserved mask is not needed here.** River and rock are called before the grove, which reads the ground:
   `treeFor` already refuses water, rock and deposits. *Fix:* delete both passages; add that the floor repaints only a vertex whose kind is
   still the meadow's grass, since a floor painted blindly would cover a bank or a rock's foot. The calm ground may still need such a mask.
9. **[minor] `:67-69` — `plantWood` in `mapdoc` serves a brush nobody has asked for.** *Fix:* keep it a function in `src/mapgen/src/grove.cpp` and
   move it when the brush is wanted.
10. **[minor] `:25` — equal keys are undefined.** *Fix:* one draw per tile in row order, sort by `(draw / weight, tile index)`. `/` is allowed
    by the arithmetic rule, so the result is the same on every machine.
11. **[minor] `:29` — woodcutters may replant another look (uncertain, not seen in play).** `treeTypeOf` takes the species from the floor's kind: grass and moss
    give species 0-6, grass-dirt and dirt 8-12. *Fix:* when the species are pictured, pair each look with a floor that regrows it.
12. **[minor] `:45`, `:60`, `:74`, `:100` — settled questions.** *Fix:* put in the answers above and drop the flag print. Among the "stones", objects 8
    and 9 are `allBlocked`; name them as excluded.

## Left out of the first slice
Open wood and clumps, two-wood starts, far woods, young trees, small objects, looks in the data file, ring growth, trimming, the mask, the
`mapdoc` operation. The table and `--without` stay, as `generator-structure.md` promises them with this element, but as one small commit.
Numbers needed: `startTrees` and `clearRadius`.

## What would prove the design wrong
Cheapest experiment, before any table or numbers: lay the dense wood by weighted order at the place of sample A and light it beside g2, g6 and
sample A. If it reads as an even carpet or thinner than the sample, take the alternative. Later: with the river in, if more than one start in
a hundred finds no centre at 12 players on the smallest map, groves need a place before the river, thus a plan.

## Numbers a test should pin
- 2, 8 and 12 players, a few seeds: each start has 32-48 full-grown trees in its own wood, all in the storehouse's walk area.
- No tree nearer than 9 tiles to a storehouse; the nearest at most 16.
- `Walk` areas are the same tile sets with and without the grove; heights are the same (one line in the same case).
- Not pinned: densities, outline, species, and touching trees, which `treeFor` already refuses.
