# Generator scenes: design review

**Adopt with changes** for [the note](../generator-scenes.md): 3 blockers, 9 majors, 6 minors. "Host first, coal fills it"
(B) is the right variant. As sliced it mostly moves the same pieces closer together, because the mountain, which makes the
picture, comes third and as thin added arms.

`N:` is `generator-scenes.md`; code is under `src/mapgen/src/`. Read: the note's subject files, six pattern-book pictures,
`coal-compare.png`, `sketch-merged.png`. No map was generated and nothing was timed. Figures marked *derived* are
arithmetic on constants in the code; *proposed* ones are starting values.

## The five questions

1. **Does it reach the look?** Not in this order. In all six coal pictures seen (0046, 0174, 0186, 0190, 0192, 0201) the
   view is carried by a broad body of rock, coal lies on a floor in front of or inside it, and in five that rock is itself
   ore. The generator has that body beside every home, the mine massif, but the note keeps coal off its front (N:103,
   N:126) and leaves its hexagon shape alone. Better: **make the home's ore mountain the host** (findings 1 and 2).
2. **Template?** No table of cases. The risk is one recipe run 2 to 4 times a home, 16 to 32 times on an 8-player map:
   always a field, a collar, a host, arms, frames, calm (finding 9).
3. **Against the code:** findings 3 to 8 and 10.
4. **Slices:** recut below. The greatest visible gain is the mountain's body and outline; it needs the earth first.
5. **Tests:** last section.

## Blockers

1. **N:102-103, N:126: the best host is excluded.** Ore rock meets the coal floor directly in 0174, 0190, 0192 and 0201.
   The code repels coal from mine fronts (`homes.cpp:338-351`, `:388`, `:411`) only because a field filling up to the
   front took its straight edge (`:336-337`). Coal is walkable and roadable, so it does not block a mine. Change: "The
   first host tried is the home's iron or gold mountain, front included. The front's level rows are earth
   (`homes.cpp:302`, today grass); coal starts at least 3 vertices below the foot row, at a distance varied by noise."
   `free()` then admits `kWalked` rows from the third on, for coal only.
2. **N:105-107, N:34-36: arms do not make a large form.** A rock vertex reaches its full lift only at depth 4
   (`homes.cpp:805`), so rock 3 to 6 thick never gets there: arms alone are low walls. The outline recipe already
   measured on hand-made maps, a spine with discs of radius 2-3 and 2 to 4 arms of 8 to 14
   ([mountain-shape](../../research/kam-remake/mountain-shape.md), Recipe), is not used, although the handover lists
   hexagonal outlines among the tells. Change step 3 to: "**Body.** The massif's rows and flanks become a body from that
   recipe round the exact ore core and foot, median half-width about 4; its arms are drawn towards or away from the
   field. Separate arms only continue a ridge or a body."
3. **N:101, N:168: a fixed split into 3 or 4 fields contradicts the owner's decision and the measurements.** Hand-made
   maps have a median coal patch of 170 tiles and 327 tiles a player
   ([foundations](../../recon/generator-recon/foundations.md), section 4), so about two patches; "50 to 120" is
   by eye. The owner wants several small fields as the usual choice and a large one on wide town ground, following from
   the ground. Coal must also lie near the mines, on which the note is silent. Today the centres of coal are sought about
   23 and 27 tiles from the start, gold and iron 20 and 25, each at any angle, so coal and iron can end about 50 apart
   (*derived*, `homes.cpp:136-137`, `:224`, `:764-765`). Replace step 1 with:
   - "Mines first. A field's seed is scored by **walking** distance to the home's nearest gold and iron fronts, then by
     the host, then by distance from the start. Coal beyond the limit L of both metals is refused; L is measured first."
   - "A field grows while the ground near its seed has room; what does not fit starts the next field. Size follows the
     free ground at the seed, tilted by a draw; the report prints the number and sizes."
   - "The total is one number per map, derived from the metals and the start setting, equal for every home and
     independent of the form."

## Major

4. **N:107: "refused over ways" cannot be done.** Ways are routed after `buildHomes` (`generate.cpp:123-124`), round
   whatever rock stands. A body can therefore seal an opening: the flood finds no parent, the way shrinks to one point
   (`barriers.cpp:421-433`) and `accept` sees only whether homes are connected at all, so the map passes with one mouth
   fewer. Change: "Before rock is added, a flood from each region's seed to its openings is taken on the mask; an arm that
   cuts one off is dropped", and `accept` fails an opening not reached from both its regions.
