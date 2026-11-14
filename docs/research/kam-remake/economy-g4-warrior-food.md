# G4: warrior hunger and feeding by serfs (Remake r16397)

Paths relative to `D:\Projekty\kam_remake_ref\src` unless noted. Tags: **Obs** = visible to the player, **Int** = how Remake does it. Time: 10 ticks = 1 s. The top of `Changelog.txt` (lines 19-21, post-r16397) touches nothing here. Delivery to a unit is already described in `economy-delivery-task.md` (`dkToUnit`, line 39) and `economy-logistics-offers.md` (line 45, demand `diHigh2`); this note adds only the warrior specifics.

## 1. Hunger

| Fact | Value | Tag | Source |
|---|---|---|---|
| Max condition | 45*60 = 2700 units (45 min) | Obs | common/KM_Defaults.pas:371 |
| Decay | -1 unit every `UNIT_CONDITION_PACE`=10 ticks, i.e. same as citizens (common `TKMUnit.UpdateState`); stops only while a unit eats in an inn (not applicable to warriors) | Int | units/KM_Units.pas:2600-2604; Defaults:369 |
| Start condition, trained in barracks / town hall | `TROOPS_TRAINED_CONDITION` 0.6 * 2700 = 1620 (27 min); "so groups get hungry at the same time" | Obs | houses/KM_HouseBarracks.pas:373; KM_HouseTownHall.pas:161; Defaults:376 |
| Start condition, map/script groups | 2700*(0.6 + rand jitter 0.1), `KaMRandomS2` | Int | units/KM_UnitGroup.pas:302 |
| Hungry (thought + message) | condition < `UNIT_MIN_CONDITION` = 6*60 = 360 (6 min left) | Obs | Defaults:372; KM_Units.pas:2050-2053; KM_UnitWarrior.pas:1100-1101 |
| Thought | `thEat` while < 360; `thDeath` while <= 120 (360 div 3); cleared when > 360 | Obs | KM_Units.pas:2157-2164 |
| Death | condition <= 0: `Kill` (same code as citizens) | Obs | KM_Units.pas:2606-2608 |
| Auto-request threshold | order allowed only if condition < 0.55*2700 = 1485 and no pending request | Int | KM_UnitWarrior.pas:290-296; Defaults:373 |

**No automatic request for the human player.** `OrderFood` is called only from the player command `gicArmyFeed` (game/gip/KM_GameInputProcess.pas:1003, `OrderFood(True)`: all members, clears offenders when the group can take orders) and from the AI (ai/KM_AIGeneral.pas:316-327: group condition = minimum of members < 360 and not in fight; autobuild AI orders only members with condition <= 360). Warriors never walk to an inn (no `TaskGoEat` for warriors). **Obs**.

**Player UI.**

| Item | Value | Tag | Source |
|---|---|---|---|
| Feed button | army panel, pos (124,138), 56x34, icon 29 of GUI atlas; click sends `gicArmyFeed` and plays warrior `spEat` sound | Obs | gui/pages_game/KM_GUIGameUnit.pas:149,511-515 |
| Hint | `TX_ARMY_FEED_HINT` = 162 "Supply troop with food" (+ hotkey `kfArmyFood`) | Obs | KM_TextIDs.inc:176; KM_GUIGameUnit.pas:414; data/text/text.eng.libx:161 |
| Enabled when | `CanTakePlayerOrders` and army can take orders and own (not allied) selection; not tied to hunger, so also enabled for a full group | Obs | KM_GUIGameUnit.pas:519-538 |
| Hunger message | `TX_MSG_TROOP_HUNGRY` = 180 "This troop is really hungry, they better get something to eat soon!", log message kind group, with position of the group | Obs | KM_TextIDs.inc:195; KM_UnitGroup.pas:2000 |
| Message trigger | every `HUNGER_CHECK_FREQ`=10 ticks: if any live member has condition < 360 and no pending food request, timer -= 10; at timer < 1 show message and set timer = `TIME_BETWEEN_MESSAGES` = 2400 ticks (4 min); timer starts 0, so first message comes at the first check; reset to 0 when nobody is hungry-unrequested (feeding, or ordering food, re-arms an immediate message next time) | Obs | KM_UnitGroup.pas:253,1975-2006,2267; Defaults:390 |
| Script hook / opt-out | `ProcGroupHungry` event; `fDisableHungerMessage` suppresses only the message | Int | KM_UnitGroup.pas:1998-1999 |

## 2. Feeding flow

