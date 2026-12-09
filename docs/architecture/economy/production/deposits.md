# Deposits, fish, exhaustion

Part of the [economy architecture](../README.md). Code: `stone_dig.cpp`, `ore_dig.cpp`, `deposit_table.cpp`.

## State

A deposit is one byte per tile in `Terrain` (`depositAt`, `decodeDeposit`): resource (stone, coal, iron, gold) and stage
1..5 or exhausted. Sim knows no tile id; `deposits.json` (`DepositTable`) maps original tile ids to deposits for import and
deposits to drawn tiles and passability flags. Mine placement does not read deposits (import mine-site bits, owned by
construction).

## Mechanisms

- **Stone** (`digStone`, from `fieldEffect`): lowers the stage by one and flattens the tile (elevation rule ignored); at
  the last stage the deposit goes, each corner shared with remaining stone becomes Stone and the others take
  `stoneGroundKind` (the stand tile's single ground kind, else Grass). No stone: the cycle is lost.
- **Ore**: a mine picks its tile at cycle start (`oreCandidates`: its ore in the `oreArea` rect, richest stage class only,
  poor stages only away from the rim, row-major), keeps it in `WorkTask::target`, digs at the end (`digOre`). The ware
  appears only if the tile still holds that ore unexhausted, so of two miners on the last stage the second gets nothing.
  Last stage: iron and gold leave an exhausted deposit (unwalkable mountain), coal leaves none and Dirt corners. Heights
  never change.
- **Fish**: shoals are animal units with `fishCount`; the water body is the `Fish` walk-connect area of the catch tile.
  `fishShoal` returns the fullest (lower slot on ties); the effect lowers it by one and kills it at zero.
- **Exhaustion**: `World::setExhaustion` stores a reason (woodcutter, quarry, fisher, three mines) and emits
  `HouseExhausted` once per set; a later success clears it. The worker keeps retrying; the house never closes.

## Inputs and outputs

In: quarry, mine and fisher work ([work-cycle.md](work-cycle.md)). Out: deposit and height writes, `HouseExhausted`,
`TerrainDirty` (deposits), which marks passability and logistics dirty.

## Gaps

`fishShoal` scans the whole unit pool; no per-body index. The relabel cost of a stone exhaustion on
`PassabilityCache::update` is unmeasured (ADR-0019 Open); the exhaustion ring look awaits the owner's in-game comparison.
No `world_check` function covers deposits.

## Tests

`stone_dig_test`, `ore_dig_test`, `deposit_table_test`; scenarios `quarry_dig*`, `quarry_exhausted`, `coal_mine_*`,
`expect_deposit_kind`. Not covered: iron and gold mines, the fisher.
