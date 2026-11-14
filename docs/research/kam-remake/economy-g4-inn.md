# Remake inn and going to eat (G4)

Behaviour reference r16397. Paths relative to `D:\Projekty\kam_remake_ref`. Time: 10 ticks = 1 s. Changelog entries above r16397 (`Changelog.txt:17-21`: terrain brushes, replays, animals) do not touch inn or eating; no finding is marked as changed. Tags: **O** Observable, **I** Internal.

## 1. Deciding to eat

| Rule | Tag | Source |
|---|---|---|
| Hungry = condition < 360 (6 min of 45 min max = 2700). Condition drops 1 per 10 ticks, so 27000 ticks = full to dead | O | `src/common/KM_Defaults.pas:369-372`, `KM_Units.pas:2050,2600` |
| Who eats: citizens, recruits (settled units), serfs, workers/builders. Warriors never use the inn (no inn reference in warrior code; `src/units` inn refs only in Units, GoEat, Delivery) | O | `KM_Units.pas:262,283,292,300,325` |
| Check runs once per tick in the unit's own UpdateState, but only after the base update returns "not busy": a unit with a running action or task is never interrupted. It leaves only between tasks (task finished or none) | O/I | `KM_Units.pas:623-632,929,1051,2652-2678` |
| Citizens (and recruits): hungry and CheckCondition finds an inn, then the current task is freed and replaced by GoEat. Inside the home the search starts from the tile below the door (Loc.Y+1) | I | `KM_Units.pas:421-431,631-633`, `KM_Hand.pas:1456` |
| Serf: CheckCondition every update when idle between tasks. After handing food to a warrior (delivery phase 7) a hungry serf tries the inn, otherwise walks back to its From house | O | `KM_Units.pas:929`, `KM_UnitTaskDelivery.pas:529-541` |
| Serf delivering into an inn while hungry and inn has food and space: starts GoEat at phase 3 (already inside), skips walking, and does not look for a follow-up delivery. A hungry serf never takes a follow-up delivery from a house | O | `KM_UnitTaskDelivery.pas:430-445`, `KM_Units.pas:446-457` |
| Inn choice (FindInn): over all own inns with food > 0 (bread+sausage+wine+fish in stock) AND at least one free slot AND reachable (walk path from Loc to the tile below the entrance), take the smallest squared straight-line distance to Loc. Not route length, not stock size | O/I | `KM_Hand.pas:1445-1476`, `KM_HouseInn.pas:112-131` |
| Food and space are checked at decision time only; food stock and slots can change during the walk | I | same |

**No inn found** (none built, no food, all slots full, unreachable):
- Serf and worker: nothing happens except the hunger thought; they continue normal idle behaviour. The check repeats every tick between tasks.
- Citizen outside its home: goes home as usual; no special task (`KM_Units.pas:654-659`).
- Citizen inside its home (invisible, no task) and hungry: GoOutShowHungry replaces the task (`KM_Units.pas:631-638`).

**GoOutShowHungry** (home must exist, else task ends at once), phases, one per finished action. Thought is eat during the task, none at the end:

| Phase | Action | Ticks |
|---|---|---|
| 0 | thought eat, stay in house | 20 |
| 1 | walk out of house door, house state Empty | door anim |
| 2 | stand outside | 4 |
| 3 | walk to tile below the door | 0 (already there) |
| 4 | walk back in | door anim |
| 5 | stay, house state Idle | 20 + rand(0..9) (1 RNG call) |

Repeats with no cooldown: next tick the unit is hungry, finds no inn, and starts again. So a hungry unit visibly pops out of its house, about every 5-6 s, until it is fed or dies (O). Source `KM_UnitTaskGoOutShowHungry.pas:29-58`.

## 2. In the inn

| Item | Value | Tag | Source |
|---|---|---|---|
| Eater slots | 6 (`INN_MAX_EATERS`); per slot: unit type, food kind, eat step | O/I | `KM_HouseInn.pas:11-20` |
| Slot pick | random start offset (1 RNG call `KaMRandom(6)`), first empty slot cyclically; slot gets food kind none until a ware is eaten. Slot decides drawing position only | I | `:63-91` |
| Drawing | slots 0-2 and 3-5 face different directions (dir by slot div 3), 3 x offsets -0.5/0/0.5; shown only once a food kind is set, animation starts at the tick of eating | O | `:142-176` |
| Condition thresholds | eat only while condition < 0.9 x 2700 = 2430 | O | `KM_Defaults.pas:370`, `KM_UnitTaskGoEat.pas:134` |
| Restore | bread 0.4 (1080 = 18 min), sausage 0.6 (1620 = 27 min), wine 0.3 (810 = 13.5 min), fish 0.5 (1350 = 22.5 min) of max; capped at 2700 | O | `KM_Defaults.pas:383-386`, `KM_Units.pas:2044-2047` |
| Order tried | bread, sausage, wine, fish (fixed, not by need) | O | `KM_UnitTaskGoEat.pas:131-178` |
| Foods per visit | max 2: each of bread and sausage once; wine and fish only while feed count < 2; every eaten food except fish counts. Bread then sausage = 2, so wine/fish are then skipped; bread then wine = 2; fish only if count < 2 | O | `:101,134-178` |
| Eating time | 116 ticks (29 x 4) locked stay with the eat animation per food | O | `:139` |
| Ware effect tick | At the START of the eat: ware leaves inn stock, WareConsumed stat, condition rises, slot shows the food, all on one tick; then 116 ticks of animation with no further change | O/I | `:135-142` |
| Condition during meal | no decay while the task is GoEat with a slot held (decay skipped) | O | `KM_Units.pas:2600-2604` |

