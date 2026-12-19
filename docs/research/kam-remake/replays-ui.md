# Replays: widget lists (Remake r16397)

Stage 8.7 input, companion of [replays.md](replays.md). Reference `D:\Projekty\kam_remake_ref` (checkout `c24539f`, read only); paths relative to it. All rows **Observable** unless marked. `GI` = `src/gui/KM_InterfaceGamePlay.pas`. Positions are relative to the parent. Colours are Remake `$AABBGGRR` (little endian, so `$FF07FFFF` is yellow). Text ids are from `KM_TextIDs.inc`; English text from `data/text/text.eng.libx` (format `id:text`). Not read: default look of `TKMButton bsGame/bsMenu`, `TKMCheckBox`, `TKMRadioGroup`, `TKMDropList`, `TKMColumnBox`, `TKMForm`, `TKMBevel` (shared with the rest of the UI). No `Changelog.txt` entry after r16397 touches these widgets (only `:20`, replays without AI, cause not examined).

## 1. Replay bar (`GI:1163-1235`, class `Create_Replay`)

Visible only in replay UI mode (`GI:2493`). Panels are children of `Panel_Main`.

| Widget | Type, style | Pos, size | Details |
|---|---|---|---|
| Panel_ReplayBar | TKMPanel | 320,5; 400x25 | `REPLAYBAR_DEFAULT_WIDTH = 400` (`GI:403`); width shrunk to end 10 px left of the spectator drop box (`GI:965-970`) |
| ReplayBar_Replay | TKMReplayBar (see 2) | 0,0; 400x25 | AnchorsStretch; hint = TX_REPLAY_LOAD_AT_HINT 1247 "Load replay at %s" |
| Label_ReplayBar | TKMLabel fntGrey taCenter | w/2, h/2-7 | AnchorsCenter; text see 2 |
| Panel_ReplayFOW | TKMPanel | 320,37; 400x80 | holds viewpoint widgets |
| Button_ShowStatsSpec | TKMButton bsGame, rxGui 669 | 0,4; 22x22 | hint TX_GAME_MENU_SHOW_STATS_HINT 1172 |
| Checkbox_ReplayFOW | TKMCheckBox fntMetal | 27,7; 173x20 | TX_REPLAY_SHOW_FOG 771 "Show fog"; unchecked on start |
| Label_PlayersColorMode | TKMLabel fntMetal taLeft | 200,5; 200x20 | TX_PLAYERS_COLOR_MODE_CAPTION 1248 "Players colors:" |
| Radio_PlayersColorMode | TKMRadioGroup fntMetal | 200,25; 200x60 | anchors left+bottom; item 0 selected; items 1249 "Default", 1250 "Ally / Enemy", 1251 "Teams", each with a hint (1252-1254) |
| Dropbox_ReplayFOW | TKMDropList fntMetal bsGame | 0,30; 185x20 | DropCount 27 (`MAX_HANDS`); hint 362 "Toggle individual player perspective"; list separator 4 px `$C0606060`; hint back colour (87,72,37); lost-focus Esc and double-click handled (`GI:1199-1203`) |
| Panel_ReplayCtrl | TKMPanel | 320,37; 185x24 | same place as Panel_ReplayFOW; the two overlap (not examined which is visible when) |
| Button_ReplayRestart | TKMButton bsGame, rxGui 582 | 0,0; 24x24 | hint 357 "Restart replay"; click = load checkpoint 1 |
| Button_ReplayPause | rxGui 583 | 25,0; 24x24 | 358 "Pause replay"; starts enabled |
| Button_ReplayStep | rxGui 584 | 50,0; 24x24 | 359 "Step 1 tick forward"; starts disabled |
| Button_ReplayResume | rxGui 585 | 75,0; 24x24 | 360 "Resume paused replay"; starts disabled |
| Button_ReplayExit | rxGui 586 | 100,0; 24x24 | 361 "Quit replay"; click shows the end panel (3) |
| Button_ReplaySaveAt | rxGui 592 | 125,0; 24x24 | 1246 "Save replay state to be able to load while watching this replay"; makes a checkpoint at the current tick and adds a mark (`GI:2015-2019`) |
| Button_ShowStatsReplay | rxGui 669 | 161,0; 24x24 | hint 1172 |

Button enable rule: Pause enabled when not paused; Step and Resume when paused (`GI:1806-1815`). A commented-out fast-forward button idea is at `GI:1215-1216`; not present in r16397.

## 2. Replay bar drawing and seek widget

- **Observable.** Not a slider and not draggable: a bar with yellow checkpoint ticks; only a click on a tick seeks (`KM_ControlsProgressBar.pas:265-314`).
- **Observable.** Bar (`src/render/KM_RenderUI.pas:416-490`): bevel background; x of a tick `v` is `Round((W-2)*Max(0,v-1)/MaxValue)+2` px, capped at 65535. Before peacetime end: green `$FF00AA26` fill up to the position, plus a cyan (`icCyan`) 2 px line at the peacetime end. After it: green up to the peacetime end, blue `$FFBBAA00` from there to the position. Each checkpoint: 2 px yellow line (`icYellow`), vertical dash pattern `$CF3` (made for height 25); the one under the mouse: solid orange (`icOrange`). Last: dark semi-transparent shadow lines on the top and left edge (`0,0,0,0.5`).
- **Observable.** Hover: the nearest mark within 2% of the total length highlights, hint "Load replay at hh:mm:ss"; leaving the bar clears it (`ProgressBar.pas:265-346`, `MAX_DIST_PERCENT = 0.02`). Time format `hh:mm:ss` from ticks at 10 per second (`src/utils/KM_CommonUtils.pas:1213-1225`).
- **Observable.** Label on the bar (`GI:4249-4264`): at the log end `hh:mm:ss` of the last tick; otherwise `current time / last time`. The bar scale (MaxValue) is the last known tick = max of stored last tick, current tick, log end, last checkpoint (`KM_Game.pas:2989-2995`), so it never overflows when playing on after the end. Position is clamped to it. The bar is refreshed each `UpdateState`, also while paused (`GI:4266`).
- **Internal.** TKMReplayBar derives from TKMPercentBar (font fntMini, text colour white; caption unused). The marks list is sorted lazily on the first hover after an add.

