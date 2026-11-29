# Remake: in-game menu, pause, in-match save and load

Sources (ref `D:\Projekty\kam_remake_ref`, relative): `src/gui/KM_InterfaceGamePlay.pas` (IG), `src/game/KM_Game.pas` (G), `src/KM_GameApp.pas` (GA), `src/gui/pages_common/KM_GUICommonGameOptions.pas` (GO), `src/gui/KM_InterfaceGame.pas` (TB_PAD=9, TB_WIDTH=180, `:94-95`), `KM_TextIDs.inc` (T). Tags: **O** Observable, **I** Internal. Coordinates are in the sidebar `Panel_Controls` (224 wide, anchored at y=368 and resized, `IG:1336`); sub-panels sit at x=TB_PAD (9), y=44, 180 x 332. English strings are the comments in `KM_TextIDs.inc`. Saving/loading naming rules already in `menu-load-save.md` section 3 are not repeated. **Changelog:** `Changelog.txt` carries no revision markers, so entries cannot be dated against r16397; one touching this area is flagged where it applies.

## 1. In-game menu: pages, layout, popups

Menu tab = 4th of 4 main buttons (42x36 at x=9+46*i, y=4, rxGui sprite 439+i, so Menu = 442; Back button sprite 443, `IG:1345-1352`). O. Opening any main button hides the other three and shows Back + a title label (54,4,138x36, Metal, word-wrapped, `IG:1354`). Menu title = "Options" (T 110, `TX_MENU_TAB_OPTIONS`). The same page object is reused; title swaps per sub-page. O.

**Main menu page** (`IG:1376-1413`, `Menu_Update` `IG:2216`). O:

| Element | y (x=0, w=180) | Text (id: English) | Notes |
|---|---|---|---|
| Load Game button (h30) | 20 | 111: Load Game | hidden in MP/spectate (replaced by "Return to lobby" vote) |
| Save Game button | 60 | 112: Save Game | |
| Settings button | 100 | 116: Settings | opens popup form, see below |
| Quit Mission button | 160 | 114: Quit Mission | opens quit page |
| "Game time:" label (Outline, centred) | 198 | 1035 | value label at y=218, Grey, `TimeToString(MissionTime)`, refreshed on page show |
| "Map:" label (Outline) | 240 | 1102 | map name label y=260, Grey, cut to `MAX_MAPNAME_LENGTH`; with mission difficulty a second line `( <difficulty> )` in the difficulty colour, track panel then shifted +15 |
| Music track panel | `PANEL_TRACK_TOP` | none | `<` (0,15,20x30) previous, `>` (160,15) next, track title Grey centred; word-wraps and buttons grow to 38 high when the title is long; disabled and shows "-" when music is off |

No Restart entry exists in single player (only replay has a restart button, `IG:1207`). No "Resume" button; leaving the menu = Back button or Esc. O. Save, Load, Settings and Quit are only reachable from this page.

**Settings** (`GO:43-59`, `IG:686-691`). O. Not a sidebar page: a 600x510 modal-style yellow form titled "Game Settings" (T 1531), closed by Esc (`HandleCloseKey`) or the options Back button. Content is the shared options panel (`guiOptGame`): resolution/fullscreen, graphics, video, sound (SFX, music, disable, shuffle), controls (scroll speed, key bindings), gameplay (autosave etc.), language. Detail belongs to the options-page note. Settings are written to disk when the form closes (`IG:612-614`). I.

**Quit page** (`IG:1465-1482`, `Menu_QuitMission` `IG:1756`). O. Not a popup but a sub-panel on the sidebar:

| Element | y | Text |
|---|---|---|
| Question label (Outline, centred, wrapped, h70) | 30 | 113: "Are you sure you\|want to quit\|this mission?" |
| Quit Mission (Yes) | 100 | 114: Quit Mission |
| "Return to map editor" (only when the game was started from the editor) | 140 | T `TX_MENU_RETURN_TO_MAPED` |
| Go Back (No) | 190 | 115: Go Back (returns to the menu page) |

