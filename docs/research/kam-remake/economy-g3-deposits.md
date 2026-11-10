# KaM Remake: workers on depleting terrain resources (E16a)

Scope: stonemason (quarry), coal/iron/gold miner, fisherman. Behaviour of r16397. Changelog entries after r16397 (`Changelog.txt:17-21`: terrain connectivity after brushes, replay without AI, animals blocking diagonal walkers) do not touch these. Tags: **O** Observable, **I** Internal. Ticks are 10/s. Paths relative to `D:\Projekty\kam_remake_ref\src`; `T` = `terrain/KM_Terrain.pas`, `M` = `units/tasks/KM_UnitTaskMining.pas`, `W` = `units/KM_UnitWorkPlan.pas`. Stone and ore stage tables are in `terrain-resources.md` Q1 and are not repeated. Generic walk-out/work/return is in `economy-work-task.md`.

## Q1. Finding the spot

Common: the plan is built when the idle worker, standing at the house entrance, asks for a job (`units/KM_Units.pas:704-753`). Search centre = tile below the house entrance (`M:53-58`, `PointBelowEntrance`). Tasks are skipped without searching when the output ware stack is full (quarry, fisher: `Units.pas:726-728`).

| Worker | Search area | Candidate = valid tile | Choice | Approach tile / facing | Source |
|---|---|---|---|---|---|
| Stonemason | `MiningRange` 16 (`ResUnits.pas:428`) tiles walk-reachable from the centre within radius 16 (`GetTilesWithinDistance`, tpWalk; shape of the radius not verified, tree finder adds `GetLengthDiag` <= r) | Walkable tile P with `Y>=2`, stone deposit on the tile **above** (P.X, P.Y-1), P not locked by another unit (a unit whose current action is "locked", i.e. working or standing in a locked stay), a walk route exists centre->P | Uniform random over all candidates (`GetRandom`, KaMRandom); no distance ranking | Stand on P, `dirN` (face the stone) | `T:2585-2628`, `W:500-513` |
| Coal miner | Rect around centre: Left 4, Top 5, Right 5, Bottom 2 (`KMRect(4,5,5,2)`, loops `T:2725-2726`) | Tile whose terrain id is an ore stage of coal, by stage, see density rule | Richest non-empty density class wins, then uniform random within class | No walking: the miner stays inside the house; `Loc` = ore tile, used only for the decrement | `T:2631-2665, 2704-2753`, `W:284-296` |
| Iron miner | Left 7, Top 11, Right 5, Bottom 2 | iron stages | as above | as above | `T:2659-2661`, `W:298-311` |
| Gold miner | Left 7, Top 11, Right 6, Bottom 2 | gold stages | as above | as above | `T:2659`, `W:312-325` |
| Fisherman | `MiningRange` 14 (`ResUnits.pas:429`), walk-reachable tiles within radius 14 | Walkable P, not locked by another unit, route exists, and at least one of its 8 neighbours is water **with a fish unit** in that water body (`WaterHasFish`, `T:3123-3125`: any fish in the same `WalkConnect[wcFish]` body, not that tile) | Uniform random over all (P, direction-to-water) pairs, so a tile with 3 water neighbours is 3x as likely | Stand on P, face the water neighbour; the fish is caught "1 tile in that direction" (`T:3134`) | `T:2900-2948`, `W:489-499` |