**Tick sequence** (each phase runs the tick after the previous action finishes; task phase numbers):

| Phase | What | Notes |
|---|---|---|
| 0 | thought eat; home state Empty; if invisible inside a house walk out, else a 0-tick stay | |
| 1 | walk to tile below inn door | |
| 2 | go inside (door anim) | |
| 3 | 0-tick stay; take a random free slot (RNG); no slot: jump to phase 7 | see Open (skip quirk) |
| 4-7 | one food check per phase: eat (116 ticks) or 0-tick pass | up to 2 meals |
| 8 | thought: eat if condition < 360 else none; walk out; slot freed, place = none | |
| 9 | task done | |

Between meals there is no extra wait, only the 0-tick passes. Condition < 2430 is re-checked per food; a unit at 13% with bread (40%) then sausage (60%) reaches 100%, so 2 foods typically are all one visit gives.

## 3. Interruptions and edge cases

| Case | Behaviour | Tag | Source |
|---|---|---|---|
| Inn destroyed (walking or eating) | task ends at once; walk is abandoned (WalkShouldAbandon); destructor frees the slot; no refund of eaten food (already consumed) | I | `KM_UnitTaskGoEat.pas:68-83,105-106` |
| Inn runs out of food mid-visit | no failure: remaining food checks just fail, unit leaves; if still < 360 it leaves with the eat thought so the player sees it was not fed | O | `:179-190` |
| Inn full on arrival | see quirk below, unit leaves, thought eat if still hungry | O | `:123-129,183-186` |
| Unit killed or removed while eating | slot freed | I | `:74-78`, `KM_Units.pas:2231-2235` |
| Home destroyed while going to eat or eating | unit keeps its GoEat task and finishes eating (explicit exception) | O | `KM_Units.pas:610-621` |
| Home closed for worker ("disjoin") during GoEat | task is not cancelled; home pointer cleaned; house state set Empty if unit is inside | I | `KM_Units.pas:552-573` |
| Hungry unit and home closed or hungry unit expelled | changelog: hungry units cannot be expelled (dismissed) from homes; GUI blocks Dismiss while hungry | O | `Changelog.txt:116`, `KM_GUIGameUnit.pas:263` |
| Cancel | GoEat can be cancelled only while in the walking phase | I | `KM_UnitTaskGoEat.pas:92-96` |
| After eating | task done; unit falls through to normal logic: a citizen with a home goes home (TaskGoHome) then gets work; serf takes next job; worker next build job. No return-to-previous-task | O | `KM_Units.pas:640-668` |
| Messages | none: no message or sound to the player for eating or hunger; feedback only via thoughts (eat bubble) | O | none found in the three tasks |
| AI | AI counts a citizen in GoEat as busy | I | `src/ai/KM_AIMayor.pas:807` |

## Open

- Phase 3 full-inn quirk: on no slot the code sets phase to 7 and returns BEFORE the phase increment, so the next execution runs phase 7 (fish), not phase 8. If the inn has fish and the unit is hungry, it eats fish without a slot (stock taken, fed, no animation, decay not paused, `UpdateEater(-1)` ignored). Intended behaviour is "skip to leaving". Reimagined decision needed (`KM_UnitTaskGoEat.pas:123-130,168-178`).
- What happens to a unit inside a destroyed inn or home (pushed out, killed): not read (`UpdateVisibility`, house destroy code).
- Exact tick cost of 0-tick locked stays and door animations (walk in/out) not measured; the table assumes one tick per phase.
- Thought bubble rules during the walk (the settled UpdateState clears it each tick and UpdateThoughts re-sets it) belong to the thoughts slice.
- Whether a worker (house "worker" flag in a closed home) with GoEat is counted for house state is only partly read (`KM_Houses.pas:1456`).
- Citizen task loop: tasks like mining or long work are never interrupted by hunger; maximum hunger delay was not computed.
