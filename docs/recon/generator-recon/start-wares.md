# Player starts on Remake's multiplayer maps

Pinned to `bcb962f2`. Source: the 216 missions in `MapsMP` of the r16397 installation, read only.

## Method

- Each `.dat` was decoded and tokenised as `src/data/src/mission_script.cpp` does, by a throwaway Python script; ids
  come from `assets_src/{houses,wares,units}`.
- A player is a human-capable location (`SET_USER_PLAYER`/`SET_HUMAN_PLAYER`); AI-only locations are left out.
- A "little start": every player has a storehouse, at most 4 houses, and only store, school, inn, towers or barracks.
- Wares are the storehouse and barracks stock; wares placed into inns, towers and schools are not counted.
- Counted as the script reads: no placement rejections, and no `.script` effects (18 of the maps have scripts that can
  give wares, units or houses).

## Coverage

| Maps | Count |
|---|---|
| Fight maps (`SET_TACTIC`, no economy) | 74 |
| **Little start (measured): 747 players** | **122** |
| Some player with no house (random, settlement-choice and similar maps) | 11 |
| Built town for all / for some players | 5 / 4 |

## Houses (747 players)

Storehouse only 659; school + inn + store 26; store + 2 towers 24; school + store 10; two stores 10;
two stores + barracks 8; school + inn + barracks + store 6; store + tower 4. Road tiles: median 3 (the store's
entrance). Fields: none for 730.

## Wares and units (per player)

| Kind | Q1 | Median | Q3 | Most common (players) | Players with any |
|---|---|---|---|---|---|
| Timber | 50 | 50 | 60 | 50 (324) | 737 |
| Stone | 60 | 60 | 75 | 60 (350) | 737 |
| Gold | 60 | 60 | 60 | 60 (518) | 737 |
| Wine | 50 | 60 | 60 | 60 (285) | 713 |
| Bread | 30 | 40 | 50 | 40 (204) | 729 |
| Sausage | 15 | 20 | 30 | 20 (182) | 713 |
| Fish | 15 | 25 | 30 | 30 (223) | 631 |
| Serfs | 4 | 5 | 6 | 4 (294) | 741 |
| Builders | 3 | 4 | 4 | 3 (353) | 741 |
| All civilians | 7 | 9 | 10 | 7 (274) | 741 |
| Soldiers | 0 | 0 | 0 | 0 (662) | 85 |

- Medians taken per map first (so large maps weigh no more) are close: timber 55, stone 65, gold 60, serfs 5,
  builders 4, bread 40, sausage 25, fish 25, wine 60.
- Every other ware is 0 at the median and Q3. The most frequent are trunks (77 players), coal (71), gold ore (42),
  corn (40), horses (33); values in the thousands are arsenal maps.
- Civilians other than serfs and builders: only recruits (28 players).
- Commonest serf/builder pairs: 4/3 (274), 5/4 (146), then 5/5 and 6/5 (46 each).

## Differences between players of one map

Maps out of 122: wares differ on 21 (timber, stone or gold on 13, mostly by 10 to 20), civilians on 12, soldiers on
18, houses on 1. Outliers: `TSK 14` (stone up to 9999), `TPR 04` (up to 3998). The norm is an equal start.

## Groups of starts

1. Economy start, the majority: 93 maps with no soldiers (per-map median), gold 60, timber mostly 50 to 60.
2. Army start: 29 maps give soldiers, often with more gold and timber.
3. Variants: school and inn already built; towers already built; a richer stock (timber 120, stone 80); arsenal maps.

## Proposed standard start

- **Houses:** one storehouse (with its entrance road).
- **Wares:** timber 50, stone 60, gold 60, bread 40, sausage 20, wine 60, fish 30.
- **Units:** 4 serfs, 3 builders. No soldiers.

These are the most common values of each kind taken separately. The most frequent complete starts have the same
timber, stone, gold and units, with bread 30 to 35, sausage 15 to 30, fish 20 to 30 and wine 50 to 60.

## Does it build a town

Costs (timber/stone) from `houses.dat`: school 6/5, inn 6/5, woodcutter 3/2, sawmill 4/3, quarry 3/2, farm, mill and
bakery 4/3 each. A road tile costs 1 stone.

- School, inn, 2 woodcutters, sawmill and 2 quarries: timber 28, stone 21. Timber 22 and stone 39 remain, the stone
  also paying for roads until the quarries deliver.
- Adding 2 farms, mill and bakery: timber 44, stone 33 in all; 6 timber and 27 stone remain for roads. The margin in
  timber is thin only if the sawmill is delayed.
- Gold: one per trainee. The 5 workers of the first houses take 5 of 60.
- Food: 164,700 condition points in stock. A unit burns 3,600 per hour (1 per 10 ticks), so about 45 unit-hours,
  e.g. 30 units for 1.5 hours. Units start near 1620 and go hungry after about 21 minutes, so the inn is needed early.

Not checked by a game run.
