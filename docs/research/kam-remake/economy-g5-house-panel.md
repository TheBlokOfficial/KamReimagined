# G5 research: full house panel (Remake r16397)

Paths (reference root): `GH` gui/pages_game/KM_GUIGameHouse.pas, `RH` houses/KM_Houses.pas, `GIP` game/gip/KM_GameInputProcess.pas, `HL` hands/KM_HandLogistics.pas, `UN` units/KM_Units.pas, `DT` units/tasks/KM_UnitTaskDelivery.pas, `TX` KM_TextIDs.inc. Panel coordinates are relative to `Panel_House`. Icons are `rxGui`.

**Changelog check.** `Changelog.txt:17-21` (after r16397) has nothing on delivery mode, repair, demolish, closed-for-worker or woodcutter; all findings are r16397. Earlier entries already in r16397: `:117` hungry units cannot be expelled, `:151` closed-for-worker abuse fixed, `:171` visual bug closing house while worker eats, `:1481` TakeOut introduced.

## 1. Delivery mode and closed for worker

| # | Finding | Tag | Source |
|---|---|---|---|
| 1.1 | Button 30x30 at (0,42), complete own house whose type `AcceptsWares` only | Observable | `GH:187,668-669`, `RH:955-958` |
| 1.2 | Icon by mode: Delivery 37 (default), Closed 38, TakeOut 664. Icon shows `NewDeliveryMode`, so it changes at command time. Hint 153 | Observable | `RH:14-16`, `GH:674-676`, `TX:166` |
| 1.4 | LMB cycle Delivery -> Closed -> TakeOut -> Delivery; RMB reverses. Enum (Closed 0, Delivery 1, TakeOut 2) | Observable | `RH:937,943`, `GH:1030-1033` |
| 1.5 | Mode applies to the whole house (all input wares); Store, Barracks, Armor workshop, Market, Town hall add per-ware rules (see Gaps) | Observable | `RH:1001-1004` |
| 1.7 | Command sets only `fNewDeliveryMode` and `fUpdateDeliveryModeOnTick := fTick + 10`. Clicking again overwrites and restarts the timer. Delay exists so click-through does not lose deliveries | Internal | `RH:374-377,922-932`, `GIP:1025-1028` |
| 1.9 | At first house `UpdateState` with tick >= c+10: `CheckTakeOutDeliveryMode`, then real mode := new. Same mode as before = nothing | Internal | `RH:904-918,2343-2368` |
| 1.11 | Not Delivery (Closed or TakeOut): `ValidDelivery` rejects the demand, so no new serf is assigned. Demands stay queued; wares inside stay and the house keeps working | Observable | `RH:1001-1004`, `HL:1229-1231,1792-1795` |
| 1.13 | TakeOut: at the flip every unlocked input ware (`ResIn - WareInLocked`) becomes an offer, so serfs carry it to other demands; leaving TakeOut removes the offers. Wares arriving during TakeOut are offered at once. Not for All/Warfare/None slots | Observable | `RH:832-862,1866-1895` |
| 1.15 | Output wares are offered normally in every mode | Observable | `RH:1015-1018` |
| 1.16 | Barracks/School with mode not Delivery (or recruits refused) are skipped by `FindEmptyHouse` | Observable | `HouseCollection.pas:255-258` |
| 1.17 | Worker button 30x30 at (60,42), icon = worker unit, click sends toggle `gicHouseClosedForWorkerTgl`. Only for `CanHasWorker` houses, not barracks (recruit-accept flag instead). Hint 1029 | Observable | `GH:195-198,612-613,1037-1049` |
| 1.18 | Red triangle 49 (12x12) at (78,42) while closed; button drawn grey while closed, or when open and no worker | Observable | `GH:199-201,1052-1062` |
| 1.20 | Closed flag flips at once; worker reaction rules: walking outside -> abandon walk, drop home; outside idle or working outside -> drop home and task; inside -> walk out, house `hstIdle` then `hstEmpty`; eating -> finish eating; recruit throwing rock -> finish; barracks recruit stays; dying/dismissed untouched | Observable | `RH:1381-1389`, `UN:529-599` |
| 1.21 | Reopening: `FindEmptyHouse` skips closed houses; a worker is assigned only after reopening | Observable | `HouseCollection.pas:248-274` |
| 1.22 | While closed the "house unoccupied" message is suppressed; cadence 2400 ticks | Observable | `RH:2372-2387` |

