# K2a, stages 6-7 (commit 2780756b, branch feat/mapgen-pencil-plan, slot3)

## Sheets

`D:\Projekty\KamReimagined\screenshots\generator\pencil-k2a-{2p-128x128,4p-2v2-192x144,8p-4v4-192x192,8p-ffa-256x160}.png`

Passing plans: 2p 5/6, 4v4 6/6, 2v2 4/6, FFA 3/6. Every failure is `stage 6: no flank` (no retry yet).

Works: roads, paths and open contact read as a network with forks; bridges, fords, passes, breaks and marshes are
distinct; ways go round a line's open end; every line has its task in Polish.

Faults:
- 8 players: the path network is too dense, with legs running side by side and several paths fanning into one crossing.
- Ways and the faint open strokes often run over reserved coal ground; some zigzag at its edge.
- Where no line cuts the map, many sheets have one crossing or none.
- Passes on one range can stand about 32 apart, three in a row on a 128 map.
- A long road can run along the top of the map behind the mountains (FFA seed 5).
- "a line left out: no room" (stage 3) is still frequent; caption notes are in English.

## Departures from the design and numbers (for generator-core.md)

- Data: a `Way` is one leg (node to node, or map edge to node); a `Route` (role, from, to, ways) is what an army
  walks. `Line` has `task`, `parted`, `shields`; `Crossing` has `role` and the open `cells`; no border or "body" refs.
- A line border takes several crossing places, at least 56 (river) or 32 (range) apart, so a front and a flank fit.
  Edge cost over a line is the length through the crossing plus 40 or 15.
- Flank: avoids the front's own borders, walking them again (cost x4) only when nothing else leads; may pass a third
  settlement at cost x4. A flank equal to the front counts as none.
- "Every place on at least 2 ways" means at least 2 legs at the place.
- Line tasks, tried in order: `Part` (a different set of players cut off), `Feed` (lake in the middle half), `Shield`
  (a settlement within 40 of the line's edge, one line each), `Carry`. A line with none is dropped, except the first,
  and the second with `Both`; a line that mines depend on stays.
- Marsh: takes a Link or Rear crossing on a river, else an extra Link way across a river that cuts the map, as far
  downstream as fits; river 14 across there, 16..28 along.
- Open contact: an unlined border of 16 cells (32 tiles) or more on a way that is not Front.
- Long road: starts at the map's edge only (never at a mountain); straight distance at least 0.6 of its length.
- Break: on Broad maps, half the range crossings that are not Front.
- Stage 7: bridge river exact for 6 tiles each way, blended over 12, at most 11 across for 18; ford 4 across for 3,
  blended over 10. A reshaping that would take ground from deposits, mountains, nodes or lines is skipped with a note.
- Ways: grid walks over uneven going (bend and merge), laid after stage 7.

## For K2b

- `include/kr/mapgen/pencil_plan.hpp`: `Plan::crossings`, `ways`, `routes`. Closing `Crossing::cells` shuts a
  crossing (they are open cells with a region).
- `src/pencil_work.hpp`: `floodRegions` (stage 5), `giveLineTasks`, `planWays` (`src/pencil_ways.cpp`),
  `finishCourses`, `layWays` (`src/pencil_courses.cpp`), `acrossAt`; `openAreas`, `forNeighbours` for walks.
- `plan.borders` is rebuilt at stage 7 with every line closed, so line borders do not show the crossings.
- `finishCourses` calls `settlePockets` again, which can add a place that no way reaches; not seen or tested.
- Stage 6 draws: `stream(plan, 6, 1)` marsh, `(6, 2)` going, `(6, 100 + crossing)` widths; all on `draws[5]`.
