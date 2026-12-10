# Match end: victory, defeat, results, return (Remake r16397)

Slice P7-R(b). Behaviour reference: KaM Remake r16397, read in `D:\Projekty\kam_remake_ref` (checkout `c24539f`, read only).
All paths below are relative to that root. Tags: **Observable** (player sees it) or **Internal** (how Remake does it).
Changelog: the entries above `KaM Remake Beta r16397` (Changelog.txt:1-21) are the only post-r16397 changes; none of them
touches victory, defeat, results or return to lobby. Entries below r16397 that were checked are cited as history only.

## 1. Victory and defeat in a non-campaign match

**Goals decide, per hand.** Each hand has a goal list. Default goals are added by `TKMGoals.AddDefaultGoals`
(`src/ai/KM_AIGoals.pas:189-205`):
- one survival goal for the hand itself (`gltSurvive`, condition `gc`), and
- one victory goal per enemy hand (`gltVictory`, condition `gc`), enemies = `Alliances[I] = atEnemy` (`src/ai/KM_AI.pas:158-170`).

The condition `gc` is chosen by mission mode (`src/hands/KM_HandsCollection.pas:1142-1148`, Observable through the
game mode it selects):
- `mmBuilding` (not tactic): `gcBuildings`. The hand is alive while it owns at least one house of
  `GOAL_BUILDINGS_HOUSES` = Store, School, Barracks, Town Hall (`src/mission/KM_MapTypes.pas:52`,
  `src/ai/KM_AI.pas:201`).
- `mmFighting` (tactic map): `gcTroops`, alive while `Stats.GetArmyCount > 0` (`src/ai/KM_AI.pas:202`).

Other conditions exist for scripted goals only (`src/ai/KM_AI.pas:203-207`): `gcMilitaryAssets`, `gcSerfsAndSchools`,
`gcEconomyBuildings`.

**Defeat overrides victory.** `CheckGoals` (`src/ai/KM_AI.pas:180-269`):
- survival not satisfied → `Defeat` (`:261-262`);
- else, if there is at least one victory goal and every victory goal is satisfied → `Victory` (`:264-265`). A goal counts as
  satisfied when the enemy `AI.HasLost` or its condition holds (`:236-238`).
- A hand with no victory goal cannot win (`hasVictoryGoal`, `:225`, `:264`). Remake's comment at `:255-258` states the
  design: defeat overrides victory, so a player cannot win by waiting for their own troops to starve.

So in a default match a hand wins when every enemy (non-allied hand) has lost, and it loses when its own houses (or troops)
are gone. Allies are not in the victory list, so an allied side wins by team only when every enemy has lost; the check
is per hand, there is no team object (Observable outcome, Internal mechanism).

**Defaults are added only in some modes.** Singleplayer map with the PlayableAsSP flag and not special/coop:
`src/game/KM_Game.pas:723-727`. Multiplayer map (`ngkMap`) and not special/coop: `src/game/KM_Game.pas:973-976`
(`CanAddDefaultGoals` = not special and not coop, `src/mission/KM_Maps.pas:1370-1373`). Any other map relies on the
goals its script adds (`ADD_GOAL`, see [mission-goals.md](mission-goals.md)). If there are no goals at all, the hand
neither wins nor loses by default (Internal, inferred from `src/ai/KM_AI.pas:225-265`).

**Schedule (Internal).** `TKMHand.UpdateState` calls `fAI.UpdateState(aTick, gHands.DoCheckGoals)` every tick
(`src/hands/KM_Hand.pas:2123`). The AI updater runs `CheckGoals` only when `(aTick + owner) mod MAX_HANDS = 0`
(`src/ai/KM_AI.pas:559-560`, `MAX_HANDS = 27`, `src/common/KM_Defaults.pas:309`). So each hand is checked once every 27
ticks, staggered by player index. Checks wait until every hand has placed its first storehouse (`DoCheckGoals`,
`src/hands/KM_HandsCollection.pas:1151-1165`; per hand `src/hands/KM_Hand.pas:2232-2236`). A hand that already has a
result is not checked again (`src/ai/KM_AI.pas:554-555`, `:222`).

**Irreversible.** `Defeat` and `Victory` return at once if a result is already set (`src/ai/KM_AI.pas:127`, `:144`);
the result is reset only through the `aAllowResetGoals` path of `CheckGoals`, which is called with `True` only from `AddDefaultGoals` (`:176`, `:267-268`).

