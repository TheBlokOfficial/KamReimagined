# G5 ware distribution ratios (Remake)

Reference: r16397 behaviour, reference copy `c24539f`. Tags: **O** observable, **I** internal. Paths relative to `D:\Projekty\kam_remake_ref\src`. Short names: WD = `hands/KM_WareDistribution.pas`, HL = `hands/KM_HandLogistics.pas`, H = `houses/KM_Houses.pas`, GR = `gui/pages_game/KM_GUIGameRatios.pas`, GIP = `game/gip/KM_GameInputProcess.pas`.

## 1. Data and defaults

16 slots, 4 wares x up to 4 houses; each a Byte per player hand (`WD:23`). Stored in the hand stats (`hands/KM_HandStats.pas:175`).

| Ware | House (slot order) | Default | Tag |
|---|---|---|---|
| Iron ore (`wtIron`) | Weapon smithy, Armor smithy | 5, 5 | O (`WD:12-13`) |
| Coal | Iron smithy, Metallurgist, Weapon smithy, Armor smithy | 3, 5, 3, 3 | O (`WD:14`) |
| Timber | Armor workshop, Weapon workshop | 2, 5 | O (`WD:15`) |
| Corn | Mill, Swine farm, Stables | 4, 5, 3 | O (`WD:16`) |

- **O** Every other (ware, house) pair is not settable; the getter returns 5 (`WD:73`, the comment calls it the only place the input limit is defined). The setter raises for a ware outside the four (`WD:66`).
- **O** Range 0..5. Script actions reject values outside 0..5 and non-listed wares with a log warning, no change (`scripting/KM_ScriptingActions.pas:545-549, 571-575`). The setter itself does not clamp (I). Script reads: `States.PlayerWareDistribution(Ex)` (`scripting/KM_ScriptingStates.pas:1747-1779`).
- **O** Mission/script: `Actions.PlayerWareDistribution(hand, wareId, houseId, 0..5)` (v5345) and `...Ex` with enums (v14600). Note in the docs: set after the 1st tick, so it has no effect in `OnMissionStart` (`ScriptingActions.pas:540-541, 566-567`). Both call `Houses.UpdateDemands` right after (`:552, :578`). No mission-file command exists in these sources (not searched beyond scripting).
- **O** Per-hand game state: saved in the savegame as a marker `WareDistribution` plus the raw 16 bytes in slot order (`WD:129-140`, `KM_HandStats.pas:903, 933`) (I: format).
- **O** Remake extra, not game state: global setting "save ware distribution between games" (`KM_GameSettings.pas:89-90, 474-476, 668-670`), stored as a 16-digit string `'0'..'5'` in the settings XML, invalid string (length != 16 or a non-digit) resets to defaults (`WD:91-115`). Disabled by default (Changelog r16020 block, `Changelog.txt:82`). When on, at game start the stored string is sent as command `gicWareDistributions` (`game/KM_Game.pas:3127-3128`, `GIP:1059-1062`). Not part of the original; skip for our game unless wanted.
- **After r16397**: none. Changelog top section is r16397 `Changelog.txt:24`; the default change (coal 5344 -> 3533, timber 34 -> 25, `:81`) sits under r16020 (line 65), i.e. already in r16397. The table above is the r16397 table.

## 2. Effect on logistics

### 2.1 Demand count (acceptance limit)

`distr` = ratio for (ware, house). It is the target of wares the house holds plus has on order ("how many items in houses input max", `WD:10-11`). Only for completed houses (demands are created via `UpdateDemands` on activation, `H:649-666`).

