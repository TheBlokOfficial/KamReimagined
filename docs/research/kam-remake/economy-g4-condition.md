# G4 research: unit condition, starvation, thoughts

Source: Remake reference copy (r16397; the top of `Changelog.txt` has no entry after r16397, section r16397 starts at line 24, so nothing below is touched by later changes). Paths are relative to `D:\Projekty\kam_remake_ref`. Game speed 10 ticks/s, so 1 s = 10 ticks, 1 min = 600 ticks. Tags: **O** Observable, **I** Internal.

## 1. Condition

Units: `fCondition` integer, "life" in decay steps (`src/units/KM_Units.pas:90`). Limits `0..UNIT_MAX_CONDITION` enforced by setter (`KM_Units.pas:1936`) and by `Feed` (`:2046`).

| Constant | Value | Meaning | Source |
|---|---|---|---|
| UNIT_MAX_CONDITION | 45*60 = 2700 | full; 45 min | `src/common/KM_Defaults.pas:371` |
| UNIT_MIN_CONDITION | 6*60 = 360 | hungry below this; 6 min | `KM_Defaults.pas:372` |
| UNIT_CONDITION_PACE | 10 | decay once per 10 ticks | `KM_Defaults.pas:369` |
| UNIT_CONDITION_FULL_THRESHOLD | 0.9 | inn serves food only while condition < 2430 | `KM_Defaults.pas:370` |
| UNIT_CONDITION_BASE / RANDOM | 0.6 / 0.1 | start condition | `KM_Defaults.pas:374-375` |
| TROOPS_TRAINED_CONDITION | 0.6 | warriors from barracks / town hall | `KM_Defaults.pas:376` |
| BREAD / SAUSAGE / WINE / FISH restore | 0.4 / 0.6 / 0.3 / 0.5 of max | per food item | `KM_Defaults.pas:383-386` |

**Decay (O/I).** Every unit: -1 condition per 10 ticks, i.e. 1 per second; full to 0 = 2700 s = 45 min (27000 ticks). Rule is in the base unit update (`KM_Units.pas:2600-2604`), `fTicker mod 10 = 0` where `fTicker` is per-unit (so units decay out of phase, by spawn tick). No difference by unit kind, inside/outside a house, walking, working, or warrior. Only exception: no decay while the unit is in the eating phase inside the inn (`fTask is TKMTaskGoEat and .Eating`, i.e. holds a slot from phase 3 to 8) (`:2602`). **O** (Internal: the ticker phase).

**Start condition.**

| Origin | Value | Source |
|---|---|---|
| Any unit created in a game (school, mission-placed without food command, script, cheat) | `Round(2700 * (0.6 + KaMRandomS2(0.1)))`, one KaMRandom draw per unit, range 0.5..0.7 of max = 1350..1890 (comment says 0.5-0.7; `KaMRandomS2(x)` is assumed to be a symmetric +-x draw, not verified) | `KM_Units.pas:1260-1263` |
| Map editor | default `Round(2700*0.6)` = 1620, flag `fStartWDefaultCondition` | `:1264-1267`, `:2706-2709` |
| Mission command `!SET_UNIT_FOOD n` | `n` (if `-1` keep random); clears the default flag | `src/mission/KM_MissionScript_Standard.pas:445-451` |
| `!SET_GROUP_FOOD` without parameter | UNIT_MAX_CONDITION | `KM_MissionScript_Standard.pas:640-642` |
| Barracks / town hall warriors | fixed 0.6 * max = 1620, no random, "so groups get hungry at the same time" | `src/houses/KM_HouseBarracks.pas:373`, `KM_HouseTownHall.pas:161` |
| Script actions setting hunger | arbitrary | `src/scripting/KM_ScriptingActions.pas:4792` |

**Observable:** a fresh citizen is hungry (below 360) after about 1000-1530 s (17-25 min); 0.6 average = 27 min of life, ~21 min to hungry. Old changelog entry: "Units now start with the same condition as in TPR" (`Changelog.txt:2044`, old, earlier than r16397). School units: `TKMHand.AddUnitInHouse` -> generic `TKMUnit.Create` (`src/hands/KM_Hand.pas:542`), so same random start; `KM_HouseSchool.pas` has no condition code. **I:** the random jitter is a Remake addition, TPR (original) used 0.6 flat (comment `KM_Units.pas:1260`).

**Condition-dependent behaviour besides eating (O).** Only: hungry state (go to inn), thoughts (section 3), death at 0, AI/army decisions (`KM_AIGeneral.pas:323`, `ArmyManagement.pas:307` use `< UNIT_MIN_CONDITION` for feeding), group hunger message (warriors), UI condition bar (`KM_GUIGameUnit.pas:218`: `Condition / MAX`). No effect on speed, work rate, fighting, or hit points found.

## 2. Thresholds and starvation

