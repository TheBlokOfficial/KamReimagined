# Mission script timing (R0b, EN)

Remake paths relative to `D:\Projekty\kam_remake_ref\src`. Changelog (top section, after r16397) has no entry on OnTick, OnMissionStart, OnUnitAttacked, GameTime or HouseAt (grep): nothing here is touched by a post-r16397 change. Tags: O = Observable, I = Internal.

## Q1. GameTime in the first OnTick, OnMissionStart relative to tick 1

| Fact | Tag | Source |
|---|---|---|
| `States.GameTime` returns `gGameParams.Tick` | I | scripting/KM_ScriptingStates.pas:1472-1475 |
| `Tick` starts at 0 on a new game | I | game/KM_GameParams.pas:128 |
| Per tick: `IncTick` (Tick+1) first, then `fScripting.UpdateState` (calls `ProcTick` = OnTick), then terrain, AI fields, `gHands.UpdateState` (units, houses), projectiles | I | game/KM_Game.pas:3081, 3101-3112; scripting/KM_Scripting.pas:2113-2115 |
| First OnTick therefore sees GameTime = 1, and OnTick of tick N runs before units/houses act in tick N | O | same |
| `OnMissionStart` runs once at game start with Tick = 0, before tick 1 (after the base save) | O | game/KM_Game.pas:796-797 |
| Loading a save at Tick = 0 repeats `OnMissionStart`; a later save does not | I | game/KM_Game.pas:2819-2821 |
| Savepoints are made before `IncTick` | I | game/KM_Game.pas:3076-3081 |

**Ours.** `World::tickCount()` returns `m_tick` (sim/include/kr/sim/world.hpp:232), initially 0, and `World::tick()` does `++m_tick` as its first statement (sim/src/world.cpp:945-946). After the first tick `tickCount() == 1`, same as Remake's GameTime. Other goal code already compares `m_tick` directly (sim/src/goal.cpp:112).

**Conclusion.** `if States.GameTime = N` is delivered in our tick N (not N-1, not N+1) if the script's OnTick is dispatched inside `tick()` after the increment. Sequence:

| Moment | Remake GameTime | Our tickCount() |
|---|---|---|
| after load, before first step: `OnMissionStart` | 0 | 0 |
| tick 1: increment, then OnTick | 1 | 1 |
| tick N: increment, OnTick, then hands/units | N | N |

Position inside the tick is an Internal ordering to pin in the design: Remake runs OnTick BEFORE terrain, hands, units and projectiles of the same tick, so actions a script issues in tick N (spawn, order) are seen by units in tick N. Ours must dispatch script events at the start of `tick()` (after `++m_tick`, near `regenerateHitPoints`, world.cpp:950), not with the commands at the end (world.cpp:959-961 comment: "commands last"), or an effect lands a tick later than in Remake (Observable, one tick, e.g. TSK02 attack at 4500).

## Q2. Where OnUnitAttacked is raised

Event path: `TKMHandAI.UnitAttackNotification(aUnit = victim, aAttacker)` ends with `gScriptEvents.ProcUnitAttacked` ("at the end since it could kill the unit") when `aNotifyScript` (default True) (ai/KM_AI.pas:397-464). Handler receives `[victim UID, attacker UID]` (scripting/KM_ScriptingEvents.pas:1072-1080).

