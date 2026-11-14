# Remake: G4 people UI (school panel, inn panel, thought bubbles)

Source: r16397 reference copy. Paths relative to `D:\Projekty\kam_remake_ref`. `GH` = `src/gui/pages_game/KM_GUIGameHouse.pas`, `HS` = `src/houses/KM_HouseSchool.pas`, `HI` = `src/houses/KM_HouseInn.pas`, `RP` = `src/render/KM_RenderPool.pas`, `KU` = `src/units/KM_Units.pas`. **O** = Observable, **I** = Internal. The generic frame (header, worker, wares rows) is in [economy-house-panel-layout.md](economy-house-panel-layout.md); widgets in `gui-widgets.md`, fonts in `gui-fonts.md`. No `Changelog.txt` entry after r16397 touches school, inn or thoughts (checked top entries `Changelog.txt:1-30`; thought, school and inn lines are all older, e.g. `:361` eat thought, `:537` school Shift click).

Coordinates: school page is `Panel_House_School` at (0,76) 180x266 inside `Panel_House` (9,44) (`GH:368`). Abs = rel + (9,120) in the sidebar frame (assumes the sidebar origin is screen x=0 as in the other note; not re-verified).

## 1. School panel

| Control | Rel (x,y) size | Abs | Sprite / font / text | Tag | Src |
|---|---|---|---|---|---|
| "Needs:" label | (0,2) 180x30, `fntGrey`, centre | (9,122) | text 137 "Needs:" | O | `GH:370`, `KM_TextIDs.inc:152` |
| gold row `TKMWaresRow` | (0,21) 180 wide (21 high) | (9,141) | rxGui `GUIIcon` gold; caption and hint = ware title; count = gold in stock minus 1 while a unit is in training (`HideOneGold`) | O | `GH:372-376,698` |
| WIP button (unit in training, queue[0]) | (0,48) 32x32 | (9,168) | rxGui = unit `GUIIcon` of `Queue[0]`, else sprite 41 (question mark); flag colour = owner; hint text 136 "Cancel current training"; Tag 0 | O | `GH:378-381,1407-1410` |
| progress bar `TKMPercentBar` | (34,54) 146x20 | (43,174) | position = `GetTrainingProgress` (0..1) | O | `GH:382,1412` |
| queue slots 1..5 `TKMButtonFlat` | (36*(i-1),80) 32x32, i=1..5 | x 9,45,81,117,153; y 200 | rxGui = `GUIIcon` of `Queue[i]`, 0 when empty; hint = unit `GUIName`, empty when empty; flag colour = owner; Tag i | O | `GH:383-388,1414-1424` |
| unit name label | (0,116) 180x30, `fntOutline`, centre | (9,236) | `GUIName` of `School_Order[last]` | O | `GH:390,1436` |
| scroll image left / chosen / right | (0,136), (62,136), (124,136), each 54x80 | y 256; x 9, 71, 133 | initial sprites 521/522/523, then unit `GUIScroll` of previous / chosen / next unit; left and right are `Disable`d (not clickable); flag colour = owner | O | `GH:391-395,1433-1442` |
| button left | (0,222) 54x40 | (9,342) | rxGui 35; hint 151 | O | `GH:396,399` |
| button train | (62,222) 54x40 | (71,342) | rxGui 42; hint 152 | O | `GH:397` |
| button right | (124,222) 54x40 | (133,342) | rxGui 36; hint 150 | O | `GH:398` |

Texts (English, `data/text/text.eng.libx`, format `id:text`): 136 "Cancel current training"; 137 "Needs:"; 150 "Next profession. Use RMB or Alt to get to the last profession"; 151 "Previous profession. Use RMB or Alt to get to the first profession"; 152 "Add to queue.|Use Shift or Ctrl to modify the queue and RMB or Alt to fill it" (`|` = line break); 707 "This unit type is not available" (train hint when the unit is blocked). Hints get the hotkey appended via `GetHintWHotkey` (a/s/d defaults for train/prev/next per `Changelog.txt:1019`; the default keys are from the changelog, not from code). Hint refresh: `GH:902-911`. **O**

**Unit chooser. O** `School_Order` (`src/gui/KM_InterfaceGame.pas:132-135`), 14 entries: Serf, Builder, Stonemason, Woodcutter, Carpenter, Fisher, Farmer, Baker, Animal breeder, Butcher, Miner, Metallurgist, Smith, Recruit. `fLastSchoolUnit` is the selected index, one value shared by all schools of the player, kept in save (`GH:15,1690,1698`). Opening a school calls `House_SchoolUnitChange(nil,[])`, which only refreshes (`GH:705`).

