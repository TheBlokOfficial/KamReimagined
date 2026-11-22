# KaM Remake menu shell (r16397 behaviour, ref checkout c24539f)

Paths relative to `D:\Projekty\kam_remake_ref\src` unless noted. O = Observable, I = Internal. Coordinates are in the 1024x768 design space of `Panel_Menu`.

## 1. Page inventory and navigation

Page enum (I): `gui/KM_InterfaceTypes.pas:11-26`. All pages are children of one `Panel_Menu`; `PageChange` hides every child panel, then shows the target (I, `gui/KM_InterfaceMainMenu.pas:259-341`). Esc is handled per page by `OnEscKeyDown` (`gui/KM_InterfaceDefaults.pas:682-690`); the main page has no handler, so **Esc does nothing there** (O, `KM_GUIMenuMain.pas` has no OnEscKeyDown).

| Page | Phase 4 | Reached from | Leaves to | Esc | Cite |
|---|---|---|---|---|---|
| gpMainMenu | yes | startup; Back/Esc of most pages; Error Back; campaign loss (see 3) | SP, MP, MapEd, Replays, Options, Credits, Quit | none | `KM_GameApp.pas:248-254`, `KM_GUIMenuMain.pas:75-110` |
| gpSinglePlayer | yes | Main; Back of SingleMap/Load/Campaigns; after SP game ends | Town Tutorial and Battle Tutorial start a game directly; Campaigns; Single Map; Load; Back to Main | to Main | `KM_GUIMenuSinglePlayer.pas:47,74-99` |
| gpSingleMap | yes | SP | game start (Start button); Back to SP | to SP | `KM_GUIMenuSingleMap.pas:121,792,872` |
| gpLoad | yes | SP | game start (Load); Back to SP; load exception shows gpError | back (EscKeyDown, line 84) to SP | `KM_GUIMenuLoad.pas:84,237,265,467` |
| gpOptions | yes | Main | Back to Main | to Main (EscKeyDown) | `KM_GUIMenuOptions.pas:51,79` |
| Quit (button, not a page) | yes | Main | `gMain.Stop` closes the app, no confirmation | - | `KM_GUIMenuMain.pas:108-109` |
| gpLoading | yes | shown by game instantiation and locale switch | replaced by the game or an error | no handler | `KM_GameApp.pas:331,533` |
| gpError | yes | failed load or parse, game error | Back to Main | to Main | `KM_GUIMenuError.pas:36,50-53` |
| gpCredits | later (skim) | Main | Back to Main | to Main | `KM_GUIMenuCredits.pas:88,138` |
| gpCampSelect, gpCampaign | later | SP / campaign win | | | `KM_GUIMenuSinglePlayer.pas:91-92` |
| gpMultiplayer, gpLobby | later | Main | Back to Main | | `KM_GUIMenuMain.pas:80-94` |
| gpMapEditor | later | Main | Back to Main | | `KM_GUIMenuMain.pas:96-97` |
| gpReplays | later | Main | Back to Main | | `KM_GUIMenuMain.pas:99-100` |

Notes:
- Tutorials (O): the two top SP buttons start `Tutorials\Town Tutorial\Town Tutorial.dat` and `Tutorials\Battle Tutorial\Battle Tutorial.dat` as single maps, with the button text as the game name (`KM_GUIMenuSinglePlayer.pas:84-89`). They are mission files, not menu pages.
- Multiplayer button first checks the instance mutex and DAT consistency, and shows gpError with TX_MULTIPLE_INSTANCES or TX_ERROR_MODS on failure (O, `KM_GUIMenuMain.pas:80-94`). Later scope.
- No intermediate splash or intro page in the menu code. Startup shows gpMainMenu directly (O, `KM_GameApp.pas:253`).

## 2. Layout

**Shell** (`gui/KM_InterfaceMainMenu.pas`):

