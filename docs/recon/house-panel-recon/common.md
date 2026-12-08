# House panel recon: the common frame and the Barracks page

Source r16397. Abbreviations: `GH` = `D:\Projekty\kam_remake_ref\src\gui\pages_game\KM_GUIGameHouse.pas`,
`CB` = `...\src\controls\KM_ControlsBase.pas`, `RUI` = `...\src\render\KM_RenderUI.pas`,
`HS` = `...\src\houses\KM_Houses.pas`, `RH` = `...\src\res\KM_ResHouses.pas`. Ours: `GP` =
`src/game/src/house_panel.cpp`, `UP` = `src/ui/src/house_panel.cpp`, `W` = `src/ui/src/widgets.cpp`.
**O** = Observable, **I** = Internal. All Remake coordinates are in `Panel_House` (180x332 at (9,44), `GH:182`).
Extends `docs/research/kam-remake/economy-house-panel-layout.md` (section 1 header table, section 3 states); ware
rows, captions and the store grid are already specified there (sections 1-2) and match ours, so they are not repeated.
No `Changelog.txt` entry after r16397 touches the house panel.

## 1. Remake's lossless widget table

### 1a. Common frame

| Widget | Type, style | Sprite (RX+idx) / text | Font, colour, align | Pos, size | Visibility / state rule | Tag | Source |
|---|---|---|---|---|---|---|---|
| Flag | TKMImage | rxHouses 1159 + `fAnimStep mod 5`, owner flag colour; hint TX_PLAYER_FLAG_HINT | - | (0,17) 20x13 | always | O | `GH:185,576,604-605` |
| Title | TKMLabel | house name | fntOutline, centre | (Left,14) width 180-Left; Left = 0 if width<=140, 20 if <=160, else max(180-w,0) | always | O | `GH:186,592-602` |
| Delivery mode | TKMButton bsGame (stone 402 + bevel) | rxGui `DELIVERY_MODE_SPRITE` = (Closed 38, Delivery 37, TakeOut 664) by `NewDeliveryMode`; default Delivery -> 37; hint TX_HOUSE_TOGGLE_DELIVERS_HINT | - | (0,42) 30x30 | **shown for every complete house**; `Enabled := AllowDeliveryModeChange` = `AcceptsWares` = `WareInput[1] <> wtNone or htMarket`; disabled = icon full brightness + black 0.5 overlay, no click | O | `GH:187-189,668-669,676`; `HS:16,534-535,955-958`; `RH:592-596`; `RUI:283-307` |
| Repair | TKMButton bsGame | rxGui 39 on / 40 off; hint TX_HOUSE_TOGGLE_REPAIR_HINT | - | (30,42) 30x30 | shown for every complete house | O | `GH:190-192,670-672` |
| Worker image | TKMImage, ImageCenter | rxGui unit `GUIIcon` (citizen 141+id, recruit 154); owner flag colour; hint = unit GUIName | - | (60,41) 32x32 | site: `CanHasWorker`; demolish ask: shown; complete: hidden, **except barracks: shown** (button hidden). Never greyed (TKMImage stays enabled, excluded from SetCanChangeEnable) | O | `GH:195-196,607-609,628,649,656,1238-1239`; `GH:569,583` |
| Worker button | TKMButton bsGame | rxGui unit GUIIcon; hungry: house htInn GUIIcon (328); owner flag colour; hint TX_HOUSES_CLOSED_FOR_WORKER_HINT with unit name | - | (60,42) 30x30 | complete && `CanHasWorker` (WorkerType <> utNone), hidden for barracks; `ShowImageEnabled` = not closed and HasWorker (else icon 0.33 grey); hungry (HasWorker and IsWorkerHungry): `Enabled := False` (icon full brightness under 0.5 black overlay, no click) | O | `GH:197-198,612-613,657-666,1052-1062`; `RH:687-690`; `CB:735`; `RUI:286,301-307` |
| Closed triangle | TKMImage, not hitable | rxGui 49 | - | (78,42) 12x12 | `IsClosedForWorker` | O | `GH:199-201,1054-1060` |
| Logo | TKMImage, ImageCenter, HighlightOnMouseOver | rxGui house GUIIcon; hint TX_HOUSE_LOGO_HINT; click centres the view on the entrance and highlights the house | - | (90,41) 32x32 | always | O | `GH:203-207,606,1065-1078` |
| Health bar | TKMPercentBar | caption `round(HP)/MaxHealth` | (bar default) | (120,50) 55x15 | always | O | `GH:209,615-616` |
| Foreign house | - | - | - | - | `Panel_House.SetCanChangeEnable(IsSelectedMyObj)`: on a house not mine every control except labels and images is **disabled but visible** (delivery, repair, worker button, cells) | O | `GH:569,583`; `KM_Controls.pas:1466-1491` |
| Site / demolish / ware rows | see existing note sections 1 and 3 | | | | | O | `GH:210-252,618-654,739-826` |
| Common rows rule | Needs section iff `AcceptsWares`; Delivers iff `ProducesWares and not DoesOrders`; orders iff `DoesOrders` (for any owner; disabled if foreign) | | | | | O | `GH:770,800-801,835` |

