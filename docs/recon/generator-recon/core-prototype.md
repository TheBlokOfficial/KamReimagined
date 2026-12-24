# Handover: layout prototype, third round

State: branch `feat/mapgen-core-prototype` in slot1, committed, not merged or pushed; `^mapgen\.` 20/20 green.
Sheets: `tools/check.ps1 -Target all -Filter '^mapgen\.'`, then `build\debug\tools\mapgen\mapgen.exe --layout --out <dir>`
(over 2 minutes in debug). The tool prints per map: mountains, rooms, dead open land (per mille), legal mines of the poorest town.

## Measure

Room: open tiles (no wood) within 38 tiles walked, nearest to that town. Dead: open, outside every room and over 8 tiles
from the shortest way between any two towns. The previous round was measured with the same code.

| Map | Rooms before | Rooms now | Dead % before | Dead % now | Mountains before | now |
|---|---|---|---|---|---|---|
| 4p seed 1 | 2716-2984 | 3004-3562 | 50.4 | 19.5 | 7 | 3 |
| 2 | 2217-3224 | 2324-3169 | 50.3 | 21.3 | 11 | 2 |
| 3 | 2639-2894 | 2731-3064 | 51.8 | 22.8 | 9 | 6 |
| 4 | 2842-3023 | 2704-3342 | 48.1 | 19.9 | 8 | 3 |
| 5 | 3107-3212 | 2986-3564 | 42.7 | 21.6 | 14 | 4 |
| 6 | 2534-3049 | 2671-3590 | 51.6 | 19.4 | 10 | 5 |
| 7 | 2771-3189 | 2256-3192 | 46.2 | 13.6 | 10 | 4 |
| 8 | 2601-3239 | 3083-3470 | 49.2 | 21.1 | 13 | 2 |
| 9 | 2882-3361 | 2757-3493 | 46.8 | 17.9 | 11 | 7 |
| 10 | 2304-2848 | 2810-3362 | 45.8 | 24.2 | 11 | 5 |
| 11 | 2694-3049 | 2711-3827 | 44.1 | 19.4 | 8 | 6 |
| 12 | 2719-3181 | 2314-3316 | 44.6 | 17.3 | 14 | 5 |
| 2p 128 s1, s2 | 2918-2950, 2713-3088 | 2606-3322, 2370-3147 | 48.6, 41.7 | 20.9, 22.2 | 5, 4 | 3, 4 |
| 2p 192x112 | 2741-3457, 2215-3395 | 3180-3511, 2349-3081 | 55.5, 55.5 | 26.6, 21.6 | 6, 7 | 3, 3 |
| 3p | 2583-2975, 2847-3068 | 2623-2871, 3170-3591 | 34.3, 30.6 | 15.8, 13.8 | 6, 9 | 3, 3 |
| 5p | 1945-3031, 2229-2871 | 2351-3086, 2235-3370 | 25.7, 25.6 | 8.0, 9.8 | 8, 11 | 3, 2 |
| 8p | 1919-3181, 2080-3295 | 2312-3203, 2198-3205 | 22.9, 26.8 | 9.3, 9.8 | 17, 15 | 7, 5 |
| 12p | 2101-3044, 2261-3331 | 1901-2868, 2484-3538 | 26.8, 24.7 | 8.6, 4.0 | 20, 25 | 10, 9 |

Bodies of rock over 150 vertices are counted, so mountains that join count once. Rock is 14-29 % of the 4-player maps and
water 2.5-15 % (hand-made about 14 and 7), deep wood 17-29 %. Every layout of the sheets passes, 12 players too, and no
town is cut off. The poorest town has room for 3 iron and 3 gold mines (8 and 12 before, with ore on a flat stamp).

## By seed

- Good: 1 (one long range along the river shared by 1 and 2), 6, 12, 5 (ranges beside or facing the river), 2 (ridge parts the teams).
- Fair: 3, 4, 7, 8, 9, 11.
- Weak: 10 (no main idea, a large wood in the middle), 9 (short mountains of like size), 8 (two ridges crossing in the middle with a pass in the knot).

## Still weak

1. Ore reads as two or three light tiles with a dark arch round each: `paintFoot` in `compose_covers.cpp`. The dark line is
   probably the transition between ore and barren rock; not checked in the tile set.
2. Woods carry much of the dead ground, so the middles are dark green rather than composed.
3. Coal lies 11 tiles before the foot and at times close to the start (4, 9, 11).
4. Rooms differ by up to 1.4 times (7, 11, 12): the limit works on ground beyond a town's share, but does not add to the poorest.
5. Roads are straight diagonals. Two metals in one range can stripe on crowded maps.
6. 12 players: 32 s and 8 s in debug; the search for a mountain is repeated per town, round and layout. It needs layouts
   rejected early, or towns placed with the ground for their mountain already checked.
