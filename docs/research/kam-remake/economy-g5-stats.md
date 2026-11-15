# In-game statistics page (G5, EN)

Reference: Remake r16397 behaviour. Paths relative to `D:\Projekty\kam_remake_ref\src`. Tags: **Obs** = Observable, **Int** = Internal.
Changelog check: the post-r16397 section (`Changelog.txt:17-21`) has three entries (terrain connectivity, replays without AI, animals blocking); none touches stats. Behaviour below is r16397 = checkout.
Existing notes: tab/panel frame in `gui-gameplay-layout.md`, build menu in `gui-build-menu.md`, not repeated.

## Q1. What the page shows

**Frame** (Obs). Page in the side panel (`Panel_Stats` at x=`TB_PAD`, y=44, width `TB_WIDTH`, height 332; `gui/pages_game/KM_GUIGameStats.pas:66`), title text TX_MENU_TAB_STATISTICS = 109 (`KM_TextIDs.inc:122`, set at `gui/KM_InterfaceGamePlay.pas:641`). Opened by the third tab button or hotkey `kfMenuStats` (`KM_InterfaceGamePlay.pas:639,3415`).

**Cell** (Obs, `KM_GUIGameStats.pas:50-105`). One block per row of `StatPlan`: a 30 px-high bevel, then house icons (30 px wide each) followed by unit icons (26 px wide each), left to right. Under each icon two right-aligned labels, grey font `fntGrey`:
- top (y=0, right edge = icon right): WIP "+N" (empty when 0);
- bottom (y=16, right edge = icon right - 2): quantity, "-" when 0.
Block width = sum of its icon widths.

**Order** (Obs, 13 rows, `gui/KM_InterfaceGame.pas:99,151-168`). Houses then citizen unit:

| # | Houses | Unit |
|---|---|---|
| 0 | Quarry | Stonemason |
| 1 | Woodcutters | Woodcutter |
| 2 | Fishermans | Fisher |
| 3 | Farm, Vineyard | Farmer |
| 4 | Mill, Bakery | Baker |
| 5 | Swine, Stables | Animal breeder |
| 6 | Butchers, Tannery | Butcher |
| 7 | Metallurgists, IronSmithy | Metallurgist |
| 8 | ArmorSmithy, WeaponSmithy | Smith |
| 9 | CoalMine, IronMine, GoldMine | Miner |
| 10 | Sawmill, WeaponWorkshop, ArmorWorkshop | Carpenter |
| 11 | Barracks, TownHall, WatchTower | Recruit |
| 12 | Store, School, Inn, Market | Serf, Builder |

Warriors and Scout are not listed; a Recruit is, so warriors show only through the Recruit count (see below).

**Layout rules** (Obs, `Resize` `KM_GUIGameStats.pas:122-166`). Pad 4 px both ways; row height = 30+4 = 34; rows that fit = 332 div 34 = 9. Blocks are packed left to right; a block starts a new line when it is the last needed or when `needToCompact` is false (remaining blocks fit in remaining lines) or the next block would overflow `TB_WIDTH`. On a tall panel every block gets its own line (13 lines); on a short one pairs are stacked. The detail-stats button (30x30, GUI sprite 669, hint TX_GAME_MENU_SHOW_STATS_HINT = 1172 "Show detailed game statistics", `KM_TextIDs.inc:1362`) sits at the right edge, top = 0 if >= 12 lines fit, one line down if 11, else two lines down. It opens the end-of-game results/charts screen (`ShowStats` calls `StopPlay(grGameContinues)`, `KM_InterfaceGamePlay.pas:704`); that screen and its charts are out of scope.

**Number meaning** (`KM_GUIGameStats.pas:169-241`, counters in Q2):

| Label | Value (Obs) |
|---|---|
| House quantity | Completed houses only: initial + built - self-destroyed - lost. Closed houses still count. Plans and construction sites are not in it. "-" at 0. |
| House WIP "+N" | Plans placed and not yet picked up + sites under construction. Counts from the click on the map, drops when the house completes or is cancelled/destroyed under construction. Blank at 0. |
| Unit quantity | Alive units of that type: initial + trained - lost (died, killed, starved, dismissed). A unit in school training is not in it; it appears when training ends. White. "-" at 0. |
| Recruit quantity | As above minus all warriors ever trained from the barracks (`KM_HandStats.pas:487-489`); a trained soldier consumes one recruit. |
| Unit WIP | Training count (school queue entries, incl. the one in progress) minus dismissing count. Positive "+N", negative "-N" (shown as the integer), blank at 0. Dismissing units are still in the quantity until they leave. |

**Shortage highlight** (Obs, `:178-227`). For every row except the last two (rows 11, 12): `openedHouses` = sum over the row's houses of completed and not closed houses. If `openedHouses > qty + wipQty` for the unit, the unit quantity is drawn in orange `$FF0080FF` (`common/KM_Defaults.pas:1042`; ABGR, so RGB FF8000) and shows "0" instead of "-" . Meaning: more open workplaces than workers plus workers in training. Default colour white (`clStatsUnitDefault = icWhite`, `:1041`). Rows 11, 12 never highlight (Barracks/TowerS and Store/School/Inn/Market).

