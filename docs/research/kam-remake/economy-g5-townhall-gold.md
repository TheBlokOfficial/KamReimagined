# Remake: town hall gold limit and acceptance (G5, slice 8a)

Source: `D:\Projekty\kam_remake_ref` (`c24539f`), read-only. `T` = `src/houses/KM_HouseTownHall.pas`, `H` = `src/houses/KM_Houses.pas`, `D` = `src/units/tasks/KM_UnitTaskDelivery.pas`, `L` = `src/hands/KM_HandLogistics.pas`, `U` = `src/res/KM_ResUnits.pas`.
**Obs** = Observable, **Int** = Internal. Changelog: no town hall entry after r16397 (`Changelog.txt` top); the earlier entries only touch troop costs (`:1805`, `:1492`), so r16397 = this code.

## 1. Max gold and demand count

| Rule | Tag | Src |
|---|---|---|
| Max gold `GoldMaxCnt` starts at `Max(MAX_WARES_IN_HOUSE = 5, highest TH_TROOP_COST)`; default costs 2/3/5/8/8 give **8** | Obs | `T:56-62`, `H`-const `KM_Defaults.pas:299`, `U:215-217` |
| The start value uses the troop costs at construction time (a script can change them) | Int | `T:57-62`, `U:668-669` |
| Range 0..65535 (`High(Word)`), saved with the house | Obs | `T:10,101-105,74,84` |
| Ware distribution for the gold slot (id 1) is `GoldMaxCnt`, other slots 0 | Int | `T:87-90` |
| Demand (`UpdateDemands`): `delivering = WareDeliveryCnt - closing`; `toMax = max - delivering`; `unmet = delivering - stock`; `toLimit = 30 - unmet`; new demands = `Min(toLimit, toMax)`. `WareDeliveryCnt` counts stock plus wares ordered or walking, so **en route counts toward the max** | Obs | `H:2221-2266` |
| At most 30 unmet gold demands at once (other houses 5) | Obs | `H:2223-2232`, `Changelog.txt:300` |
| Surplus demand is removed only if no serf has taken it; walking serfs keep going | Int | `H:2268-2275` |
| `UpdateDemands` runs on activation, after load and whenever the max changes | Int | `T:105,190,196` |

## 2. Delivery over the max

| Rule | Tag | Src |
|---|---|---|
| A serf is turned back (delivery abandoned, not accepted) when `GoldCnt + deliveries taken and walking to this house > GoldMaxCnt`. Strictly `>`; the count includes the serf asking | Obs | `T:200-205`, `L:993-1009` |
| Same check also fails for any ware except gold, and when delivery mode is not delivery (base rule) | Obs | `T:202`, `H:1001-1004` |
| The check runs while walking and again inside the house; skipped when the delivery is forced (`fForceDelivery`) | Int | `D:185-195` |
| Example, max 8: stock 5, 3 walking (including this serf) gives 8, accepted; a 4th walking gives 9, abandoned | Int | derived from `T:204` |
| Gold already above the max (max lowered) stays; it only blocks arrivals | Int | `T:101-105`, `T:204` |

## 3. Can the max be changed

Yes, in the game: the house panel row `ResRow_TH_MaxGold` with -/+ steps via `House_TownHall_Change`, command `gicHouseTownHallMaxGold`, clamped 0..65535 (`KM_GUIGameHouse.pas:896,1300-1308`, `KM_GameInputProcess.pas:1047`). Also by script action (`KM_ScriptingActions.pas:3116`, read `KM_ScriptingStates.pas:3283`) and in the map editor (`KM_GUIMapEdHouse.pas:542-550`). Obs.

## Attention

- Not read: the step sizes of the panel buttons (`GetMultiplicator` is used elsewhere; see `economy-g5-market.md`).
- The "taken" count excludes demands not yet assigned to a serf (`jsTaken` only), so the abandon test can pass while demand exceeds the max briefly; `UpdateDemands` keeps demand at the max.
