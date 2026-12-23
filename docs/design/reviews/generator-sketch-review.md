# Composition sketch: design review

**Adopt with changes** for [the note](../generator-sketch.md): 2 blockers, 7 majors, 6 minors. Scattered places with
blended values are the right variant; the defects are in how the sketch gets onto the map and where homes stand. No map
was generated or looked at. "Simulated" numbers come from a throwaway model of the placement rules (300-1000 draws a
row), not from the project's code. `S:` is `generator-sketch.md`; code is under `src/mapgen/`.

## Blockers

1. **S:86-88: dearer steps and cheaper borders do not put an element on the map.** Rock and water exist only on borders
   between two regions (`src/barriers.cpp:371-416`). Each team has one field region (`src/layout.cpp:240-258`), so a
   belt or river inside a team's land has no border and vanishes; on an ally border it is at most a rock spur
   (`src/barriers.cpp:210-220`). A dearer step only delays a front, so the border lands off the spine unless both fronts
   arrive together. A massif or inner lake has no reader in the table (S:89 covers edges only). Fix, replacing S:86-89:
   - **Areas** (sea, lake, massif, edge belt): vertices the flood may not enter. `rasterise` stamps them into
     `masks.barrier` before `keepOpen`; borders and openings are clipped to them. Relief and deposits then see them.
   - **Lines** (crossing belt, river): the flood may not step across the spine, and the fields on its two sides are
     different regions. The border on the spine carries the element's index: material given, closed whatever its
     relation, with wide openings between allies. Only the chains draw it, never the sketch's raster.
2. **S:52, S:72-77: homes at place centres miss the 50-tile spacing at the default sizes.** Places 22..30 apart are too
   coarse a choice. The table gives the simulated share of single draws that pass (of 48 per map,
   `assets_src/mapgen/generator.json:36`). With "shrink, drop, reject", crowded maps would nearly always lose their
   dominant element. Fix: search homes over all vertices outside the areas (step 4 tiles), drawing among those at 92 %
   or more of the largest distance; the places within town reach then become town ground. Size the element by
   `edge^2 / players` before the towns, not after failures.

   | Players, edge | Centres, no element | Centres, element 12 % | Any vertex, 12 % | Any vertex, 25 % |
   |---|---|---|---|---|
   | 4, 141 | 22 % | 13 % | 100 % | 97 % |
   | 8, 200 | 9 % | 2.5 % | 99 % | 79 % |
   | 12, 245 | 1 % | 0.1 % | 73 % | 21 % |

## Major

3. **S:80: the safety net does not exist.** The measures of map-generator section 3 are not implemented: `drawPlan` tests
   spacing only (`src/generate.cpp:44-56`), `accept` deposits, reach and leaks. Farthest-first picking tends to put a home
   in the middle with five or more players, enemies all round, and nothing rejects it. Fix: implement Exposure and
   Solitude in the slice that moves the towns, or keep towns off the middle until then.
4. **S:74-75: angle round the middle does not order a home near the middle,** so it joins an arbitrary team; fields,
   seeded between each home and the map's middle (`src/layout.cpp:247-250`), collapse onto it. Fix: group teams by
   nearness (from the outermost home, add the nearest free ones, equal sizes); seed fields from free places.
5. **S:119-127: the measure looks at the wrong masks, with a wrong control.** The lattice bites hardest in groves (cell
   15, cut at 172) and ground (cell 22, cut at 164), neither measured; cells 4-6 lie below the tested periods. A cut near
   the mean hides it (simulated share on and between lattice columns: 0.28 and 0.18 at 172, but 0.50 and 0.50 at 128).
   So a pass proves no lattice fixed to the map, not that none is visible. The autocorrelation test gives false alarms:
   points with a minimum distance have a ring at one spacing in every direction, which uniformly random places lack.
   Neither test sees what an eye does, cells of equal size. Fix: fold woods and dirt too, periods 4 to a quarter of the
   window, per map size; drop autocorrelation; the contact sheet stays the judge.
6. **S:115-117: a seeded offset hides the noise lattice from the test, not from the eye.** It stays axis-aligned within
   each map and shapes most of the ground and woods, so it matters more than the places do. Fix: one helper beside
   `Context::noise` (`src/work.hpp:50-58`) samples every field through a seeded offset and an integer rotation (3-4-5),
   with a different turn per channel, plus the warp for cells of 13 and more.
7. **S:148-156: slice 1 changes no map, and the dominant feature comes fourth.** Merge 1 and 2 and recut:

   | # | Slice | On the picture |
   |---|---|---|
   | 1 | Places, `stone` and `rough`, lookup; relief, ground, groves read it; noise helper; fold test with grid control | Calm and wild country |
   | 2 | One dominant area blocked in the partition; free town search; fixes 3 and 4 | A dominant feature, homes round it |
   | 3 | Belt and river spines as forced borders, handed to the chains | The sketched river and ridge |
   | 4 | Coal shelf; then secondary areas, showpiece, passes, valleys | Coal in a half ring |
8. **S:57 contradicts rivers-ridges section 4:** "ends in water or the edge" against "leaving over the bare edge is not a
   mouth". Fix: "ends in a sea, lake, swamp, streams or another river"; the edge is a source only.
9. **S:88: two masters for the main river.** The chains draw their own longest path; a discount only tilts it. Fix:
   `chooseChains` later takes a list of borders fixed by an element as the main chain; without one its own choice stands.

## Minor

10. **S:48-59**: draw the sketch once per attempt, before the 48 home candidates, and keep the dominant kind for the first
    five attempts like the character (`src/generate.cpp:18-24`); otherwise retries favour the easy kinds.
11. **S:10** against "Scale" in map-generator section 3: places keep their size, but element areas are a share of the map.
12. **S:65**: a stone neighbour above every town repeats one arrangement up to 12 times, a template in disguise. Make it a
    preference the seed may ignore; mine massifs are built anyway.
13. **S:52**: points thrown into the bare rectangle crowd along its rim. Throw into one a spacing larger and keep the
    outside places as values only.
14. **S:54, S:104**: no table of cases found. Keep it so: no pass branches on the dominant kind, and "under a quarter" is
    a report line, never a quota on draws.
15. **S:138-142**: rectangles last means converting every new pass. New code takes width and height at once; the rest
    (status row 11.8) follows slice 1. The map document has both (`src/content/include/kr/content/kr_map.hpp:78-79`).

**Cut from the first version**: size weight, `wood` and `water` values, secondary elements, showpiece, autocorrelation,
the rule on a group of calm places. Places, two values, one dominant element and free town search give composition.

**Running work.** Chains and crossings go on; a spine must run straight for the length of a crossing. Rivers-ridges slice
4 should not start: slice 2 replaces it. Merge `fix/mapgen-ground` (`ground.cpp`, `generate.cpp`, `work.hpp`) first.