**Defeated player's assets (Observable).** `Defeat` only sets `wolLost` and reports upward (`src/ai/KM_AI.pas:123-136`).
The comment says: "Defeated player remains in place, but does no actions" (`:124`). The houses and units stay on the map
as they are. The AI does nothing after that (`:554-555` stops the AI update). The hand's remaining units and houses are
not removed.

**Disconnect counts as defeat (Observable).** When a joiner drops, `OtherPlayerDisconnected` queues
`gicGamePlayerDefeat` (`src/game/KM_Game.pas:1040-1042`, hooked at `:985`). Executing it disables the goals that point at
that hand (`UpdateGoalsForHand(…, False)`, `src/ai/KM_AIGoals.pas:159-166`) and calls `AI.Defeat(False)`
(`src/game/gip/KM_GameInputProcess.pas:1105-1108`). `False` suppresses the defeat message. The command is in the
`ALLOWED_BY_SPECTATORS` set too (`:166-167`), so a spectator can send it. The player's goals stop counting for the others,
so a disconnected enemy does not block their victory (Observable, from the code above).

**Hold on victory or defeat, singleplayer only (Observable).** In `gmSingle` and `gmCampaign`, the game pauses on the
result: `RequestHold(grWin)` (`src/game/KM_Game.pas:1218-1220`) or `RequestHold(grDefeat)` (`:1249-1251`). `Hold` pauses the
game and shows the play-more panel (`:1164-1179`). In multiplayer the game is not held: the result is set and the panel
shows, and the game goes on for the others (`:1211-1217`, `:1258-1263`).

## 2. What the player sees at victory and defeat

**Messages (Observable).** In MP, every client gets a system chat line: "player won"
(`TX_MULTIPLAYER_PLAYER_WON`, `src/game/KM_Game.pas:1196-1198`) or "player defeated"
(`TX_MULTIPLAYER_PLAYER_DEFEATED`, `:1255-1256`, `:1271-1272`). A spectator-only MP game (`gmMultiSpectate`) gets the
defeat line but no victory handling (`:1204-1205`, `:1268-1276`).

**Sounds (Observable).** Victory plays `sfxnVictory` for the local player's own hand, and defeat plays `sfxnDefeat`, both
with music fade. Both are skipped when videos are on (`src/game/KM_Game.pas:1207-1209`, `:1239-1243`). The
original videos are a separate setting and are not covered here.

**Panel (Observable).** The play-more panel shows the result text and two buttons (`src/gui/KM_InterfaceGamePlay.pas:2582-2630`):
- Win: "Won" (`TX_GAMEPLAY_WON`), "Continue playing" (`TX_GAMEPLAY_CONTINUE_PLAYING`), "Victory" as the quit button.
- Defeat: "Lost" (`TX_GAMEPLAY_LOST`), "Continue watching" (`TX_GAMEPLAY_DEFEAT_CONTINUEWATCHING`), "Defeat" as the quit button.
- In MP on defeat the build menu is closed and the menu buttons are disabled (`:2619-2623`).
- Clicking "continue" in SP calls `gGame.Hold(False, …)` and resumes (`:2646-2649`). Clicking quit calls
  `StopPlay(result)` (`:2641-2642`, MP `:2663-2667`).

**End screen.** After quit, `StopPlay` shows the results page (`src/gui/KM_InterfaceGamePlay.pas:1725-1731`, a
`PrepageStopGame` then `showStats := True`). The results page is covered in section 3.

**Autosave (Observable).** If the "autosave at game end" setting is on, a save named "<map> <date> #<day count>" is written
at win or defeat, not for replays (`src/KM_GameApp.pas:627-633`).

## 3. Results screens

Two pages, both created in `src/gui/KM_InterfaceGamePlay.pas:925-928`. The SP page can open the MP page with "more stats",
and the MP page can go back to the SP page (`src/gui/pages_game/KM_GUIGameResultsMP.pas:1998-2010`).

**SP results (`src/gui/pages_game/KM_GUIGameResultsSP.pas`, Observable).**
- Title: the map name with the difficulty, and "Mission time" (`:172`, `:200-210`).
- Ten counters (`:229-238`): units lost, citizens retired, units killed, houses lost, houses destroyed, houses built,
  citizens trained, weapons produced, warriors trained, mission time.
- Four graph buttons: Army, Citizens, Houses, Wares (`:442-487`).
- Buttons: "More stats" (`TX_RESULTS_MORE_STATS`), "Continue campaign" (campaigns only), "Restart" (not on win or
  continue), "Back" (`:494-509`, `:519-532`). Continue calls `fOnStopGame` with the campaign id (`:535-538`).

