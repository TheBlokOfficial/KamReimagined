# Economy G3 (E16b): farmer and winemaker fields

Reference r16397, `D:\Projekty\kam_remake_ref` (checkout c24539f). Changelog top (`Changelog.txt:17-21`, "r_____" block) has only unrelated fixes after r16397 (terrain connectivity after brushes, replay, animals); nothing on fields. Builds on `terrain-resources.md` Q2, `economy-construction-road-field.md`. Tags: O = Observable, I = Internal. Tick = 1/10 s. Paths relative to the reference `src/`.

## 1. Growth

| Finding | Value | Source | Tag |
|---|---|---|---|
| Cadence | Each tile processed once per `TERRAIN_PACE` = 200 ticks; tile index `A` (row-major, 0-based) is visited when `animStep mod 200 = A mod 200`. Per-tile fixed phase, not global | `common/KM_Defaults.pas:17`, `terrain/KM_Terrain.pas:5439-5491` | I (phase), O (period) |
| Age counter | `FieldAge` increments by 1 per visit while `1 <= age <= 254`; age 0 and 255 never grow | `KM_Terrain.pas:5448-5450` | I |
| Corn thresholds (ages) | stage1 sown 1..6, stage2 at 7, stage3 at 11, stage4 at 22, ripe at 32 (= 6400/200); jump to 255 on reaching 32 | `res/KM_ResMapElements.pas:89-93`, `KM_Terrain.pas:5452-5461` | O |
| Corn visuals | age 1 terrain 61 (set instantly by sow); 7 -> terrain 59, no object; 11 -> terrain 60; 22 -> terrain 60 + object 58; 32 -> terrain 60 + object 59, age = 255. Stage 5 (ripe look) by `GetCornStage` is age 31 or 255, but harvestable only at 255 | `KM_Terrain.pas:3345, 5453-5459, 5353-5376` | O |
| Wine thresholds | object 54 at age 1 (after planting/cut), 55 at age 8, 56 at 17, ripe at 25 (= 5000/200) -> object 57, age 255. Terrain stays 55 | `KM_ResMapElements.pas:99-101`, `KM_Terrain.pas:5464-5471` | O |
| Real time sow -> ripe, corn | age 1 -> 32 is 31 visits: 6001..6200 ticks (~600-620 s) depending on tile phase | derived from the above | O |
| Real time, wine | age 1 -> 25 is 24 visits: 4801..5000 ticks (~480-500 s). Same after each harvest (CutGrapes resets to age 1) | derived | O |
| What sowing resets | `SowCorn`: age = 1, terrain 61. Cut corn: age 0, terrain 63 (stubble), object none; corn at age 0 is "empty/cut" and sowable. Fresh builder-made corn field: age 0, terrain 62 | `KM_Terrain.pas:3342-3358, 2397, 3422` | O |
| Wine harvest reset | age 1, object 54 (no stub state, no sowing) | `KM_Terrain.pas:3361-3368` | O |
| Dependencies | None: no owner, house, terrain-type or season check. Growth runs only if `DYNAMIC_TERRAIN` is on. Field kind is checked (`TileIsCornField` / `TileIsWineField`) only to pick the visuals; age still increments otherwise | `KM_Terrain.pas:5426, 5451-5472` | O |
| Road over field | `SetRoads` and `RemRoad` set `FieldAge := 0` and overlay road; wine/corn object removed. Field stops being a field (`TileOverlay <> toNone`) | `KM_Terrain.pas:2222-2229, 2246-2250, 1652-1661` | O |
| Random start age | Only with `aRandomAge` (map/script load) via `KaMRandom`; normal play uses fixed age (corn 0, wine 1) | `KM_Terrain.pas:3421-3470` | I |

Note: wine ages 8/17 and corn 7/11/22 are the same 200-tick-quantised values as `terrain-resources.md` Q2 records; the new point is that a tile's phase is its index mod 200, so ripening varies by up to 200 ticks per tile.

