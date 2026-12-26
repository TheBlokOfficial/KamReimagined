# Generator river: direction and design review

2026-12-26, of [generator-river.md](../generator-river.md) ("note") against `direction.md`, `strategy.md`, the code, the two recon notes and
the finished picture samples (commit `411b5a13`, throwaway). Placement rules were worked through with throwaway scripts, 400-4000 draws
per case, at the recommended map size; they model seats and the course, not the calm ground's spread.

## Verdict: build changed
A river is worth building and one map-wide course is right. Three things in the note are not: placing it by each bank's share of ground, sand
fords as the first crossing, and areas and borders before anything reads them. With seats first and walkable shallows the first slice is
smaller than the note's and already is the river the owner described. The samples do not yet reach the hand-made rivers, so the look is open.

## Strongest alternative (recommended)
**Seats first, then the river through two gaps between them.** Seats go round today's ring, turned by the seed. Two gaps are chosen, between
teams if there are any and about opposite each other, and widened. The river enters the map through one, leaves through the other, and is free
in between. No bank share, no areas, no redrawing because a bank is too small. Worked through 14 cases (1v1, 2v1, 3v1, 5v1, 3v2, 6v2, 9v3,
4v4, 6v6, three teams of 4, four of 3, free-for-all with 5, 7 and 12): seats that keep 22 tiles from the river and have the nearest enemy at least
1.2 times as far as the nearest ally were found within 16 turns of the ring in every case.

Cost: about the note's first slice without its shares, seat arcs and river redraws. Given up: a river truly indifferent to the players, because its
two ends are chosen by them. Both outside examples work in this order (finding 5). It is variant A without its areas.

Other ways out: cutting whole river scenes from hand-made maps looks right by construction, but fits no player layout and needs a cutting
tool; keep it for bends and crossings if the drawn look fails. Building no river until rock exists is safer for the look, against the owner's order.

## The note's variant C, case by case

| Case | What happens |
|---|---|
| 1v1, 2v2, 4v4, 6v6 | Works, but every line that halves a square passes through its centre. Equal shares therefore always give a river through the middle |
| 3 players (2v1 or free-for-all) | On 20% of seeds no seat on the small bank is 26 tiles off the water |
| 3v1 / 5v1 | The same on 49% / 66% of seeds. A bank of a sixth of the map is 29 tiles deep at 173, and the ring itself runs 29 tiles from the edge |
| 6v2 / 9v3 | 27% / 20% without a seat, 46% / 47% too narrow for all of them |
| Free-for-all, 5, 7, 12 | Fits (5 and 7: under 10% cramped). The river parts neighbours in 2 places of 5, 7 or 12; the rest stays open meadow until rock |
| 3-4 teams | Two of the three or four gaps between teams get the river |
| One team | Undefined: one bank would have no players. `generate()` refuses `teams == 1` and the panel offers 0, 2, 3, 4 |

One river cannot do more for a free-for-all in any variant. What it can promise is the owner's rule: where it runs, it divides enemies.

## What the code and the samples say

| Question | Answer |
|---|---|
| Do shallows need a picture writer | **No.** Tiles 120-122 are already drawn from grass and green-water corners. Only walking is closed, and the tile base opens it: `Stroke::setTile` writes it without a look table (`document.cpp:150-168`), composing keeps it, the map file has a layer for it. The samples did so: 9 of 9 crossings joined, parted without it |
| How much of the sample code is needed | Little: about 35 lines of `river.py` (turn the width green, speck it with grass, list the tiles), its 20-line corner clean-up, which any river needs, and the 6-line `b` branch of `river_plan.hpp`. No change in `mapdoc`. The crossings' poor look, flat green rectangles, is a matter of outline, depth and reeds, not of missing tools |
| Do bridges need one | Yes, but small: the old generator filled `look.looks` and `kindSnapshot` when the document was finished, in about 15 lines (`997a3d31^:src/mapgen/src/document.cpp`). The bridge pieces were the hard part (906 lines) |
| Do sand fords work today | Yes, by the walking rule |
| Is a river with sand fords continuous | No, see finding 1 |
| Is everyone reachable by the map's own check | The note is right: it only asks that each player reaches some other one |

## Findings
1. **[blocker] `generator-river.md:89-101`, `:155` — sand fords break the owner's continuous river.** A ford every 28 tiles, 6-14 wide, turns about
   a third of the course into land: a two-player map gets six ponds of some 20 tiles. Hand-made rivers have about 0.3 land gaps per 100
   tiles of course, this has 3.6. *Fix:* first crossing = green shallows across the whole width; every tile of it has one to three grass corners, no deep
   water and no diagonal pair, and gets `tileBase = encodeTileBase({false, kKindWalkable})` through `setTile`, after the last `setKind` near it. Replace the
   table's "not writable" and "So shallows are not cheaper than bridges", and proposal 3's last sentence at `:114`. Drop sand fords.
