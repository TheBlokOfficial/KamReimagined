# Remake: Load game screen, save metadata, in-game save naming

Sources (ref copy `D:\Projekty\kam_remake_ref`, paths relative): `src/gui/pages_menu/KM_GUIMenuLoad.pas` (L), `src/res/KM_Saves.pas` (S), `src/game/KM_GameInfo.pas` (GI), `src/game/KM_Game.pas` (G), `src/gui/KM_InterfaceGamePlay.pas` (IG), `KM_TextIDs.inc` (T), `src/common/KM_Defaults.pas` (D). Tags: **O** = Observable, **I** = Internal. Text ids are LIBX ids; English strings are the comments in `KM_TextIDs.inc` (data/text `*.libx` are binary-ish, not read). Menu coordinates are in a 1000-wide menu layout (panel stretches to parent, `L:91`).

## 1. Load screen layout

Reached from Single player page, button "Load Saved Game" (T:252, id 233; `KM_GUIMenuSinglePlayer.pas:62`). Back returns to Single player page (`L:467`).

| Element | Pos / size (x,y,w,h) | Text id: English | Notes |
|---|---|---|---|
| Title label | centre x=500, y=50, font Outline, centred | 317: "List of savegames" (`L:94`) | O |
| Column box | 22,86,956,450, font Metal, menu style (`L:96`) | | O; anchored left/top/bottom |
| Load button | 200,555,350,30 (`L:110`) | 320: "Load" | O |
| Delete button | 200,595,350,30 (`L:114`) | 321: "Delete" | O |
| Back button | 200,700,350,30 (`L:118`) | 232: "Back to Menu" | O |
| Minimap | 630,555,191,191 (`L:122`) | none | O; hidden unless a loadable save is selected |
| Delete popup | gray form, width max(450, text+40), height 200, centred horizontally, top = panelH/2-90 (`L:127-130`) | title 321 "Delete"; body 322 "Are you sure you want to delete this save?"; Yes 323 "Delete"; No 324 "Cancel" | O; label at y=85 centred in Metal font; Yes button x=20,y=155, No right half, each (w-60)/2 x 30 (`L:132-143`) |

**Columns** (`L:98-101`, header font Outline, header x offsets 0,22,440,580,805,885): O

| # | Header (id: English) | Cell content | Sortable |
|---|---|---|---|
| 0 | none (22 px icon column) | icon from GUI atlas `rxGui` 657 (building mission) or 658 (fighting mission) (`L:352`) | yes, by mission mode |
| 1 | 318: "File name" | save folder name | yes |
| 2 | 770: "Date" | save time, local, format `ddddd t` = system short date + short time (`GI:312`) | yes |
| 3 | 1382: "Map name" | `Title` from header (see 2 for error text) | yes (natural/logical compare, `S:511`) |
| 4 | 1383: "Time" | game tick count as time, `TickCount/10 s` (10 ticks per second) (`CommonUtils:1222`) | yes, by ticks |
| 5 | 1384: "Version" | game revision string the save was made with | yes, by numeric revision |

**Row colour** (whole row, `L:341-351`, D:1078-1080): O. White = fully valid, light-light-red `$FF9DB4FB` = loadable only via "try" (version mismatch), light red `$FF7070FF` = invalid/unloadable. Colours are ARGB; check channel order before porting.

**Selection and interaction.**

| Behaviour | Tag | Source |
|---|---|---|
| Single click selects row; selecting hides an open delete popup | O | `L:208-229` |
| Double click on row = Load (only when Load button enabled) | O | `L:106,244` |
| Type-to-search on file-name column (`SearchColumn=1`), list scrolls to column 2 | O | `L:102-103` |
| Truncated cells show a hint tooltip with brown back colour (87,72,37) | O | `L:107-108` |
| Load button caption becomes "Try to load save" (1378) for version-mismatch saves; disabled for unusable ones or no selection | O | `L:164-187`, T:1587 |
| Delete button enabled whenever a row is selected (also for invalid saves) | O | `L:166` |
| Delete: popup; while shown list loses focus; Enter confirms Delete, Esc cancels popup (else Esc = Back) | O | `L:280-307,444-459` |
| After delete selection moves to the same index (clamped to last row); if list empty, no selection | O | `L:295-303` |
| Deleting sends the whole save folder to the OS recycle bin (`KMDeleteFolderToBin`) | O | `S:454` |
| Load on version-mismatch save: any exception shows the error page with "Error loading unsupported version %s save from %s" (1380) + exception text | O | `L:253-267`, T:1589 |
| Header info area: only minimap, no text details (map name, time are in the columns) | O | `L:122` |
| Minimap loads from the save (SP) when selected; failure silently hidden/logged | O | `L:190-205`; `S:259-294` |
| List fills incrementally while a background scan runs; selection restored by file name each refresh; list jumps to selected row after scan/sort/delete only if it is off-screen | O | `L:310-381` |
| Scan terminated on Back and on Load | I | `L:248,465` |