Yes sets result `grCancel` in SP and calls `StopPlay` (`IG:1765`): the Defeat video is queued (if videos are enabled, `IG:1718`), then the **SP results page** is shown (statistics), not the main menu directly. After it, `StopGame(grCancel)` goes to the Single player menu page (`GA:656-657`), or the main menu for a campaign mission (`GA:658-660`). O. Auto-saves nothing; quitting loses unsaved progress with no further warning. O.

**Save page** layout/rules: see `menu-load-save.md` section 3 (list 0,4,180x220; edit 0,235; "Save already exists" 0,260; checkbox 0,280; Save 0,300). Added here: the page opens with focus in the edit field and the name preset to `fLastSaveName` or the game name (`IG:667-671`); the title "Save Game" replaces the menu title. O. **Overwrite confirmation is inline** (label + checkbox), never a popup; there is no confirmation popup for quit-after-save or for load. O.

**Load page** (`IG:1444-1461`). O. List 0,2,180x260 (Metal, auto-hide scrollbar, type-ahead search, truncated-name hover hint on brown 87,72,37); description label 0,265 (Grey, wrapped) = map title + time of the selected save; Load button 0,300 "Load" (344). Double click loads. Load is disabled for invalid saves. No delete, no minimap, no sort, no column headers, no recycle-bin handling in the match menu. No confirmation before replacing the running game.

