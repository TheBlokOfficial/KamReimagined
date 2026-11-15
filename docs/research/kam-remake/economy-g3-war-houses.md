# Economy G3: war-industry houses, ware orders, E23

Behaviour of Remake r16397. Changelog.txt in the reference copy (`c24539f`): the unreleased block at the top has three entries (terrain connectivity, replays without AI, animals blocking diagonally); none touches these houses. Tags: **O** Observable, **I** Internal. `WP` = `src/units/KM_UnitWorkPlan.pas`, `TM` = `src/units/tasks/KM_UnitTaskMining.pas`, `KH` = `src/houses/KM_Houses.pas`, `GH` = `src/gui/pages_game/KM_GUIGameHouse.pas`.

## 1. Work cycles

Step notation: `wN x r` = house action `haWorkN` shown for `Round(Anim[haWorkN].count * r)` ticks (`WP:116-121`). The 0.25 and 0.1 entries only shorten that step to a quarter or a tenth of its animation length; they are not a separate mechanism. Delphi `Round` is round-half-to-even (I). Frame counts live in binary `houses.dat`, so I could not read them. Our importer has them (`house_dat.hpp`); tick totals need those counts.

| House (worker) | Recipe per cycle (consumed, then produced) | Steps | Actions | Source |
|---|---|---|---|---|
| Iron smithy (metallurgist) | 1 IronOre + 1 Coal, produces Iron | 4 x (w2 x1, w3 x1), then w2 x1, w3 x0.25 | 10 | `WP:583-594` |
| Metallurgists (gold) | 1 GoldOre + 1 Coal, produces Gold (x2 per cycle) | 4 x (w2, w3, w4), then w2 x1, w3 x0.1 | 14 | `WP:595-607` |
| Weapon workshop (carpenter) | 2 Timber, one of Axe / Lance / Bow (identical steps) | w1, 3 x (w2, w3, w4), w5 | 11 | `WP:411-451` |
| Armor workshop (carpenter) | Leather Armor: 1 Leather. Wooden Shield: 1 Timber | 4 x (w2, w3, w4), then w2 x0.25 | 13 | `WP:385-409` |
| Weapon smithy (smith) | 1 Iron + 1 Coal, one of Sword / Pike / Crossbow (identical steps) | w1, 3 x (w2, w3, w4), w5 | 11 | `WP:542-582` |
| Armor smithy (smith) | 1 Iron + 1 Coal, Iron Armor or Iron Shield (identical steps) | 4 x (w2, w3, w4), then w2 x1, w5 | 14 | `WP:514-541` |

Confirmed against §4 of economy-work-plan: every row matches. Details §4 left out:

| Finding | Tag | Source |
|---|---|---|
| Both inputs are taken at once, at the first tick of the house animation (phase 9). The house goes `hstWork` and smoke starts. An interrupted cycle does not refund them | O | `TM:340-351` |
| Output is added in phase 35 after the last action, then the house goes `hstIdle`. Armor workshop: leather gives Leather Armor, timber gives Wooden Shield, always 1 input and 1 product per cycle | O | `TM:413-424`, `WP:385-409` |
| Amount produced per cycle is `ResProductionX` (Product1 only; Product2 unused in these houses). Our import has Metallurgists = 2; the other five fall under "rest = 1" in economy-house-data §2. Not verified against the dat | O | `WP:124-130`; economy-house-data.md:73 |
| Ticks per action = `TimeToWork`, minus 1 or 2 tick compensation for the unit's update (`TM:359, 377-379`). Branch `-1` applies when `fPhase < ActCount`. `fPhase` is 9+k for action k (`Inc(fPhase)` at the end, `:428`), so `9+k < ActCount` holds for k = 1..ActCount-10: houses with more than 10 actions run that many actions 1 tick longer (weapon houses 1, armor workshop 3, armor smithy and gold 4, iron smithy 0). This corrects "dead branch" in economy-work-task §1. At most 4 ticks per cycle | I (shifts cycle time by up to 4 ticks = 0.4 s) | `TM:373-380`, `:428` |
| After the cycle: rest `max(WorkerRest*10-1,1)` ticks, then straight to the next cycle. No work found: waits `max(WorkerRest,1)*10` ticks and retries | O | economy-work-task.md:52-53 |
| Needs a free hand of resources only: `CheckWareIn(res) >= count` for both inputs and `CheckWareOut(product) < 5` | O | `KM_Units.pas:743-750` |
| `MAX_WORKPLAN = 24`, so 14 actions fit | I | `WP:10` |

## 2. Ware orders