**Sorting.** Click on a column header toggles direction. The column to sort-method mapping is in `L:384-424`. The comments in the source say file name "A..Z" and date "Old..New" by default, but the compare function in `S:505-525` is written as "return True if items should be exchanged", and its Asc/Desc naming is inverted for some keys (FileName/Time vs Date), so the real direction per click is **not verified**. Check in game or define our own: recommend name A..Z, date newest first. Sort state (column + direction) of the list control persists while the app runs and is reapplied on every `Show` (`L:485-486`) (O, not saved to disk as far as read). Initial sort: collection constructor default is `smByFileNameDesc` (`S:352`) but `Show` calls `Load_Sort` immediately with the control's initial `SortIndex`, which was not traced. **Unverified.**

**Remembered** (O): the last selected / last saved file name for the single-player list, `MenuSPSaveFileName` in game settings (`L:273-277,480`; `S:2392` set on every SP save, including autosaves). On open, that row is re-selected and scrolled into view.

## 2. Save metadata and discovery

**Discovery** (S:747-785, D:420-435, 550-551): O unless noted.

| Item | Fact |
|---|---|
| Folder | `<exe dir>/Saves/` for single player, `SavesMP/` for multiplayer (the menu Load screen uses single player only, `L:483` passes `False`) |
| Layout | one **sub-folder per save**; folder name = save name = shown file name |
| Files per save | `<name>/<name>.sav` (main: header + body), `.rpl` (replay commands), `.bas` (base save for replay start); MP also `.sloc` (local minimap data) |
| Listed when | folder contains **all three** `.sav`, `.rpl`, `.bas`; otherwise skipped silently |
| Scan | background thread, one entry added at a time, list re-sorted after each add; unreadable entry skipped and logged only |
| Names | the folder name is the displayed name; no separate display name |
| Reserved names | `autosave`, `autosave01..NN`, `autosave_after_pt_end`, `basesave`, crash and lobby-return saves live in the same folder (see 3) |

Our saves are single versioned binary; the replay and base files are Remake-specific (I), and the "all three files must exist" rule would not carry over (I).

**Header fields** (read before the body, `S:190-205`, GI:183-221; I for layout, O for what the list uses):

| Field | Used by list | Notes |
|---|---|---|
| Format marker `KaM_GameInfo` | validity | wrong marker = "unsupported format" (627, "Unsupported format %s") |
| Game revision (string) | Version column, version check | mismatch with the running build = unsupported version |
| Data defines CRC | validity | mismatch = "Unsupported modifications" (629) |
| Title (map/game name) | Map name column | for broken saves replaced by the error string (`S:213-215`) |
| TickCount | Time column | |
| SaveTimestamp (UTC, stored; shown in local time) | Date column | |
| MissionMode (building/fighting) | row icon | |
| Difficulty, map size X/Y, per-hand flags (enabled, human/AI, nickname, colour, team), player count, map text info | not on the SP list | used by MP lobby; "valid" requires `PlayerCount > 0` |
| Minimap | preview image | stored after the header block in the main file (SP) |

**Invalid / old-version saves** (S:176-219,312-334; L:164-187; O):

| State | Detection | List row | Load button |
|---|---|---|---|
| OK | revision equals current and DAT CRC equal | white row, real title | "Load" |
| Different revision | `gipetUnsupportedVersion` | light-red-ish row, Map name cell = "Unsupported version %s" (628) | enabled as "Try to load save" only when debug option `DBG_ALLOW_LOAD_UNSUP_VERSION_SAVE` is on; otherwise treated as invalid (`S:314-315`) |
| Different DAT CRC (mods) | after parse | red row, "Unsupported modifications" | disabled |
| Wrong format / unreadable | parse error | red row, "Unsupported format %s" | disabled |
| Missing main file | at scan | "Save file does not exist" (1599) | disabled |

