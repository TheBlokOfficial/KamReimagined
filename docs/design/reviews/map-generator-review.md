# Review: map generator, first version

Subject: [map-generator.md](../map-generator.md), code at `bcb962f2`. Read by hand and checked with arithmetic; nothing
was built or run. `MG` = map-generator.md, `EG` = editor-generator.md.

**Verdict: request changes** (1 blocker, 9 major, 9 minor). The direction is right: a plan first, components, acceptance
on the real rules, integers, a pure function. Not ready is the step between the plan and the terrain: the geometry that
separates players is named but nobody computes it, and some numbers exclude each other. All of it can be fixed in the
note, without new research.

## Blocker

**B1. `MG:50-51, 109-122, 128-132`: no step computes the separation lines, and corridors stamped into rock cannot give
the map described.**

- L1 yields places and links, M1 stamps them, and B1 routes a river "along the middle of its separation". Where that
  line runs, that it crosses each link exactly once at a narrow, and that it reaches the map edge or another barrier is
  stated nowhere. A least-cost path that prefers the grain can cut a home off or cross a link elsewhere. The closing
  check then rejects, and a reroll has the same weakness.
- The area does not add up. A 1v1 at 128 has 16,384 tiles, 75 % is about 12,300. Two homes of radius 25 give 3,900, and
  four links of 80 x 15 give 4,800, together 53 % before overlaps. The rest becomes "scenery", mostly rock. Corridor
  area grows by about edge^1.5 and the map by edge^2, so a larger map gets more rock, not "calm ground" (`MG:102`).

*Fix.* Make the plan a partition: ground is open unless a border closes it. Replace the recommendation of section 3 with
"M2 for regions, M1 for ways", and `Separation` in section 1 with a border between two regions:

1. Place home centres. Give every vertex to a region by a multi-source integer Dijkstra with noisy step cost: one home
   region per player (capped by walking cost), one field per team (what is left on its side), and a shared middle when
   the topology asks for it.
2. The common border of two regions is an ordered vertex path. Type it: enemy field to enemy field is a **cut**, home to
   field a **rim**, home to an enemy region **closed**, ally to ally open or a rim. Borders end at the map edge or at a
   junction with other borders, so the network is closed by construction.
3. Choose crossings on the cuts and entrances on the rims by arc length, with the minimum spacing.
4. Bend each border piece between those fixed points by low-frequency noise inside a band of about 8 tiles, then sweep
   the barrier core along it, through the first and last vertex row or column where it meets the map edge.
5. Route links afterwards, field centre to crossing and entrance. M1 stamps them as a **protected minimum width**.
   Scenery may then fill open ground outside the stamps up to a budget (the 25 % not walkable, barriers included) and
   gives the narrowing towards homes.

The plan stays the source, leaks become bugs instead of bad luck, and the 75 % is met on every size.

## Major

**M1. `MG:80, 118-119, 146-151, 248-256`: the numbers of a home exclude each other.** The entrance is 14 tiles from the
centre, but iron is 20 +/- 4 away with ore up to 11 tiles behind the mine, and the buildable floor of 2,000 tiles alone
is a disc of radius 25. With the rim at 14 the iron lies outside the home; with the iron inside, the check "a flood
stays inside the home radius" has no radius to use, because only the core's 8 is given.
*Fix:* add "home region: at least 2,000 tiles including the massifs, walking cost at most about 28" to the table.
Entrance distance: at least 20 and outside every deposit of the kit. Give the buildable floor as 1,300 inside the
region, and keep 2,000 within 40 tiles as a reported measure (the measured 2,485 counts ground shared with neighbours).
Homes at least 50 apart. Check of the outline at inset 24: 8 players at 190 give 71 each, at 161 (0.85) 56; 12 at 232
give 61, at 197 only 50, so 12 players have no room for jitter at the lower limit.

**M2. `MG:75, 79, 120-121, 257`: "two routes that share no narrow" cannot hold with one entrance.** An entrance is a
narrow (`MG:49`), so a 1v1 home with one entrance fails for every candidate. "Except where the matchup has one crossing
by design" has no such matchup in the table and contradicts `EG:75`.
*Fix:* count routes from field to field over the crossings of the cut only, at least two, and delete the exception. A
home has 2 entrances; 1 only for a reserve home with an ally's region in front.

