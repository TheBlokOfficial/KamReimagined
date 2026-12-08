# Data files

Part of the [economy architecture](README.md). Files live under `assets_src/`; numbers live there, loaders in
`src/data`. The simulation reads the joined `HouseEconomy` record, never the files.

## Files

| File | Holds |
|---|---|
| `houses/houses.json` (`parseHouseTypes`) | per house type: keys, plan, mine kind, input and output wares, worker, `accepts`, `market`, `orders`, `outputSumLimit`, `scarceOffer`, `inputToggle`, `workerPost`, `maxBuilders`, `releasedBy`, `trains` and `trainPhases`, `equips`, inn rules, `maxGold`, `statsSlot`; a type's `id` is saved and never changes |
| `wares/wares.json` (`WareTable`) | wares, groups (`food`, `arms`), `foodRestore`; `loadSimData` rejects another count (`kWareCount`) |
| `houses/work_plans.json` | work plans, field-work kinds, recipes, ore rects, beast flags (format: header of `kr/data/work_plans.hpp`) |
| `terrain/deposits.json` | tile ids to deposits, drawn tiles, passability |
| `objects/map_objects.json` | tree species and ages, saplings, field stages, `killByRoad`, mission draws |
| `houses/ware_distribution.json`, `wares/market_ratios.json` | distribution table and defaults; integer market ratios (generated offline) |
| `houses/build_menu.json` (`parseBuildMenu`) | Build tab order, each house key once, validated against `houses.json`; `houses/market.json` is look only |
| `units/units.json`, `units/movement.json` | condition rules, `equip` costs, builder type, `statsSlot`; `group.hungerCheckEvery`, `group.hungerRepeat` |

## HouseEconomy

`HouseEconomy` (`work_plans.hpp`, `houseEconomyTable`) joins `houses.json`, the `houses.dat` record with its overrides
(production count, worker rest, cost) and the work plan, with keys resolved to ids. It rejects a recipe ware outside the
house's slots.

Footprint helpers: `house_footprint.hpp` and `house_cells.hpp` (plan tiles, entrance, the tile below it, walk distance).
`door_walk.hpp` (`doorOf`, `stepToDoor`, `leaveIfInside`) is the caller side of entering and leaving.

## Inputs and outputs

In: the files at load. Out: `HouseEconomy` per type, `WareTable`, unit rules, `TreeRules`, deposit table, build menu.

## Invariants

A house type's `id` never changes (it is saved). `loadSimData` rejects a ware count other than `kWareCount`. The build
menu lists each house key once and only keys of `houses.json`. A recipe ware lies in the house's slots.

## Deviations from Remake

None numbered; the market ratio table is computed offline with float32 rules so the game holds no prices (see
[deviations.md](../../design/deviations.md), #46).

## Gaps

- Tuning numbers kept as code constants although stats belong in data (the owner decides; most are Remake behaviour
  numbers): production (`kMaxWareOut`, `kChopAlwaysAbove`, `kBeastReleaseAge`, the near-field radius in `drawField`,
  the chop-or-plant share, the growth periods); construction (dig ticks and flatten schedule, hit stays, per-hit progress
  and repair amounts, band size, road, corn and wine phase tables, slope limits, assignment weights, rubble ids); people
  (`kHungryStayTicks`, `kHungryStayExtraTicks`, `kHungryStandTicks`, `kMaxEquipCount`, `kJoinRadius`,
  `kDeliveryStayTicks`, `kBarracksDistanceFactor`).
- `kWareCount` is checked against `wares.json`, so a data file cannot add a ware.
- `kMaxLockableHouseTypes` (a u32 mask per hand) caps house types; a type past it is never buildable.
- `maxBuilders` and per-id `canBeRemoved` and `allBlocked` are Remake values unverified against the original
  (ADR-0018 Open).

## Tests

`tests/data`: `house_types_test`, `houses_kam_remake_test`, `ware_types_test`, `house_footprint_test`,
`work_plans_test`, `work_plans_kam_remake_test`, `deposit_table_test`, `market_ratios_test`, `ware_distribution_test`,
`build_menu_test`.
