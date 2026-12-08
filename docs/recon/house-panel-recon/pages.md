# House panel: pages of functional buildings (owner report 7)

Scope (owner update): pages with their own controls: order workshops, woodcutter, school, market, store, town hall. Passive houses (common frame plus ware rows: sawmill, mines, tannery, inn, siege workshop...) are out; the common frame and the barracks are another researcher's. Extends `docs/research/kam-remake/economy-house-panel-layout.md` (cited as ER). Tags: **O** observable, **I** internal. `GH` = `D:\Projekty\kam_remake_ref\src\gui\pages_game\KM_GUIGameHouse.pas`, `CB` = `src\controls\KM_ControlsBase.pas`, `WR` = `src\controls\KM_ControlsWaresRow.pas`, `RS` = `src\controls\KM_ControlsSwitch.pas`. Ours: `UI` = `src/ui/src/house_panel.cpp`, `GM` = `src/game/src/house_panel.cpp`. All coordinates below are in the house page (Panel_House origin); Remake child pages sit at y = 76, so "Remake y" = 76 + the page-relative value. Colours are ABGR (Remake `TColor4`; `icRed = $FF0707FF`, `KM_Defaults.pas:981`).

Verified: all Remake rows (read from source). Not verified: font metrics (fntGrey `x` height), binary `houses.dat`, in-game look. Not read: ours `widgets.cpp` beyond the Frame draw (:1338-1345) and the radio draw comment (:881).

## 1. Order workshops (weapon smithy, armor smithy, weapon workshop, armor workshop)

The four houses with `NeedsPlayerOrder` (`KM_ResHouses.pas:237,248,512,523`), ours `"orders": true` (`houses.json:6,14,23,24`). Tannery is NOT order-based in Remake (`:482`).

### Remake widget table (Panel_House_Common, page y = 76 + row; `Show` `GH:739-757`, `ShowCommonOrders` `GH:829-883`)

| Widget | Type / style | Position, size | Font, colour, align | Behaviour (O) | Source |
|---|---|---|---|---|---|
| "Needs:" | TKMLabel | y = 2+0*25+6 = 8 (+76), w 180 | fntGrey, white, center | none | `GH:229,773` |
| input row k | TKMWaresRow (flat bevel, not clickable, no hover veil) | (0, 2+line*25), 180x21 | name fntGame `$FFE0E0E0` left at (4,3) w172; icons 14x14 at x=W-18-I*14, y+3 | count 0..5 icons | `WR:96-110` |
| "Delivers(xN):" | TKMLabel | y = 2+line*25+6 | fntGrey, center | | `GH:837-840` |
| order row | TKMWareOrderRow: `-` TKMButton bsGame 20x19 at (0,+1); `+` 20x19 at (46,+1) with CapOffsetY 1; count TKMLabel fntGrey centre x=33, y+4, caption `IntToKStr(n,1000)`; ware row at x=68, w=112 (same ware-row paint) | (0, 2+line*25) 180x21 | button caption font fntMetal (`CB:651`) white | click: 1 / RMB (or Alt+LMB) 10 / Shift 100 / Shift+RMB 1000 (`KM_UtilsExt.pas:73-84`); hold repeats (`WR:191-210`); wheel step 5, Shift x10 (`WR:167-188`, `GH:167,240`); hints TX 145 / 146; order max 999 on the common page; minus below 0 clamped | `WR:114-138,260-269`; `GH:239-244,841-855` |
| "Cost:" | TKMLabel | y = 2+line*25+2 | fntGrey, center | | `GH:856-858` |
| cost row I (1..4) | TKMCostsRow: NO bevel (class derives TKMControl, Paint draws nothing of its own, `WR:56,281-305`); caption at (0,+4) w160 **fntGrey white `$FFFFFFFF`** left | y = 2+line*25 - 2*I - 6, 180x21 | icons 20x21 at x=W-40 (TexID1) and x=W-20 (TexID2), 0 = none; no hint | | `GH:859-881`; `WR:286-304` |
| cost icon pairs | `WARFARE_COSTS[ware]` = (left, right): shield (none,timber), iron shield (coal,iron), leather armor (none,leather), iron armor (coal,iron), axe/lance/bow (timber,timber), sword/pike/crossbow (coal,iron) | | | | `KM_ResWares.pas:72-83` |
| input order of "Needs" | armor smithy (coal, iron); weapon smithy (coal, iron); weapon workshop (timber); armor workshop (leather, timber). Output order: armor smithy (iron armor, iron shield); armor workshop (wooden shield, leather armor); weapon smithy (sword, pike, crossbow); weapon workshop (axe, lance, bow) | | | | `KM_ResHouses.pas:240-241,251-252,515-516,526-527` |