| Call site | Attack kind | When | Notifies script | Source |
|---|---|---|---|---|
| `AimTargetUnit`, after `AddItem` | ranged (arrow, bolt, tower stone) at a unit | at the moment of firing, arrow still in the air, so BEFORE any damage; fires even if the shot misses | yes (victim's hand) | KM_Projectiles.pas:185-188; fire step: units/actions/KM_UnitActionFight.pas:258-263 |
| `ExecuteProcessMelee`, step 1 | melee hit on a unit | step 1 of the fight animation; damage comes at `MELEE_STRIKE_STEP = 5`, so 4 steps BEFORE damage | yes for the victim; attacker's own notification (only melee vs warrior) has `aNotifyScript = False` | KM_UnitActionFight.pas:278-286, 289-296, 50 |
| `AimTargetHouse` (arrow at a house) | ranged at a house | no `UnitAttackNotification`; house events are `OnHouseDamaged` | no OnUnitAttacked | KM_Projectiles.pas:194-209 (no call) |
| `TKMHouse.AddDamage` | any attack on a house | AFTER damage applied (`fDamage` updated first); `HouseAttackNotification` then `ProcHouseDamaged` | OnHouseDamaged, not OnUnitAttacked | houses/KM_Houses.pas:1296-1317; ai/KM_AI.pas:376 |
| `TKMUnit.HitPointsDecrease` | actual HP loss (melee strike, projectile landing) | AFTER `fHitPoints` is reduced, before the kill; raises OnUnitWounded, not OnUnitAttacked | OnUnitWounded | units/KM_Units.pas:1627-1637; ai/KM_AI.pas:380-393 |

Summary:
- **O** OnUnitAttacked = "an attack on a unit has started" (arrow released, melee swing begins). Never on houses, never tied to a landed hit. The "damage applied" event is OnUnitWounded.
- **O** Melee repeats the event every fight cycle (step 1 of each swing); ranged once per shot.
- **I** Not event-queued: the script runs synchronously inside the unit's update, within `gHands.UpdateState` of the same tick (after OnTick of that tick). Handler sees the victim at its pre-damage HP.
- Not verified: whether `UnitAttackNotification` is also called for the target of tower (`TKMHouseTower`) shots (they use the same `AimTargetUnit`, so yes by KM_Projectiles.pas:188; I did not read the tower caller).

## Q3. States.HouseAt in TSK/TPR scripts, start houses

TPR scripts: no `HouseAt` use (grep of `Campaigns\The Peasants Rebellion`, `*.script`).

| Script | Call | Where evaluated | Source |
|---|---|---|---|
| TSK02 | `GroupOrderAttackHouse(GroupAt(41,39), HouseAt(32,86))` and `GroupAt(53,38)` | `OnTick`, `if States.GameTime() = 4500` (7:30): evaluated at that tick, each time, no cache | `D:\Gry\KaM Remake Beta r16397\Campaigns\The Shattered Kingdom\TSK02\TSK02.script:193-203` |
| TSK08 | `HouseAddWaresTo(HouseAt(104,102), 1, 75 / 50 / ...)` | `OnMissionStart` (tick 0), inside `case MissionDifficulty`: only mdEasy2 / mdEasy1 / hard branches shown; in r16397 only mdNormal exists so these branches are dead | `TSK08\TSK08.script:163-205` (192, 198); dead branches per campaign-scripts-difficulty.md |
| TSK08 | `GroupOrderAttackHouse(iGroup[1], HouseAt(104,102))` and `iGroup[2]` | `OnTick`, `if States.GameTime = 4290` (7:09) | `TSK08\TSK08.script:214-224` |

`HouseAt(x,y)` = `gHands.HousesHitTest`: any non-destroyed house whose footprint (BuildArea mask relative to the position) covers the tile, over all hands, returns UID, else -1 (scripting/KM_ScriptingStates.pas:2590-2605; houses/KM_HouseCollection.pas:207-215; houses/KM_Houses.pas:1159-1163). **I** Returns -1 if destroyed by then; `GroupOrderAttackHouse` with -1 is then a no-op (not read; unverified).

Start houses in `.dat` (text, plain grep works; `SET_HOUSE id x y`, id 11 = Store, coordinates 0-based in file, house position = file (x+1,y+1) 1-based, entrance tile = position X-1 for Store, house-placement.md:184):

| Mission | Script tile | `.dat` line | Player | Verdict |
|---|---|---|---|---|
| TSK02 | (32,86) | `TSK02.dat:56  !SET_HOUSE 11 32 85` (after `SET_CURR_PLAYER 0`, line 5) | 0 (human) | start Store. File (32,85) = game position (33,86), entrance tile (32,86) = the script tile. |
| TSK08 | (104,102) | `TSK08.dat:51  !SET_HOUSE 11 104 101` (after `SET_CURR_PLAYER 0`, line 5) | 0 (human) | start Store. Game position (105,102), entrance (104,102) = script tile. |

Both `.dat` paths: `D:\Gry\KaM Remake Beta r16397\Campaigns\The Shattered Kingdom\TSK02\TSK02.dat` and `...\TSK08\TSK08.dat`. Footprint inclusion of the entrance tile: inferred (the Store's entrance is in its bottom row by construction); the BuildArea table was not read.

**O** Consequence: both are the player's Store. TSK02's attack at tick 4500 and TSK08's at tick 4290 target it only if it still stands at that tick. In our design the target is a fixed tile resolved at trigger time, not a start-time handle.
