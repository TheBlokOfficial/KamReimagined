# Remake: barracks and recruits (G4)

Source: r16397. Paths relative to `D:\Projekty\kam_remake_ref`. **O** = Observable, **I** = Internal. `H` = `src/houses/KM_HouseBarracks.pas`, `GH` = `src/gui/pages_game/KM_GUIGameHouse.pas`. Changelog entries above r16397 (`Changelog.txt:19-21`: terrain, replays, animals) do not touch barracks or recruits. Already known (not repeated): recruit entry rules, tower priority, recruit list join (`docs/backlog.md` "Recruits and the barracks").

## 1. Barracks sim

**Wares.** 11 warfare wares only (`WARFARE_MIN..MAX` = shield ... horse, `src/res/KM_ResTypes.pas:32-35`); anything else is refused (`H:203-206`, delivery abandoned `H:297-302`). No stock cap: counter is a Word, max 65535 (`H:198`; `KM_Houses.pas:1669`). Storehouse is similar (65k). **O**

| Equip order (`Barracks_Order`) | Wares consumed, 1 each | Tag | Source |
|---|---|---|---|
| Militia | axe | O | `src/res/KM_ResUnits.pas:169` |
| Axefighter | wooden shield, leather armor, axe | O | `:170` |
| Swordfighter | iron shield, iron armor, sword | O | `:171` |
| Bowman | leather armor, bow | O | `:172` |
| Crossbowman | iron armor, crossbow | O | `:173` |
| Lance Carrier | leather armor, lance | O | `:174` |
| Pikeman | iron armor, pike | O | `:175` |
| Scout | wooden shield, leather armor, axe, horse | O | `:176` |
| Knight | iron shield, iron armor, sword, horse | O | `:177` |

Order of units: `src/gui/KM_InterfaceGame.pas:137-139`. Always plus 1 recruit.

**Equip rule.** `CanEquip` = at least 1 recruit AND unit not blocked by mission lock AND each cost ware count > 0 (`H:331-341`). `EquipWarrior` runs on the command tick, all in one tick **I** (`H:344-380`):
1. Subtract 1 of each ware; stats WareConsumed; remove the delivery offer (`H:356-364`).
2. Kill the first recruit in the list silently (`KillInHouse`), delete it from the list (FIFO) (`H:367-368`; `src/units/KM_Units.pas:434-441`).
3. Create warrior in the house, invisible, condition `0.6 * max` (`TROOPS_TRAINED_CONDITION`, `src/common/KM_Defaults.pas:376`; the comment in `H:373` says 3/4, stale), start walk-out action, fire OnUnitTrained (stats UnitCreated(trained=true), `KM_Hand.pas:553-565`).
Wares and recruit are consumed immediately at equip, not at walk-out. Count N: loop N times, stop at first failure (`H:393-400`). **O**

**Walk-out and group.** Warrior leaves via the door, steps out at the unit's walk speed; if all three tiles below the entrance are blocked he waits inside, pushing idle units (`KM_UnitActionGoInOut.pas:378-396`). On arrival at the street tile `WalkedOut` fires (`KM_UnitActionGoInOut.pas:487-490`, `KM_UnitWarrior.pas:984-989`) and the hand then (`KM_Hand.pas:568-605`):
- Human: group is formed at that moment. Warrior links to the nearest same-group-type warrior (melee / ranged / mounted, `UNIT_TO_GROUP_TYPE`) already in a group within radius 5 of his position (`GROUP_LINK_RADIUS`, `KM_Defaults.pas:395`; `KM_UnitGroup.pas:2455-2473`); else a new 1-man group. Linking re-squares the formation (`UnitsPerRow = ceil(sqrt(count))`) unless the player set it manually, and repeats the group's last order.
- Only if the group has exactly 1 member (new group) it walks to the rally point, when set and reachable (`G.Count = 1`, `KM_Hand.pas:591-602`). A joiner stays with his group.
- Computer players: always a new group, AI decides (`KM_Hand.pas:582-589`). Script event WarriorEquipped fires here. **O**
Equip in peacetime is blocked (command filtered `KM_GameInputProcess.pas:155,987`; button disabled `GH:1281`). **O**

**Flags.** All stored per barracks and saved (`H:97-99`). **O** unless noted.