**Navigation rules.** O. Esc (`kfCloseMenu`) closes in order: troop join menu, open message, settings form, chat, allies, message log, then `Back` if visible (`IG:3338-3360`). Back from Save/Load returns to the menu page; Back from the menu page (or Quit's Go Back, via the same handler) returns to the 4 tabs (`IG:647-653,695-699`). Opening any tab or the Menu/Settings/Quit deselects the selected unit/house (`IG:601-604`). I: leaving Save or Load terminates the background save scan (`IG:616-618`).

## 2. Pause

| Fact | Tag | Source |
|---|---|---|
| Opening the menu, Save, Load or Settings does **not** pause. The simulation keeps running behind the menu. | O | no `IsPaused` set in `SwitchPage` (`IG:587-701`) |
| Only the pause key (`kfPause`, shown as "P" in the overlay text; default binding lives in binary key data, not read) toggles pause in SP | O | `IG:3294-3323`; label `IG:1022` |
| Pause overlay: full-screen bevel (dims the view), `rxGui`? sprite 556 centred at (W/2, H/2-40) in the default atlas, text "PAUSE" (T 181, `TX_POPUP_PAUSE`, Antiqua, centred at y=H/2), under it "Press "P" to resume the game" (T 338, Grey, y=H/2+20). Sprite atlas of 556 not verified (`TKMImage.Create` default atlas). | O | `IG:1011-1028`, T:196,390 |
| Paused flag stops `UpdateState` ticks (`fIsPaused or ReadyToStop` exits before the tick) and AFK timer; the sidebar and minimap still render | O/I | `G:3241`, `G:3357` |
| Pause also releases held scroll keys and any troop-direction drag, so scrolling does not stick | O | `IG:2571-2572` |
| Mouse in SP while paused: world clicks, drags, selection and orders are ignored (`MouseDown/Move/Up` return early); sidebar controls under the overlay are blocked by the full-screen bevel | O | `IG:3635,3762,3904,4375` |
| Keys while paused: all blocked except music/sound volume, mute, track keys, chat, `kfCloseMenu`, replay next tick, plus in SP scroll (arrows) and zoom (in/out/reset). Unbound keys (`kfNone`) are blocked. Speed keys are blocked while paused | O | `IG:405-412,3094-3137,3225-3227` |
| Because world input is ignored and keys blocked, the player cannot give orders, build, or change speed while paused; the camera can still be moved with keys | O | as above |
| Speed keys `kfSpeedup1..4` (SP): x1 (toggles back to the normal speed), medium, fast, very fast from game settings; pressing the active speed toggles back to x1. Speed is stored separately from pause, so unpausing resumes at the previous speed | O | `IG:3442-3459`, `G:1945-1966` |
| Speed in SP is applied directly; in multiplayer it is a game command | I | `G:1930-1933` |
| Pause key typed in the save-name edit used to also pause the game; `Changelog.txt:316` lists this as a fix (date vs r16397 unknown) | O | Changelog.txt:316 |
| Replay: separate Pause/Resume/Step buttons (582/583), pause key mapped to them; not part of the SP in-game menu | O | `IG:3313-3316`, `IG:1207-1224` |
| `IsPaused` also set by return-to-lobby (MP) and the "play on?" popups; the win/defeat PlayMore popup pauses via `fIsPaused := True` | I | `G:1149-1178`, `GA:694` |
| No auto-pause on window focus loss was found in the files read | **Unverified** | not searched |

## 3. Save and load inside a match

**Differences from the main-menu Load page** (`menu-load-save.md` section 1). O:

| Aspect | Main menu Load | In-match Load |
|---|---|---|
| Where | Single player > Load (1000-wide layout) | sidebar page 180 x 332 |
| Columns | icon, name, date, map, time, version, sortable | names only (no headers, no sort) |
| Details | minimap + coloured rows (red for bad) | one description line: map title + time |
| Invalid saves | shown red, can be deleted | listed, Load disabled |
| Delete | button, confirmation popup, recycle bin | none |
| Selection memory | `MenuSPSaveFileName` | none; `fSave_Selected` reset to -1 each open (`IG:676`) |
| Pause | n/a | game keeps running while the page is open and while saves scan |

**Save.** O. `Menu_Save_Click` trims the name, ignores empty, stores it as `fLastSaveName` first (so it is inside the save), calls `gGame.Save(name, UTCNow)` and closes to the 4 tabs (`IG:491-506`). `fLastSaveName` is serialized in the interface state of the save (`IG:4138,4157`) and reset to `''` for a new game (`IG:828`), so after loading a save the Save edit shows the name last used. Overwrite: the live existence check runs on every edit change (`IG:442-447`): the checkbox/label appear, Save is disabled until ticked; ticking enables Save again (`IG:455-460`). Selecting a list row copies the name and re-runs the same check, so a row pick always asks for Overwrite. A name with leading/trailing space disables Save (`IG:449-450`). The save is taken at the current tick while the sim runs, no pause, no progress message. No "game saved" confirmation message was found in this path. I: the file write itself is done on a worker thread (see `menu-load-save.md`).

**Load.** O. `Menu_Load_Click` stops the scan and calls `gGameApp.NewGameSingleSave(name)` (`IG:526-531`, `GA:924-931`), with no confirmation popup:

1. `InstantiateGame` calls `StopGame(grSilent)`, which frees the current game with **no results screen and no page change** (`GA:558-562,674`), loads assets and creates a new game object.
2. `CreateFromSavegame` then `AfterLoad` build the world from the save; the game mode is single player (`GA:737-758`).
3. On any exception the game is stopped with `grError`, and the error page shows "parse error" text + exception (T `TX_MENU_PARSE_ERROR`); the player lands on the error page then the main menu (`GA:741-755,666-672`).
4. There is no dedicated loading screen page in this path; the UI blocks until loaded and the new game's interface appears directly. Whether the engine draws a "loading" frame is **not verified**. O (inferred).
5. The loaded game starts with the same pause state the save contained (the interface state is part of the save); a save made while paused is possible only through the menu while paused (but the pause overlay blocks the sidebar, so SP saves are made unpaused). **Unverified** what the pause flag does after load. I.

**Autosave** (details in `menu-load-save.md`): runs while playing with no UI; shares the `Saves/` folder and appears in both lists. O.

## Attention

- Default key bindings (P, Esc) are in binary key data and were not verified; text id 338 shows `"P"` literally.
- Sprite 556 atlas and the exact sidebar y of the Menu tab (y=4) are as read; the pause overlay text colours/fonts are in `IG:1019-1022`.
- Open for design: no Restart, no quit confirmation beyond the single question page, saves not paused, Remake bug 316 (P in the name field) is fixed in the changelog, so we should block game hotkeys while a text field has focus.
- Nothing in the match menu reads `menu-load-save.md` rules for sorting, delete or minimap; they would be new work if wanted.