| Element | Value | Tag | Line |
|---|---|---|---|
| Menu panel | fixed 1024x768, centered in the window, anchors center | O | 118-119 |
| Background | `rxGuiMain` sprite **17**, tiled, resized to the **whole window** (Left/Top = minus the panel offset) | O | 122-123, 239-242 |
| Frame/vignette | `rxGuiMain` sprite **18**, at (-18,-18), size 1071x822, anchored center, drawn on every page | O | 124 |
| Version label | on `Panel_Main` (window root), at (8,8) top-left of the window, font `fntAntiqua`, left aligned | O | 156 |
| Version text | only on gpMainMenu, `'KaM Remake - ' + GAME_VERSION + ' / ' + RenderVersion`; empty on all other pages. Window status bar also gets `KMR <version>` | O | 264-278 |

**Resize** (O/I, lines 233-250): `Panel_Menu` keeps 1024 width, height = min(window height, 768), vertically centered; pages are NOT scaled. Background fills the whole window. Page panels use `AnchorsCenter` ("without anchors this page is centered on resize"), so content stays at design size, centered. Loading and Error panels stretch with the window and centre their labels. `GameApp.Resize` also resizes the hidden menu during play so it is correct on return (`KM_GameApp.pas:382-384`). Minimum window design size is 1024x768 (`common/KM_Defaults.pas:25-26`).

**Main page** (`gui/pages_menu/KM_GUIMenuMain.pas:46-71`, O). Panel (0,0,1024,768), anchors center.

| Element | x,y | size | Detail |
|---|---|---|---|
| Logo image | 300,120 | 423x164 | `rxGuiMain` #4 |
| Label "Remake" | 512,300 | centered | literal English string, `fntMetal`, not localized |
| Left decoration | 50,220 | 283x378 (218x291 x1.3) | `rxGuiMain` #5, stretched |
| Right decoration | 705,220 | 269x383 (207x295 x1.3) | `rxGuiMain` #6, stretched |
| Button panel | 337,340 | 350x400 | contains buttons |
| Buttons | x=0 | 350x30, style `bsMenu` | y = 0, 40, 80, 120, 160, 200, 290 |

Buttons top to bottom (the 40 px pitch holds; the gap before Exit is 90 px, so Exit is at y=290):

| y | Button | TX id | English |
|---|---|---|---|
| 0 | Single Player | 284 | Single Player |
| 40 | Multiplayer | 234 | Multiplayer |
| 80 | Map Editor | 285 | Map Editor |
| 120 | Replays | 625 | Replay Viewer |
| 160 | Options | 235 | Options |
| 200 | Credits | 236 | Credits |
| 290 | Quit | 237 | Exit Game |

**Single Player page** (`KM_GUIMenuSinglePlayer.pas:49-71`, O). Same logo, "Remake" label, decorations and button panel (337,340,350x400) as Main. Buttons 350x30 `bsMenu`:

| y | Button | TX id | English |
|---|---|---|---|
| 0 | Town Tutorial | 282 | Town Tutorial |
| 40 | Battle Tutorial | 283 | Battle Tutorial |
| 100 | Campaigns | 227 | Campaigns |
| 160 | Play Single Map | 230 | Play Single Map |
| 200 | Load Saved Game | 233 | Load Saved Game |
| 290 | Back | 232 | Back to Menu |

English strings are from `D:\Gry\KaM Remake Beta r16397\data\text\text.eng.libx` (ids 227-237, 282-285, 314-315, 625, 631-636) and agree with the comments in `D:\Projekty\kam_remake_ref\KM_TextIDs.inc`.

**Loading page** (`KM_GUIMenuLoading.pas:36-42`, O). Panel stretches to the window. Title label TX 314 "Loading... Please wait", `fntOutline`, centered at (W/2, H/2-20). Below it, at (W/2, H/2+10), a `fntGrey` label starting as "..." and replaced on show by the argument text. There is **no background image of its own** (the shared tiled background shows). No progress bar and no buttons.

