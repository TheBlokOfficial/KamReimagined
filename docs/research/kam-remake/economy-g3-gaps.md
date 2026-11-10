# Economy G3 gaps

Remake r16397 reference copy `D:\Projekty\kam_remake_ref`. O = Observable, I = Internal.

## 1. GetTilesWithinDistance (stonemason 16, fisherman 14)

| Question | Finding | Tag |
|---|---|---|
| Metric / bound | Walking-distance flood fill, not straight-line. `FEAT_USE_WALKING_DISTANCE = True` (`src/common/KM_Defaults.pas:87`). Cost 5 per straight step, 7 per diagonal (about 1.41x), tile accepted while `walkDistance <= radius*5` (`src/terrain/KM_TerrainFinder.pas:217-218,228`). So radius 16 = 80 cost units: 16 straight steps, or about 11 diagonal steps. | O |
| Reachability | Every tile on the path must have `aPass` in its passability (tpWalk for the callers, `KM_Terrain.pas:2460` etc.); blocked tiles are not entered. Diagonal steps are denied if the object on a neighbouring tile has `DiagonalBlocked` (`KM_TerrainFinder.pas:248-267`). Reachable = within the bound through walkable tiles, no separate route test. | O |
| Unused fallback | Only if the flag were False: square box scan, `GetLengthDiag <= radius` (`KM_TerrainFinder.pas:291-294`). Dead code in the release. | I |
| List order | Recursive depth-first, not sorted by distance. A tile is added on its first visit (`fVisited = 255`), later shorter paths only update the distance (`:234-238`). Neighbour order per tile: (x-1,y-1), (x-1,y), (x-1,y+1), (x,y-1), (x,y+1), (x+1,y-1), (x+1,y), (x+1,y+1) (`:246-267`). The order is only an implementation detail unless a caller takes the first item. | I |
| `TKMPointList.GetRandom` | One draw: `fItems[KaMRandom(fCount)]`; returns False with no draw if empty (`src/common/KM_CommonClasses.pas:854-858`). | I (one RNG draw is O for replay parity) |

## 2. Fish choice in a water body

`TKMHandAnimals.GetFishInWaterBody(aWaterID, FindHighestCount)` is at `src/hands/KM_Hand.pas:2280-2305`.

| Question | Finding | Tag |
|---|---|---|
| Which shoal | Linear scan of animal units in list order. Keeps the shoal with the strictly highest `FishCount` in that water body (`WalkConnect[wcFish] = aWaterID`); ties go to the first in list order. No RNG, no distance. Skips dead and dying fish. Returns nil if `aWaterID = 0`. | O (largest shoal) |
| `aTestOnly` | `CatchFish(aTestOnly)` passes `not aTestOnly` as `FindHighestCount` and does not call `ReduceFish` (`KM_Terrain.pas:3129-3139`). With `aTestOnly` the scan exits at the first shoal with count > 0 (`KM_Hand.pas:2301`), and the result is only used as nil / not nil. `WaterHasFish` uses False too (`KM_Terrain.pas:3125`). Nothing else changes. | I |
| Water body of the catch | The tile one step in the fisherman's direction (`KM_Terrain.pas:3134`), not the shoal's own tile. | O |

## 3. Beast sprites and unit actions in our code

| Question | Finding |
|---|---|
| Does our importer read the beast table? | Yes. `src/data/src/house_dat.cpp:109-118` reads 30 loops (`kHouseDatBeastLoops`, `src/data/include/kr/data/house_dat.hpp:30`) into `file.beasts`, indexed by `houseDatBeastIndex(house 0 swine / 1 stables, beast 0..4, age 0..2)` (`house_dat.hpp:116-119`). Each loop is a 70-byte `AnimLoop` (`anim_loop.hpp:14-23`): `steps` (int16, as stored, sprite number = value + 1), `count`, `moveX`, `moveY`. Nothing is missing. |
| Remake layout | `fBeastAnim: array[1..2,1..5,1..3] of TKMAnimLoop` read raw as 30*70 bytes at the start of the file (`src/res/KM_ResHouses.pas:125,913`). 1 = swine, 2 = stables (`:893-894`). |
| Remake drawing (O) | `AddHouseStableBeasts` (`src/render/KM_RenderPool.pas:976-993`): sprite id = `Interpolation.Beast(house, beast, age, animStep, TickFrac)` (an interpolated frame of the loop). Position = house position + (`MoveX` + sprite pivot) / CELL_SIZE_PX, minus terrain height. Anim step = the house `FlagAnimStep` (`src/houses/KM_HouseSwineStable.pas:106`). Slots 1..5 are drawn when `fBeastAge[I] > 0`, age = `Min(age, 3)`, only when the house is built, on top of the house work animation and under the breeder. |
| `UnitAction` coverage | `src/data/include/kr/data/unit_dat.hpp:42-57` has Walk, Work, Special, Die, Work1, Work2, WorkEnd, Eat, WalkArm, WalkTool, WalkBooty, WalkTool2, WalkBooty2, Unknown. All six asked for are present. |
