# world.cpp cut B map (main a2b036d, world.cpp 1864 lines)

Line numbers from `src/sim/src/world.cpp`. Ranges include the leading comment lines where one exists. Verified by reading.
Pinned to a2b036d; the `doorOf` change merged after it (282d8d5) edits lines 1213 and 1437 in place, so the ranges still
hold within a line or two. Session 119 accepted all four recommendations below: the place/complete half moves too,
`demolishHouse` stays in the commands file, `SetUnitChoice` and the terrain applies move, files take the `world_` prefix.

## 1. Function tables

### (a) House lifecycle -> `world_houses.cpp`

| Function | Lines | Size | Note |
|---|---|---|---|
| `insertBuiltHouse` | 335-357 | 23 | mission/placed finished house; uses `planRect`, `forEachPlanTile` |
| `completeSite` | 359-420 | 62 | site -> Done; `entranceTile` at 392 |
| `unlockReleasedHouses` | 422-429 | 8 | called by insertBuiltHouse and completeSite |
| `assignWorker` | 1170-1183 | 14 | |
| `releaseWorker` | 1185-1200 | 16 | calls `dropRecruit` |
| `enterHouse` | 1202-1222 | 21 | **line 1213 `tileBelowEntrance`** (parallel slice) |
| `finishEntry` | 1224-1248 | 25 | comment block 1224-1227 |
| `dropRecruit` | 1282-1288 | 7 | |
| `leaveHouse` | 1290-1339 | 50 | |
| `standOutside` | 1341-1353 | 13 | |
| `evictWorker` | 1355-1381 | 27 | comment starts ~1355 |
| `damageHouse` | 1383-1407 | 25 | |
| `houseHealth` | 1409-1420 | 12 | |
| `lockSiteFootprint` | 1422-1459 | 38 | **line 1437 `tileBelowEntrance`** (parallel slice) |
| `destroyHouse` | 1461-1624 | 164 | uses `rubbleTile`, `kRubble*`, `planRect`; 1532 `entranceTile` |

Ranges 1170-1248, 1282-1459 and 1461-1624 are almost contiguous; carve out the four delivery/recruit
members that sit inside (stay in world.cpp, see below). Total about 420 lines of members plus 95 (335-429).

Stay in world.cpp although they sit inside the range:
- `isBarracks` 1250-1252 (house-type query, also used by `storeBarred`)
- `storeBarred` 1254-1266 and `stockPairAllowed` 1268-1275 (delivery policy, used by `openDelivery` at 613-614)
- `hostsRecruit` 1277-1280 (barracks recruit query; recommendation: stays, or moves with barracks glue later)

Ambiguous, recommendation:
- `insertBuiltHouse`/`completeSite`/`unlockReleasedHouses` (335-429): heat-map names only `enterHouse..destroyHouse`.
  Recommend moving them too; they are the place/complete half of the lifecycle, and moving them makes `planRect`
  private to the new file (otherwise it must go to world_internal.hpp).
- `assignBuilder` x3 (800-847), `linkBuilder` 1035-1052, `isFreeBuilder`, `releaseBuilderBooking/Deliveries`: builder
  logistics, stay in world.cpp.
- `houseAt` 1060-1077: query, stays.
- `demolishHouse` 1022-1029: validates and calls `destroyHouse`; it sits inside the command block (below). Keep in the
  commands file so the block stays contiguous; a one-line move later if wanted.
- Plans (`placeHousePlan`, `addFieldPlan`, `removeFieldPlan`, plan `apply`s) are already in `plan.cpp`; nothing to move.

### (b) Fields -> `world_fields.cpp`

| Function | Lines | Size |
|---|---|---|
| `missionFieldEntry` (anon helper) | 111-127 | 17 |
| `fieldAllowed` | 1079-1098 | 20 |
| `fieldAt` | 1100-1110 | 11 |
| `insertMissionField` | 1112-1126 | 15 |
| `placeField` | 1128-1154 | 27 |
| `setField` | 1156-1168 | 13 |

Contiguous 1079-1168 (90 lines). Growth (`growFields`, wheel, `queueFieldGrowth`) is not in world.cpp; no change.
`fieldAllowed` uses `lockBit`/`kFootprintLocks` (already in world_internal.hpp). `missionFieldEntry` uses
`core::RandomStream`, `RngDomain::Terrain` (includes `kr/core/random.hpp`, `kr/sim/rng_domain.hpp`).

### (c) Command `apply` overloads -> `world_commands.cpp`

Contiguous block 849-1033 (185 lines), no anon-namespace helper used inside:

| Function | Lines |
|---|---|
| `setRepair` | 849-856 |
| `apply(SetRepair)` | 858-860 |
| `apply(SetDeliveryMode)` | 862-870 |
| `apply(SetHouseAccept)` | 872-906 |
| `apply(SetHouseTakeOut)` | 908-926 |
| `apply(SetBarracksRecruitAccept)` | 928-935 |
| `apply(SetClosedForWorker)` | 937-952 |
| `apply(SetWoodcutterMode)` | 954-973 |
| `apply(SetWareDistribution)` | 975-990 |
| `updateDeliveryMode` | 992-1001 (helper of the SetDeliveryMode/Accept applies; stays with them) |
| `setWareOrder` | 1003-1016 |
| `apply(SetWareOrder)` | 1018-1020 |
| `demolishHouse` | 1022-1029 |
| `apply(DemolishHouse)` | 1031-1033 |