| Rule | Value | Source |
|---|---|---|
| IsHungry | `condition < 360` (strict) | `KM_Units.pas:2050-2053` |
| Thought eat | hungry and thought is none or quest | `:2157` |
| Thought death | `condition <= 120` (360 div 3), i.e. last 2 min | `:2160` |
| Kill | `condition <= 0` | `:2607-2608` |
| Inn takes food | only while `condition < 2430` | `src/units/tasks/KM_UnitTaskGoEat.pas:134` etc. |

**Citizen go-eat (O/I).** Civil units call `CheckCondition` every update: if hungry, `FindInn` (best inn = nearest by squared distance among inns that have food and a free slot and are reachable, unit at home counts from outside the door) then `GoEat(inn)` (`KM_Units.pas:421-431`, `KM_Hand.pas:1445-1476`). Callers: serf each update (`:929`), worker each update (`:1051`), settled unit (house workers) each update (`:631-632`), and a serf right after a delivery (`KM_UnitTaskDelivery.pas:534`). No inn with food and space: unit stays working; a house worker that is hungry, still inside its house, and could not go eats nothing but runs `TKMTaskGoOutShowHungry` (below). It does not stop working forever: house worker in a work cycle keeps the task until it ends, then the check runs again.

**GoEat state machine (I, phases in `KM_UnitTaskGoEat.pas:99-196`).**
0 thought eat, set home to empty, walk outside if inside; 1 walk to inn door; 2 enter; 3 take a random free slot (none: jump to 7 then 8, exits hungry); 4 bread, 5 sausage, 6 wine, 7 fish, each only if condition < 2430 and the ware is in stock (4 and 5 unlimited per visit; 6 and 7 only while `fFeedCnt < 2`), each takes 29*4 = 116 ticks (11.6 s) eating, ware consumed (stat), condition +restore*2700 (bread +1080, sausage +1620, wine +810, fish +1350); 8 thought eat if still < 360 else none, exit. `Inc(fFeedCnt)` is missing after fish, harmless. Order is fixed Bread, Sausage, Wine, Fish. **O.** Eating happens as long as stock lasts and below 90%: a unit at ~13% eats bread (to ~53%), sausage (to ~100%), stops.

**Hungry and nothing found (O).** `TKMTaskGoOutShowHungry` (`src/units/tasks/KM_UnitTaskGoOutShowHungry.pas:29-58`): a house worker still invisible inside its house, hungry and `CheckCondition` false: thought eat 20 ticks, walks out of the door, 4 ticks, walks back to the door spot, goes in, waits 20+random(10) ticks (one KaMRandom draw), thought none. Purpose: the player sees who is starving (Changelog `:2443` fixed walking into the wall). Hungry units can no longer be dismissed/expelled (`Changelog.txt:116`, `:1589`; r15472).

**Death at 0 (O/I).**
1. Settled/civil/warrior all use the same base update: `if fCondition <= 0 then Kill(HAND_NONE, True, False)` (`KM_Units.pas:2607`). Check runs every tick (not paced); decay stops at 0 so it fires at tick of the last decrement.
2. `Kill`: ignored if already dying or invulnerable; `fKilledBy = HAND_NONE`; fires `OnUnitDied` immediately (`:1532-1566`): `Stats.UnitLost(type)` (not UnitKilled, since killer is none), removes any ware demand of the unit, AI warrior-died hook, script event `OnUnitDied(unit, killer=-1)` (`KM_Hand.pas:2074-2086`). If the unit is mid-exchange while walking, kill is delayed one tick (`fKillASAP`, `:1556-1562`).
3. `DoKill`: thought none, action and task disposed, task `TKMTaskDie` started (`:1569-1575`). Task Die (`src/units/tasks/KM_UnitTaskDie.pas:59-116`): phase 0 skipped when visible; inside a house: home set idle then empty and the unit walks out the door (one step) first; phase 1 plays the die animation (length = frame count of `uaDie` for the unit type and direction; ticks not in code, data) and the death sound, only if shown/not animal; phase 2 `CloseUnit`, unit removed, script event `OnUnitAfterDied`. Dying unit has no thought. Eating unit that dies frees the inn slot (`KM_UnitTaskGoEat.pas:74-83`).
4. **Left behind:** nothing (no corpse object, no ware drop). Carried ware and house work are lost (internal cleanup not traced; serf delivery demand is removed through the demand cleanup above, not verified further).
5. **Notification (O):** no message to the player for a single citizen's hunger or death (only groups, below); only the `thDeath` skull-thought for the last 2 min and `thEat` bubble.
6. **Statistics (O/I):** `UnitLost` count per unit type (`KM_Hand.pas:2076`); no distinct "starved" stat.

