# Handover: idle mine sites after merging the barren rock work into `fix/mapgen-ground`

State: branch at merge `7c1740aa`; no code changed since. Nothing below was built or run after the merge: the cause is
read from the code, not reproduced. Reported failure: `generate_test.cpp:320`, idle mine sites 3, 10, 2, 4 on four maps.

## Likely cause

`closeEmptyMineFeet` (`src/mapgen/src/homes.cpp:156`, called at 715) breaks the south edges before `separateKinds`
(`generate.cpp:121`) changes mountain vertices (`src/mapgen/src/tiles.cpp`, `separateHardTile`):

- the river contact strip turns rock into grass, which exposes new south edges (top corners mountain, bottom soft);
- merging mountain kinds turns plain Stone into barren iron or gold, and one metal into the other, which adds sites.

The rim and soft passes only swap roadable soft kinds, so they should not add sites. Confirm by counting before and
after each step.

## To do

1. Run `closeEmptyMineFeet` after `separateKinds` (move it, or call it again from `generate.cpp`). Its `cut` writes
   Grass, which can put a third kind on a tile when the outline round it is dirt or sand: cut to the outline's kind, or
   repeat the soft-kind pass afterwards. It must use the real rule over every mine footprint, and the player's own feet
   must stay legal (their tiles have ore in reach, so they are not cut).
2. `limitSlopes` and `settleMountains` then need to see the final kinds: run them after the last kind change.
3. Conflict to settle: `settleMountains` keeps every soft-to-rock tile on the ground, while `raiseCliffs` in
   `tiles.cpp` deliberately climbs 28 over the river contact strip. Without that climb the strip is a walkable corridor
   through a closed barrier (a tile with two soft and two rock corners is walkable). Options: keep the face as the one
   exception, as a scarp beside a river (recommended, cheapest); or close the corridor with a map object that cannot be
   removed. Turning the strip soft without either leaks.
4. Check an ore massif leaning on a ridge of the other metal: deposit vertices outrank barren in `mountRanks`, so the
   ridge takes the massif's metal along their outline; heights come from `settleMountains`.
5. `accept` only checks that enemies stay apart with openings plugged. Confirm the strip closes a barrier with a test
   or a count of its own.
7. Trees that look as if they stand in water (added by the coordinator, not started). A tree may be placed only where
   no tile touching the point its sprite is anchored at shows water or a shore. Read the renderer for that anchor
   (tile or vertex, offset) instead of assuming it, apply the rule to the kinds after `separateKinds`, and do the same
   for rock if a trunk can end up on a mountain's edge tile. Water plants are not covered. `plant` in
   `src/mapgen/src/ground.cpp` is the one place trees are placed, for woods and first timber alike; the first timber
   count must still be met. Report counts of offending trees before and after.
6. Deliver: `tools/check.ps1 -Filter '^mapgen\.'`, format, commit; counts of idle sites before and after; accepted
   seeds (before this merge: 100/100 on the sheets of seeds 500, 1000, 2000, 3000, 4000); contact sheet of 1v1, 2v2,
   4v4 and free for all of 8, 6 seeds each. `tools/mapgen` changed in the merge, so read its options first.
