# Generator river: last review before the first slice

2026-12-26, of [generator-river.md](../generator-river.md) as rewritten (`a124c8c2`), against `direction.md`, the
[first review](generator-river-review.md), the code of `src/mapgen` and `src/mapdoc`, [river-banks.md](../../recon/generator-recon/river-banks.md) and
the shape samples (branch `feat/mapgen-river-samples`, throwaway). The seat rule was run in a throwaway script, 400 draws per setting, at the
panel's smallest and recommended edges; its courses are plain curves, so it tests seats and room, not the look or the course search.

## Verdict: ready after fixes
The seam is right and the shapes fit the owner's decisions. Four things must change before code: the seat rule leaves no usable gap on small crowded
maps, the measured failure rates belong to another algorithm, the valley is specified narrower than the pictures show, and the course and the choice of
gaps leave too much to guess. The first slice is too large for one agent and is cut below.

## The seam
**It holds: rebuilding the river touches no other element.** Checked against the code:

| Change | Files that really change | Verdict |
|---|---|---|
| Replace the course | the course file and the `river` section | As the note says. New numbers also stay inside if finding 7 is applied |
| Add forks | shape, course and crossing files, the section, river tests | As the note says. A fork needs three usable gaps, which the seat rule does not promise for two teams; it then simply leaves the draw |
| Add scarps | river files, the new shared tool, one line of `CMakeLists.txt` | No other element: `closed` and `uneven` are masks of any outline |
| Remove the river | the note's five one-line places, plus the `Element` number, the tests that name it, and the double gaps of a free-for-all (below) | Small. `closed` and `uneven` stay, empty, and rock can fill them |

| Hidden dependence | Finding |
|---|---|
| Anything handed over that only suits a river | No. `closed`, `uneven` and `lay` say nothing of water |
| Random draws | Not shifted. Each element has its own nonce, the grove draws per player or per tile (`grove.cpp:136`, `:299`, `:506`). Results still move: other calm ground gives other relief and other wood places, which is the seam working |
| Heights changed after calm ground was measured | Safe. Calm ground is spread from prices, not from heights (`meadow.cpp:286-296`), and never enters `uneven`, the only place the river writes |
| The same mask in both uses | `meadowCalm` runs twice, in `generate()` and in `layMeadow` (`generate.cpp:169`, `meadow.cpp:313`). Both must get `uneven`; passing it through `inputOf` does that |
| Order | Forced as the note says. Start place and grove run after the river and read the finished ground |
| Starts | One river-shaped thing: without teams, two gaps "about opposite" are doubled, and only the river reads that. Acceptable, since any border can use a wide gap, but it stays when the river goes |
| Grove | Two real couplings, findings 6 and 10 |

**Reach behind scarps.** For the seam only a number: the river marks more tiles `uneven`. It strains the room of the seats, not the interface. Rock of 3-5
and 14 tiles of raised ground reach 17-19 tiles from the water, against 22 to the nearest allowed seat. The real trouble there is finding 5.

## Findings
1. **[major] `generator-river.md:49-52`, `:90`, `:180-185` — on small crowded maps no shape fits, so the map is refused.** With doubled gaps round a square ring,
   a corner shortens the gap under the 60 tiles every shape needs. Seeds without a single usable gap, at the smallest edge the panel offers: 26 % for 8
   players in 4 teams (168), 28 % for 12 in 4 teams (205), 18 % for 12 without teams and 16 % for 12 in 2 teams (205). At recommended edges: 3 % for 12 in 4
   teams, else 0. The last resort, a short lake, needs a gap too, so "should not be reachable" is untrue. The 1.2 rule never triggers another turn here, so it does not help.
   *Fix:* in `:51-52` the ring is turned again until **both** hold: the 1.2 rule, and the two widest gaps are each at least 60 tiles in a straight line; the best turn is
   judged by the narrower of the two. One turn passes in about two of three cases, so 16 turns suffice. Add to the tests at `:219-222`: smallest edge, 8 and 12 players, 0, 2, 3 and 4 teams, many seeds,
   **map accepted**, not only "no river failure".