So by default in release builds, an old-version save is shown in the list in red with the error text, can be selected and deleted, but not loaded. Text id 1385 warns "Loading unsupported version could cause game not being properly loaded or even cause game crash" (T:1591); its use site was not traced.

## 3. In-game save naming, overwrite, autosave

**Save panel** (IG:1418-1440, 655-672; O). Menu title "Save Game" (112), "Load Game" (111) on the Load panel.

| Element | Pos / size (in the 332 px high toolbar panel) | Text |
|---|---|---|
| List of existing saves (names only) | 0,4,w,220 | with type-ahead search |
| File name edit | 0,235,w,20 | max length 50 (`KM_ControlsEdit.pas:705`) |
| "Save already exists" label | 0,260 | 341 "Save already exists" |
| Overwrite checkbox | 0,280,w,20 | 342 "Overwrite" |
| Save button | 0,300,w,30 | 343 "Save" |

| Rule | Detail | Source |
|---|---|---|
| Default name | last name used in this game session (stored in the save itself, so persists through save/load), else the game/map name | IG:667-670, 4138 |
| Allowed characters | everything except control chars 0-31, `< > | " \ / : * ?` and char 176 | `KM_ControlsUtils.pas:31,38` |
| Valid name | trimmed non-empty, does not end in `.`, not a Windows reserved name (CON, PRN, AUX, NUL, COM1-9, LPT1-9), no leading or trailing space | `KM_ControlsEdit.pas:714-732`; IG:449-450 |
| Overwrite | if a save of that name exists (checked live on each edit change) label and checkbox appear and Save stays disabled until the checkbox is ticked; no modal dialog | IG:436-460 |
| Selecting a list row | copies the name into the edit and shows the overwrite prompt | IG:416-433 |
| After Save | closes the save panel; name trimmed; written under `Saves/<name>/` (old save of the same name replaced; Changelog notes an overwritten "paused" save is not sent to the recycle bin) | IG:491-506; Changelog.txt:350 |
| In-game Load panel | list of names, selected save's "Map name + time" as a description line below (font Grey, word-wrapped), Load enabled only for valid saves; double click loads; no delete, no minimap | IG:1444-1461, 509-532 |
| Quicksave | none found in the files read (no F5/F9 handling in `KM_InterfaceGamePlay.pas`); hotkeys not searched elsewhere | **Unverified** |

**Autosave** (O; D:322-330; G:1369-1412, 2934-2953, 3057-3061; `KM_GameSettings.pas:441-446,770-778`; `KM_GameApp.pas:627-633`):

| Item | Value |
|---|---|
| On/off | option "Autosave" (123), default on |
| Interval | every N ticks, default 600 (= 1 minute at 10 ticks/s), range 300 (30 s) to 6000 (10 min); also one at tick 0 |
| Count kept | default 5, range 1-50 (2-digit suffix) |
| Naming | written as `autosave`, then rotated: oldest `autosaveNN` deleted, `autosave(k)` -> `autosave(k+1)`, new one becomes `autosave01`; so `autosave01` is the newest |
| Rotation timing | file moves done on a worker thread right after the save |
| Peacetime end | separate save `autosave_after_pt_end` (multiplayer feature) |
| End of game | option "Autosave at game end" (1221), default off; on win/defeat (not replay) saves as `<game name> <yyyy-mm-dd> #<day game count>` |
| Settings | stored in game settings XML: Enabled, OnGameEnd, Frequency, Count |
| Remember | autosaves also set `MenuSPSaveFileName`, so the Load screen selects the latest autosave or manual save on next open; the autosave flag excludes them from "saved by player" (`G:2385-2388`) |

## Attention

- Sort direction per click and the initial sort were not resolved from source (inverted Asc/Desc naming); decide our own default.
- Quicksave not found in the files read.
- Remake keeps three files per save and scans folders; this is Internal and our single versioned file replaces it.