Notes:
- **O** Rect wording: `KMRect(7,11,6,2)` fields are Left, Top, Right, Bottom (loop bounds `T:2725-2726`: `Y from aLoc.Y-Top to aLoc.Y+Bottom`, `X from aLoc.X-Left to aLoc.X+Right`). Gold 7/11/6/2, iron 7/11/5/2, coal 4/5/5/2. Mines thus reach mostly **north** of the entrance (up to 11 rows), 2 rows south.
- **O** Ore density rule (`T:2704-2753`, tile ids as measured from KaM, `T:2717`): five classes by remaining stage. Class 0 = poorest stage (gold 144, iron 148, coal 152) only inside the rect shrunk by 2 on every side; class 1 (145/149/153) only inside the rect shrunk by 1; classes 2 (146, iron also 259 / 150 / 154), 3 (147/151/155), 4 (307/260/263) over the whole rect. Search order: class 4, 3, 2, 1, 0 (`T:2645-2649`). So the miner always takes the richest stage in reach; poor tiles are used only when close to the house. The dead code `FindOrePointsByDistance` (`T:2668`) is not used by `FindOre`.
- **I** Mines have no approach tile and no reservation: two miners of one mine may pick the same tile; the second decrement hits a changed tile and returns False, no ware (`T:3720` comment, `M:405-415`). Max workers per mine (gold 3, iron 4, coal 6) are in `economy-construction-assign.md`.
- **I** RNG: `GetRandom` of the point list draws from KaMRandom (the game RNG); stone and fish lists are built in tile scan order of the finder, so the draw is reproducible only with the same scan order. Not verified: the exact `GetTilesWithinDistance` order.
- **O** Retarget on arrival: walking phase 2 re-checks that the stone still exists, the tile is still free and the worker stands on it; otherwise a new spot is searched excluding the old (`M:265-273`, `:141-159`); no new spot ends the task with no ware. While walking, the task is abandoned if someone took the tile or the resource vanished (`M:77-85`). Walking can be cancelled only at the walking phases (`M:212-216`).

## Q2. Working the spot

| Worker | Sequence | Timing | Decrement moment | Yield | Source |
|---|---|---|---|---|---|
| Stonemason | walk out (`uaWalk`), face N, work (`uaWork`) cycles, then walk back with a tool (`uaWalkTool`) carrying the stone, enter, house works | work = `WorkCyc 8` x frame count of the work animation; after-work delay 0. House: `haWork1` x1, `haWork2` x9, `haWork5` x1 (animation-frames x count) | In phase 6, right **after the work swing, before walking home**: `DecStoneDeposit(P.X, P.Y-1)` (stage down + flatten, see `terrain-resources.md`). Result False (not a stone tile) -> no ware | `ResProductionX` of the quarry (`W:128`, `W:505`), added to house output after the house animation (`M:413-416`) | `W:500-513`, `M:296-297, 306-308, 399-421` |
| Coal / iron / gold miner | no walking; house animations only: `haWork1` x1, `haWork2` x23 (coal) or x24 (iron, gold), `haWork5` x1 | house animation time, see rows | At the **end** of the house work (phase 11+MAX_WORKPLAN): `DecOreDeposit(Loc, ware)`; ware added only if it returned True | `ResProductionX` of the mine | `W:284-325`, `M:399-421` |
| Fisherman | walk out, face water dir, throw line (`uaWork1`, 13 ticks), work `uaWork2` cycles (`WorkCyc 10` x frames), pull in (`uaWork`, 15 ticks), then walk back with `uaWalkTool` if caught | as listed; fish carried back only on success | Phase 6: `CatchFish`: look at the tile 1 step in the work direction, take any fish unit of that water body (random pick, see below), **reduce its count by 1**; count 0 kills the fish unit. Success -> `uaWalkTool` (carries fish) | `ResProductionX` of the fisherman's hut (r14765 plan: 1 bucket per trip, `Changelog.txt:417`) | `M:276-279, 299-303, 312-316`, `T:3129-3139`, `Units.pas:1204-1219` |