**M3. `MG:77-86, 257, 222`: gates and counts cover only two equal teams, while the page offers 2-12 players, free for
all and 3-4 teams.** "A way to the nearest ally" fails or is undefined in free for all and in 1v1; crossings for 2v2v2,
FFA and 5 players in 2 teams are missing; "in range", "farther than one group covers" and "not much farther" have no
values. Also 4v4 gets fewer crossings (3-4) than 3v3 (4-5), against "slightly more than the defenders can watch"
(`EG:76`).
*Fix:* one rule instead of a table: crossings of a cut between two teams = players of the smaller side + 1, plus 0 or 1
at random (2-3, 3-4, 4-5, 5-6). With three or more teams or FFA, 2 per pair of neighbouring regions, or 2 per side of a
shared middle. Spacing at least 25 tiles along the cut (compare with the bow range in the unit data). Ally gates apply
only to teams of two or more: ally distance at most 1.5 times the nearest enemy's, and the way stays on the own side of
the cut. Add to acceptance: with all crossings closed, allies still reach each other.

**M4. `MG:32-33, 36-39, 144, 161-163`: the pass order contradicts "nothing later writes in homes" and "a pass reads only
earlier passes".** Pass 5 writes the plain kinds and base heights of every vertex, homes included, after pass 4 has
flattened the core and proved the mine sites. Sites depend on slope (25) and on roadable kinds at the foot, houses on
slope 18, so ground written later can spoil proven sites. The rough sketch of the land (`EG:159`) is absent, so nothing
decides why a separation is a river here and a ridge there.
*Fix:* insert pass "1b Relief" after the layout: low-frequency base height plus high/wet values per region, flat inside
the home core and along mine feet. It feeds the choice of river or ridge. Pass 5 then writes kinds only, and in homes
only grass, grass-dirt and dirt. Prove sites after the pass 5 content, not in pass 4. In layer terms the relief belongs
to the slot "ground", written as constants.

**M5. `MG:56-63, 130-132`: the mask contract does not describe a river, and one value means two things.** At 192 "must
place" and below 64 "must place nothing" leaves a component only edge noise, yet section 4 has the river find its own
path, width and ends. Low values mean both "not wanted" and "a crossing that must stay open". For groves "must place" at
every vertex is a solid wood. The climate that `MG:160` promises is missing from the signature.
*Fix:* the composer decides path and width and rasterises the band; the component decides cross-section, bank, bed,
heights and ragged edge from the distance to the mask's edge. Signature:
`fill(const VertexMask& area, const VertexMask& keepOpen, Climate, std::uint64_t seed, const TerrainBelow&, Content& out)`.
`keepOpen` is absolute, one vertex wider than the way it protects, and empty for a hand mask. Each component states its
meaning of `area`: barrier, 192 = closed; grove, density; ground, strength. A hand-painted wood or river then works from
mask and seed, without a plan.

**M6. `MG:88-91, 258`: the choice among candidates is undefined and pulls towards sameness.** The penalties have no
units or weights. "Within 10 % of the best" is empty when the best scores 0, which leaves the most regular plan every
time. A new attempt (`MG:183`) redraws traits, so hard ones (river, shared middle) fail more often and vanish quietly.
*Fix:* turn penalties into limits (spread between teams under 25 %, as in `MG:251`) and draw uniformly among all
candidates that pass; no score. Keep the traits for the first 5 of 8 attempts. The report and contact sheets print the
traits, and the slow test prints the accepted share per trait. For each topology write one line on how it makes regions
and cuts: front line = one cut edge to edge; shared middle = a middle region, cuts between neighbours closed; ring =
cuts between neighbours plus an impassable centre feature.