Also, non-contiguous:
- `apply(SetUnitChoice)` 1740-1747 (8). Ambiguous: sits after `unitChoice`/`isUnitChoice`; recommend move (it is a command apply).
- Terrain edit applies `(command, TerrainDirty&)`: `SetVertexHeight` 1823-1829, `AdjustVertexHeight` 1831-1840,
  `SetVertexKind` 1842-1852, plus `writeHeight` 1854-1862 (comment at 1854). Ambiguous: heat-map lists only the
  hand-based overloads. Recommend moving them too (same dispatch in `tick`, 40 lines, `writeHeight` used only by them).
- `matchSnapshotSizes` 1817-1821 sits between; stays.

Other `apply` overloads already live in `barracks.cpp`, `group_order.cpp`, `market.cpp`, `plan.cpp`, `school.cpp`.

## 2. Shared helpers and file-local state

File-local items in the anonymous namespace (26-129) and who uses them:

| Item | Lines | Users | Destination |
|---|---|---|---|
| `kOccupancyCheckInterval` | 28 | `tick` (1802-1808) | stays |
| `kNeedsHand<T>` | 31-47 | `tick` dispatch (1773) only | stays (not command-file local: it is `tick`'s) |
| `kRubbleObject`, `kRubbleVariants`, `rubbleTile` | 49-61 | `destroyHouse` 1546-1549 only | -> world_houses.cpp |
| `kInputDemandCap`, `kTownHallQueuedCap` | 63-66 | `updateInputDemand` 501 only | stays |
| `defaultEnemies`, `startUnlocked`, `unitTypesOf` | 68-101 | constructor only | stays |
| `planRect` | 103-109 | 349 (`insertBuiltHouse`), 1434 (`lockSiteFootprint`), 1561 (`destroyHouse`) | -> world_houses.cpp (all three move) |
| `missionFieldEntry` | 111-127 | `insertMissionField` 1118 only | -> world_fields.cpp |

So nothing new has to go to `world_internal.hpp`. Already there and used by moved code: `forEachPlanTile`,
`lockBit`, `kFootprintLocks`, `footprintLocks`, `isUnitOwner`. No `static` variables, `using` declarations, local
structs or thread_locals exist in world.cpp (grep). Only local lambdas, which move with their functions.
If `insertBuiltHouse` were left behind, `planRect` would have to move to world_internal.hpp as `inline`.

Includes the new files need (derive from the code): all: `world_internal.hpp`, `<kr/sim/world.hpp>`; houses:
`footprint_pos.hpp` (`toTilePos`), `<kr/core/random.hpp>`, `<kr/sim/rng_domain.hpp>`, `<cassert>`, `<algorithm>`;
`ware_slot.hpp` possibly for `completeSite`/`destroyHouse` (check at compile); commands: `ware_slot.hpp` (accept/take-out),
`<algorithm>`. Unused includes left in world.cpp are harmless (check clang-tidy/warnings-as-errors only for
unused-include rules, none seen).

## 3. Target files and sizes (estimates)

| File | Content | Lines |
|---|---|---|
| `world_houses.cpp` | (a) + `rubbleTile`, `planRect`, constants, includes | about 560 |
| `world_fields.cpp` | (b) + `missionFieldEntry` | about 125 |
| `world_commands.cpp` | (c) block + SetUnitChoice + terrain applies | about 255 |
| `world.cpp` after | 1864 minus about 890 moved | about 980 |

Register all three in `src/sim/CMakeLists.txt` next to `src/world_check.cpp`/`src/world_save.cpp` (lines 54-56).
No UNITY_BUILD in the top CMakeLists.txt (grep found none), so the anon-namespace items do not collide.

Names: the heat-map proposed `house_life.cpp`, `field_ops.cpp`, `world_commands.cpp`; the brief proposes the `world_*`
prefix, consistent with `world_save.cpp`/`world_check.cpp`. Recommend the `world_` prefix.

## Risks

- No static state, no namespace-scope variable with dynamic init, no inline functions defined in the cpp, so no
  static-init-order or ODR change. `kNeedsHand` is a variable template and stays in `tick`'s file.
- `apply` overloads are all declared in `world.hpp`; moving does not change overload resolution. The two
  `apply(...)` families (hand-based and `(command, TerrainDirty&)`) are dispatched in `tick` by `kNeedsHand`; keep that list in world.cpp.
- `assert` bodies: same NDEBUG configuration for every TU, no change. `releaseWorker` asserts at 1192.
- Parallel slice `tileBelowEntrance` -> `doorOf`: occurs at 1213 (`enterHouse`) and 1437 (`lockSiteFootprint`), both
  in the lifecycle move. Do the move after that slice merges or re-grep by name; whichever lands second must reapply.
- Compiler-dependent: GCC inlining across TUs can differ without LTO, but results are bit-identical (integer code);
  only speed could shift marginally (houses are cold paths). Check with the hash-equality test noted in the heat-map (step 3).
- World.cpp line numbers cited in heat-map (1303-1421, 1510-1599, 1633-2086) are stale; this note uses current ones.