| Rule | Formula | Source | Tag |
|---|---|---|---|
| Delivery count per input slot | `WareDeliveryCnt[I]` = stock in house + orders open or walking (`H:128-133`) | H:128-133 | I |
| Slot demand update | `resDelivering = WareDeliveryCnt - WareDemandsClosing`; `toMax = distr - resDelivering`; `needed = resDelivering - stock`; `toLimit = 5 - needed` (30 for Town Hall); `change = min(toLimit, toMax)` | `H:2244-2258`, `H:2223-2224` | O (outcome) |
| change > 0 | one demand of `change` units, type once, importance normal | `H:2261-2266` | O |
| change < 0 | `TryRemoveDemand(-change)` | `H:2269-2275` | O |
| After a ware is consumed | `WareDeliveryCnt -= n`, then one new demand per unit while `WareDeliveryCnt < distr` | `H:1956-1966` | O |
| Trigger | house update on every in/out change; player change (command or script) calls `UpdateDemands` for every house of the hand at once | `GIP:1055-1062`, `KM_HouseCollection.pas:416-422` | O |
| Town Hall | its "distribution" is its own gold max, not a ratio | `houses/KM_HouseTownHall.pas:87-90` | O |

Net: a house never asks for more than `distr` units of that ware in stock plus en route; `distr = 0` asks for none. Houses with no setting use 5 (`GetMaxInWare` is 5 for all but store, barracks, market, Town Hall, `H:1666-1673`). Ratio and input-slot cap are independent: ratio 5 equals the full 5-slot house.

### 2.2 Wares already en route when a ratio is lowered

- **O** Lowering calls `TryRemoveDemand(n)` (`H:2271`, `HL:1023-1071`): it scans this house's demands newest first and closes every one **not yet assigned to a serf** (`BeingPerformed = 0`, `:1043-1046`) immediately.
- **O** Still short of `n` after that: demands whose serf already carries or walks the ware are marked deleted (`ddtDeleting`) but not cancelled (`:1048-1069`); `WareDemandsClosing` counts them (`H:2274`) so they are excluded from `resDelivering`. The delivery that is in progress completes and the ware enters the house (stock can exceed the new ratio; nothing is thrown out). Whether a marked one is really aborted when the serf has not picked up yet is decided by the delivery code (`HouseDemandWasClosed`, `H:1676-1684`), not read here.
- **O** Raising the ratio just adds the missing demands on the same call. Changelog: "Decreasing the resource distribution removes demands immediately when nobody has taken the task yet" (`Changelog.txt:2043`); "redispatch delivery when demand should be cancelled (... ware distribution change ...)" (`:1213`); script action initially did not update houses (`:1878`, fixed).
- **I** The comment at `H:1730-1733` mentions the tested edge case: lower then raise the ratio while a serf enters the house; handled without the closing counter.

### 2.3 Noise added to bids (`HL:1492-1591`)