| Input | Effect | Tag | Src |
|---|---|---|---|
| left click Left / Right | index -1 / +1, clamped; button disabled at the end (`index>0`, `index<13`); the matching neighbour scroll image hidden when disabled | O | `GH:1383-1386,1428-1431` |
| RMB or Alt+LMB on Left / Right | jump to first (0) / last (13) entry, then the clamped step above is a no-op for that end | O | `GH:1378-1381`; `src/utils/KM_UtilsExt.pas:39,61-64` |
| left click Train | add 1 unit of the chosen type | O | `GH:1394-1397` |
| RMB or Alt+LMB on Train | add 10 (queue fills up to the free slots; `AddUnitToQueue` loops `Min(count,6)`, stops when full) | O | `GH:1391-1392`, `HS:116-133` |
| LMB Train + Shift | add 1, then move that unit to queue position 0 (`SCHOOL_CH_ORDER_TO_0_SHIFT=ssShift`) | O | `GH:169,1399-1400` |
| LMB Train + Ctrl | add 1, then move to position 1 (`ssCtrl`; ahead of everything but the unit in training) | O | `GH:170,1402-1403` |
| LMB queue slot / WIP button | remove that entry (slot 0 = cancel training: the gold is released, next unit starts) | O | `GH:1468`, `HS:213-224,136-150` |
| RMB or Alt+LMB queue slot id | remove id and everything after it (loops `QueueLength-1` down to id, i.e. from index 5) | O | `GH:1457-1459` |
| Shift+LMB queue slot | move that unit to position 0 | O | `GH:1461-1462` |
| Ctrl+LMB queue slot | move to position `min(id,1)` | O | `GH:1464-1465` |

Queue: `fQueue[0..5]`, 6 entries; index 0 is the unit in training, 1..5 are the waiting slots shown (`HS:17`). Full = `Queue[5]<>utNone`. The queue shifts only when index 0 is free and there is gold (`HS:249-262`); at start the unit is created and 1 gold is hidden, consumed at training complete (`HS:233-283`). **O**

Progress bar source **O**: `GetTrainingProgress` = 0 with no unit in training, else (30 for each of work-states 2..5 reached up to 120, plus the current `WorkAnimStep` in the work state) / 150 (`HS:293-305`). So the bar tracks the school work animation (5 phases of 30 steps).

Disabled states **O**: Train disabled when the queue is full or the chosen unit is blocked for the player (`GH:1426-1427`); the chosen scroll image `Enable`d only when the unit is not blocked, so a blocked unit shows a dimmed scroll (`GH:1439`); hint 707 then replaces hint 152 (`GH:908-911`). Left/Right disabled at ends. Hotkeys call the same handlers only when the button is enabled (`GH:1160-1206`). Panel refresh: the page is refreshed on every click handler and when the house is shown; periodic refresh of the progress bar relies on the generic house update (not pinned, see Open).

## 2. Inn panel

**O** Remake has no inn-specific panel: `htInn` falls to the generic branch (`GH:738-757`, `ShowCommonDemand` at `GH:762-789`). There are no eater or food slots in the panel.

| Element | Detail | Tag | Src |
|---|---|---|---|
| layout | "Needs:" label (text 137, `fntGrey`) at Panel_House y 84, then 4 `TKMWaresRow` 180x21 at y 103, 128, 153, 178 (Common y 27+25k; formula from `GH:773,783`, derived) | O | `GH:770-787`; layout formulas as in economy-house-panel-layout.md |
| rows (order) | Bread, Sausage, Wine, Fish, each with the ware icon, title as caption and hint, `CheckWareIn` stock as repeated 14x14 icons (max 5) | O | `src/res/KM_ResHouses.pas:339` |
| output section | none: the inn is not shown with "Delivers" (not verified: `ProducesWares` for the inn; `GH:800-801` shows the gate) | O | see Open |
| worker button | the inn has no worker (not verified), but a hungry worker of any other house shows the inn `GUIIcon` in the worker button | O | `GH:658-662` |
| refresh | rebuilt when the house is selected and by the generic house refresh | I | `GH:739-757` |

Eaters are shown in the world, not in the panel. **O** `INN_MAX_EATERS = 6` slots (`HI:11`); slot choice is a random free slot (`KaMRandom`, `HI:63-87`); an eater is drawn only after it has food (`FoodKind<>wtNone`, `HI:167`). Draw (`HI:142-176`, `AddHouseEater`): offset by `I mod 3` -> x -0.5 / 0 / +0.5, y -0.05 / 0 / +0.05 tiles; unit `uaEat` animation, step = house flag anim - start step; direction from food and row: `dir = 2*k-1 + (slot div 3)` with k = 1 wine, 2 bread, 3 sausage, 4 fish (so slots 0-2 and 3-5 are the two mirrored rows). Per-unit food limit "max 2 food items" is in `Changelog.txt:1211,2106` (behaviour in the eating task, not covered here).

## 3. Thought bubbles

Thoughts: `TKMUnitThought = (thNone, thEat, thHome, thBuild, thStone, thWood, thDeath, thQuest, thDismiss)` (`src/common/KM_Defaults.pas:710`). **O**