- **O** Stone/ore stage tiles, heights and the "flatten after every dig" rule: `terrain-resources.md` Q1. Ore stage loop (richest to exhausted) 5 digs for gold (307 to 144), iron 5 (260/151/150/149/148, with 259 as an alternative stage 3), coal 5 (263/155/154/153/152). Exhausted ore tile: gold 157-159 (rnd 3), iron 160-163 (rnd 4), coal tile 35 or 36 (rnd 2, `T:3728-3743`).
- **I** The tile rotation is rolled with KaMRandom(4) after each ore dig even when the dig returned False (`T:3747`), so RNG draws differ from stone; for our own RNG this is irrelevant but a determinism pin if replay compat were wanted (it is not).
- **O** Fish: a fish unit is a map animal with `FishCount` 1-255, default 10 (`ResUnits.pas:197`), drawn with a fill-level animation by count (`Units.pas:1182-1200`). One catch = -1. Which fish unit: `GetFishInWaterBody(body, not testOnly)` picks within the connected water body, not only the targeted tile (`T:3135`; internal choice rule in `KM_HandAnimals`, not read). Catch fails (no ware) if the body has no fish left.
- **O** Resource vanishing during the trip: stone gone on arrival -> re-plan or give up (Q1). Each stone has exactly one standing tile (P = stone + (0,1)), locked while a worker stands there, so two quarry workers never dig the same stone at once. Fish: `ResourceExists` tests the catch with `aTestOnly` (`M:201`); if the body empties during the swing, `CatchFish` returns False and the fisher returns empty (`M:312-316`). Ore: a second miner finishing on an already-lowered tile still decrements it if it is a valid stage, else gets False and no ware.
- **O** After the trip: house goes `hstIdle`, worker waits `WorkerRest * 10` ticks (`W:250`, `M:423-424`); `WorkerRest` is in `houses.dat` (not in the checkout; value not verified here).

## Q3. Exhaustion

| Item | Rule | Source |
|---|---|---|
| Quarry | At plan time: if no free candidate (locked tiles excluded), a second search **ignoring locked tiles**; depleted only if that also finds nothing, i.e. a stone tile is only "busy" otherwise | `W:500-513` |
| Fisherman | Same two-step search, locked tiles then ignored | `W:489-499` |
| Mines | Depleted when `FindOre` finds no ore tile of the ware in the rect (first search, no second pass) | `W:284-325` |
| Message | `TaskGetWork`: if the plan says depleted and the house has not yet shown the message, issue it once: `TX_MSG_STONE_DEPLETED`, `TX_MSG_COAL_DEPLETED`, `TX_MSG_IRON_DEPLETED`, `TX_MSG_GOLD_DEPLETED`; the fisher gets `TX_MSG_FISHERMAN_TOO_FAR` if there is no water tile at all within 14 of the entrance-below tile (`CanFindFishingWater`, diag-distance, `T:2951-2960`), else `TX_MSG_FISHERMAN_CANNOT_CATCH` (water but no fish). Flag `ResourceDepleted` is saved with the house | `Units.pas:733-741`, `Houses.pas:961-997` |
| Flag reset | Any later plan that finds a resource resets the flag (the message can come again), e.g. fish appearing by script | `Units.pas:738-741` |
| Retry | The worker is not removed: a task with no plan is discarded and the worker rests `Max(WorkerRest,1)*10` ticks (>= 1 s) then asks again, forever | `Units.pas:666-667, 743-752` |
| Other effects | The flag is read by the GUI (house panel label, `gui/pages_game/KM_GUIGameHouse.pas:732-733, 822-823`), scripting (`KM_ScriptingStates.pas:2842`) and the AI (`ai/KM_AIMayor.pas:687`) which may demolish/replace the house. The house does not close itself | as listed |
| Mid-trip exhaustion | The task has no check at start of the house work; the miner with a lowered tile just produces nothing; the stonemason with a gone stone produces nothing (`DecStoneDeposit` returns False) | `M:308, 405-415` |

## Open

1. Exact radius shape of `GetTilesWithinDistance` (square vs diagonal metric) for quarry and fisherman, and the scan order that feeds `GetRandom`; needs `KM_PathFindingRoadMap`/`KM_TerrainFinder` read.
2. `WorkerRest` and `ResProductionX` for quarry, mines, fisher, and house animation frame counts (`haWork1/2/5`) live in `houses.dat`; not verifiable from the checkout, read from the game install.
3. Fish unit selection inside a water body (`KM_HandAnimals.GetFishInWaterBody`) and how fish initial counts are placed on maps.
4. Whether a quarry stone tile is also reserved by a worker walking toward it (only a worker standing on it locks it; walkers racing to the same P are handled by the arrival check).
5. Whether we want the second "ignore locks" pass as an observable (quarry shows "depleted" only when really empty).