**MP results (`src/gui/pages_game/KM_GUIGameResultsMP.pas`, Observable).**
- Tabs: Statistics (bars), Army, Economy, Wares (`:1835-1844`). Economy and Wares are disabled for non-normal missions
  (`:1406-1407`).
- Players or Teams toggle; "Teams" is disabled in a free-for-all (`:1440`).
- Bars: columns for citizens (trained, dismissed, lost), soldiers (equipped, lost, defeated), buildings (constructed,
  lost, destroyed), wares produced, weapons produced (`:380-385`). A rosette marks the best value per row
  (`:871-873`, `STATS_SKIP_BEST`). Bars switch between two panels (`:429-435`, `:680-685`).
- Graphs: Citizens and Houses by Players or Teams (`:445-469`); Wares by quantity or GDP (`:581-582`); Army in four kinds:
  instantaneous, total equipped, defeated, lost (`:648-651`).
- Title line: map name, difficulty, and game time (`:1386-1397`).
- Buttons: "Back to MP" (`TX_RESULTS_BACK_MP`, `:1436`) or "Back to game" while the game continues (`:1409-1424`).

**Spectator stats (Observable, out of scope here).** Spectators and replays see all players' stats; players in a game
see only allies (`src/game/KM_Game.pas:1754`). The in-game F3 and spectator panels are covered by
[economy-g5-stats.md](economy-g5-stats.md).

## 4. After the match: lobby, rematch, menu

**Back from MP results (Observable).** `Back` in the MP page calls `StopGame(grWin|grDefeat)` and opens the multiplayer
menu (`src/KM_GameApp.pas:654-663`). The game object is freed (`:678`). No rematch button exists in the results page.

**Return to lobby without leaving (Observable, MP).** A dedicated command saves the game under the fixed name
`paused` (`RETURN_TO_LOBBY_SAVE`, `src/common/KM_Defaults.pas:407`). It freezes the game, waits for all clients to reach
the step, then frees the game and opens the lobby with that save selected (`src/KM_GameApp.pas:683-721`, command
`gicGameSaveReturnLobby` at `src/game/gip/KM_GameInputProcess.pas:108`). This is the only route back to the lobby with
the same setup. It is not in the results page; the UI trigger was not traced (see gaps).

**Singleplayer skirmish.** The results page "Restart" repeats the mission (`src/gui/pages_game/KM_GUIGameResultsSP.pas:505`,
shown on defeat or cancel, `:175`). "Back" returns to the singleplayer map list (`src/KM_GameApp.pas:657`).

**Seed on rematch (Unverified).** I did not trace whether a restart or a return-to-lobby load keeps the random seed. The
seed is saved with the game (`src/game/gip/KM_GameInputProcess.pas:170-173` names "seed + map config" as the reproduction
input), so a reload from the same save is reproducible. A new game from the lobby is a new start: this is an inference,
not checked.

**What survives (Observable).** After a lobby return, the lobby gets the saved game and its map selection (`src/KM_GameApp.pas:718`).
Whether player slots, colours, teams and options survive is set by the save; not traced in full (gap, see the lobby
note being written in parallel).

## 5. Player leaving mid-match and victory

Covered in section 1 (Disconnect). In short: a dropped player is defeated silently, their goals stop blocking the others,
and their assets stay on the map (`src/game/KM_Game.pas:985`, `OtherPlayerDisconnected`). Networking itself is phase 8.
The reconnect path (`gicGameLoadSave`, reconnecting state) was not traced.

## Gaps

- Not traced: how the in-game menu triggers return to lobby, and whether the save keeps the lobby's slot and option state.
- Not traced: the RNG seed on a SP restart (`RepeatClick` path) and on a return-to-lobby load.
- Not traced: the random map generator's goal setup.
- Whether the win/loss state (`fWonOrLost`) is saved and restored with the game was not checked here.

## Owner decisions (candidates)

1. Default defeat rule: Remake's building rule (Store, School, Barracks, Town Hall) or the troop rule (`mmFighting`).
   Remake's rule is the default under CLAUDE.md; the owner decides any change.
2. Keep the "continue watching" option after defeat, for both SP and MP.
3. Results scope for phase 7: SP counters only, or the MP tabs (Bars, Army, Economy, Wares) too.
4. Whether a MP rematch in phase 7 means only "return to lobby" (as Remake), or a new button in the results page.