5. **N:140-141: "dropped first when `buildable` fails" has no place to happen.** `buildable` is known only at the end of
   `accept`, and there is no repair round, only up to 8 new maps (`generate.cpp:117-140`). Change: the scene pass keeps a
   budget. A home region is about 2000 tiles and 1300 must stay buildable; with two massifs of 150 to 200 and 86 stone
   tiles some 200 to 300 remain (*derived*, upper bound). So **at most one scene per home adds rock**, other
   fields only use what stands; added rock shrinks per attempt as the chains do (`chains.cpp:237-240`).
6. **N:109-111: the collar "as in the hand-made pictures" is not in them.** In 0186 and 0201 one mountain meets earth
   inside and grass or sand outside. In the code one outline does keep one kind (`tiles.cpp:229-249`), because a change
   along it puts three kinds on a tile. Where rock meets a river the outline runs on along the banks, so one coal field
   could turn a whole river's shore to dirt and remove its beaches. Dirt has a transition to every hard kind used. Change:
   "The rim of iron and gold mountains is earth wherever it touches a scene; an outline that also holds water is counted
   first (share of maps, length). If over 1 in 10 (*proposed*) carries dirt more than 15 tiles from its scene, a stretch
   rule is designed before slice 1 merges." The outer rim then gets worn grass beyond the one earth vertex.
7. **N:120-125: choosing and stamping cannot simply be split.** `massif()` finds free ground through `stamped` and
   `keepOpen`, which earlier massifs fill as they are stamped (`homes.cpp:284-310`, `:567`); chosen first, spots overlap.
   Stone is also laid before the coal, nearer the start, and can take the hollow. Rock added at a massif is refused by
   nothing and would overwrite ore cells, since stamping skips barrier vertices (`:264`). Change: "Planning reserves each
   massif's core, foot and front, then each field with its earth, in a mask that later choices, stone and arms respect."
8. **N:112, N:142: `walk` is a straight line in the code** (`homes.cpp:148`), so coal behind a mountain counts as near.
   "Quota and walk stay equal" is then false as soon as rock is added. Change: one flood per home, capped at 45 tiles,
   after rock is planned and used by both field seeds and the report.
9. **N:99-114, N:145: how sameness is prevented is not checkable.** Closed bearings with 0 allowed does not help when the
   massif always stands at coal's distance. Change: "At most one composed scene per home; whether it adds rock, uses
   standing rock, water or nothing is an outcome of the ground. The report gives per map the host (ore mountain, ridge,
   water, none), held bearings, opening direction and field count. Over 50 maps no combination of host, opening side
   (4) and one or several fields holds more than a fifth of the scenes (*proposed*)." A report line, never a quota.
10. **N:135-136: the 3/4 floor is too low and counts coal nobody can reach.** `accept` counts every coal tile within 45
    tiles, also a neighbour's, and asks for one reachable tile (`accept.cpp:143-174`); more fields make a partial loss
    likelier. One home may hold 278 tiles and another 370, against the rule of equal amounts. A 370-tile
    quota also needs about 335 to smelt its metals (*derived* from mean stages 2.66 coal, 3.77 ore), so 278 is short by a
    sixth. Change: count coal per field and owner, by walking; each home at least 340 of 370; homes within 5 %, by
    trimming to the least.
