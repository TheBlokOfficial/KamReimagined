# S1 coal floor: handover

State: code committed as `f703ef67` on `feat/mapgen-coal-floor`. Closed on the context budget.

## Left to do

1. Run the `[slow]` case "Nearly every seed gives an accepted map". Not run.
2. Time per map on an idle machine (`mapgen --stats --seed 1..3 --players 12 --size 256`), against main. Not run.
3. Up to two fix rounds on the picture (below), if wanted.
4. After the last edit of `generate_test.cpp` (the earth-line case) only that case was rerun; the other 11 mapgen
   cases passed in the run before it, with no source change since. One full `^mapgen\.` run confirms it.

## Measured

Seeds 1-12 (three each with 2, 4, 6, 8 players). Walks in tiles, p10 / p50 / p90.

| | Hand-made | Main | Branch |
|---|---|---|---|
| Nearer best mine site to coal | 0 / 0 / 6 | 2 / 5 / 13.1 | 1 / 1 / 7.1 |
| Other metal | 0 / 6 / 19.2 | 5 / 16 / 28.8 | 1 / 5.6 / 14.5 |
| Largest difference between homes of a map | 0 / 3.1 / 11.3 | 4 / 10.6 / 17.3 | 0 / 0 / 5.3 |
| Coal tiles per start (shared) | 260 / 369 / 513 | 315 / 449 / 610 | 270 / 426 / 623 |

Maps built over the sample: 19 on main, 20 on the branch (all accepted). Time summed over the sample: 6.2 s and
8.0 s, on a busy machine. Reach drawn over the 12 maps: 11 once, 12 seven times, 15 twice, 17 and 18 once.

`coal.py` treats a generated tile without a saved look as unwalkable, so it needs a wrapper that walks such tiles
unless a corner is rock or water; the figures above come from that wrapper.

## Picture

`screenshots/generator/coal-floor.png`: stripes red main, green branch, blue hand-made; 60 homes. Only the first
two blocks of ten homes and the hand-made row were looked at.

- Floors now start under the mine mountain and run into the meadow, where main had coal apart from it.
- Our coal is thinner and paler than hand-made: about 2.2 units a tile against 2.6 to 2.7, spread very wide.
- The floor often follows the foot of the mountain only as a broad horizontal band, not its whole outline.
- The meadow left inside the earth reads as rounded blobs with fairly straight edges.
- Mountains are small beside the hand-made ones, which the next slices address.