| Rule | Tag | Source |
|---|---|---|
| Four weapon/armor houses (Weapon smithy, Armor smithy, Weapon workshop, Armor workshop) "do orders" (`DoesOrders`); `TaskGetWork` calls `PickOrder` and the returned slot 1..4 selects `WareOutput[slot]`. Result 0 means no task. Iron smithy, Metallurgists, sawmill etc. never use orders and just produce slot 1 | O | `KM_Units.pas:717-721`, `KM_ResHouses.pas:670` |
| Fresh house: all four orders = 0. So a new weapon/armor house produces nothing until the player adds orders | O | `KH:538-545` |
| Order range 0..999 per slot (`MAX_WARES_ORDER`). Set by command `gicHouseOrderProduct` with signed delta, clamped to the range | O | `KM_Defaults.pas:301`, `KH:1555-1560`, `KM_GameInputProcess.pas:1030` |
| Player step: left click +-1, right click +-10, Shift+left +-100, Shift+right +-1000 (clamped at 999). Ctrl ignored, Alt+left counts as right. Holding the button repeats. Mouse wheel +-5 per notch, x10 with Shift. "-" button is the same negated | O | `KM_UtilsExt.pas:73-84`, `KM_ControlsWaresRow.pas:141-210`, `GH:167, 240` |
| `PickOrder` is sequential, not proportional. It scans slots starting after the last produced slot (`fLastOrderProduced`, initially 0 so slot 1 first), wrapping mod 4, and takes the first slot that passes all four checks. Orders 6 and 2 give 1,2,1,2,1,1,1,1 | O | `KH:1572-1601`, `KM_Defaults.pas:97` |
| Checks per slot: order > 0; `CheckWareOut(ware) < 5` (that ware's own output); inputs per `WARFARE_COSTS`: both cost wares present (> 0) when different, count > 1 when the same ware (Axe, Lance, Bow = 2 Timber) | O | `KH:1590-1595`, `KM_ResWares.pas:72-83` |
| A slot with no inputs is skipped, the next slot with inputs is made: a missing ingredient for one ware never blocks the others | O | `KH:1586-1601` |
| Order is decremented by 1 when `PickOrder` picks it, i.e. when the cycle starts (before the work plan, inputs taken in the same task). An interrupted cycle still spends the order. The count is not tied to the ware appearing | O | `KH:1635-1640` |
| Any player order change resets the "order completed" message flag. When all four orders reach 0 right after a pick and a pick came after the last change, message TX_MSG_ORDER_COMPLETED is shown once. Message text needs verification | O | `KH:1567-1568, 1638-1650` |
| Workshop gate before `PickOrder`: a workshop does not look for work while the sum of all its output wares is >= 5 (`MAX_WARES_OUT_WORKSHOP`) | O | `KM_Units.pas:662-664`, `KM_Defaults.pas:300` |
| `WareOutput` slot order sets the rotation. Our `houses.json`: weapon smithy sword, pike, crossbow; weapon workshop axe, lance, bow; armor smithy iron_armor, iron_shield; armor workshop wooden_shield, leather_armor. Slot order for the armor houses was copied from the dat table in economy-house-data (armor smithy: IronArmor, IronShield) | O | `assets_src/houses/houses.json:4,5,13,22,23`; economy-house-data.md:46,48 |

### E23: armor workshop delivery toggles

| Rule | Tag | Source |
|---|---|---|
| Two flags, `AcceptWood` and `AcceptLeather`, both True at creation. Saved with the house | O | `KM_HouseArmorWorkshop.pas:28-34, 41-54` |
| Player toggles a flag by clicking the Timber or Leather row of the "needs" list (command `gicHouseArmorWSDeliveryToggle`). A refusing ware shows a red marker (image 49) at the row's right edge | O | `GH:541-557, 1475-1488`, `KM_GameInputProcess.pas:1053` |
| A ware not accepted is not delivered: `ShouldAbandonDeliveryTo` = base rule or not accepted, so queued demand and deliveries on the way are dropped. Only wares delivered later are affected; stock already inside is still used, and `PickOrder` ignores the flags | O (effect of the hook), inference for demand matching | `KM_HouseArmorWorkshop.pas:66-79`, `KM_HandLogistics.pas:1231, 1794`, `KM_UnitTaskDelivery.pas:195` |
| Independent of orders: refusing Leather does not remove the Leather Armor order, it only starves it. Orders (slots 1..2) use the standard order rows | O | `GH:841-855` |
| The Remake also has a per-house ware distribution slider (timber share for the armor workshop, `fWareDistribution[3,1]`). Not read here; a separate feature. Correction (owner, 2026-11-15): the original KaM had the distribution tab, so it is not Remake-only; it is in G5 ([ADR-0021](../../decisions/0021-economy-g5.md)) | O (unchecked) | `KM_WareDistribution.pas:61, 81` |

## 3. No work and panel

| Situation | Behaviour | Tag | Source |
|---|---|---|---|
| Input missing or order 0 or output full for all slots | `PickOrder` returns 0, no task, worker stays inside idle `max(WorkerRest,1)*10 = 50` ticks, retries. House stays `hstIdle`, no animation, no message | O | `KM_Units.pas:666-667`, `KH:1583` |
| Iron smithy and Metallurgists: no order logic. Cycle starts when both inputs present and Iron/Gold output < 5, else the task is discarded and the worker rests 50 ticks | O | `KM_Units.pas:743-752` |
| Output >= 5 | Cycle not started. Workshops: also blocked by the 5-total gate | O | above |
| Order panel (weapon/armor houses) | Header "Delivers (x N)", N = `ResProductionX`; per slot (up to 4, skipped when the ware slot is empty) a row: ware icon, title, ware count in output, minus button, order number, plus button. Below it a "Costs" header and one row per ware with the one or two ingredient icons (none for the empty slot) | O | `GH:829-870` |
| Panel for the other houses | Header "Delivers (x N)" and rows with output counts only; no buttons | O | `GH:798-825` |
| Order number display | Large numbers shown as k abbreviation (threshold 1000) | O | `KM_ControlsWaresRow.pas:268` |

## Open

- Anim counts for work1..5 and `ResProductionX` of the six houses are in binary `houses.dat`; tick totals and the product count per cycle (iron smithy and weapons: 1 or 2?) need the importer output, not read here.
- Whether to reproduce the -1/-2 tick compensation quirk (§1, up to 5 ticks per cycle) or to model one clean tick per action: a design choice.
- Armor smithy and armor workshop slot order (matters for the rotation): confirm from the dat; our houses.json says iron_armor first, wooden_shield first.
- Whether the original (not Remake) had ArmorWS delivery toggles and distribution sliders: E23 is flagged as a Remake exception; the user decides.
- Text of the "order completed" message and its message-list behaviour.