**M7. `MG:171-185, 202, 258`: the failure ladder has no bounded cost and no answer when nothing was built.** Eight
attempts, 12 candidates and a repair per fault, each checked on a `DisplayWorld`, do not fit 2 s; a display world build
is 4.7 s at 1024 (`editor.md:103`), so about 0.3 s at 256 by area. When no plan passes the gates (12 players at 128),
there is no "attempt with the fewest failed rules" to load.
*Fix:* at most 8 built maps in total; one repair round per map, then one re-check. Reject early on a bare
`sim::PassabilityCache` and `mineSiteOfTile`; build the `DisplayWorld` once, for a map that passed. `GenerateResult.map`
becomes optional: without a valid plan nothing is loaded and the page says the map is too small, before the run when
`edge^2 / players` is under about 3,000.

**M8. `MG:270-282`: the prototype does not contain what later slices build on.** The plan arrives in slice 5, yet slice 3
closes "planned crossings" and slice 4 places homes from it, so slices 1-4 rest on a layout that slice 5 throws away.
Pictures come only in slice 2, so nobody can judge slice 1 except the owner by clicking. Mine sites come in slice 4, so
the first button gives an unplayable map.
*Fix:* see [Slices](#slices).

**M9. `MG:133-139` and recon section 0.2: rock and water do not close the same width.** A tile with two walkable corners
is walkable when its lowest-order kind is (`passability.cpp:25-36, 47-64`). Water has a negative order and wins, so such
a shore tile is closed. IronMount, GoldMount and Stone have orders 19-21, above grass, so the tile stays open: a
one-vertex rock line leaks even when straight, not only diagonally. N vertices of water close about N + 1 tiles, N of
rock N - 1. The disc of 3 is enough for both, but every width given in mask vertices is wrong by up to 2 tiles, and a
4-wide crossing in a river shrinks to about 3.
*Fix:* define all widths of ways in walkable tiles measured on `PassabilityCache`, convert per material when
rasterising, and correct the recon sentence. Pin with a test: straight, both diagonals and a 1:2 slope, in water and in
IronMount, core 3, flood on both sides; and the clear width of a crossing.

## Minor

1. `MG:149-152, 177, 250`: "3 legal sites" can be one place shifted by a tile. Count sites that can stand together. The
   iron mine's bottom row is 3 tiles, gold 2, with a one-tile gap: a straight foot of at least 11 and 8 tiles, the first
   mountain row under 25 Remake units above the foot, two free rows in front joined to the storehouse. Put these in the
   table and pin them with a test.
2. `MG:133`: barren ridges are IronMount and GoldMount, and every horizontal south edge of them gives mine sites without
   ore (`mine_sites.cpp:22-28`). Near homes the build panel offers dead mines. Use Stone kind without a deposit for
   ridges within reach of a home, or keep their south edges uneven.
3. `MG:199`: the key has no candidate, so 12 candidates of an attempt draw the same numbers. Use `nonce = attempt * 256 +
   candidate`, and store the winning attempt and candidate with the seed, otherwise a single pass cannot be rebuilt.
   Reserve a seed per pass in the settings (`EG:184`), derived from the main one now.
4. `MG:100, 246`: "edge ratio" has no reference. Use `edge / recommendedEdge(players)`. Scale the wavelength of the
   middle-level noise with the region size and set the number of groups per region, not per area; this is what keeps a
   large map from becoming scatter. Apply it from slice 1, since the page offers the size there.
5. `MG:190-191`: "no `mapdoc` types, so a later lobby use replaces only the writing" is not true: the component writes
   through a layer writer that `mapdoc` publishes, and acceptance uses `canPlaceHouse`, `DisplayWorld` and `checkMap`.
   Let components fill a plain `mapgen` struct of arrays, converted to `mapdoc` in one file, and drop the lobby claim: a
   host that generates runs in `game`, which may use `mapdoc`. A mask layer is likewise run by `game`, because `mapdoc`
   must not know `mapgen`; say so in the layers note.
6. `MG:53-55`: offers with weights by traits are speculative with one river and one ridge. Start with a plain choice from
   relief, grain and the enabled set; add offers with the third barrier component. Keep only `fill`.
7. `MG:224-225`: `replaceMap` on the resize mechanism must also recompute teams for do, undo and redo (`replay` does not,
   `history.cpp:100-116`), return `resized = true` even at equal size (with `rebuild` alone the renderer is skipped,
   `editor_screen.cpp:638`), put the camera on the first start, and keep title, author and description. State what it
   does with a layer stack before layers slice L7: drop it to one layer, as resize does.
8. `MG:202-204`: decide the thread by a number: a worker when a run at 256 takes over 200 ms in the headless report. A
   `std::jthread` loader is the precedent (`application.cpp:253`). While it runs the document takes no edits; the result
   is applied on the UI thread as one step; leaving the editor drops it. The input is const data, so nothing else
   changes. The noise goes to `core`, as it needs only `Fixed` and the RNG.
9. `MG:259`: the standard start's wares are `TODO`, and slice 1 cannot place a start without them. Measure them on the
   installed multiplayer missions before the ADR.

## Walkthrough

As the note stands, and with the fixes applied:

| Step | 1v1, 128 | 2v2, 135 | 4v4, 190 |
|---|---|---|---|
| Homes | fit | fit | fit at 71 tiles each; at 0.85 size nearly no jitter |
| Corridors | about half the map is rock (B1) | same | same, less visible |
| Crossings | impossible with one entrance (M2) | 3-4 about 30 apart, fits | fewer than 3v3 (M3) |
| Barrier | path undefined; with B1 one cut, 2-3 gaps | one cut, 3-4 gaps | one cut of 190-270 tiles, 5-6 gaps |
| Rims | entrance nearer than the iron (M1) | same | same; ally rims may stay open |
| Mines | foot length not given (minor 1) | same | same |
| Acceptance | likely runs out of attempts | often passes | often fails on ally distance without a value |

A river reads as a river when it enters at a map edge or a ridge, bends at a scale of 20-40 tiles, narrows at crossings
and is one piece per cut; a ridge when its height rises from the edge of the mask to a crest line and its width varies by
at least a third. Put both in section 4 as the criterion for the contact sheet.

**Does the plan decide?** With B1 and M5 yes: noise only bends borders inside a band and roughens edges. As written, the
least-cost path and rerolls decide more than the plan.

## Slices

| # | Slice | Read / write |
|---|---|---|
| 1 | Module, plan types (regions, borders, narrows, links), layout for any teams, partition, relief, plain river and ridge with gaps, home kits with legal mine feet, start, plain ground, some trees, cheap check with at most 8 maps; **headless tool: `.krmap`, plan picture, terrain picture, report** | 1300 / 1500 |
| 2 | **Button**: `replaceMap`, Generator sub-tab, result text; the owner's first look | 700 / 450 |
| 3 | Contact sheets, moved measures, full acceptance and repairs | 800 / 600 |
| 4 | Traits, candidates, limits, share per trait | 400 / 500 |
| 5 | Ways: protected widths, narrowing towards homes, scenery budget, middle-level groups, scale classes | 500 / 500 |
| 6 | `fill` interface; river and ridge that hold up on a sheet | 600 / 700 |
| 7 | Homes that look grown (massifs from ridges), ground and groves | 700 / 600 |
| 8 | Output to generated layers, after layers slice L7 | 600 / 300 |

Slices 1 and 2 follow each other at once. Slice 1 is the largest; if its map shows more than this, cut trees and relief
variation, not the plan or the pictures. The worker thread joins the slice in which the measurement passes the limit.

Tests worth writing in slice 1: same settings, same map bytes; the closing test of M9; mine feet accepted by
`checkHousePlan`; cut closed separates enemies and leaves allies joined, over a few seeds and team splits.

## Owner questions

- **Ask now:** 1 (standard start; agree), 6 (**disagree:** 2 entrances, 1 only for a reserve home, because one entrance is
  the single crossing the owner calls a stalemate), 7 (**disagree on 4v4:** 5-6 crossings, reached by 3-4 ways of different
  length, instead of 3-4 crossings).
- **Ask later:** 12 when masks are built; 14 with slice 8 (before layers the run replaces the map and undo brings it back,
  so no dialog).
- **Take, and list in the report:** 2 (load the best map and list its faults, but load nothing when no plan fits), 3, 4, 5,
  8, 9, 11, 13. 10 is already settled by the direction as a starting value.