2. **[major] `:98-110`, `:90-91`, `:183` — the failure table does not describe this design.** The samples drew random ends and splines, up to 1500 courses per river (3000 for a
   lake) (`shapes.py:182`, `:313`, `:344`); the note picks gaps first, walks a heading and allows about 12. The samples' ring had a gap weight of 1.8 with jitter, equal gaps
   without teams and up to 400 turns. They kept 26 tiles to the centre line, which leaves 22 to the water only while the river is 8 wide or less; the note
   allows 12 and ragged banks. The round before needed 738 tries for 12 players. The claim "every case found such seats" comes from the first review's straight-line model.
   *Fix:* state these differences under the table and mark "about 12 courses" **[A]**. Clearance is measured from the outline of the water, not from the centre line. The number of tries
   is a number in the section, starting at 200; the slice reports how often each shape and the last resort occur per setting, at both edges.
3. **[major] `:134-137` — the valley is not the one in the pictures.** Bank steps of 11/20/24/25 blended from 3.5 to 11.5 tiles are the first round (`river.py`), which looked too flat.
   The pictures the owner is asked to approve use steps of 10/18/25/30/33/35, hills and hollows drawn out along one diagonal, and a blend from 6 to 17
   tiles (`river2.py`, "17 tiles each side" in the notes of round 2). An implementer would build a flatter river than the one approved.
   *Fix:* take the second round's profile and say that the river owns up to 17 tiles on each side. Room is there: in the script, calm ground of 1200 tiles
   stayed full in almost every setting, the exception being 4 players in 3 teams at 128 (7 of 20 short), which the 1.3 rule then has to refuse.
4. **[major] `:112-129` — choosing gaps and drawing the course cannot be built without guessing.** Missing: how a gap is drawn when several qualify ("teams first, then wide" gives a free-for-all the same
   two every time); how often the river is to part teams; what an entry's "sector" is; how a walked heading arrives at its chosen end; and when a course touches itself. The 80 degree
   limit stops crossing, not touching: a bend from +80 to -80 leaves two arms a few tiles apart, which a width of 7 turns into one wedge. The samples rejected self-approach under 17
   tiles and rivers hugging the map edge, and the note mentions neither.
   *Fix:* write these rules: (a) draw gaps with weights, team gap 4, other usable gap 1, no gap twice; (b) for a river across, the wish to part teams holds in 3 of 4 maps **[A]**, until the owner answers; (c) the entry lies on the map
   edge between the rays from the centre through the two seats, in the middle half of that angle; (d) the walk is made freely, then turned and scaled so that its last point meets the end, and rejected if the scale leaves 0.8-1.25;
   (e) reject a course with two points under 17 tiles apart that are over 30 apart along it, or with more than a fifth of its length within 10 tiles of the map edge.
5. **[major, slice 2] `:165` against `:24` — a distance is compared with an area.** `seatRoom` is the meadow's calm size, 1200 **tiles of area**. "Farther from every seat than `seatRoom`" then
   forbids every scarp. *Fix:* replace the bullet with "rock and raised ground stay at least 20 tiles from every seat (the radius of a disk of `seatRoom` tiles, `sqrt(seatRoom / 3.14)`), and the plan's 1.3 rule is checked with them included". In `:24` write "area each seat needs, in tiles".
6. **[major] `:40`, `:43`, `:73-74` — a crossing shut later is only half caught.** Losing the walk flag on a repaint is safe while everything keeps off `closed`, but the final check asks only whether the storehouses are joined.
   One of three crossings can close and nothing reports it. It can also be shut at birth: a tile whose corners differ by 25 cannot be walked (`passability.cpp:15`, `:150`), and the plan's flood runs before heights exist.
   *Fix:* `lay` limits steps between neighbouring vertices to 17 (22 on diagonals) on crossings and approaches, as `limitSteps` does in the meadow. In the grove `closed` is honoured
   in `Ground::reachable` (`grove.cpp:228`), so for small objects too, which the note's row forgets and which would lie on the shallows, and in the `free` test of `layGround` (`:364`). Keep the existing test "A wood changes no walk area and
   no height" (`generate_test.cpp:284`): it compares every tile, so it is the guard for shallows. Add settings with teams to it.
7. **[minor] `:60-61` — the hand-over of the numbers is unclear.** `GeneratorNumbers` is a public struct of values and its reader fails on anything under 1, so a weight of 0 cannot be written.
   *Fix:* `RiverNumbers` in `include/kr/mapgen/river_numbers.hpp`, a member of `GeneratorNumbers`, filled by `RiverNumbers readRiverNumbers(const data::JsonValue&, std::string& error)` in `src/river/`; weights may be 0, not all of them.