`distr = WareDistribution[ware, Loc_House.HouseType]` for any house demand (`HL:1511`), including houses under construction (the construction site's demand has `Loc_House` = site with its final type, `units/tasks/KM_UnitTaskBuild.pas:637-638`). `KaMRandom(n)` = integer 0..n-1 of the sim RNG. Lower bid = served first.

| Case | Condition | Bid | Tag |
|---|---|---|---|
| A. Shared-share | house complete, `DoesOrders` or Iron smithy, offer count <= 2, house has <= 1 of that ware | distance ignored; `bid = 5 + (5 - distr)*4 + KaMRandom(16 - 3*distr)` (`:1516-1528`, fast pass only) | O |
| B. Any other house demand (also sites) | else | route cost `+ KaMRandom(16 - 3*distr)` (`:1554`) | O |
| C. Site extras | `not IsComplete` | `Addition -= 4 * BuildResDeliveredPercent` (`GetBuildResDeliveredPercent`, `:1576`), stone `+0.1` (`:1579`); skips the generic `Rnd(10)` | O |
| D. Complete house, other demand | complete | `+ KaMRandom(10)` (`:1585`) | O |

Values of `KaMRandom(16 - 3*distr)`: distr 5 -> `KaMRandom(1)` = 0 (no noise, though one RNG draw); 4 -> 0..3; 3 -> 0..6; 2 -> 0..9; 1 -> 0..12; 0 -> 0..15. Case A with distr 5 adds 5; each step down adds 4 (distr 0 adds 25 + Rnd(16)). Case A is the "weapon and armor smiths get equal iron" rule (`:1513-1515`). **I**: a draw happens even for `distr = 5`, which matters for replay/RNG parity of Remake, not for rules.

### 2.4 Timber for workshop sites (session 101 question)

- **O** Only a (ware, house type) pair with a setting changes: `wtTimber` + Armor workshop (default 2) and Weapon workshop (default 5). For every other site timber and stone read the fallback 5 -> no noise (`WD:73`).
- **O** So a **Armor workshop under construction**: its timber bids get `+KaMRandom(10)` (distr 2 -> 16 - 6 = 10), its stone bids `+0` (stone is not a distributed ware). A **Weapon workshop site**: noise 0 at default. If the player sets timber ratio 0 for a workshop type, its construction timber bids get `+Rnd(16)`: sites of that type are served later and with random jitter against equal-distance sites, and the effect disappears once the house is complete (then case A or B applies for the ratio-based demand).
- **O** It does not change the amount ordered for the site: site demands are fixed to the full house cost (`UnitTaskBuild.pas:637-638`), unrelated to ratios (the house is not yet in the `UpdateDemands` loop). Only the order of service is affected.
- **O** The noise adds at most 9 distance units at defaults; the site percent bonus is `-4 * percent` where percent is 0..1 fraction delivered (unit of `GetBuildResDeliveredPercent` not checked: 0..1 or 0..100, I).
- Consistent with `economy-logistics-cost.md` row 1 (same formula, no new rows).

## 3. Ratios UI (`GR`)

- **O** Opened by the second main-menu button (`tbRatio`, key function `TX_KEY_FUNC_MENU_RATIO` 850); button hint `TX_MENU_TAB_HINT_DISTRIBUTE` = 103 "To distribution of wares" (`KM_TextIDs.inc:116`, `gui/KM_InterfaceGamePlay.pas:1329`). Disabled in tactic missions and for a lost MP game (`:2451`). Panel placed at (TB_PAD, 44), size TB_WIDTH x 332 (`GR:69`).
- **O** Tab row: 4 buttons 32x32 at x = `40*i`, y = 20, ware icon `GUIIcon`, hint = ware title (`GR:71-78`). Order: iron, coal, timber, corn (`GR:10, 45`). Default tab is the first one with an unblocked house, else the first (`GR:168-199`). The last opened tab is remembered (changelog `:422`).
- **O** Header: ware icon 32x18 at (0, 72), ware title label (36, 72), font outline (`GR:80-87`, baseline 80).
- **O** Rows (per ware: 2, 4, 2, 3): per row K: house icon 32x32 at (0, 122 + 50K); track bar at (36, 116 + 50K), width 140, caption width 150, font grey, range 0..5 (`GR:89-99`). Step: default track bar step (not read, 1 assumed, I). Caption = house name; the value shown by the track bar control.
- **O** Row slot order = `RES_RATIO_HOUSE` (`GR:48-52`): iron: weapon smithy, armor smithy; coal: iron smithy, metallurgist, weapon smithy, armor smithy; timber: armor workshop, weapon workshop; corn: mill, swine farm, stables.
- **O** A house blocked by the mission and not built shows question-mark icon (GUI texture 41), caption `TX_GAMEPLAY_NOT_AVAILABLE` = 337 "Not available", position 0, disabled (`GR:131-143`). A tab with all houses blocked is skipped as the default.
- **O** Hints: the only hint IDs are the tab (ware title) and the commented-out old pairs 298/300/302/304 (`GR:46`, unused). Sliders have no hint.
- **O** Change: any drag fires `RatiosChange`: sends `gicWareDistributionChange(ware, house, value)` (3 ints) via the command queue (`GR:151-165`, `GIP:1055-1058`); on execution (a later tick, as with all commands) it sets the value and calls `UpdateDemands` for the whole hand, so the effect is on the next tick of that command. Editing is allowed in SP/MP, read-only in replay and spectate (`KM_InterfaceGamePlay.pas:1359`, view refreshes in replay `:4289-4290`).
- **I** The "stored between games" option writes the value to the settings too (`GR:161-162`).

## Not verified

- `TKMTrackBar` step and exact drawing of the value (control code not read).
- `GetBuildResDeliveredPercent` range (`houses`, not read).
- Whether a mission file (`.dat`) command sets ratios (only script actions read).
- Whether the original game (not Remake) had this page: `economy-g3-war-houses.md:54` flags it as a Remake feature, unchecked here.