### 1b. Barracks page (`Panel_HouseBarracks` at (0,76) 180x266, `GH:470`)

| Widget | Type | Sprite / text | Font, colour | Pos (in page), size | Rule | Tag | Source |
|---|---|---|---|---|---|---|---|
| Arms cell i=1..11 | TKMButtonFlat (bevel, 0x40 hover veil) | rxGui ware GUIIcon at (TexOffsetX 1, TexOffsetY 1 **- 6** because caption is never empty), centred in 28x38 | caption fntGame white, centre, y = H/2+4+CapOffsetY(2) = 25; `-` for 0, else `IntToKStr(n,1000)` | ((i-1) mod 6 *31, 8+(i-1) div 6 *42) 28x38 | Down (1 px white outline) iff ware in TROOP_COST of chosen unit | O | `GH:471-482,1246-1256`; `CB:794-809` |
| NotAccept / NotTakeOut | TKMImage, not hitable | rxGui 49 at (dX+16,dY) / 676 at (dX,dY), 12x12 | - | | flags | O | `GH:484-489,1257-1258` |
| Recruit cell | TKMButtonFlat | rxGui `Units[utRecruit].GUIIcon` = 141+13 = 154, owner flag colour, same offsets as arms cells | caption as above from `RecruitsCount`; hint `"<n> Recruit"` or empty | (155, 8+42=50) 28x38 (BARRACKS_RES_COUNT=11) | always shown; **Down always** (white outline) | O | `GH:492-500,1243,1261-1264`; `KM_ResUnits.pas:381-393` |
| Recruit refused | TKMImage | rxGui 49 at (171,50) 12x12 | - | | `NotAcceptRecruitFlag` | O | `GH:501-503,1265` |
| Unit name | TKMLabel | unit GUIName | fntOutline centre | (0,96) w180 | | O | `GH:505,1291` |
| Scrolls | TKMImage | GUIScroll, owner colour; left/right disabled (dim) and hidden at list ends | | (0/62/124,116) 54x80 | | O | `GH:507-511,1284-1296` |
| Buttons | TKMButton bsGame | rxGui 35 / 42 / 36 | | (0/62/124,222) 54x40 | Train enabled iff not peacetime and CanEquip | O | `GH:513-520,1281-1283` |
| Top worker slot | Image_House_Worker | recruit 154, coloured, enabled, hint "Recruit" | | (60,41) 32x32 | button hidden, image shown | O | `GH:1238-1239,607-609` |

## 2. Ours, row by row

| Widget | Ours | Mismatch |
|---|---|---|
| Flag, title, logo image, health bar | `UP:175-179,339-352`, `GP:233-240` | logo: no hint, no hover highlight, no click-to-centre (`UP:178` plain `addIcon`, not in `actionOf`) |
| Delivery | `model.delivery` only for owner and `acceptsWares()` (`GP:264-268`); hidden otherwise (`UP:373-378`) | **hidden instead of disabled** for non-accepting houses (farm, mines, woodcutter, quarry, fisher, vineyard, ...) and for foreign houses. `acceptsWares()` (`house_types.hpp:154-156`: accepts!=None or market or inputs) equals Remake's AcceptsWares |
| Repair | only for owner (`GP:264-265`) | hidden on foreign houses (Remake: visible, disabled) |
| Worker image `m_worker` | `UP:180,535-540`: visible on site/demolish and on complete non-store houses when no close button; `enabled = hasWorker && !hungry` | greyed when no worker (Remake never greys the image); no `teamColor`, no hint; shows the inn icon when hungry (Remake image always the unit icon); used for foreign complete houses instead of the disabled button |
| Worker button `m_closeWorker` | `UP:541-550`, model `GP:306-330` (owner only, not Arms) | hungry: ours keeps the button enabled (clickable) and sets `imageEnabled=false` (0.33 grey); Remake: `Enabled=False` (0.5 overlay, icon full brightness, no click) |
| Closed triangle | `UP:193,543` (78,42) 12x12 GUI 49 | matches |
| Site page worker | `GP:252-255` uses `economy.worker` | barracks site shows no recruit icon (see section 5) |
| Ware rows, captions, exhausted label | `GP:418-466`, `UP:551-602,711-766` | match (`!inputs.empty()` == AcceptsWares on the common page; orders only for owner, `GP:433`, Remake shows them disabled to foreign viewers) |
| Barracks arms cells | `UP:249-255,465-472` icon box (1,1,28,38) centred, label (0,24,28,14) | **icon 6 px too low** (Remake lifts by 6 when a caption exists; our store cells do this with `-kCellIconLift`, barracks cells do not); counter at 24 vs Remake 25 (CapOffsetY 2) |
| Recruit cell | `UP:256-258,473-483`, model `GP:373-381` | **empty**: no icon, no counter, no hint (section 5) |
| Barracks top worker slot | `GP:306` `if (plan.worker)` | **nothing shown** (section 5); Remake shows the coloured recruit image |
| Chooser, name, scrolls | `UP:139-141,208-221,453` | rows match the table |