Armor workshop (own page `Panel_HouseArmorWorkshop`, 180x75, `GH:541-559`, `ShowArmorWorkshop` `GH:934-976`): same layout as above, but input rows are TKMWaresRow clickable (hover veil `$40FFFFFF`, click sound; click toggles delivery of that ware) and a 12x12 red triangle (rxGui 49) at **(168, 2+I*25) = the row's top edge, i.e. flush with the row top**, visible while delivery of that ware is refused. Hitable false.

### Ours (row by row)

`UI:173-328,551-621`, `GM:418-466`. Order row geometry matches Remake: minus (0,1,20,19), plus (46,1,20,19), number box centred at x=33, y 4, ware box (68,0,112,21) (`UI:32-35`). Line pitch 25, base 2, caption label offset 6, cost caption +2, cost row lift `-2*(slot+1)-6` (`UI:36-38,573-612`) all match.

| # | Mismatch / missing | Ours | Remake | Scope |
|---|---|---|---|---|
| W1 | Cost icons packed from slot 0 in recipe order | `GM:455-460` fills `icons[next++]`, recipe order from `work_plans.json:26-48` (iron before coal) | fixed pair (left,right): coal LEFT, iron RIGHT; single-ingredient shield and leather armor RIGHT (icon at W-20) | shared: all 4 houses, one place (`GM:452-461`) |
| W2 | Cost row has a bevel and a hover hint | `UI:281` bevel, `UI:613` hint | no bevel, no hint | shared (cost row), `UI:278-289,613` |
| W3 | Cost caption font/colour | `FontId::Game`, `$FFE0E0E0` (`UI:282-284`) | fntGrey white | shared (same rows) |
| W4 | Order `-`/`+` have no hints | no `.hint` on `row.minus/plus` (`UI:263-272`) | TX 145 / 146 | shared |
| W5 | No click-hold repeat, no mouse wheel (step 5, Shift x10) on order rows | none found in `game_input.cpp` (grep wheel/hold) | see table | shared; needs a hold/wheel path in the UI toolkit: inference, not read in full |
| W6 | Order count label has no K form, no 999 cap | `std::to_string` (`UI:575`) | `IntToKStr(n,1000)` | shared, minor |
| W7 | Armor smithy input order | `houses.json:14` `["iron","coal"]` | coal, iron | page-specific data (two houses) |
| W8 | Armor workshop input order | `houses.json:24` `["timber","leather"]` | leather, timber (so row 1 is leather, toggle row 1 too) | page-specific data |
| W9 | Armor workshop refused triangle 2 px too low | `UI:723` y=2 inside the row | row top (y 0) | page-specific (`buildLine` is shared with plain rows; the plain rows' triangle is only drawn here) |
| W10 | Clickable rows lack hover veil | `UI:715` plain bevel | clickable ware row paints `$40FFFFFF` on hover | page-specific, unverified in toolkit |
| W11 | Non-owner view shows plain output rows | `GM:433` order rows only for the local owner | order rows shown, controls disabled | cosmetic (spectator) |

W7/W8 caveat (decision, see Questions): `inputs` order is probably the sim's `wareIn` slot order (`GM:421`, `work_plans` consumes), so reordering the JSON changes saves and hashes. Safer: a presentation-only permutation in the model builder.

## 2. Woodcutter

### Remake (`Create_HouseWoodcutter` `GH:525-537`, `Show` `GH:712-735`, `House_WoodcutterChange` `GH:1112-1147`)

| Widget | Type | Position, size (page) | Detail | Source |
|---|---|---|---|---|
| mode page | TKMPanel | **(9, 76)** (parent Panel_House at x=9, child at TB_PAD: 9 px right of the page), 180x266 | | `GH:527` |
| mode button | **TKMButtonFlat** (bevel, hover veil) | (9, 76+64=140), 32x32 | icon rxGui 310 (plant and fell) / 51 (fell) / 666 (plant); no hint; LMB next, RMB previous (mod 3) | `GH:528-529,1098-1146` |
| radio | TKMRadioGroup, fntGrey | (9+38=47, 140), 142x48, 3 items, 16 px each | item box = bevel (edge alpha 1, back 0.3) of side CheckSize-4, `CheckSize = height of "x" in fntGrey + 1`; `x` mark fntGrey at box centre, y-1, white (disabled `$FF888888`); caption at x+CheckSize, white, width = 142-16; no outline; texts TX 616 / 617 / 1028 (plant and fell, fell only, plant only); hit zone = row, x up to text end | `GH:531-536`; `RS:420-451,307-320` |
| "Delivers(xN):" | label | y = 8+76 = **84**, centre w180 | `Label_Common_Offer.Top := 8` | `GH:720-722` |
| output row | TKMWaresRow | **y = 2+25+76 = 103**, 180x21 | trunks icons | `GH:724-729` |
| exhausted message | TKMLabel fntGrey left wrap, w180 | **y = 76 + (64+48+5) = 193** | `Radio.Bottom` is panel-relative (112), label lives in Common (offset 76) | `GH:731-734` |

Order top to bottom: header, 84 label, 103 row, 140 mode controls, 193 message. No input section.

### Ours (`UI:79-88,194-203,379-395,561,599`)

| # | Mismatch | Ours | Remake | Scope |
|---|---|---|---|---|
| T1 | **Root cause: mode controls placed without the page's 76 offset** | `kWoodcutterModeBox {0,64}`, `kWoodcutterEntryY 64` = page y 64, on top of the header (worker 41..73, health bar at 50) | y 140 | woodcutter |
| T2 | Workaround for T1 | `kWoodcutterLineShift = 34` moves caption and row to 118/137 (`UI:86,562,600`) | caption 84, row 103, no shift | woodcutter; delete the shift |
| T3 | Missing x offset | x 0 and 38 | x 9 and 47 | woodcutter |
| T4 | Entries are 3 full-width flat buttons with a pressed state | `UI:195-203` (`addFlatButton` + label) | radio with small check boxes and an `x` | `addRadioGroup` exists (`widgets.hpp:347`, drawn per Remake `widgets.cpp:881`): use it with box (47,140,142,48) |
| T5 | Mode button is a 3D button with a hint | `addButton` + hint (`UI:194,386`) | flat button, no hint | woodcutter |
| T6 | Exhausted message position | `76+2+n*25+5+34` (167 for 2 lines) | 193 | woodcutter (`UI:597-600`) |

## 3. School (`Create_HouseSchool` `GH:364-403`)

Remake rows (page = 76 + y): label "Needs:" (0,2) fntGrey centre; gold ware row (0,21); trainee button 32x32 bsGame (0,48); progress bar (34,54,146,20); 5 queue flat buttons 32x32 at ((i-1)*36, 80); unit name label (0,116,180) fntOutline centre; 3 scroll images 54x80 at x 0/62/124, y 136 (side two disabled, only shown when the button is enabled); 3 buttons 54x40 at y 222 with icons 35 / 42 / 36. Empty trainee shows icon 41; empty queue slot icon 0 and empty hint.

Ours `UI:97-126,208-229`: every coordinate and size matches (offsets +76). Differences: (S1) the centre scroll is never greyed for a blocked unit (`Image_School_Train.Enabled := not blocked`, `GH:1439`; ours `scroll.enabled = i == 1`, `UI:411`), (S2) the train button hint for a blocked unit and the queue modifier clicks are behaviour, not layout (not checked). School layout needs no slice.

## 4. Market (`Create_HouseMarket` `GH:265-332`, `House_MarketFill` `GH:1574-1635`)

Remake (page = 76 + y), `MARKET_RES_HEIGHT = 35` (`KM_InterfaceGame.pas:188`):

| Widget | Position, size | Detail |
|---|---|---|
| 28 ware cells | TKMButtonFlat 26x31 at ((i mod 6)*31, 12+(i div 6)*35), TexOffsetY 1 | icon drawn at y TexOffsetY-6 = **-5** (caption never empty), counter fntGame white at y = h div 2 + 4 = **19**, centre; `0` or blocked -> `-`; count `IntToKStr(n,1000)`; hint `"<n> <title>"` or empty; **a ware not allowed to trade: icon 41, caption `-`, hint TX_HOUSES_MARKET_HINT_BLOCKED** |
| From / To frame | TKMShape outline **2 px**, 26x30 over the chosen cell; From `$FF00B000` dark green, To `$FF0000B0` dark red | hidden while none chosen |
| ratio labels | (0,187,85) fntGrey left; (95,187,85) right | `TX From/To` with the ratio, 0 when none |
| in / out slots | TKMButtonFlat 36x40 at (0,207) and (144,207), not clickable, no hover | icon of the chosen ware, **wtNone icon = 41**; counter `IntToStr(total)` (no K), `-` when none; permanent 2 px outline frames over them: green `$FF00B000` left, red `$FF0000B0` right |
| `-` / `+` | TKMButton bsGame 20x20 at (70,217) and (90,217) | disabled unless both wares set |
| amounts | TKMLabel fntGrey centre at x 53 and 127, **y = 217** | `ratio*order` |

Ours (`UI:143-165,293-327`, `GM:153-205`): grid, step 35, ratios, slot boxes, buttons and the 53/127 centres match.

| # | Mismatch / missing | Ours | Remake | Scope |
|---|---|---|---|---|
| M1 | Frames are 1 px | `widgets.cpp:1339-1344` fixed 1 px | 2 px | shared with any `addFrame`; add a width field |
| M2 | Frame colours | From `0xFF00FF00` bright green, To `0xFFFF8000` blue (`UI:160-161`) | dark green `$FF00B000`, dark red `$FF0000B0` | market |
| M3 | In/out slots have no permanent frames | none | green and red frames over both slots | market, missing element |
| M4 | Empty slot icon | none (`GM` leaves 0) | sprite 41 | market |
| M5 | Slot counter | K form (`GM:188,193`) and `-` for 0 | full number, `0` for a chosen ware with none | market |
| M6 | Blocked wares not shown | all 28 shown normally (`GM:175-182`) | icon 41, `-`, blocked hint | needs a lock source in sim: no `AllowedToTrade` in `src` (grep): feature gap, ask owner |
| M7 | Cell icon 1 px high | `-kCellIconLift` = -6 (`UI:294`) | -5 | market |
| M8 | Cell counter y | `box.height - 14` (`UI:239`) = 17 | h div 2 + 4 = 19; slots 24 vs ours 26 | **shared cause**: one rule in `addCell`; store (h 36) happens to agree (22), barracks (h 38, CapOffsetY 2: 25 vs 24) and its icon lift (+1 vs -5) are in the other researcher's scope but come from the same `addCell` |
| M9 | Amount label 3 px low | `kMarketButtonY + 3` (`UI:317`) | 217 | market, probable (label origin not verified) |

## 5. Store (`Create_HouseStore` `GH:336-360`, `House_StoreFill`)

Layout, grid, order, counters and triangles are already covered by ER sec. 2 and ours matches (`UI:43-54`: grid {2,95,36,42,32,36,5}, icon lift 6, triangles (20,0) and (0,0), counter y 22). Note: ER's remark that the grid order is not the ware id order is not a defect: Remake's `StoreResType` equals the id order (`GM:278`). No mismatch found.

## 6. Town hall (`Create_HouseTownhall` `GH:407-461`, `ShowTownHall` `GH:886-899`, `House_TH_UnitChange` `GH:1311-1363`)

Remake (page = 76 + y): gold ware row (0,8) with the count as a number (`WareCntAsNumber`: number fntGame right to x=W-64 w40, one 14x14 icon at W-18); "Max Gold" order row (0,33): WareOrderRow max 65535 (`KM_HouseTownHall.pas:10`), caption TX 1026, hint TX 1027, count shown = max gold; unit name label (0,62) fntOutline centre; 3 scrolls 54x80 at (0/62/124, 82) sprites 535/536/537, sides disabled; 3 buttons 54x40 at y 188 (icons 35, 42, 36; train disabled in peace time or when it cannot equip); "Cost:" label (0,234) fntGrey centre; cost row (0,254,180x21): caption "Gold", icon 20x21 repeated Count times at W-gap*(I+1), gap 20 up to 6, else `trunc(6*20/Count)`. Units `TownHall_Order` = rebel, rogue, vagabond, barbarian, warrior (`KM_InterfaceGame.pas:141`). Header: worker image shown, worker button hidden (`GH:1321-1322`).

Ours: **no town hall page**. Only the generic "Needs: Gold" row with gold drawn as repeated icons (`houses.json:22`: inputs gold, `maxGold: 8`, no `trains`; `UI` has no town hall model). `docs/backlog.md:75`: no -/+ for max gold (needs a command, save, hash). This is a feature, not a margin fix: needs sim (max gold command, unit training, save) before any UI slice. Recommend the owner decides separately; not in the slices below.

## 7. Not audited / out

Inn, tannery, siege workshop, passive producers: only common frame plus ware rows (rows verified against ER; only the input orders in W7/W8 matter). Mouse-wheel/hold behaviour of the toolkit not read.

## Shared versus page-specific

| Shared cause | Fixes | Effect |
|---|---|---|
| Cost row build (`UI:278-289`, `GM:452-461`) | W1, W2, W3 | all four workshops |
| `addCell` counter and icon rule (`UI:233-248`) | M7, M8 (+ barracks) | market, barracks |
| Frame width and colour (`widgets.cpp:1338`, `UI:160-161`) | M1, M2 | market |
| Order row control details (`UI:263-272`) | W4, W5, W6 | four workshops |
| Missing `kCommonTop` in woodcutter constants (`UI:82-88`) | T1, T2, T3, T6 | woodcutter only |

## Fix slices (sizes read/write in lines; fixed ~88k plus ~40k build per agent)

| Slice | Content | Files (read/write) | Size |
|---|---|---|---|
| F1 workshops | W1-W4, W6, W9, W10; cost rows no bevel/hint, grey caption, fixed (left,right) icon pair, order hints, triangle y | `UI` 768/45, `GM` 470/30, `ui/house_panel.hpp` 311/5, `tests/game/house_panel_test.cpp` ~100/20 | ~1650/100 |
| F2 workshop data | W7, W8 presentation order of inputs (needs the Questions decision) | `GM` 470/25, `houses.json` 40/4 or new field + `src/data` loader ~150/30 | ~700/60 |
| F3 woodcutter | T1-T6: switch to `addRadioGroup`, flat button, offsets, delete shift | `UI` 768/70, `ui/house_panel.hpp` 311/10, `widgets.cpp` radio part ~120/0, `tests/ui/house_panel_test.cpp` ~100/15 | ~1300/95 |
| F4 market | M1-M5, M7-M9 (frame width field, colours, slot frames, icon 41, counters, offsets, `addCell` rule M8) | `UI` 768/80, `GM` 470/25, `widgets.cpp` ~60/10, `widgets.hpp` ~20/3, tests ~200/25 | ~1500/145 |
| F5 W5 (wheel and hold) | toolkit feature, only if the owner wants it | `widgets.cpp`, `game_input.cpp` (not measured) | not measured: map first |
| F6 M6, town hall | feature work with sim, save and hash: separate design | not mapped | not mapped |

F1, F3, F4 all touch `UI`: run them one after another, not in parallel (shared file). Suggested order F3 (visible, largest report), F1, F4, F2.

Check by hand: woodcutter page in game (button at y 140, radio under it, message at 193); a weapon smithy cost row (coal left, iron right); armor workshop triangle; market frames.