| Flag | Meaning | Source |
|---|---|---|
| NotAcceptFlag[ware] | red triangle: no delivery of this ware | `H:251-256,297-302` |
| NotAllowTakeOutFlag[ware] | orange triangle: ware may not leave in take-out mode | `H:274-279,311-322` |
| NotAcceptRecruitFlag | recruits not allowed in. Recruits already inside are sent out (home ejection logic) | `H:325-328`; `KM_Units.pas:544` |
| Shift+LMB | toggles NotAccept for ALL wares to the state of the clicked one (set all to "accepted" = not previous) | `H:259-271` |
| Delivery mode | house button; dmDelivery / dmTakeOut. Out-transfers only in dmTakeOut and only to market, store, other barracks | `H:311-322` |
| Rally point | `fFlagPoint`, default = tile below entrance = "unset"; set by map right-click or minimap right-click for a selected barracks in SP/MP; command refused (sound) if no walk route | `KM_Houses.pas:2554,2576-2579`; `KM_InterfaceGamePlay.pas:766-780,4063-4085` |

New barracks copies NotAccept, NotAllowTakeOut and NotAcceptRecruit from the player's first barracks (`H:122-140`). **I**

**Delivery.** Warfare wares prefer a barracks over a store: store may take them only if no barracks of the player accepts that ware in delivery mode (`KM_HandLogistics.pas:1238-1255`). Store to barracks bids get +10000 cost when the barracks already holds more than 50 of the ware (`:1630-1637`). Barracks to store/other barracks only in take-out mode (`:1272-1282`). Demand is `dtAlways`, 1 per ware (`KM_Houses.pas:659`). **O** (behaviour), **I** (numbers).

## 2. Barracks panel

Panel_House is 180x332 at absolute (9,44). `Panel_HouseBarracks` is (0,76) 180x266 in it, so absolute origin (9,120) (`GH:470`). No header differences (flag, name, delivery button, repair, logo, HP as in the economy panel note). No worker button (barracks has no worker). **O**

| Control | Rel. to page | Abs. | Size | Sprite / font | Source |
|---|---|---|---|---|---|
| ware button k=1..11 | x=((k-1) mod 6)*31, y=8+((k-1) div 6)*42 | (9+x, 128+y...) i.e. row1 y=128, row2 y=170 | 28x38, flat, tex offset 1,1, caption offset y 2 | ware GUIIcon (351+id), caption font default of flat button (open) | `GH:471-482` |
| red triangle (per ware) | (dX+16, dY) | | 12x12, not clickable | rxGui 49 | `GH:484-486` |
| orange triangle (per ware) | (dX, dY) | | 12x12, not clickable | rxGui 676 | `GH:487-489` |
| recruit button | (155, 50) | (164,170) | 28x38 | recruit unit GUIIcon, player colour, always pressed ("Down") | `GH:492-500,1264` |
| recruit red triangle | (171, 50) | | 12x12 | rxGui 49 | `GH:501-503` |
| unit name label | (0,96) width 180 | (9,216) | centred | `fntOutline`, unit GUIName | `GH:505,1291` |
| left / selected / right scroll image | (0,116) / (62,116) / (124,116) | y=236 | 54x80 each | rxGui 535 / 536 / 537 replaced by unit GUIScroll, flag colour | `GH:507-511,1288-1296` |
| left / train / right button | (0,222) / (62,222) / (124,222) | y=342 | 54x40 each | rxGui 35 / 42 / 36, style bsGame | `GH:513-515` |

Ware grid order: wooden shield, iron shield, leather armor, iron armor, axe, sword, lance, pike, bow, crossbow, horse (`KM_InterfaceGame.pas:118-120`). **O**

**Texts (English, `data/text/text.eng.libx`).**

| Use | ID | Text |
|---|---|---|
| ware hint | 1602 | `%s|use LMB to block delivery / RMB to block take out in 'take out' mode and Shift to apply it to all wares` (initial hint; after refresh replaced by `<n> <ware>` or empty when 0, `GH:1250`) |
| red triangle hint | 1259 | `Delivery of %s is prohibited` |
| orange triangle hint | 1260 | `Supply of %s is prohibited` |
| recruit triangle hint | 1261 | `Recruit is not allowed to enter Barracks` |
| previous | 147 | `Previous soldier type. Use RMB or Alt to get to the first soldier type` |
| next | 148 | `Next soldier type. Use RMB or Alt to get to the last soldier type` |
| equip | 149 | `Equip current soldier type. Use RMB or Alt to equip 10 soldiers` |
| equip, locked unit | 706 | `This soldier type is not available` |