**Icons and hints** (Obs). House icon: `gRes.Houses[HT].GUIIcon` with hint = house name when `Locks.HouseCanBuild(HT)` or qty > 0; otherwise the question-mark texture 41 and hint TX_HOUSE_NOT_AVAILABLE = 156 "Building not available at this time" (`KM_TextIDs.inc:170`). Unit icon `gRes.Units[UT].GUIIcon`, hint = unit `GUIName`, tinted with the hand flag colour. Initial house icon (before the first update) is texture 41.

**Click** (Obs, `House_Stat_Clicked` `:253-269`). Only house icons, only when qty+WIP > 0 (then the icon highlights on mouse-over; otherwise no click, no highlight). Each click cycles to the next house or house plan of that type (`GetNextHouseWSameType` over houses and plans, remembering the last UID per type), highlights it as the selection and centres the viewport on its entrance. Unit icons and labels do nothing (labels are not hit-testable).

**Refresh** (Obs/Int). `fGuiGameStats.UpdateState` runs from the interface update only while the page is visible (`KM_InterfaceGamePlay.pas:4291`); the same function also refreshes the build page. The interface update is called at the UI timer (about every 100 ms; the minimap refresh at `mod 10` is commented "every 1000ms", `:4269`) and returns early while the game is paused (`:4267`), so the page freezes on pause. It also refreshes once on `Show` and on resize. Values are read for the spectated hand (`gMySpectator.Hand`), so spectators and replays see the watched player.

## Q2. Counters kept by the simulation

Per hand `TKMHandStats` (`hands/KM_HandStats.pas`). Record fields at `:14-43`.

**Houses** (per type; Int record, Obs results):

| Counter | Incremented | Read by page |
|---|---|---|
| Planned | `AddHousePlan` on click (`KM_Hand.pas:1302`) | WIP |
| PlanRemoved | player cancels plan (`KM_Hand.pas:1346`), script removes plan (`KM_ScriptingActions.pas:4620`), builder cancels/invalidates the plan (`units/tasks/KM_UnitTaskBuild.pas:623,675`) | WIP |
| Started | builder arrives and creates the site, phase 1 of `TKMTaskBuildHouseArea` (`KM_UnitTaskBuild.pas:709`, `KM_Hand.pas:1321`); at the same moment the plan counter is closed (PlanRemoved+1), so the house moves from plan to started without a dip | WIP |
| Ended | site reaches 100% (`houses/KM_Houses.pas:1262`) or a site is destroyed/cancelled (`KM_Hand.pas:1574`) | WIP |
| RdyToBuild / BuildEnded | first build-progress tick (`KM_Houses.pas:1238`) / completion or destruction of such site (`:1263`, `KM_Hand.pas:1577`) | not on page (script/AI) |
| Initial | house placed by mission script, via `Activate(False)` | quantity |
| Built | `Activate(True)` at completion, same call as `Locks.HouseCreated` (`KM_Houses.pas:684-685,1264`) | quantity |
| SelfDestruct | completed house destroyed by its owner (`KM_Hand.pas:1587`) | quantity |
| Lost | completed house destroyed by an enemy (or unknown source) (`KM_Hand.pas:1590`) | quantity |
| Destroyed | counted for the attacker's hand (`KM_Hand.pas:1593`) | results screen |
| Closed | +1 / -1 when the player toggles "closed for worker" (`KM_Houses.pas:1388`); a closed house that is destroyed is decremented first (`KM_Hand.pas:1583`) | highlight rule |

Only completed houses touch Initial/Built/SelfDestruct/Lost; a site destroyed under construction counts only as Ended (`KM_Hand.pas:1571-1577`).

**Units** (per type, citizens and warriors):

| Counter | Incremented | Page |
|---|---|---|
| Initial | mission start units, `AddUnit` not from training, also cheat scout (`KM_Hand.pas:514-522`); barracks recruits entering the house also as Initial (`houses/KM_HouseBarracks.pas:416`) | quantity |
| Training | +1 when a type is put into a school slot, -1 when removed (finished, cancelled, replaced) via `SetQueue` (`houses/KM_HouseSchool.pas:161-168`) | WIP |
| Trained | at `OnUnitTrained`, when the training task finishes and the unit leaves the house (`KM_Hand.pas:553-564`; creating the unit object at training start deliberately does not count, `:549`) | quantity |
| Dismissing | +1 when the dismiss task starts, -1 if cancelled (`units/tasks/KM_UnitTaskDismiss.pas:45,64`) | WIP |
| Lost | unit dies of any cause (`KM_Hand.pas:2076`), and at the end of a dismissal (`KM_UnitTaskDismiss.pas:138`) | quantity |
| Retired | +1 together with Lost on dismissal; dismissed units are not "losses" in results (`:139`, Changelog.txt:121) | results |
| Killed | killer's hand gets +1 for the victim type when `KilledBy <> HAND_NONE` (`KM_Hand.pas:2077`) | results |