2. **[blocker] `:26`, `:53-60`, `:126` — the bank share cannot seat uneven teams.** See the table; 5v1, 3v1 and even three players fail often, and
   the 0.4 limit at `:76` forbids the course a small share asks for. *Fix:* replace steps 2-4 with the alternative above: seats, two gaps,
   each at least 60 tiles wide, course through their middles. Delete the variant's "one number" and the shares in the table at `:123-129`.
3. **[major] `:53-55`, `:76` — equal shares make maps alike.** With even teams the course can only turn round the centre and sag. The owner asked for
   equal start resources and building room, not equal ground. *Fix:* no ground target; let the middle of the course bow up to 0.15 of the side
   either way, as long as every start stays 22 tiles from the water.
4. **[major] `:36-42`, `:61-67`, `:156` — areas, neutral areas and border kinds have no reader before rock.** Slice 2 would still put a crossing about
   every 28 tiles, so nothing changes in the game. This is how the earlier plans grew. *Fix:* the first plan holds the course with widths, the crossings and `taken`.
   Move areas, borders and their kinds to the design of rock, which first needs them. The owner's crossings per border then
   means, for now, the stretch of river between two facing neighbours: at least two each, checked by count.
5. **[major] `:24`, `:30-32` — an assumption against A is marked as the owner's, and its evidence points the other way.** The owner decided that the river
   is continuous and good looking *whatever it separates*; that does not forbid placing it by players. Age of Empires II places
   player starts in its first land step and cuts shallows along paths between them later; Unexplored 2 makes regions first and grows rivers on their
   borders. *Fix:* mark the "Against" of A as **[A]** and cite both as players or regions first.
6. **[major] `:56-60`, `:178` — ring distance is not distance.** With the enemy gap 1.5 times the ally gap round a square, and seats pushed 4%, a corner eats
   the difference: in 28% of 4v4 maps and 42-49% with three or four teams somebody's nearest start is an enemy (the wider river gap not counted).
   *Fix:* gap 2 instead of 1.5; measure straight lines; turn the ring again until each nearest enemy is at least 1.2 times as far as the nearest ally.
7. **[major] `:82-83`, `:42`, `:68` — the banks are too small.** The samples tried a sink of 16 units: no visible valley. They needed about 25, blended into the
   meadow over 11 tiles, and still look shallower than the hand-made ones. *Fix:* the river owns relief for 11 tiles on each side; `taken` for calm
   ground covers all of it, not only the 3-tile slope. That makes 26 tiles from start to water tight for a calm ground of 1200
   tiles: check in the first slice that all shares keep their full size.
8. **[major] `:75-79` — the course is the sample that looked worse.** An offset along a chord is sample B: long straight runs and 45-degree
   stairs. A swinging heading (A) was better, but shows a regular wave at map scale. *Fix:* swing the heading, held under 1.5 radians from the chord
   so that it cannot cross itself, with wavelength and swing varied by noise and calm stretches between bends. Width base 7, not 5: both of the
   owner's models are wide rivers.
9. **[major] `:78`, `:127` — "no branches" ignores the owner's own model.** Across the Desert forks, and the fork parts three sides; a third of long
   hand-made rivers have a side branch. *Fix:* keep one course in the first slice, but name a fork as the next step for three teams, before
   "a second river" becomes a reason to call the design failed (`:170`).
10. **[minor] `:61`, `:131`, `:140` — smaller corrections.** Today's settings do give uneven teams (3 players in 2 teams is 2v1, 5 in 2 is 3v2). `:112` quotes
    26 tiles between crossings, which holds only for hand rivers with two or more; over all it is one per 95 tiles. *Fix:* correct both, and
    count a river that cannot be placed as a reported failure, not as a quiet map without borders.
11. **[minor] uncertain — shallows in a running match.** A tile loses its base when a corner's kind changes, in the editor too. *Fix:* one test that saves, loads
    and walks a crossing; note the editor case under the element's traps.

## The first slice instead
Seats turned by the seed, two gaps, one course with banks and its own relief, two or more shallows, the walk check. Visible at once at every player
count. Tests: equal settings give equal maps; 2, 3, 5 and 12 players and 5v1 over several seeds share one walk area through a save and load; without the
tile bases the banks are parted; calm shares are full size. Then rock, not a second river slice, because rock and woods at the bank are what the
samples miss most. Bridges, plants, water turned along the flow and forks wait.

## What would prove the design wrong
Cheapest experiment, before any game code: extend the sample script to seats and two gaps and make one sheet of 12 whole maps (1v1, 2v1, 5v1,
4v4, three teams, free-for-all with 5 and 12, several seeds), and beside it one close view with rock and trees painted on the bank and a crossing with reed
beds and uneven depth. If the twelve look like one map turned round, or the close view still loses clearly to Golden Cliffs, stop: the course
or the pasted scenes need another idea. Later, in play: crossings that are all held, or enemies that still walk in unseen.

## For the owner
- Is sample A, with a deeper valley and better crossings, good enough to go to code on a bare meadow, or is it judged only together with rock?
- Is it right that the river's ends are chosen by where the teams sit, if its shape stays free? Recommended: yes.
- In a free-for-all the river guards two places and the rest stays open until rock. Recommended: accept for now.
- What is "one team"? Recommended: leave it out until a match against computer players needs it.