| Thought | rxUnits ids (8 sprites) | Meaning / set where | Src |
|---|---|---|---|
| thEat | 6250-6257 | hungry (see rule below) | `src/res/KM_ResUnits.pas:184-186` |
| thHome | 6258-6265 | going home (task GoHome, mining without a spot) | `KM_UnitTaskGoHome.pas:28,52`, `KM_UnitTaskMining.pas:334` |
| thBuild | 6266-6273 | builder working | `KM_UnitTaskBuild.pas:157,232...` |
| thStone | 6274-6281 | builder waiting for stone | `KM_UnitTaskBuild.pas:258` |
| thWood | 6282-6289 | builder waiting for wood | `KM_UnitTaskBuild.pas:405,415` |
| thDeath | 6290-6297 | condition <= `UNIT_MIN_CONDITION div 3` | `KU:2160-2161` |
| thQuest ("?") | 6298-6305 | idle citizen (always); serf at random | `KU:649,936` |
| thDismiss | 6314-6321 | task Dismiss | `KU:2167-2168` |

(ids 6306-6313 are not used by any thought; `UNIT_THOUGHT_BOUNDS`.) Numeric values of `UNIT_MIN_CONDITION` not looked up here; see the unit research notes.

**Rules (O)** `UpdateThoughts` every unit update (`KU:2155-2172`): thNone or thQuest plus `IsHungry` -> thEat (shown even when no inn has food, `Changelog.txt:361`); condition <= MIN/3 -> thDeath; thDeath or thEat clear when condition > `UNIT_MIN_CONDITION`; Dismiss task forces thDismiss, Die task clears. `SetThought` ignores any thought but Dismiss while thDeath (`KU:1690-1702`); setting thNone re-runs the update, so there is no one-frame blink (`Changelog.txt:361`). Eating tasks set thEat (`KM_UnitTaskGoEat.pas:111,184`, `KM_UnitTaskGoOutShowHungry.pas:38`). Warriors set thEat when hungry (`KM_UnitWarrior.pas:1101`).

**Animation (O)**: frame = the bubble animates through the 8-sprite range with the global terrain anim step (`gTerrain.AnimStep`), which increments once per game tick (`KM_Game.pas:3279`, `KM_Terrain.pas:5218-5221`), so the frame rate is the tick rate and it is not per-unit (all bubbles of one type are in phase). Non-interpolated path (the r16397 base look): `step = AnimStep mod (last-first) + 1` (cycle of 7), id = `last + 1 - step`, i.e. played in reverse from the last sprite down to first+1; the first sprite is never shown (`KM_ResInterpolation.pas:112-129`). The interpolated path (`INTERP_LEVEL` sub-steps, data loaded from a file) is only used when HD interpolation is on and falls back to the path above; its ids are not pinned (Open).

**Placement (O)** (`RP:1111-1137`): x = unit paint x + sprite `Pivot.X/CELL_SIZE_PX`; y = unit paint y (flat-height) + `(Pivot.Y+Size.Y)/CELL_SIZE_PX - 1.5` tiles, i.e. the sprite bottom is 1.5 tiles (about 1.5*40 px at 40 px/cell, `CELL_SIZE_PX` value not re-read) above the unit anchor; the bubble follows the interpolated unit position and is not tied to the animation frame. The unit anchor is the standing-frame bottom (`UNIT_STILL_FRAMES[dir]` of the current action, `RP:1124-1128`).

**Draw order (O)**: added to the render list with `AddSpriteG` at ground y = unit feet y + `THOUGHT_X_OFFSET` 0.02, so it sorts just in front of its unit and in front of the warrior flag (flags are offset by `FLAG_X_OFFSET` 0.01) (`KM_ResUnits.pas:191-194`, `RP:1127-1136`). It is in the same depth sort as units and houses, so a house in front of the unit hides it (inferred from the shared list; not tested).

**Which units (O)**: every paintable unit type that has the call: serf/citizen base (`KU:524-525`), citizen (`KU:893-894`), worker (`KU:1038-1039`), warrior (`KM_UnitWarrior.pas:1148`). Painting is per unit, only when `not IsDead` and the position is inside the view rect grown by 2 tiles (`KM_UnitsCollection.pas:394-411`); units inside a building (`fVisible=False`, worker `Paint` exits at `KU:1027`) have no bubble. Selection does not change the bubble (no selection test in `AddUnitThought`). Fog of war: no check in `AddUnitThought`; units in hidden tiles are not painted by the same path as the unit sprite, but the exact fog rule for units was not found (Open).

## Open

- Interpolated thought sprite ids (`fUnitThoughts`, `KM_ResInterpolation.pas`, loaded from a data file) and whether HD interpolation was on in r16397.
- Where the school panel refreshes while it stays open (the progress bar, gold count); `House_SchoolUnitChange` was found only on clicks and show; a periodic update caller was not located.
- Whether the inn has `ProducesWares`/a worker (affects "Delivers" block and the worker button); inn data lines after `KM_ResHouses.pas:339` not read.
- Fog rule for units and their bubbles (where units are culled by fog); `CELL_SIZE_PX`, `UNIT_MIN_CONDITION` and tick rate values.
- Unit `GUIName` text ids and `GUIScroll` sprite ids (units data, not in the files in scope); scroll images 521-523 assumed rxGui.
- Remake hotkey defaults (a/s/d) only from the changelog.