**Error page** (`KM_GUIMenuError.pas:38-46`, O). Panel stretches to the window. Title TX 315 "An Error Has Occurred!", `fntAntiqua`, centered at (W/2, H/2-20). Message label `fntGrey`, word-wrapped, x=8, width W-16, y = H/2+10, height 200. Back button (TX 232) at (100,630) 224x30 `bsMenu`, anchors center. `|` in a message is a line break (e.g. `'||' + exception` in load errors, `KM_GameApp.pas:748`).

**Sprites and fonts** (O): all menu sprites are in `rxGuiMain` (GUIMain.rxx): 4 logo, 5/6 decorations, 17 tiled background, 18 frame; `bsMenu` button background is GUIMain #9 (see `docs/research/kam-remake/gui-widgets.md:20`). Fonts: `fntMetal` ("Remake" tag), `fntAntiqua` (version, error title), `fntOutline` (loading title), `fntGrey` (messages). Button label font comes from the `bsMenu` style (not read here). I could not tell what sprites 4/5/6/17/18 look like (binary); verify with the asset pipeline.

**Music** (O): the menu plays track index 0 of the sorted-scan `Music\` folder (a file scan, no fixed filename) when music is enabled and `-nomusic` is absent. It starts as soon as loading finishes and fades in; shuffle is configured afterwards (`KM_GameApp.pas:232-236`, `media/KM_Music.pas:345-359`). If the folder is empty nothing plays. Which file is track 0 depends on the install's `Music` folder; not checked.

## 3. Mission start and end

**Start** (O unless noted). Clicking Start (Single Map), Load, or a tutorial button calls `NewGameSingleMap` or `NewGameSingleSave` (`KM_GameApp.pas:913-931`):
1. `InstantiateGame` calls `StopGame(grSilent)` (no page change), then `LoadGameAssets` (`KM_GameApp.pas:558-563`).
2. `LoadGameAssets` shows **gpLoading** with empty text and renders immediately (`:530-534`).
3. It appends three status lines, rendering after each: "definitions" (TX 636), "initializing" (TX 631), "script" (TX 632); each is appended with a trailing `|` (line break) (`:536-542`, `KM_GUIMenuLoading.pas:45-48`). If resources are already loaded the lines still show (steps happen regardless; speed unknown).
4. The game object is created from the script or save; the game's own interface replaces the menu (the menu keeps existing, hidden: `GetActiveInterface`, `:1137-1143`). No separate map-name text is shown on the loading page. The map name is only passed as game name.
5. On a parse or load exception: `StopGame(grError, text)` shows **gpError** with `Format(TX_MENU_PARSE_ERROR, [path]) + '||' + ExceptionClass: message` (`:748-753`, `:791-796`). Esc/Back returns to Main.

**End** (O). `StopGame(result)` switches the menu page and then frees the game (`KM_GameApp.pas:647-680`):

| Cause | Mode | Page shown |
|---|---|---|
| win, defeat, cancel (quit by the player) | single | **gpSinglePlayer** |
| win/defeat/cancel | campaign | gpMainMenu if no text, else gpCampaign with campaign id |
| win/defeat/cancel | multiplayer | gpMultiplayer |
| replay end | | gpReplays |
| error or disconnect | | gpError with text |
| silent (loading another save from gameplay) | | no change |
| map editor end | | gpMapEditor |

So after a single-player game the player lands on the **Single Player** page, not on the map list or Main. Before returning, a win or defeat in a non-replay game increments the daily game counter and, if `AutosaveAtGameEnd` is set, autosaves as `<name> <yyyy-mm-dd> #<n>` (I/O, `:627-633`). The results screen is drawn by the game interface before this (not in scope).

Menu music: nothing in the end path restarts the menu track (I, not verified for gameplay music handling, which lives in the game UI code outside this slice).

## Surprises

- "Remake" under the logo is a hard-coded English string, not a LIBX text. For KaM Reimagined, the logo label is a branding choice (deviation candidate).
- Window-sized tiled background plus fixed 1024x768 content means large windows show background filling the edges; nothing is scaled.
- Version label is positioned relative to the window corner, not the menu panel.
- The Error page's Back button sits at y=630 with `AnchorsCenter` over a 768 design height.