## 3. End-of-log panel (Panel_PlayMore, `GI:1046-1067`, `:2582-2606`)

Shown by `Hold(True, grReplayEnd)`: the log end check (`KM_Game.pas:3209-3210`) or the Exit button. The game is paused behind it. **Observable.**

| Widget | Type | Pos, size | Details |
|---|---|---|---|
| Panel_PlayMore | TKMPanel | 0,0; full Panel_Main | AnchorsStretch, hidden at start |
| Bevel_PlayMore | TKMBevel | -1,-1; Main size +2 | darkens and blocks clicks |
| Panel_PlayMoreMsg | TKMPanel | centre, 200x200 | AnchorsCenter |
| Image_PlayMore | TKMImage | 100,40 centred | texture id 556 (atlas not stated at the call; rxGui assumed) |
| Label_PlayMore | TKMLabel fntOutline taCenter | 100,80 | text 334 "Replay has ended" |
| Button_PlayMore | TKMButton bsGame | 0,100; 200x30 | 335 "Continue Watching" |
| Button_PlayQuit | TKMButton bsGame | 0,140; 200x30 | 336 "Quit to Menu" |

- **Observable.** Continue: hides the panel, sets "skip end check" so the panel never returns in this session, unpauses, and the replay goes on past the log (`GI:2650-2653`). The flag survives seeking (`KM_Game.pas:2724-2747`). What the simulation does with no commands left was not examined.
- **Observable.** Quit to Menu, and also the in-game menu "Quit replay" (text 361, confirm 1052 "Are you sure you|want to quit|this replay?"): shows the results page with the header 281 "Replay ended" + " - " + map name, hides Restart and Continue-campaign, then its Back button (TX_MENU_BACK 232 "Back to Menu") returns to the Replays page (`GI:1755-1766`, `GUIGameResultsSP.pas:166-200`, `:519-532`, `KM_GameApp.pas:665`). MP replays use the MP results page instead (`GI:1741`; layout not read).
- **Observable.** Desync dialog: system message box, text 642 (see replays.md), buttons Yes / Yes to All / No (`KM_Game.pas:1150`).

## 4. Replays menu page (`src/gui/pages_menu/KM_GUIMenuReplays.pas:94-181`)

Constants `PAD = 30`, `BTN_LEFT = 180`; W = parent width. Page parent is the main menu panel.

| Widget | Type, style | Pos, size | Font, text, anchors |
|---|---|---|---|
| Panel_Replays | TKMPanel | 0,0; parent size | AnchorsStretch |
| title | TKMLabel taCenter | W/2,45 | fntOutline; 317 "List of savegames" |
| bevel | TKMBevel | 30,86; W-60 x 46 | |
| Radio_Replays_Type | TKMRadioGroup | 38,91; 250x40 | fntGrey; 590 "Singleplayer maps", 589 "Multiplayer maps"; item 0 |
| ColumnBox_Replays | TKMColumnBox bsMenu | 30,140; W-60 x 400 | row fntMetal; header fntOutline; header ids '', 318 "File name", 770 "Date", 1382 "Map name", 1383 "Time", 1384 "Version"; columns at x 0, 22, 440, 580, 805, 885; anchors L,T,B; hint on short text, hint back (87,72,37); search column 1; scroll column 2 |
| MinimapView_Replay | TKMMinimapView | 610,555; 191x191 | anchors L,B |
| Button_ReplaysPlay | TKMButton bsMenu | 180,560; 350x30 | 626 "View Replay" (1379 "Try to view replay" for a yellow row); anchors L,B |
| Button_Rename | bsMenu | 180,597; 350x30 | 833 "Rename Replay" |
| Button_Delete | bsMenu | 180,634; 350x30 | 804 "Delete Replay" |
| Button_ReplaysBack | bsMenu | 180,700; 350x30 | 232 "Back to Menu" |
| Form_Delete | TKMForm fbGray, 400x200 | centred: left (W-400)/2, top H/2-90 | title 834 "Delete this Replay" |
| - Label_DeleteConfirm | TKMLabel fntMetal taCenter, word wrap | 25,50; 350x75 | 801 "Deleting a replay also deletes the associated save. Are you sure you want to delete this save?" |
| - confirm / cancel | TKMButton bsMenu | 20,155 / 210,155; 170x30 | 323 "Delete" / 324 "Cancel" |
| Form_Rename | TKMForm fbGray, 400x200 | centred as above | title 832 "Rename this Replay" |
| - name label | TKMLabel fntMetal taLeft | 25,75; 60x20 | 835 "Name:" |
| - FilenameEdit_Rename | TKMFilenameEdit fntMetal | 105,72; 275x20 | |
| - confirm / cancel | TKMButton bsMenu | 20,155 / 210,155; 170x30 | 836 "Confirm" / 324 "Cancel" |

Row colours and column contents: see replays.md section 2. The 5 row-text ids above were taken from `KM_TextIDs.inc` comments (English); only ids 281, 334-336, 361-362, 771, 1052, 1246-1251, 1379 were checked in the `.libx`.
