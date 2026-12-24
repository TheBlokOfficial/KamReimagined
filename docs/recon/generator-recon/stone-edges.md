# Stone deposits: why ours have square edges

Diagnosis, 2026-12-24. Hand-made: 1927 deposits of 12+ tiles on 278 maps. Ours: 93 on 20 maps (scratchpad
`banks2/v2`). Scripts and mock-ups: session scratchpad `stone/` (`measure.py`, `render.py`). Picture:
`screenshots/generator/stone-handmade-vs-ours.png`.

## Tiles

| Ids | What the picture shows |
|---|---|
| 132, 137 / 131, 136 / 130, 135 | stages 5 / 4 / 3: rock to all four borders; stage 5 is visibly lighter |
| 129, 134 / 128, 133 | stages 2 / 1: rock to the borders with grass showing through |
| 274 / 139 / 138 | stone on grass, 1 / 2 / 3 corners: a ragged, grainy edge |
| 282 / 278 / 277 | stone on earth, 1 / 2 / 3 corners: a few pale specks, almost bare |

## Findings

| | Hand-made | Ours |
|---|---|---|
| Ground touching the deposit, grass / earth | 86 / 4 % | 29 / 70 % |
| Ring tiles beside the deposit | 139 50 %, 138 38 % | 278 50 %, 277 20 %, 139 20 %, 138 9 % |
| Stages 5/4/3/2/1, outermost tiles | 49/16/14/15/6 % | 18/32/50/0/0 % |
| Stages 5/4/3/2/1, three or more in | 41/18/17/18/6 % | 72/24/4/0/0 % |
| Outline of stage 2+ tiles in straight runs of 6+ | 6 % | 15 % |
| Height step between neighbours inside, mean | 17 | 15 |
| Rise of the north rim over the ground above, mean | 4 | 0 |

- **Cause 1, ground.** A full tile stops at its border, so the outline is hidden only by the ring. On grass 139/138
  break it up; on earth 278/277 are nearly invisible. Ours on grass still step (picture, ours 3): causes 2 and 3.
- **Cause 2, amounts.** Hand maps do not thin towards the edge: the stages have about the same shares at every depth,
  mixed tile by tile (some deposits are stage 5 throughout). We lay 5, 4, 3 in bands from the seed, and their
  brightness differs, so the band boundary is a square step.
- **Cause 3, outline.** Hand-made edges climb one tile per tile (274, 138, full), which reads as a diagonal.
- **Secondary.** Hand-made bodies are crumpled into peaks and pits about 3 tiles apart, which shades over the grid;
  ours are one dome. The step size is alike, the pattern is not (by eye).
- Stage 1-2 pictures are not an edge fringe on hand maps. 143/200/236 (stone on water) appear on few edges.

## Pure tile recipe: yes

No renderer change. Mock-ups on one generated deposit, flat and unlit (`mock-current/ground/mixed/jagged.png` in the
scratchpad): grass outside alone removes the square edge; mixed stages remove the block step.

From core to edge:

1. **Core and edge deposit tiles alike:** draw each tile's stage on its own: 5: 50 %, 4: 18 %, 3: 15 %, 2: 12 %,
   1: 5 % (mean 3.96, today's is 4, so the stone total holds). The renderer already picks between the two pictures
   (132/137 ... 128/133) and the turn. Draw from the generator's stream; no order by distance from the seed.
2. **Outline:** straight runs mostly 1-2 tiles and none of 5+ (runs of 3+: hand 31 % of the outline, ours 47 %);
   step one tile at a time where the body narrows or widens.
3. **Ring:** grass vertices all round, so the tiles are 139 on sides, 138 in inner corners, 274 at outer corners.
   Never 282/278/277.
4. **Beyond the ring:** grass for one more vertex, then earth through the ordinary grass-earth transitions (56-58,
   84-86). No earth apron round stone.

## Where this lands in the code

- `src/mapgen/src/homes.cpp` `layStone`: replace the thirds by the per-tile draw. `growStone` (or a pass after it):
  break long straight runs.
- `src/mapgen/src/tiles.cpp` `rimKind`: an outline whose only hard kind is stone is always grass; today it takes the
  commonest ground, mostly earth.
- Traps: `rimKind` gives one kind to a whole connected outline, so a stone outline joined to coal earth (`m_bare`), ore
  or water still turns to earth or sand; stone needs its own rule per stretch, with a transition where the two meet.
  `keepEarth` and `closeGreenThreads` must not paint the grass ring back. A stage-1 tile takes its picture from the
  ground at its corners, so a partly spent deposit follows the ring. Acceptance counts stone units.
- Not tested: the look with the generator's heights and light, and while being dug.

## Optional, later

In `relief.cpp` `raiseStone`, lift alternate spots by different amounts (peaks about 3 tiles apart) and keep the north
rim above the ground behind it. Judge on a sheet after the tile recipe.
