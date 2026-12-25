# K3a: details and what is left

Branch `feat/mapgen-pencil-starts`, commit bfaba0c2, slot1.

## Sheets

`D:\Projekty\KamReimagined\screenshots\generator\pencil-k3a-{2p-128x128,4p-2v2-192x144,8p-4v4-192x192}.png`

- Four quarters per start, names and tints; no round bite in any deposit; stone beside a storehouse on some starts.
- Do the starts of a map look different? Partly. Stone, wood and fields change sides. The top of every start is the
  same: a long mountain, the feet, a large dark coal patch. At 8 players the map is crowded and names overlap.
- Coal reads as beans and lenses of one size. A clear band hugging a foot is hardly ever seen.
- Fields and woods come out ragged and often touch each other.
- A mountain right beside the storehouse (6 north) is rarely visible.

## Passes over 100 seeds

| Case | Passed | Not enough room | No second barrier (stage 3) |
|---|---|---|---|
| 2 players, 128x128 | 74 | 21 | 5 |
| 4 in two teams, 192x144 | 50 | 46 | 4 |
| 8 in two teams, 192x192 | 20 | 63 | 17 |

If the 80 % comparison counted no town above 2000 tiles (not applied; computed from the captions), room would fail
4 of 95, 14 of 96 and 45 of 83 maps that reach stage 9. At 8 players 31 of 83 have a town under 1300.

## Departures and changed numbers

- Stage 2, mine box near side: was 16..28; now 10..24, 6 on a start with a mountain beside it, 14..18 with coal beside it.
- Stage 2, new: a stand of settlements is taken only if each has 2400 tiles of open ground within 36, outside mine
  boxes, and the poorest has 5/6 of the mean (each counted up to 3000). The demand drops to 2000, 1600, none.
- Beside the storehouse: 400 of 1000, mountain, coal or stone alike; a mountain becomes stone where a range carries the
  mines. Not guaranteed: a part that does not fit close goes further.
- Free ground: 3 tiles round a 4 x 5 box (storehouse, door, troops).
- Own mountain beyond the feet: off the free ground, and 16 from the storehouse where south of it (was 24 all round).
  Other storehouses keep 24.
- 5 tiles below each mine foot stay free of everything (not in the design).
- Coal: some of it within 12 of a foot, seen from the south, its middle within 24; where nothing fits, 24 and 36.
- Stone 8..18 out; wood 150..300 tiles at 13..25; fields 400..480 at 14..26, left out with a note when no ground.
- Stone, wood and fields take three of four sides; arrangements using the north come last.
- Coal and stone are laid in stage 9, after regions, no longer reserved in stage 3.
- Stage 9 tries up to 6 layouts and keeps the first with enough room, else the one whose tightest town is largest.
- Room: spread by steps of 2 x 2 cells. Thresholds 1300 and 80 % unchanged.

## Ways

`detail::layQuarters(work, numbers, keepFree)`: `keepFree` is empty or one byte per grid cell; non-zero cells take no
deposit, wood or field. `composePlan` passes `{}`. After stage 6, build the mask from the cells the ways pass and give it
there; the call stays after the ways. `placeLaterLineAndMines` lost its `numbers` argument (merge point).

## Left

- Room for a town on many maps (above). Next levers: the 80 % rule, stage 2 spacing and edge distance, retries (K2b).
- Hiding woods (behind a crossing): needs ways.