## 2. Repair and demolish

Repair mechanics are in `economy-construction-house.md` (E14): free, 5 HP per hit, same builders.

| # | Finding | Tag | Source |
|---|---|---|---|
| 2.1 | Repair button 30x30 at (30,42), icon 39 on / 40 off, default off, hint 155. Visible on every complete house | Observable | `GH:190-192,670-672`, `RH:532` |
| 2.2 | Click sends `gicHouseRepairToggle`; flag flips at command tick; a damaged complete house joins the repair list in that call. Off: list prunes the house, walking builders cancel. Damage with flag on adds the house; damage during construction carries over | Observable | `GH:1014-1020`, `RH:1266-1308,1366-1378`, `HandConstructions.pas:1068-1079` |
| 2.4 | Demolish starts from the build menu erase mode (click own house), opens the confirm page, click sound | Observable | `KM_InterfaceGamePlay.pas:4032-4033` |
| 2.5 | Confirm page: house name, flag, logo, worker icon, HP bar, text 143 "Do you really want to demolish this building?", "Destroy" (142, y 185) and "Cancel" (135, y 220). Also for unbuilt houses | Observable | `GH:219-226,618-633` |
| 2.6 | Destroy sends `gicBuildRemoveHouse`, clears selection; Shift re-enables erase mode. Cancel only returns to the build menu | Observable | `GH:997-1011` |
| 2.8 | Demolish, one call at command tick: destroyed flag, wares inside consumed (vanish, no refund), terrain freed, rubble, repair off. Worker sees the destroyed home on its next update: abandons walk, frees task, drops pointer; an eating worker finishes eating first | Observable | `RH:730-786`, `UN:610-621` |

## 3. Panel states

| # | State | What the panel shows | Tag | Source |
|---|---|---|---|---|
| 3.1 | Header | Animated flag (1159 + step mod 5) at (0,17), name centred y 14, logo 32x32 at (90,41) (click = go to house), HP bar at (120,50), caption `cur/max` | Observable | `GH:182-209,567-616` |
| 3.2 | Under construction | Only header, text 141 "House under construction", wood icon 655 and stone icon 654 at y 170 with `Delivered / Cost` labels at y 210, worker icon if any. No buttons, no progress bar | Observable | `GH:210-217,635-654` |
| 3.3 | Hungry worker | Worker button disabled, icon replaced by Inn icon; no text | Observable | `GH:656-666`, `RH:1454-1457` |
| 3.4 | Missing worker | Button enabled but grey; "house not occupied" message every 2400 ticks when complete, not closed, type can have a worker, not barracks | Observable | `GH:1059`, `RH:2370-2387` |
| 3.5 | Damaged | Panel: only the HP bar. World: 8 fire levels, one per `MaxHealth/8` of damage | Observable | `RH:1348-1363` |
| 3.6 | Normal | Buttons row delivery (0), repair (30), worker (60), logo (90), HP bar (120); house page from y 76 | Observable | `GH:182-206,656-686` |

**Woodcutter page** (`GH:525-537,712-724,1098-1146`). Flat button 32x32 at (0,64) and a 3-entry radio group at (38,64): "Plant and fell" (616, icon 310), "Fell only" (617, icon 51), "Plant only" (1028, icon 666). LMB cycles forward, RMB back; each click sends `gicHouseWoodcutterMode` with no delay and the page reads the real mode back. Default plant and fell. Below: "Delivers" row with trunk only. **Observable**