11. **N:9-11, N:49, N:105: eye estimates contradict measurements already in the repo.** Long axes of mountains are
    east-west 46 %, `\` 21 %, `/` 16 %, with no preference for the tile diagonal, and coal lies in bays less often than
    on average ground (2.5 % against 5.8 %, mountain-shape section 2). The pattern book shows chosen views, so bays may
    still be wanted, but as one outcome. Change: drop "preferring the NW-SE grain"; an arc's direction comes from the host
    or a free draw; coal **in front of** a mountain is as usual as coal in a bay. Cite both documents under Sources.
12. **N:156-161: the first two slices show little.** S1 alone changes only fields that happen to lie by rock, while growth
    is still priced away from massifs (`homes.cpp:411`). S2 puts fields beside today's hexagons. S3 holds the gain and its
    size (900/500) also includes the riskiest refactor. Recut as below.

## Minor

13. **N:114, N:128: calm has two masters.** The sketch already makes calm places. Cut the disc or wedge: frames and dirt
    noise read the sketch's `rough`; add calm later only if pictures lack it.
14. **N:20-22 against N:102:** the back of a massif as host puts tall rock south of the coal and hides it. Weight a host
    south of the field down, instead of lowering its arms afterwards.
15. **N:26: "water comes right up to rock with no strip"** contradicts `tiles.cpp:127-143`, which opens ground along their
    contact beside soft ground. State it as not covered.
16. **N:59-60, N:128: cypress lines need more than `ground.cpp`.** `pickSapling` draws any species of the ground's type,
    so a slice for lines needs a way to name the species. Leave lines out of the first groves slice. First timber is
    planted 11 to 16 tiles from the start whatever the scene (`ground.cpp:200-236`) and should prefer a frame seed.
17. **Random draws.** Subjects are `player * 8 + 0..5`; four fields and arms run into the next player's. Add
    `Pass::Scenes` at the end of the enum, so that other passes keep their draws.
18. **Performance** is plausible but unmeasured. Growth clears a whole-map array for each of up to 40 seeds
    (`homes.cpp:416`); four fields for 12 players on 256 and 8 attempts multiply that. Floods are capped at 45 tiles and
    bodies planned once per attempt; budget: at most 15 % more time per map at 256 with 12 players (*proposed*), read from
    `mapgen --stats` in release, on an idle machine.

## Recommended slices

| # | Slice | R / W | On the picture |
|---|---|---|---|
| 0 | Measure on hand-made maps (table below); no code in `src/` | 300 / 150 | none; numbers |
| **1** | **Coal floor at the ore mountain**: seeds by walk to the mines and by rock, size from room, coal allowed at rock, front and rim in earth, equal amounts, invariant tests | 1700 / 350 | One brown floor from the mountain's foot through the coal into meadow |
| 2 | **Mountain body**: massif outline by the recipe round its core, reservation mask, opening check, one bay or arm where the budget allows | 1900 / 500 | A large bent form ruling the view: the greatest gain |
| 3 | Clumped groves, one family, map-wide; clumps at a floor's open end | 500 / 250 | Woods with cores; openings framed |
| 4 | Ridges and water as hosts; the chain score towards homes | 900 / 300 | Homes whose scene is not a massif |
| 5 | Satellite rocks, echo lines; calm if still missing | 600 / 200 | Middle and small forms |

Slice 1 comes first although slice 2 shows more: without the earth and the seeds a new mountain still repels its coal and
keeps its grey collar. It is a thin whole scene and does not split `massif()`. Each fits one agent; if slice 2 grows, the
bay is cut, not the outline. Slice 3 can run beside 1, since it touches only `buildGroves`. Judge 1 and 2 by crops beside
hand-made ones, one crop per home over at least 12 seeds, not chosen for beauty. Before slice 1, settle the open trap in
the handover: a script found a start without an iron site on 4 of 36 maps that acceptance passed.

## Measure first

| Number | Why | How |
|---|---|---|
| Walk from coal to the nearest gold and iron mine site, median and p90 per start | sets L in finding 3 | hand-made `mp_build` maps |
| Coal field size with patches under 3 tiles apart joined; fields per start; against free ground there | replaces 50-120 and the fixed count | same |
| Gap between coal and rock where under 6 tiles; share of fields near rock | 1-3 tiles of earth, up to 4 filled | same |
| Buildable tiles per home, median and p10, on generated maps | rock budget of finding 5 | `accept`, printed also when it passes |
| Outlines holding both rock and water, and their length | finding 6 | generated maps |

Opening width (4-8), frames and calm share (25-40 %) may stay estimates: they are judged on the picture.

## Pin with tests

On the four settings of the existing transitions test unless said otherwise; a violation count is zero.

1. Corners of a tile holding coal are coal or dirt only; no rock, water, grass or sand corner on the eight tiles round a
   vertex of coal kind.
2. Between a coal tile and iron or gold rock within 4 tiles, on the straight line, every vertex is coal or dirt.
3. Every home has at least 340 coal tiles that are its own and reachable on foot; homes differ by at most 5 %; coal units
   cover gold plus twice the iron **per home** (today only the map's sum is tested). With the start setting the first
   number becomes 92 % of the quota.
4. Every field lies within L, on foot, of a gold or iron mine site of its home.
5. Every opening is reached from both its regions; no leak (exists).
6. At least 3 legal sites per metal and no idle mine site (exist), extended to seeds whose mountain has a bay.
7. `[slow]`: acceptance stays at 92 % or more and average maps built rises by at most 0.3 (*proposed*); neither floor is
   lowered to fit a slice.

Not to pin: arm count, curve, clump density, composition shares.
