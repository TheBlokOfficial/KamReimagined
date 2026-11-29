# Mission goals (ADD_GOAL, ADD_LOST_GOAL, victory and defeat)

Source: `D:\Projekty\kam_remake_ref` (c24539f), behaviour reference r16397. No `Changelog.txt` entry after r16397 touches goals (the
`r_____` section lists only terrain, replay and animal fixes, `Changelog.txt:17-21`), so nothing below is post-r16397. Tags: **O** = Observable,
**I** = Internal. Our parser: goal commands are NOT parsed today (`src/content` has no goal handling; the only "goal" hits are the unrelated
`houseGoalReached`).

## Q1. Commands, defaults, "defeated"

**Command syntax (O)** `!ADD_GOAL condition status message_id player` and `!ADD_LOST_GOAL condition status message_id player`
(`KM_MissionScript_Standard.pas:728-758`, comment `:728`). Applies to the current hand (`fLastHand`, set by `SET_CURRENT_PLAYER`); ignored if none.

| Param | Meaning | Remake handling |
|---|---|---|
| P0 condition | goal condition id, see below | out of range 0..8 = error; not in supported set = error "deprecated", goal dropped (`:731-735`, `:746-753`) |
| P1 status | 0 = condition must be true, 1 = must be false | **ignored** by the static script; derived from goal type (`:741`, `:756`; `Changelog.txt:1189`) |
| P2 message_id | text shown on completion | non-zero = error "deprecated, use .script", goal dropped for ADD_GOAL (`:737-738`); for LOST_GOAL only an error, goal still added (`:754-756`) |
| P3 player | the hand whose assets/troops are tested | must be an enabled hand, else the command is silently ignored (`:740`, `:749-750`) |

The 4-th value of the original time-goal form (`ADD_GOAL 2 0 500 600`, `KM_AIGoals.pas:37`) is therefore dead: time goals are not loaded (see below).

**Goal type (I)** `ADD_GOAL` makes `gltVictory` with status `gsFalse`; `ADD_LOST_GOAL` makes `gltSurvive` with status `gsTrue`
(`KM_AIGoals.pas:100-110`, `KM_MapTypes.pas:20-24,40`). Status `gsTrue=0`, `gsFalse=1` (inverted vs. intuition, `KM_MapTypes.pas:40`).
So: victory goal = "player P3's thing must be gone"; survive goal = "player P3's thing must still exist".

**Condition ids (O)** (`KM_MapTypes.pas:27-38`, tests `KM_AI.pas:196-210`; "has" = count > 0):

| Id | Name | Supported | "Thing exists" test |
|---|---|---|---|
| 0, 5 | unknown | no | n/a |
| 1 | build tutorial | no (always true) | n/a |
| 2 | time | no, always true (messages moved to script events, `KM_AI.pas:198-200`) | n/a |
| 3 | buildings | yes | any of Store, School, Barracks, TownHall (`KM_MapTypes.pas:52`) |
| 4 | troops | yes | army count > 0 (all warriors) |
| 6 | military assets | yes | army > 0 OR any of Barracks, CoalMine, WeaponWorkshop, ArmorWorkshop, Stables, IronMine, IronSmithy, WeaponSmithy, ArmorSmithy, TownHall, SiegeWorkshop |
| 7 | serfs and schools | yes | any School OR serf count > 0 |
| 8 | economy buildings | yes | any of Store, School, Inn |

(`GOALS_SUPPORTED` = 3,4,6,7,8, `KM_MapTypes.pas:55-56`.) Counts come from hand stats. Note id 6 lists "Tannery" in a comment (`KM_MapTypes.pas:34`)
but the code does not test it (`KM_AI.pas:203-206`). **I**

**Defaults when a mission has no goals (O/I)** Default goals are NOT added to a normal mission `.dat`. They are added only for a single-player game
of a map flagged playable-as-SP and not special/coop (`KM_Game.pas:723-727`; `CanAddDefaultGoals = not IsSpecial and not IsCoop`, `KM_Maps.pas:1370-1373`),
and for MP games (`:975-976`), plus by script `PlayerAddDefaultGoals`. Rule (`KM_AIGoals.pas:189-205`, `KM_HandsCollection.pas:1142-1147`):

- Mission mode building (not fighting): condition 3 (buildings); fighting: condition 4 (troops).
- One survive goal on own hand, one victory goal per enabled enemy hand (alliance = enemy, `KM_AI.pas:158-171`).