| Step | Rule | Tag | Source |
|---|---|---|---|
| Demand owner | one demand per **warrior** (not per group): `AddDemand(nil, unit, wtFood, 1, dtOnce, diHigh2)`; `fRequestedFood := True` | Int | KM_UnitWarrior.pas:294-295 |
| Priority | `diHigh2` ("food to soldiers"), above normal demands | Int | hands/KM_HandLogistics.pas:34 |
| Accepted wares | any of `WARES_FOOD` = wine, bread, sausage, fish (demand type `wtFood` matches all four) | Obs | KM_HandLogistics.pas:1184; res/KM_ResTypes.pas:39 |
| Preference | no fixed order: bid cost + `KaMRandom(5 + 100 div offerCount)` (`KaMRandom(155)` if count 0), so the more plentiful ware wins more often; else normal distance cost. Route needs only walk passability from offer entrance to within radius 1 of the unit, no road (see `economy-construction-road-field.md:121`) | Obs/Int | KM_HandLogistics.pas:1639-1647 |
| Condition gained | **full refill to 2700 regardless of ware** (`Feed(UNIT_MAX_CONDITION)`, clamped). Ware restore constants (bread 0.4, sausage 0.6, wine 0.3, fish 0.5) apply only to citizens eating at an inn | Obs | KM_UnitTaskDelivery.pas:517; KM_Units.pas:2044-2047; Defaults:383-386 |
| One serf per warrior | one ware per demand; a second ware is never sent for the same request | Int | KM_HandLogistics.pas:2248 |

**Delivery tick sequence (serf, phases of `TKMTaskDeliver`, `dkToUnit`).**

| Phase | Action | Source |
|---|---|---|
| 5 | `WalkToUnit` to octile distance <= 1.42 (unit may be moving; target is followed) | KM_UnitTaskDelivery.pas:490 |
| 6, tick T | if serf-to-unit diagonal distance > 1.5, walk again and stay in phase 6 (retry loop, no limit). Else in the **same tick**: `Feed(MAX)`, `RequestedFood := False`, ware consumed (`CarryTake`), demand marked given and delivery closed; serf does a 5-tick locked stay ("handing over") | :493-525 |
| 7, T+5 | walk away: if serf hungry go to inn, else look for a new delivery, else walk back to the source house | :527-553 |

Condition rises and the ware leaves the serf in the same tick T. The demand-owner (`RequestedFood`) is cleared at T, so the hunger message can re-arm from T+1 to T+10 if condition is still <360 (not possible after a full refill). **Int**.

**Cancellation.**

| Case | Rule | Tag | Source |
|---|---|---|---|
| Warrior dies | `TKMHand.UnitDied` calls `RemDemand(unit)`: the `wtFood` demand is closed, or flagged deleted if a serf is already en route; an en-route serf task is abandoned when `fToUnit` is nil or dead-or-dying, and the serf's ware is re-offered | Int | hands/KM_Hand.pas:2081; KM_HandLogistics.pas:957-989; KM_UnitTaskDelivery.pas:197 |
| Warrior moves away | not a cancellation: the serf follows (phase 5/6 re-walk); `CheckForBetterDemand`/`DeliveryFindBestDemand` may re-target the ware to another demand unit (not dead, different from old one) | Int | KM_UnitTaskDelivery.pas:211-233; KM_HandLogistics.pas:1656-1690,1789 |
| Already fed meanwhile | **not found** (no check on delivery or in `RemDemand`): the demand stays and delivery refills to full. Only the order is gated by `condition < 1485` and `not fRequestedFood` | Int | KM_UnitWarrior.pas:292 |
| Player re-orders | second Feed press does nothing for members with a pending request | Obs | KM_UnitWarrior.pas:292 |

## 3. Edge cases

| Case | Behaviour | Tag | Source |
|---|---|---|---|
| Starvation | identical to citizens: condition 0 -> `Kill(HAND_NONE)`; warrior additionally reports death to its group | Obs | KM_Units.pas:2607; KM_UnitWarrior.pas:270-285 |
| Group split / new group | condition and `fRequestedFood` are per unit, so pending requests travel with the warrior; hunger reminder timer is copied to the new group | Int | KM_UnitGroup.pas:1700,1821 |
| Group merge | members keep condition and request flag; the group condition is the minimum over members; no request is lost or re-issued | Int | KM_UnitGroup.pas:471-478 |
| Group condition API | `SetCondition` sets all members (script/mapped) | Int | KM_UnitGroup.pas:635-640 |
| Barracks / tower | warriors exist as units only when outside: not found any hunger or feeding rule for units in a barracks or tower (no `OrderFood` or condition code touches house occupants in grep). Trained recruits get condition 1620 on leaving | Int | houses/KM_HouseBarracks.pas:373 |
| Fighting | player order clears offenders first (`ClearOffenders`); AI never orders food during a fight | Int | KM_UnitGroup.pas:1463-1464; KM_AIGeneral.pas:322 |
| Serf hungry during feeding | after handing over, a hungry serf goes to the inn instead of continuing | Int | KM_UnitTaskDelivery.pas:531-535 |

## Open

- Whether units that are not outside (barracks recruits, tower garrison) have any decay: not pinned (no code found; not read whole `KM_HouseBarracks.pas`/tower files).
- Behaviour when the group is selected by the player but `CanTakePlayerOrders` false (storming, fighting): button disabled; exact definition not read.
- What happens to the ware when the target dies mid-route (re-offer path in `AbandonDelivery`): see `economy-delivery-task.md`; not re-verified here.
- Whether the moving-warrior phase 6 retry has an implicit timeout: none seen.
- Hotkey default for `kfArmyFood` not looked up.
