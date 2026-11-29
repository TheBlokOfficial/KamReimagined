# Mission end (single player) in KaM Remake

Reference: r16397 behaviour; copy `D:\Projekty\kam_remake_ref` (`c24539f`). The two unreleased `Changelog.txt` entries
(lines 19-21: terrain connectivity, replay without AI, animals) do not touch this area. No finding is tainted.
Tags: **Observable** = player sees it, **Internal** = mechanism. Paths relative to `src/`.

## 1. Gameplay screen at victory and defeat

| Item | Finding | Tag | Source |
|---|---|---|---|
| Trigger | Script/goal win -> `PlayerVictory`; SP human lost -> `PlayerDefeat`. Both call `RequestHold(grWin/grDefeat)` | Internal | `game/KM_Game.pas:1189-1221, 1237-1252` |
| Timing | Hold is applied at the end of the same `UpdateGame` pass (after `PlayNextTick`), so the popup appears the tick the result is decided | Internal | `KM_Game.pas:2896-2903` |
| Sound | Victory/defeat jingle (`sfxnVictory`/`sfxnDefeat`, fades music) only if the Videos option is off (video replaces it) | Observable | `KM_Game.pas:1207-1209, 1239-1243` |
| Pause | `Hold(True)` sets `fIsPaused := True`: the game stops while the popup is shown | Observable | `KM_Game.pas:1164-1179` |
| Popup layout | Full-screen `TKMBevel` (blocks all controls behind; panel created last), centred 200x200 panel: image sprite 556 (rxGui) at (100,40) centred; label `fntOutline` centred at y=80; button 1 at (0,100) 200x30 `bsGame`; button 2 at (0,140) 200x30 | Observable | `gui/KM_InterfaceGamePlay.pas:1046-1067` |
| Victory texts | label TX 328 "You've won!"; button 1 TX 329 "Continue playing"; button 2 TX 330 "Victory!" | Observable | `KM_InterfaceGamePlay.pas:2587-2591`, `KM_TextIDs.inc:380-382` |
| Defeat texts | label TX 331 "You've lost!"; button 1 TX 332 "Continue watching"; button 2 TX 333 "Defeat" | Observable | `KM_InterfaceGamePlay.pas:2592-2596`, `KM_TextIDs.inc:383-385` |
| Replay end | label TX 281 "Replay ended" (gameplay TX id in code: `TX_GAMEPLAY_REPLAY_ENDED`); button 2 TX 336 "Quit to Menu" | Observable | `KM_InterfaceGamePlay.pas:2597-2601` |
| Button 1 (continue) | `gGame.Hold(False, msg)`: unpauses, popup closes, `GameResult` stays grWin/grDefeat; game keeps running with full control (no UI lock in SP). Popup does not return by itself for that result | Observable | `KM_InterfaceGamePlay.pas:2646-2649`, `KM_Game.pas:1177-1178` |
| Button 2 (victory/defeat/quit) | `StopPlay(msg)`: shows the results screen (section 2) over the game, still in the gameplay scene | Observable | `KM_InterfaceGamePlay.pas:2639-2643` |
| Map Editor test | extra button "Return to Map Editor" (TX_MENU_RETURN_TO_MAPED) between; out of scope here | Observable | `KM_InterfaceGamePlay.pas:1060, 2475-2481` |
| Continue after defeat | SP defeat means the hand lost all houses/army per its AI/script state; player may keep "watching" (no check blocks it) | Observable | inference from the click path above; not verified in the win-check code |
| Who is "won" | SP: `PlayerVictory` for my hand only; MP uses a different popup (`Panel_MPPlayMore`, 400x200) with no pause | Internal | `KM_Game.pas:1211-1220`, `KM_InterfaceGamePlay.pas:1070-1086` |
| Quit from menu | Menu "Quit mission" calls `StopPlay(gGame.GameResult)`; GameResult defaults to grCancel if the game was never decided, so the results header reads "Mission canceled" (TX 280) | Observable | `KM_InterfaceGamePlay.pas:1756-1766`, `KM_Game.pas:381` |
| Mid-game stats | In-game menu "Statistics" button calls `StopPlay(grGameContinues)`: same results screen, no header, "Back to game" (TX 1171), game stays alive | Observable | `KM_InterfaceGamePlay.pas:704-707`, `KM_GUIGameResultsSP.pas:186-189` |

## 2. Results screen

**Where it lives (Internal).** It is not a main-menu page. `TKMGameResultsSP` is a panel inside the gameplay interface
(`Panel_Stats`) that covers the game; the game object is still alive underneath until a button is pressed
(`KM_InterfaceGamePlay.pas:925, 1739-1752`). MP-style results are used only for MP and replays of MP games
(`MP_RESULTS_IN_SP = False`, `common/KM_Defaults.pas:253`). `StopPlay` also plays a mission video "Victory"/"Defeat"
if videos are enabled (`:1713-1721`). Sizes below are in the 1024x768 UI space (`gui/pages_game/KM_GUIGameResultsSP.pas`).

**Layout (Observable).**
- Background: `rxGuiMain` image 7 stretched, covered by a black shape `$A0000000` (62.5% fade) (`:395-405`).
- Header label at y=70, width 900, `fntMetal`, centred: `<result> - <mission name> (<difficulty>)`. Results: TX 243
  "VICTORY!", 244 "DEFEAT!", 280 "Mission canceled", 281 "Replay ended", empty when game continues. Difficulty in
  brackets only if the mission has one (`:191-210`).
- Left panel (20,146, backplate image 18 `rxGuiMain` 385x399): 10 rows of `label | right-aligned number`, row step
  25 px, +15 px gap before rows 4, 7, 8, and +45 before the last (time) row (`:410-433`).