Effect (`UnitTaskMining.pas:94-102`, `KM_HouseWoodcutters.pas:83-97`): Fell only always cuts, Plant only always plants, plant and fell plants when the house holds 5 trunks, else cuts or plants (E3/E17). Switching to a single mode clears `ResourceDepleted` so the message can fire again. The running action is not interrupted; the new mode is read at the next work plan (inferred). **Observable**

## Gaps closed (delivery mode)

Tick model: in one game tick `gHands.UpdateState` runs first (per hand: units, then houses) and commands apply afterwards (`KM_Game.pas:3106,3114` multiplayer; `:3193,3200` single and replay; `KM_Hand.pas:2110-2112`). So a command at tick c is first seen by units and houses at c+1, and the house's `fTick` is already c, which makes the effect tick e = c+10. In e the house flips after the units have moved, so serfs see the new real mode from c+11. **Internal**

**G1 Overrides** (all modes allowed for every `AcceptsWares` house; no per-type limit, `GH:770`)
- Store: also abandons wares with `NotAcceptFlag`. Store-to-store evacuation continues only while the source is TakeOut and `NotAllowTakeOutFlag` is clear (`HouseStore.pas:260-277`). **Observable**
- Barracks: accepts only warfare wares and not `NotAcceptFlag`; carries out only to Market (any mode), Store or Barracks, and to the latter two only in TakeOut (`HouseBarracks.pas:297-322`). **Observable**
- Market: also refuses when trade amount is 0 or the ware is not the selected "from" ware (`HouseMarket.pas:312-315`). TakeOut offers the incoming-ware pool and a ware arriving in TakeOut is offered at once (`:226-227,532-549`). **Observable**
- School: no override; TakeOut only adds or removes the gold offer when training starts or is cancelled, the gold in training is not evacuated (`HouseSchool.pas:144,237`). Town hall: gold only, and refuses above max gold counting en-route (`HouseTownHall.pas:200-205`); Armor workshop: per-ware toggle. No delivery-mode code found for Inn. **Observable**
- Restart: a mode change never touches demands (`RH:904-918`); demands and `WareDeliveryCnt` stay queued, and `UpdateDemands` runs only on ware or demand events (`RH:2221-2277,1676-1684`). So on return to Delivery at e nothing is re-requested; the already queued demands (cap 5 per ware, town hall 30) become pairable at the next logistics pass, whose cadence was not re-traced. **Observable (amounts), Internal**

**G2 In-flight delivery** (`DT:173-199,355-452`; check at every walk step `UnitActionWalkTo.pas:660,1223`; real mode used, not forced)
- Walking to or entering the source (before the ware is taken): task ends, no ware, reservations released, demand stays queued. From c+11, next walk step.
- Inside the source: only source-side checks (`DT:376-377`, store/barracks use the icon mode, so from c+1). The ware is taken even if the target is closed.
- Leaving the source or carrying, walking to the target: redirected to another accepting demand, else an open Store, else any Store (forced, no further abandon). Serf waits 5 ticks with "?" thought, then walks on with the same ware. No Store at all: the ware is destroyed (consumed statistic). Observable
- Door and inside the target: the check requires a visible serf (`DT:361`), so once inside the serf always delivers; the ware enters a closed house, and in TakeOut it is offered at once (`RH:1866-1877`). A serf delivering in c..c+10 is unaffected. Exact visibility switch during go-in not traced. Observable

**G3 Closed for worker.** Toggle at c; worker's `ProceedHouseClosedForWorker` is the first step of its update (`UN:623`), so it reacts at c+1, not c (corrects 1.24). Inside worker: house `hstIdle` then `hstEmpty`, task freed, and the walk-out starts the same tick c+1, so the current work step is cut, not finished (loss of consumed inputs not traced). A worker walking in finishes entering and leaves a tick later. Eating and rock throwing finish first. **Observable**

World drawing: `TKMHouse.Paint` has no closed branch (`RH:2395-2434`); the house only stops its work animation, no marker (render pool not read). **Observable**