**Warriors (O).** Same decay, same hungry threshold, same death at 0 (shared base, `KM_Units.pas:2600-2608`). Warrior thought eat when `< 360` (`src/units/KM_UnitWarrior.pas:1100-1101`), death thought from the base. Group hunger message `TX_MSG_TROOP_HUNGRY`, location and UID of the group, when any living member is `< 360` and has no food requested; checked every 10 ticks, first message when the countdown reaches 0 (counter starts 0 so immediately), then 4*600 = 2400 ticks (4 min) between repeats; counter resets to 0 as soon as nobody is hungry (`src/units/KM_UnitGroup.pas:1975-2006`, `KM_Defaults.pas:390`, `UnitGroup.pas:253`, `:2267`); script can disable (`GroupDisableHungryMessage`, `KM_ScriptingActions.pas:5094`). Warrior feeding (delivery sets condition to max, `KM_UnitTaskDelivery.pas:517`) is another slice.

## 3. Thoughts

Enum: `thNone, thEat, thHome, thBuild, thStone, thWood, thDeath, thQuest, thDismiss` (`KM_Defaults.pas:710`). Thought is drawn whenever non-none (`KM_Units.pas:524`, `:893`, `:1038`, only on the visible-unit paint path; units inside houses are not painted, so no thought shows there **O**). Thought is a single value per unit, one at a time.

| Thought | Set by | Cleared by |
|---|---|---|
| thEat | base update: hungry and thought none/quest (`:2157`); GoEat phase 0 (`GoEat.pas:111`); GoEat phase 8 if still < 360 (`:184`); GoOutShowHungry phase 0 (`ShowHungry.pas:38`); warrior hungry (`UnitWarrior.pas:1101`) | base update when condition > 360 (`:2163`); GoEat phase 8 if not hungry; ShowHungry end (`:53`); task destruction (`KM_Units.pas:2749`) |
| thDeath | `condition <= 120` every tick (`:2160`) | cleared if condition > 360 (after eating, `:2163`); starts again after eating only if low; `SetThought` refuses all changes while thDeath except thDismiss (`:1694`); dying task clears (`:2170`) |
| thQuest | idle serf without home... serf: idle since last update, not hungry, 50% each update (`KaMRandom(2)`, `:935`); delivery phase 4 (`KM_UnitTaskDelivery.pas:398`) cleared at phase 5 (`:403`); settled unit with no home and not hungry: always (`KM_Units.pas:649`, "?") | serf update resets each update (`:927`); settled unit update resets each update (`:629`); eat overrides quest (`:2157`) |
| thHome | go-home task start and walk (`src/units/tasks/KM_UnitTaskGoHome.pas:28,52`); miner/worker walking home after work (`KM_UnitTaskMining.pas:334`); links: see `docs/research/kam-remake/economy-citizen-home.md` | go-home: when right inside (`GoHome.pas:57`); mining: at phase 9 on arrival (`Mining.pas:340`) |
| thBuild | builder tasks while working on a site (`KM_UnitTaskBuild.pas:157,232,314,377,458,517,569,703,790,860,922,986`) | the same tasks between phases (`:235,380,534,715,888,1005`); worker with no task (`KM_Units.pas:1053-1054`) |
| thStone | stonecutter/builder phase carrying/working with stone (`Build.pas:258`) | `:268` |
| thWood | builder phase with wood (`Build.pas:405,415`) | `:420` |
| thDismiss | unit has `TKMTaskDismiss` task every update (`KM_Units.pas:2166-2168`); also overrides thDeath | dismissed unit's task end / destruction |

**Priority per update (I)** (`:2155-2172`): eat (if none/quest) -> death (always wins on <= 120) -> clear eat/death if > 360 -> dismiss (task) -> die task clears. Reset per update: serfs and settled units set thought to none at each update start and re-derive it, to avoid flicker (r14787 change: "smoother thought changes", `Changelog.txt:361`). **O:** the eat bubble now shows even if no inn with food exists (same entry).

**Inside houses (O).** Not visible, so no bubble. Exception behaviour: GoOutShowHungry makes the worker leave the house so the bubble is visible. Home-bound workers that are visible only while walking show thHome/thEat on the way.

## Open

- `KaMRandomS2` exact distribution and rounding not read (function in `KM_CommonUtils` or `KM_Points`); the note assumes +-0.1 uniform.
- Die animation length per unit type (data, `gRes.Units[].UnitAnim[uaDie]`), so exact death ticks beyond phase structure unknown.
- Whether `FindHouse(htInn, I)` iteration order affects ties (strictly nearer wins, first found on equal distance).
- What happens to a carried ware / delivery in progress when a serf starves (cleanup in `TKMTaskDeliver.Destroy` not traced).
- Whether house worker in the middle of a work cycle can interrupt to eat (`TKMSettledUnit.UpdateState` runs the check only when `fTask = nil` path or hungry-with-home; full flow not traced).
- Sound/message on citizen death beyond `PlayCitizen(spDeath)` not checked.