8. **[minor] `:83-88` against `:209-214` — slice numbers contradict.** Forks and two rivers are slice 2 in one table and slice 3 in the other; `:95` and `:122` follow different ones. *Fix:* 3 in the first table.
9. **[minor] `:189-198`, `:139`, `:214` — "done" of slice 1 is not said.** The look table asks for irregular crossings at once, the slice table puts the crossing outline in slice 4; bays, islands and dirt patches have no slice.
   *Fix:* give every row of the look table and every item of `:139` the number of its slice, as in the cut below.
10. **[minor] `:40` — a wood may stand across the river.** Shallows join the banks into one walk area, and `Ground` only asks for the same area and the nearest storehouse. Water starts 22 tiles from
    a seat, a wood may be centred 26 away. *Fix:* `Ground` floods from the doorstep over walkable tiles outside `closed` and opens only tiles that flood reached; the lake shape is unaffected.
11. **[minor] `:80-81` — generality ahead of its slice.** The list of stretches costs nothing and keeps later shapes out of shallows and relief. The end kind `fork`, "none within 8 of a joint" for forks, and shape rows for forked and two rivers have no reader until slice 3.
    *Fix:* one sentence: slice 1 codes a list of stretches with ends `edge` and `lake` only. All else in the slice has a reader: `teams` (starts, river), `seatRoom` (the 1.3 rule), `closed` (grove), `uneven` (meadow).
12. **[minor] `:236-240` — the owner's open questions are incomplete.** Missing is whether a river may sometimes part nobody. It is no detail: a river into a lake (45 % in slice 1) never closes a border, and an across river in the samples parted nobody in 0-7 of 50 seeds, with 12 players in 12 of 20.
    *Fix:* add it, with the recommendation below.

## Risks that do not show at once
- **Determinism:** the rules at `:202-205` are right and match the code. Add: a course is accepted by order of attempts, never by a score compared across doubles that could tie; ties go to the lower attempt.
- **Save and map format:** no version change. The tile base is a saved layer and is written back from it (`document.cpp:150-168`, `layers.cpp:186`); it returns if a kind is changed back. The existing save-and-load test compares whole files and
  will hold a river as soon as its settings have one; the note's extra walk check after loading is worth having. In a match nothing repaints a shallow: no road, field or house can stand on it, because the tile base says walkable only.
- **Below the panel's smallest edge** the `mapgen` tool accepts 12 players at 128, where 22 tiles from every seat is impossible. A refused map with a clear reason is right there; say so in the note.

## Evidence, assumption, decision
Mostly told apart truthfully; every **[O]** was found in `direction.md` or, for scarps, in the owner's words of today, which are not in `direction.md` yet. To correct: `:90-91` and the table (finding 2); `:134-137` mixes two sample rounds (finding 3); the study calls its scarp counts
upper bounds (6 or 7 of 10 finds are clear), so `:157` should say "at most 38 %"; the doubled gaps of a free-for-all at `:50` are an open question of the owner's and should carry **[A]**.

## The first slice, cut in three
At about 13 tokens a line the note's slice 1 fits an agent only on paper: the samples it follows are some 830 lines of Python, and course, two shapes, fallback, shores,
relief, crossings, starts, seam and tests come to about 1300-1500 lines of C++, not 850. Each part below leaves `main` green.

| Part | Contents | Read / write | Done when |
|---|---|---|---|
| 1a Starts | `src/starts.*`, seeded ring, gaps, turns (finding 1), teams in `ElementInput` | 900 / 200 | Maps of all settings accepted at both edges; the 1.2 rule and the two gaps tested |
| 1b River that works | Seam with its readers, joined-entrances check, both shapes, course, plain width, valley, clean-up of diagonals, crossings, fallback. Both shapes together, because across alone fails for 12 players | 1500 / 850 | The note's critical tests, at both edges; a picture sheet of 12 maps; the counts of finding 2 |
| 1c River that looks right | Ragged shores, bays, varying width, green patches, islands, dirt, lake and crossing outlines | 700 / 300 | The look table without reeds, beside the two models |

1a changes nothing about the river and may go first. 1b waits for the owner's yes to the samples.

## For the owner
- **Does the river go into code on a bare meadow?** Recommended: yes, and judge it again with scarps.
- **May a river sometimes part nobody?** Recommended: yes, in about one map in four of those with a river across. A river ending in a lake is always walked round, so it guards a stretch, not a border; if every river must part enemies, the lake shape falls or needs a second border.
- **May an arm or a second river part allies?** Recommended: yes, with the usual crossings. It is not needed before slice 3.
- **May some free-for-all neighbours sit closer?** At 12 players the nearest are about 36 tiles apart at the recommended size and 30 at the smallest. Recommended: yes; without it no river fits between 12 players.