Derived: `GetArmyCount` = sum of quantities of warriors, `GetCitizensCount` = sum over citizens including recruits (`KM_HandStats.pas:572,592`).

**Wares** (Int, per hand, 3 counters: Initial, Produced, Consumed; `:321-348`). Balance = Initial + Produced - Consumed; it is **not** the storehouse content and is not shown on the page.
- Initial: mission script wares (`mission/KM_MissionScript_Standard.pas:487-557`) and the starting choice (`KM_Hand.pas:2209`).
- Produced: when a work cycle puts the product into the house output slot (`units/tasks/KM_UnitTaskMining.pas:415-418`, all gatherers/producers); market trade result (`houses/KM_HouseMarket.pas:267`); store "cheat" ware (`KM_HouseStore.pas:194`); script `AddWare*` actions.
- Consumed: work cycle takes inputs (`KM_UnitTaskMining.pas:350-351`); delivery to a house under construction (`KM_UnitTaskDelivery.pas:475`) and to a unit or warrior (`:520`); a serf carrying a ware that is abandoned (`:160`); food eaten in inn (`KM_UnitTaskGoEat.pas:138-173`); gold at school/town hall (`KM_HouseSchool.pas:276`, `KM_HouseTownHall.pas:156`); stone for the tower (`KM_UnitTaskThrowRock.pas:90`); barracks equipment (`KM_HouseBarracks.pas:362`); market sale (`KM_HouseMarket.pas:264`); contents of a destroyed store, barracks, market, or any house inputs/outputs (`KM_HouseStore.pas:142`, `KM_HouseBarracks.pas:152`, `KM_HouseMarket.pas:104`, `KM_Houses.pas:757-760`). Construction supply wood/stone of an unfinished site destroyed is deliberately not consumed (`KM_Houses.pas:750`).

**Charts** (Int, results screen only). `UpdateState` pushes one sample per stats period (comment says 30 s): houses total, citizens without recruits, produced per ware, army per kind (`KM_HandStats.pas:1027-1066`, gate `CanDoStatsUpdate` `KM_Hand.pas:2128`). Not read by the in-game page.

**In-game users of the counters** (Obs): only the stats page (this note) among player-facing UI. House quantity also feeds the unlock chain: the same `Activate(True)` that increments Built calls `Locks.HouseCreated`, which re-evaluates which houses can be built (`KM_Houses.pas:684`, `hands/KM_HandLocks.pas:80-95`); that drives both the build menu and the stats icon (`HouseCanBuild`).

## Q3. Other in-game dependencies (list)

| Dependent | Where | What it reads |
|---|---|---|
| Build menu availability | `KM_HandLocks.pas:80-95`, `gui/pages_game/KM_GUIGameBuild.pas:218` | completed-house events via `Locks.HouseCreated`; same TX 156 hint |
| Stats page icon lock | `KM_GUIGameStats.pas:190-199` | `HouseCanBuild` or qty > 0 |
| Script states (mission scripts, goals via `Actions/States`) | `scripting/KM_ScriptingStates.pas`: army count `:1388`, army power `:1408`, citizens `:1428`, houses `:1527-1672` (completed qty, plans), units `:1974-2079`, killed `:2097-2174`, lost `:2201-2280`, wares produced `:2307-2398` | Quantity, plans, killed, lost, produced |
| Static-script win/lose goals | grep of `Stats.` in `KM_HandGoals.pas` found no use; goals check units/houses by other paths | none found (not exhaustively verified) |
| First store check | `hands/KM_Hand.pas:2159` | `GetHouseTotal(htStore) > 0` (completed + WIP) |
| AI (balance, equip, training, defence) | `ai/KM_AIMayorBalance.pas`, `ai/newAI/KM_CityManagement.pas`, `KM_AIGeneral.pas`, `navmesh/KM_NavMeshInfluences.pas:121-123` | quantity, totals, ware balance, army count; mostly Int |
| Results screens | `GetHousesBuilt/Lost/Destroyed`, `GetCitizens*`, `GetWarriors*`, `GetWaresProduced`, charts | end of game only |
| Hint "house name" on page | `gRes.Houses[HT].HouseName` | static |

## Notes for G5 design (Int, inferences)

- All page numbers are derivable from events: completed house, plan placed/cancelled, site created, training queue change, unit finished/died/dismissed. No per-tick scanning is needed; the Remake page does none (it reads counters).
- WIP house = plans + sites, with plan to site transfer in one step; quantity excludes both; closing a house does not change quantity but changes the shortage highlight.
- Unit quantity changes at school exit, not at queue time; unit WIP is school queue length minus dismissing.
- Open point: exact stats period (30 s) and `CanDoStatsUpdate` not read further; only needed for charts.