## 2. Choosing the field

| Finding | Detail | Source | Tag |
|---|---|---|---|
| Centre and radius | Centre = `Home.PointBelowEntrance`; radius = `MiningRange` of farmer = 10 (tiles within distance 10 reachable by `tpWalk`; vineyard worker uses the same unit type) | `units/tasks/KM_UnitTaskMining.pas:53-58`, `res/KM_ResUnits.pas:423-427` | O |
| Candidate filter, corn | tile is corn field (no overlay), not the avoid tile, not locked (a unit standing on it with a locked action), a route can be made from the centre | `KM_Terrain.pas:2548-2563, 1775-1786` | O |
| Sow vs harvest | Mode from `ChooseToCutOrPlant`: farm with corn output `>= MAX_WARES_IN_HOUSE` -> plant only; otherwise "any". Plant = age 0 tiles; cut = age 255 tiles. In "any" mode both kinds are candidates in one pool, so no priority: the pick is random among them | `KM_UnitTaskMining.pas:103-106`, `KM_Terrain.pas:2553-2554` | O |
| Ranking | None. Near list: `lengthSqr <= (radius div 2)^2` = 25 (5 tiles); far list: the rest. Random pick from near; if near empty, random from far | `KM_Terrain.pas:2558-2568` | O |
| RNG | `GetRandom` of the point list (game RNG, `KaMRandom`), one draw per search | `KM_Terrain.pas:2566-2568` | I |
| Result mode | Result action follows the chosen tile: age 255 -> cut, else sow. If nothing: no plan (farmer idles) | `KM_Terrain.pas:2574-2580`, `units/KM_UnitWorkPlan.pas:352-361` | O |
| Reservation | No explicit claim. A tile is excluded only while another unit stands on it in a locked action (`TileIsLocked`). Two farmers may head for the same tile; the later one at arrival (phase 2) finds it locked/depleted and re-plans from the house door with the old tile as avoid | `KM_UnitTaskMining.pas:77-85, 141-160, 268-273` | O |
| Wine search | Same radius/centre, only age-255 wine tiles, same near/far random choice, avoid and lock tests. Target direction forced to N | `KM_Terrain.pas:2452-2488`, `KM_UnitWorkPlan.pas:166-167, 370` | O |
| Approach and facing | The worker walks onto the field tile itself (`Loc` = field tile). Corn: `dirNA` (no turn; work animation direction taken from the walk direction, first direction with frames if none); wine: `dirN` | `KM_UnitWorkPlan.pas:357-359, 370`, `KM_UnitTaskMining.pas:285-294` | O |
| Walk animation | Cut: `uaWalkTool` out, `uaWalkBooty` back, work `uaWork`; sow: `uaWalk`/`uaWork1`/`uaWalk`; wine: `uaWalkTool2` / `uaWork2` / `uaWalkBooty2` | `KM_UnitWorkPlan.pas:357-370` | O |

## 3. Working