## 3. Root cause of (8): delivery-mode icon

Not hardcoded per house: both sides decide from data. Remake shows the delivery button on **every** complete house
and only toggles `Enabled` by `AcceptsWares` (`GH:668-669`, `HS:955-958`, `RH:592-596`), so a farm shows a darkened
Delivery icon (37). Ours sets `model.delivery` only when `acceptsWares()` and the house is the local hand's
(`GP:264-268`) and the UI hides the button when the optional is empty (`UP:374`). Same predicate, wrong consequence
(hide vs disable). The same pattern hides repair and delivery on foreign houses where Remake disables them
(`GH:583`).

## 4. Root cause of (9): a house picture in the worker slot

The worker slot's sprite is reassigned on every `apply` from `shownIcon = hungryIcon > 0 ? hungryIcon : workerIcon`
(`UP:538-545`); `workerIcon` = 141 + unit id, which matches Remake's citizen icons (`units.json` ids = KaM ids,
`KM_ResUnits.pas:388`), and the atlas mapping is a plain `number-1` (`ui_atlas.hpp:27-31`). No stale index or wrong
atlas path exists. The only house sprite that can land there is `hungryIcon` = the inn's `guiIcon` (328), set when
the house's worker has condition < 360 (`GP:309-318`). That is Remake's rule (`GH:658-662`), but ours draws it like
the "no worker" state: `imageEnabled = false` gives the 0.33 grey (`UP:548`, and `m_worker.enabled` at `UP:540`),
while Remake keeps the icon at full brightness under a 0.5 black overlay with the button disabled. So the owner saw
the hungry-worker inn icon, greyed as if no worker. Inference: "Sawmill" is the owner's reading of a greyed inn
picture on a sawmill panel; not verifiable from code. Also in the demolish ask our `m_worker` shows the inn icon when
hungry, Remake the unit icon (`GH:607,628`).

## 5. Barracks recruit render cause (6, B-072)

`houses.json:25` gives the barracks `"worker": "recruit", "workerPost": false`; `work_plans.cpp:471-475` then fills
`economy.resident`, not `economy.worker`. `GP:373` (`if (plan.worker)`) is therefore false: `recruitIcon` stays 0,
counter and hint empty, so the recruit cell draws only its bevel and outline. `GP:306` is false too, so the top worker
slot is empty, and on the site page `GP:252` shows no worker. The B-072 handover's check missed `workerPost`. The
flat-button "down" outline is drawn inside `drawFlatButton` before the sibling icon (`W:776-797`), so it does not hide
icons. Composition differences: arms and recruit icons 6 px low, counter 1 px high (section 2).

## 6. Fix slices

Both touch `GP` and `UP`: run them one after the other (or as one agent if the budget allows ~45k of reading).

| Slice | Content | Files (read ranges) | Size read/write |
|---|---|---|---|
| H-C1 barracks | recruit from `plan.worker.value_or(resident)` or a `panelWorker` helper for the recruit cell, the top image (complete and site); barracks top slot = `m_worker` image enabled, team colour, hint unit name; arms/recruit icon y `1-6`, label y 25 (CapOffsetY 2); test: `housePanelModel` of a barracks has recruit icon 154 and counter | `GP:219-385`, `UP:128-141,230-258,452-483,534-550`, `work_plans.hpp:185-195`, `ui/include/kr/ui/house_panel.hpp` (model structs), existing `tests/game/*house_panel*` | ~420 / ~40 |
| H-C2 common buttons | delivery always shown on complete houses, `enabled = acceptsWares && mine` (sprite from mode); repair shown on foreign houses disabled; worker button for every `CanHasWorker` complete house (foreign: disabled); hungry: `enabled=false`, `imageEnabled=hasWorker && !closed`; `m_worker` never greyed, team colour + hint, always unit icon; optional logo hint/highlight/click (needs a game action) | `GP:219-330`, `UP:1-95,334-378,534-550,632-641`, `house_panel.hpp` model, `W:691-772` (disabled button), `game_input.cpp` around 660-680 and the click handler for delivery/repair (foreign guard) | ~550 / ~60 |

Owner questions: none required (Remake-consistent defaults). The logo click-to-centre is a new interaction; include it
only if the orchestrator wants full parity.
