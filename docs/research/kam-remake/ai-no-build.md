# Classic AI with `SET_AI_NO_BUILD`

Remake reference `D:\Projekty\kam_remake_ref` at `c24539f`, paths under `src\ai\` unless noted. Nearly every AI hand of
TSK and TPR has this flag ([mission matrix](mission-matrix/)), so it decides which AI slices the campaigns need.

**Flag.** `SET_AI_NO_BUILD` only sets `Setup.AutoBuild := False` (`KM_MissionScript_Standard.pas:676-677`; default
True, `KM_AISetup.pas:67,141`). Computer hands run `fMayor.UpdateState` then `fGeneral.UpdateState` (`KM_AI.pas:566-576`).

| Part | With NO_BUILD | Source | Tag |
|---|---|---|---|
| Mayor: CheckHouseCount, CheckWareFlow, CheckRoadsCount | stopped (the only gated block) | `KM_AIMayor.pas:1001-1010` | Observable |
| Builder-death road re-plan | lost | `KM_UnitTaskBuild.pas:195-197` | Internal |
| Mayor: CheckAutoRepair | runs | `KM_AIMayor.pas:993, 971-973` | Observable |
| Mayor: CheckUnitCount (school training) | runs | `KM_AIMayor.pas:996, 210-266` | Observable |
| Mayor: CheckArmyDemand, CheckWeaponOrderCount | runs | `KM_AIMayor.pas:998-999, 270-316` | Observable |
| General: defence, attacks, CheckArmyCount (barracks equipping) | runs; gated by `AutoDefend`/`AutoAttack`, peacetime, `MaxSoldiers` | `KM_AIGeneral.pas:777-810, 197-233` | Observable |
| General: feeding | `OrderFood(False, AutoBuild)`: with NO_BUILD the whole group is fed, not only hungry members | `KM_AIGeneral.pas:327` | Observable |

**School training (CheckUnitCount).** Per school with a queue below 2: first citizens for existing houses by worker
type (no gold gate), then serfs up to `Round(SerfsPerHouse*(HouseQty+Builders/2))`, then builders up to `WorkerCount`
(trained even with NO_BUILD), then recruits after `CheckTime(RecruitDelay)`. Serfs, builders and recruits need
`HasEnoughGoldForAux` (gold produced > 1 or balance > 20, `:148-153`). Recruit demand (`:168-192`): 0 without barracks;
in peacetime what the stocked weapons can equip; otherwise `RecruitCount × barracks count`.

**Weapon orders.** For each smithy or workshop whose total ware order is 0, orders scaled by `WarfareRatios*8`
(`:283, 297-316`), with ratios from the army demand of the defence positions.

**Net.** A NO_BUILD hand builds nothing new, but its existing town keeps working: schools train, smithies get orders,
barracks equip soldiers up to the defence-position demand and `MaxSoldiers`, repair mode applies. So the campaigns need
the mayor's training and repair (ADR-0030 S8) and weapon orders (S9), but not the town builder (S10-S12).

**Unchecked.** Where `AutoBuild` is cleared when `fLastHand` is unset (`KM_MissionScript_Standard.pas:676` skips it);
CheckAttacks and `GetArmyDemand` internals; the 108-tick mayor cycle constant.