**No victory goal at all (O)** Player never wins by goals (victory only by script); `hasVictoryGoal` stays false (`KM_AI.pas:233-235,264`;
`Changelog.txt:1995`). Survive goals still work, so defeat is still possible.

**"Defeated" (O/I)** A hand is lost when any of its survive goals is unsatisfied (`KM_AI.pas:240,261-262`), or by script `PlayerDefeat`.
The state `wolLost` is permanent for AI/scripts (`KM_AI.pas:123-136`); for a human, goals are rechecked only if `aAllowResetGoals` (see Q2).

## Q2. Evaluation

**Frequency (I/O)** Each hand's AI update calls `CheckGoals` when `(tick + handIndex) mod 27 = 0` (`MAX_HANDS = 27`, `KM_Defaults.pas:309`;
`KM_AI.pas:559`). So every hand is checked once per 27 ticks (2.7 s at 10 ticks/s), staggered by hand index; hands that are already won/lost
skip it (`:554-555`). Humans and computers are checked identically, "to maintain multiplayer consistency" (`:557`).

**Gate (I)** Checking starts only after every non-disabled hand has chosen its start location (`KM_HandsCollection.pas:1151-1165`,
`KM_Hand.pas:2232-2236`); then it stays on.

**Evaluation (I)** (`KM_AI.pas:215-269`) For each goal of the hand in order:

- victory goal: satisfied if target hand `HasLost` OR condition holds (status false = inverted). All must hold (AND).
- survive goal: condition must hold; all must hold (AND).
- a goal with `Disabled` counts as satisfied (`:188-189`).

**Precedence (O)** Defeat beats victory: if survival is unsatisfied -> Defeat; else if has a victory goal and all satisfied -> Victory; else nothing
(`:255-269`, comment `:255-258`). Same-check ties go to defeat.

**Allies (O/I)** Goals are per hand and per target hand; allies are not considered. A victory goal names only the hands the mission author listed (defaults:
enemies only). An allied target is never in the default list, so allied hands do not need to be beaten. No team victory logic found in this path. (Not
verified for MP team rules.)

**Trigger moment and delay (O)** On victory: `PlayerVictory` plays the victory sound (music fade), requests Hold; `UpdateGame` runs `Hold` right after the
tick finishes (`KM_Game.pas:1189-1221,2899-2902`, `Hold` `:1164-1179`): game paused, win panel shown. **No delay** beyond the
check period (0..26 ticks after the condition became true). Defeat the same with the defeat sound and panel (`:1237-1252`). Only the local human hand
triggers the screen; AI victory/defeat is silent in SP (`KM_AI.pas:149-151`, `KM_Game.pas:1248`). Scripted text messages no longer delay victory since
time goals always read true (`KM_AI.pas:198-200`; `Changelog.txt:2067` is the older rule). In MP the panel offers "continue playing"/quit instead of a hard stop
(`KM_InterfaceGamePlay.pas:2609-2632`).

**Defeated hand afterwards (O)** "Defeated player remains in place, but does no actions" (`KM_AI.pas:123-124`): units and houses are NOT removed or
destroyed; AI stops updating (`:554-555`). A human who chooses to play on keeps playing; goals are no longer checked unless reset
(`KM_AI.pas:220-222`, `KM_HandsCollection.pas:226-228`, resets `WonOrLost` for a human who lost). Other hands treat a lost hand's victory goal as satisfied
(`:237`), which is how destroying "enough" ends a mission even if the lost hand still has assets.

## Q3. Where the player sees goals

- **In play (O)** No in-game objectives list or goal messages in the gameplay interface (no goal handling found in `KM_InterfaceGamePlay.pas`). Goal
  messages from the script are now script events (`KM_AI.pas:242-253`). Only the result panel (win/defeat, `ShowPlayMore`/`ShowMPPlayMore`) appears.
- **Before play (O)** Goals are shown as text/hints on the SP map page (`Changelog.txt:774`); see [menu-single-map.md](menu-single-map.md).
- **MP (O)** Chat line "player won/defeated" and players-panel marks (`KM_Game.pas:1196-1201,1255-1266`).

## For our implementation

- Needed new parse: 2 commands, 5 supported conditions; ignore P1/P2 as Remake does. **I**
- 27-tick staggered check and defeat-over-victory ordering are the observable timing/ordering rules. **O**
- Open: original-game behaviour for goal messages (P2) and for goal ids 2/1 is lost in Remake; only the Remake rule is documented here.