- Right panel (400,100, 630x420): four flat tab buttons 208x20 (Army sprite 53 at 40,0; Citizens 588 at 40,22; Houses
  587 at 252,0; Resources 360 at 252,22), chart 610 wide below at y=46 with a 150 px legend, and a "More
  statistics" button (sprite 663, 150x42, top right) that swaps to the MP-style detailed stats page (`:435-497`).
- Buttons 280x30 `bsMenu` at x=30: y=570 continue/to campaign map, y=620 restart, y=670 back (`:84-87, 499-509`).
- Opens on the Army tab (`GraphToggle(Button_ResultsArmy)`, `:356`).

**Numbers (Observable, source Internal).** All from the human hand's `Stats` (first human hand, else hand 0):

| Row | TX | Value | Source line |
|---|---|---|---|
| 1 | 245 Units lost | CitizensLost + WarriorsLost - CitizensRetired | `:229` |
| 2 | 1604 Citizens dismissed | CitizensRetired | `:230` |
| 3 | 246 Units defeated | CitizensKilled + WarriorsKilled | `:231` |
| 4 | 247 Buildings lost | HousesLost | `:232` |
| 5 | 248 Buildings destroyed | HousesDestroyed | `:233` |
| 6 | 249 Buildings constructed | HousesBuilt | `:234` |
| 7 | 250 Units trained | CitizensTrained | `:235` |
| 8 | 251 Weapons produced | WarfareProduced | `:236` |
| 9 | 252 Soldiers equipped | WarriorsTrained | `:237` |
| 10 | 253 Mission completed in / 1512 Mission time (when game continues) | `gGame.MissionTime` as time string | `:172, 238` |

**Charts (Observable/Internal).** Army = instantaneous army size over time; Citizens; Houses; Resources = per-ware
production lines (only wares with any non-zero value; ware title and GUI colour). Chart data are per-hand arrays
sampled in `Stats` (`CHARTS_SAMPLING_FOR_ECONOMY = 150` ticks = 15 s, `..._TACTICS = 30` = 3 s, `KM_Defaults.pas:404-405`).
X axis maximum = `Tick div 10` (seconds). Titles: TX 266-270, "No data" 271. Human lines coloured by flag colour; AI
hands of the same colour are summed into one line. Citizens/Houses/Resources tabs are disabled for non-normal
missions (tactic maps) (`:323-325`). **Spoiler rule:** AI lines are hidden unless the result is win, replay end, or the
game continues and my AI-state is "won"; so a defeat or cancel shows only the player's lines (`:166-171, 273-321`).

**Buttons by result (Observable)** (`:174-189, 513-546`):

| Button | grWin | grDefeat / grCancel | grReplayEnd | grGameContinues |
|---|---|---|---|---|
| Continue (TX 238 "Continue" on win, TX 1535 "To Campaign Map" otherwise) | campaign only | campaign only | hidden | hidden |
| Restart (TX 239) | hidden | shown | hidden | hidden |
| Back (TX 232 "Back to Menu"; TX 1171 "Back to game") | menu | menu | replays | hides panel, resumes |

Restart re-runs the same map with the same location, colour, difficulty, AI type (or the same save), campaign name
and map index (`gGameApp.NewGameRestartLast`, `:24-32, 144-157, 541-546`).

**Side effects at stop (Internal), `KM_GameApp.pas:577-637`** (run once, when the results panel opens, not when it
closes): stop long sounds; for win/defeat/cancel in a campaign: store script data, unlock the next mission on win,
save campaign progress (also on defeat). Win or defeat (not replays): `GameFinished` bumps the daily games counter
(`:1176-1183`) and, if the option is on, autosaves "`<map> <yyyy-mm-dd> #<n>`".

## 3. Return path and what is remembered

| Event | Destination (Observable) | Source |
|---|---|---|
| Back after win/defeat/cancel, single map (`gmSingle`) | page "Single player" (the hub: tutorials, campaigns, single map, load, back), not the map list | `KM_GameApp.pas:657`, `gui/pages_menu/KM_GUIMenuSinglePlayer.pas:57-63` |
| Back, campaign mission (no campaign id passed) | Main menu (`gpMainMenu`), win or lose | `KM_GameApp.pas:658-660`, `KM_GUIGameResultsSP.pas:519-532` |
| Continue / To Campaign Map | Campaign map page of that campaign (`gpCampaign` with campaign id; next map unlocked after a win) | `KM_GameApp.pas:661`, `KM_GUIGameResultsSP.pas:535-538` |
| Back, replay | Replays list page | `KM_GameApp.pas:665` |
| Restart | New game directly, no menu | `KM_GUIGameResultsSP.pas:541-546` |

**Remembered (Internal).** The game is freed (`FreeThenNil(gGame)`) after the page change (`:678`). The single-map
list page remembers the selected map per map type by CRC (`MenuSPScenarioMapCRC`, `MenuSPMissionMapCRC`,
`MenuSPTacticMapCRC`, `MenuSPSpecialMapCRC`) and the map type tab (`MenuMapSPType`) in `gGameSettings`, written when
a map is selected, not on mission end (`gui/pages_menu/KM_GUIMenuSingleMap.pas:145, 445-450, 571-576, 849`). So
reaching the list again via "Single player" -> "Single map" re-selects the last map. Nothing about win/lose is stored
for single maps; only campaign progress and campaign script data are saved at the end.

## Not verified

- Exact win/lose detection rules per hand (`fWonOrLost`, `KM_AI.pas:272`) and the in-game moment the popup is requested
  by script/goals: not read here.
- Popup stays closed after "Continue playing" for the same result: inferred from `Hold(False)` setting no new request.