(IDs `src/../KM_TextIDs.inc:160-162,1469-1472,1669`; hotkeys appended by `GetHintWHotkey`, `GH:913-920`.) The recruit button hint is the unit name, then `<n> <name>` once refreshed.

**Behaviour.** **O**
- Counts: caption `-` when 0, else number (K-abbreviated from 1000; 10k shown from 10000, `Changelog.txt:418`) (`GH:1248-1250,1262`). Recruit count the same.
- Highlight: ware buttons that the selected unit needs are pressed ("Down") (`GH:1252-1255`).
- Chooser: left/right arrows step one unit; RMB or Alt+LMB on an arrow jumps to first/last (`GH:1268-1276`). Arrow disabled and its scroll hidden at the ends. Last choice is remembered across all barracks of the player (`GH:16`). Neighbour scrolls are disabled images, the centre one is greyed if unit locked (`GH:1293`).
- Train button enabled only if not peacetime and `CanEquip` (recruit present, unit unlocked, wares present) (`GH:1281`). All nine units listed, locked ones included.
- Amount per click: LMB 1, RMB or Alt+LMB 10, Shift+LMB 100, Shift+RMB 1000, capped at 100 (`src/utils/KM_UtilsExt.pas:73-84`; `MAX_UNITS_TO_EQUIP = 100`, `GH:164,979-982`). Equip stops at the first unit that cannot be made (`H:393-400`). Hotkeys prev/next/equip: defaults a/s/d (`Changelog.txt:1019`).
- Ware / recruit click: LMB toggles red triangle (recruit: accept flag), RMB toggles orange triangle (wares only), Shift variants apply to all wares (`GH:1493-1530`; changelog `:167,1481-1482`).
- The panel refreshes on each selection / click; there is no per-tick update beyond that (`GH:1225-1300`). **I**

## 3. Edge cases

| Case | Rule | Tag | Source |
|---|---|---|---|
| Barracks destroyed | recruit list cleared, recruits become visible and are on their own (not killed with the house); all stored wares counted as consumed in stats and vanish | O | `H:143-155` |
| Recruit dies inside | removed from list, so cannot be equipped later (r16397 fix: crash on equip after recruit died inside) | O | `KM_Units.pas:778-789`; `Changelog.txt:42` |
| Recruit walking in | joins the list only once inside, so cannot be equipped while still walking | O | `KM_UnitActionGoInOut.pas:458` |
| Recruit walking out | leaves the list when he steps out of the door | O | `KM_UnitActionGoInOut.pas:311-315` |
| No recruits | `CanEquip` false: train button disabled, command no-op | O | `H:335` |
| Mission stock | `ADD_WEAPON` / `ADD_WARE_TO_LAST` add wares to the first barracks, -1 = 65535, counted as initial stats; `UNIT_ADD_TO_LAST` with recruit puts a recruit inside, only barracks accepts it | O | `src/mission/KM_MissionScript_Standard.pas:431-440,549-559` |
| Unit limits | none found in barracks: only the mission unit lock and peacetime; no army cap | O | `H:336`, `GH:1281` |
| Script equip | scripts call `Equip(type, n)`, same path | I | `src/scripting/KM_ScriptingActions.pas:3582,3610` |
| Reload | recruits saved by UID; flags saved | I | `H:80-100,421-435` |

## Open

- English unit names (Militia ... Knight, Recruit) and their text ids: `GUIName` comes from the unit spec text table, not located.
- Caption font of the flat ware buttons (default of `TKMButtonFlat`), and `UNIT_MAX_CONDITION` to turn 0.6 into a number.
- Walk-out tick count from equip to appearing at the street tile (walk speed per unit, `GetEffectiveWalkSpeed`), not computed.
- Rally point flag graphic and the rendering of the set point (`KM_RenderPool.pas:552-558,1482`) not read; also the rally point `MaxDistanceToPoint` is unlimited for barracks (`KM_Houses.pas:2603-2606`), validity fallback only for the tile below the entrance.
- Whether the hand's recruit "ejection" on flag toggle (`KM_Units.pas:536-560`) goes to hunger/idle behaviour: only the first lines were read.
- Whether an AI barracks differs in equip count limits (`KM_ArmyManagement.pas:280` calls `Equip(UT,1)`): not read further.