| Finding | Detail | Source | Tag |
|---|---|---|---|
| Work time | `WorkCyc * max(frameCount of work anim in facing direction, 1)` ticks. Corn cut 6 cycles, sow 10 cycles, wine 5 cycles. Frame counts come from the unit anim data (not read here) | `KM_UnitTaskMining.pas:296-297`, `KM_UnitWorkPlan.pas:357-370` | O |
| After-work delay | `AfterWorkDelay` = 0 for farmer and winemaker; phases 3 and 5 add 0-tick stays | `KM_UnitWorkPlan.pas:102-113`, `KM_UnitTaskMining.pas:275-281, 299-304` | O |
| When the field changes | At the end of the work (phase 6), once, instantly: `SowCorn` / `CutCorn` / `CutGrapes`. Not during the swing | `KM_UnitTaskMining.pas:305-311` | O |
| Cut check | `CutCorn` works only if tile is corn and `GetCornStage = 5` (age 31 or 255); `CutGrapes` only at wine stage 3 (object 57). Failure -> `fDistantResAcquired = false`, no ware | `KM_Terrain.pas:3350-3368` | O |
| Walk home | Carries the ware in `uaWalkBooty` (corn) / `uaWalkBooty2` (grapes); sow trip returns with the plain/tool walk | `KM_UnitWorkPlan.pas:357-370`, `KM_UnitTaskMining.pas:331-336` | O |
| Yield per trip | `ProdCount = Houses[home].ResProductionX` (value from the house data file; code sets a literal only for fisherman, `res/KM_ResHouses.pas:801`). Product added to the house output at the end of the in-house phase, only if the cut succeeded. Sow trip yields nothing (product none, count 0) | `KM_UnitWorkPlan.pas:124-131`, `KM_UnitTaskMining.pas:399-421` | O; value not verified |
| Winemaker in the house | On entry (phase 9) house state = work, smoke on, then 3 house actions in order: `haWork1` x1 cycle, `haWork2` x11 cycles, `haWork5` x1 cycle; each lasts `round(animFrames * cycles)` ticks (the unit idles `time-1`, last one `time-2`); house work sub-action switches per step. Farmer (corn) has no in-house actions: the task goes straight to the ware output after entering | `KM_UnitWorkPlan.pas:116-121, 371-373`, `KM_UnitTaskMining.pas:339-387` | O |
| After the trip | House idle, unit rests `WorkerRest * 10` ticks (`AfterWorkIdle`), then the next search | `KM_UnitWorkPlan.pas:250`, `KM_UnitTaskMining.pas:423-424` | O |
| Mid-trip: field gone | Phase 2 (arrival): `ResourceExists` false (tile no longer a field of the kind, or age changed) -> `FindAnotherWorkPlan`. Corn special case: if the target was ripe but is now age 0 (someone cut it), the plan converts to sow (10 cycles, no corn, `uaWalkTool` back). Walking phase: `WalkShouldAbandon` stops the walk if locked, missing or gone | `KM_UnitTaskMining.pas:77-85, 183-199, 268-273` | O |
| Mid-trip: road over the field | Tile gets overlay road, so `TileIsCornField` is false -> same as field gone. After phase 2, if the road appears during the work swing, phase 6 still runs: `SowCorn` writes age 1 + terrain 61 onto the road tile without checking the overlay (`SowCorn` has no field test; `CutCorn`/`CutGrapes` do check, so they just fail). Not verified in play | `KM_Terrain.pas:3342-3368` | O (inferred) |
| Home destroyed mid-trip | Task ends at once | `KM_UnitTaskMining.pas:233-238` | O |
| Walk cancel | The task may be cancelled by the game only in phases 1 and 7 (walking) | `KM_UnitTaskMining.pas:212-216` | I |

## Implications for our registry (ADR-0018 point 10)

Registry needs: `age` (0..254, 255 = ripe) or equivalent, growth step every 200 ticks per tile with phase = tile index mod 200 (Observable effect: ripening scatter of up to 200 ticks, ~20 s; a global 200-tick phase would be a tiny deviation). Candidates by mode, near/far split at `lengthSqr <= 25`, one RNG draw, no ranking.

## Open

- `ResProductionX` of farm and vineyard (data file, not read here): corn/wine per trip. Check `terrain-resources.md` or house data table.
- Work-animation frame counts for farmer `uaWork`/`uaWork1` and winemaker `uaWork2` (needed for exact tick times); not in the code read.
- Wine house action frame counts (`haWork1/2/5`) for the winemaker's in-house duration.
- Whether `SowCorn` on a road tile (road laid during the swing) is reachable in play: needs a scenario test in Remake; only inferred from code.
- `GetRandom` of `TKMPointList` (single `KaMRandom(Count)` draw?) not opened.
- Is `DYNAMIC_TERRAIN` always true in release? Not checked.
- Tile phase ordering at game start (`fAnimStep` initial value, load/save) not checked.
