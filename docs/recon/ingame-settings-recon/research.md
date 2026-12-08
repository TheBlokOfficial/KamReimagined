# In-match Settings form: Remake vs ours

Research note, spec for the UI fix. Remake = r16397 source at `D:\Projekty\kam_remake_ref`. Tags: **O** Observable, **I** Internal. Paths are
relative to the Remake `src/` unless a repo path is given. Abbreviations: GCGO = `gui/pages_common/KM_GUICommonGameOptions.pas`, GCO =
`gui/pages_common/KM_GUICommonOptions.pas`, CF = `controls/KM_ControlsForm.pas`, IGP = `gui/KM_InterfaceGamePlay.pas`.

## 1. Remake: how the in-game settings open and what they show

### 1.1 Opening and behaviour

| Finding | Tag | Source |
|---|---|---|
| The side panel's 4th tab (Menu, tab title text TX 110 "Options") shows `Panel_Menu`: Load (y20), Save (y60), **Settings (y100, text 116)**, Quit (y160), time, map, music player. There is **no Goals button** in Remake. | O | IGP:1376-1414 (Settings button 1392-1394, Quit 1396) |
| Clicking Settings: `Menu_Update`, title "Options", `Panel_Menu.Show` (so the Menu page stays visible in the side panel behind the form), then `fGuiMenuOptions.Show`. | O | IGP:686-691 |
| The settings window is a **popup form** (`TKMForm`), not a page: `TKMGUICommonGameOptions`, created with content size 600x510, caption TX 1531 "Game Settings" (TX 1532-ish replay variant `TX_MENU_SETTINGS_REPLAY` set by `IGP:2444`), background `fbYellow`, no close cross, no content bevel, modal background on. `HandleCloseKey := True`, `CapOffsetY := -5`. | O | GCGO:43-59; IGP:896-897, 2444-2446 |
| The game is **not paused** and keeps rendering behind the form; no pause is set in `SwitchPage`. (Gate during cinematics keeps the options page allowed.) | O | IGP:587-701 (no `IsPaused`), 1509-1511; `docs/research/kam-remake/gui-ingame-menu.md:46` |
| The background is **dimmed**: the form owns `Bevel_ModalBackground`, a 10000x10000 `TKMBevel` at (-5000,-5000) with default colour black, back alpha 0.4, edge alpha 0.75. The still-visible game and side panel show through at 40 % black. The bevel is a control, so it swallows clicks; nothing closes the form on a click outside (inferred: no handler is attached to it). | O (dim), I (swallow) | CF:116-117; `controls/KM_ControlsBase.pas:17-18,245-276` |
| Form parent is `aParent.MasterParent` (the whole screen panel), so it is centred on the whole window, not on the game area: `Left = max(0,(parentW - W)/2)`, `Top = max(0,(parentH - H)/2)`, `AnchorsCenter`. Created after the replay controls / chat / allies so it draws above them; `Create_PlayMore` is created later still. | O | CF:99-102,142; IGP:895-899 |
| Closing: (a) the **Close** button (below), (b) **Esc** (`kfCloseMenu`): the form's own `KeyUp` when focused, and the game's Esc chain (`fGuiMenuOptions.Hide` after the join mode and message window, before chat/allies/log/Back). (c) No cross icon (`aCloseIcon=False`), no click-outside. | O | CF:260-272; IGP:3338-3348; GCGO:50-51 |
| Settings are **applied at once** on every change (`Change` writes `gGameSettings`, volume and music immediately) and **saved to disk** when the form closes (`BackClick` -> `SaveSettings`; also in `SwitchPage` when it was the last visible page). | O | GCO:649-762, 943-954; IGP:612-614 |
| Show runs `Refresh` (fills all controls from settings) then `Form_Settings.Show; Focus` (focus so Esc is received). | I | GCGO:100-105; GCO:577-646 |
| The form is hidden when the game stops. | I | IGP:1705 |

### 1.2 Form geometry (fbYellow, content 600x510)

`TKMForm.Create`: width = content + 2*marginSide, height = content + marginTop + marginBottom (CF:99-100). For `fbYellow`: side **35**, top **80**,
bottom **50** (CF:153,161,169). So the form is **670 x 640**, centred. Items panel at (35, 80) size 600x510 inside it (CF:132).

| Widget | Type | Sprite / style | Position (form coords) | Size | Anchors | Source |
|---|---|---|---|---|---|---|
| Modal dim | TKMBevel | black, back alpha 0.4, edge 0.75 | (-5000,-5000) | 10000x10000 | default | CF:117 |
| Background | TKMImage | **rxGuiMain 18** (`fbYellow`; "Yellow scroll without header roll"), `ImageStretch` | (0,0) | 670x640 | AnchorsStretch | CF:94-95,119-121 |
| Items panel | TKMPanel | none | (35,80) | 600x510 | AnchorsStretch | CF:132-133 |
| Caption | TKMLabel | font `fntOutline`, `taCenter`, white default | (0,-25-5=-30) in items panel, i.e. form y 50 | 600x20, text TX 1531 | default | CF:140; GCGO:52 |
| Content bevel | none (`aBevelForContents=False`) | | | | | GCGO:50 |
| Close cross | none | | | | | GCGO:50 |

Sprite 18 native size and its exact look are **not verified** (binary). Our repo uses guiMain 18 as the 1071x822 menu frame
(`docs/research/kam-remake/menu-shell.md:38`, `campaign-ui-widgets.md:12`) and stretched at 385x399 as a stats backplate (`campaign-ui-widgets.md:96`),
so it is a stretchable parchment with a margin that the form margins (35/80/50) are tuned to. The implementer must render it at 670x640 and compare with
the owner's Remake screenshot. Fallback if it does not look right: rxGui 409 (`fbScroll`, margins 20/50/20), already imported and used for our message window.

### 1.3 Widget table, in-match (`guiOptGame`, not replay, not spectator)

Contents live in `Panel_Options` at (0,0) size 600x510 inside the items panel (GCO:170, panelTop 0, wid 600). Two columns, left x=0 and x=300, each section 280 wide;
`BLOCK_SPAN` = 18 between stacked sections (GCO:135,245-249). Fonts: section header `fntOutline` `taLeft`, rows `fntMetal`. Every section = a
header label (6,0,270,20) + a `TKMBevel` (0,20,280,h-20) (default black 0.4/0.75) + rows. Y values below are within the section unless marked "panel".
Section tops assume every caption fits on one line at its row width (a wrapped caption adds 20 per line to Gameplay; Remake measures with `GetTextSize`, GCO:414-421).

| Section (panel x,y,w,h) | Widget | Type / style | Text id | Position | Size | Source |
|---|---|---|---|---|---|---|
| **Graphics** (0,0,280,125) | header | Label Outline Left | 305 | (6,0) | 270x20 | GCO:289-291 |
| | HD movements | CheckBox Metal | 1516 | (10,30) | 260x20 | GCO:294 |
| | HD animations | CheckBox Metal (disabled when HD movements off) | 1526 | (10,50) | 260x20 | GCO:298, 583, 662 |
| | Brightness | TrackBar Metal, range 0..20, caption above (track 20 high) | 306 | (10,70) | 256 wide, 40 high | GCO:302,314-316; `controls/KM_ControlsTrackBar.pas:76,117-126` |
| | (VSync, shadow quality, resolution: **menu only**, not in-match) | | | | | GCO:304-312 |
| **Sound** (0,143,280,175) | header | Label | 303 | (6,0) | 270x20 | GCO:371 |
| | SFX volume | TrackBar 0..20 | 118 | (10,27) | 256 | GCO:374,378 |
| | Music volume | TrackBar 0..20 (disabled when music off) | 121 | (10,77) | 256 | GCO:375,379,671 |
| | Disable music | CheckBox Metal | 304 | (10,127) | 256x20 | GCO:376 |
| | Shuffle tracks | CheckBox Metal (disabled when music off) | 593 | (10,147) | 256x20 | GCO:377 |
| **Video clips** (0,336,280,95) | header | Label | 1398 | (6,0) | 270x20 | GCO:332 |
| | Enable | CheckBox | 1399 | (10,30) | 260x20 | GCO:334 |
| | Stretch | CheckBox (disabled when video off) | 1400 | (10,50) | 260x20 | GCO:336 |
| | Show at startup | CheckBox (disabled when video off) | 1401 | (10,70) | 260x20 | GCO:338 |
| | (video volume, test button: menu only) | | | | | GCO:341-351 |
| | Panel is hidden when the video player is disabled / no VIDEOS build | | | | | GCO:357-361 |
| **Controls** (300,0,280,120) | header | Label | 301 | (6,0) | 270x20 | GCO:393 |
| | Scroll speed | TrackBar 0..20 (setting = position x 2.5) | 591 | (10,27) | 256 | GCO:396-398, 134, 585, 664 |
| | Key-bindings | Button `bsMenu` (opens the keys form `TKMGUICommonKeys`) | 838 | (10,77) | 260x30 | GCO:401-403, 937-940 |
| **Gameplay** (300,143,280,205) | header | Label | 302 | (6,0) | 270x20 | GCO:430 |
| | Autosave | CheckBox | 123 | (10,27) | 256x20 | GCO:437 |
| | Autosave at game end | CheckBox | 1221 | (10,47) | 256x20 | GCO:440 |
| | Make replay savepoints | CheckBox | 1429 | (10,67) | 256x20 | GCO:444 |
| | Save ware distribution | CheckBox (text has a line break: 2 lines, +20) | 1600 | (10,87) | 256x20 | GCO:448, 420 |
| | Players colors | Label Metal Left | 1248 | (10,122) before wrap, see note | 256x20 | GCO:464-467 |
| | Colour mode | RadioGroup Metal, 3 items: Default 1249 / Ally-Enemy 1250 / Teams 1251, hints 1252-1254 | | (10,142) | 256x60 | GCO:469-476 |
| Mods (300,356,280,50) | header | Label | 1404 + ":" | (6,0) | 270x20 | GCO:532 |
| | Snow houses | CheckBox | 1405 | (10,27) | 256x20 | GCO:535 |
| **Close** (in `Panel_Options`) | button | Button `bsMenu`, anchors Left | TX_WORD_CLOSE = 1117 | (0, 510-30-20 = **460**) | 280x30 | GCO:159,161,227-229; `KM_TextIDs.inc:1312` |

Notes on the table.
- Gameplay height: Remake sets `Height = top + 23` with `top` = 7 + 20 per checkbox row (+ 20 per extra wrapped line) + 15 gap + 20 + 20 + 40 (GCO:433-479). With
  four one-line checkboxes that is 205; the Save-ware-distribution caption contains a `|` break so add 20 (225 and the Mods section moves down 20). The implementer
  must measure with our font as Remake does; the numbers are a floor.
- The replay variant of the form adds the Replays section (autopause, show beacons) and drops the autosave rows (GCO:435,490-519). The spectator variant adds a
  "show beacons" checkbox (GCO:454-459). Out of scope here (no replay or multiplayer yet).
- Settings read and written: see `Refresh` (GCO:577-646) and `Change` (GCO:650-762). Ranges: sliders `OPT_SLIDER_MIN..MAX` = 0..20
  (`gui/KM_InterfaceTypes.pas:39-40`); SFX and music volume = position/20; scroll speed = position x 2.5; brightness = position.
- Control looks (checkbox box and tick, trackbar thumb sprite rxGui 132, radio, `bsMenu` button) are the menu's, the same widgets our menu options page already draws.
- Key-bindings opens a second popup (`TKMGUICommonKeys`, GCO:233); not specified here.
- Checkbox/trackbar/button states, hints: only the checkboxes with hints are HD movements (TX 1517-ish, `TX_SETTINGS_LERP_RENDER_HINT`), HD animations, beacons and the colour radios.

## 2. Ours

### 2.1 Why it shows the main-menu look

- Side panel Menu page: Settings button `m_menuSettings` `src/game/src/panel_ui.cpp:74-75` (created disabled, enabled by `attachSettings`, `:451`). Its click only sets
  `m_settingsOpen = true` (`panel_ui.cpp:879-880`).
- `PanelUi::attachSettings` (`panel_ui.cpp:441-452`) builds the "form": a full-window root panel, an **opaque tiled `guiMain(17)` wall** (the main menu's stone background,
  `:444-446`), a 1024x768 `m_settingsPage` and then **reuses `menu::OptionsPage`** (`src/menu/src/options_page.cpp`, the main-menu options page) with an empty language list
  and no developer-mode flag, plus a title label TX 1531 at (0,8).
- `PanelUi::showSettings` (`panel_ui.cpp:454-471`) sizes root and wall to the whole window, centres the 1024x768 page, `setModal`. Called each frame from
  `match_screen.cpp:371`.
- `OptionsPage` is the **main-menu layout**: 880-wide three-column page at Remake's *menu* positions (`options_page.cpp:13-21`), the helmet decoration (`addHelmetDecor`,
  `:49`, guiMain 6), Resolution/Fullscreen section (`:54-60`), VSync, UI scale, Videos, Replays, Mods sections, many disabled placeholders, and a Back button (text 232)
  at column 1 (`:161-163`). The in-match differences are only: no language column and the Mods placeholder instead of the developer-mode box (`:109-120`).
  Result: opaque stone wall, menu page content, Back instead of Close, no parchment, game hidden and not dimmed. The design doc chose this on purpose
  (`docs/design/ingame-menu.md:43-47`: "Remake's 600x510 form with its own rows is replaced by the modern options panel", under deviation #52), but deviation #52
  (`docs/design/deviations.md:40-41`) only covers screen options (window mode, VSync, no resolution lists), not replacing the form's look and layout. The owner now
  asks for the Remake form back, so that design paragraph is superseded.
- Close paths now: Back button (`options_page.cpp:217-218` -> `OptionsAction::Back`, `panel_ui.cpp:785-788`), Esc (`match_screen.cpp:311-313` -> `PanelUi::backMenuPage`
  `panel_ui.cpp:660-664`). Closing sets `m_settingsClosed`, which the shell reads via `takeSettingsClosed()` (`panel_ui.hpp:438`, `src/game/src/shell.cpp:245-246`) to
  write the settings file. No pause source involves the settings (`match_screen.hpp:114`: Key, Hold, Results), so the game keeps running (as Remake).
- State is in `PanelUi`: `m_settingsRoot`, `m_settingsWall`, `m_settingsPage`, `m_options`, `m_settingsOpen`, `m_settingsClosed` (`panel_ui.hpp:540`, around it).

### 2.2 Reusable pieces

| Piece | Where | Use |
|---|---|---|
| Modal dim + `fbGray` form | `src/ui/src/popup.cpp:17-42` (`addPopup`): 10000-wide bevel (`kDimExtent = 5000`, `:13,28`), `guiMain(15)` image stretched with all anchors (`:30-31`), items panel at pad 20, title label at (0,-25) in the items panel (`:35`), `addMenuButton`s; `showPopup`/`hidePopup` use `setModal`/`clearModal` (`:44-54`) | Exact recipe for the Remake form: same structure with `guiMain(18)`, margins 35/80/50, content 600x510 |
| Yellow scroll sprite (`fbScroll`) | rxGui 409 as `kMessageScrollSprite` (`panel_ui.hpp:258`), used at `panel_ui.cpp:127,142` | Fallback background |
| `Section` helper | `src/menu/include/kr/menu/section_layout.hpp`: titled bevel + stacked checkbox/slider/button/dropdown rows on a 20 px grid, 280 wide | Rows are placed on our grid (deviation #56), not at Remake's pixel positions (e.g. checkbox rows touch; other rows get a 10 px gap, `:35-37`). The grid and the Remake numbers differ, so use `Section` only if the owner accepts that; for pixel parity place widgets directly via `UiTree::addCheckbox/addSlider/addMenuButton/addBevel/addLabel` (`src/ui/include/kr/ui/widgets.hpp:317-362`) |
| Controls | `UiTree::addCheckbox, addRadioGroup, addDropdown, addMenuButton, addGameButton, addBevel, addImage, setModal, clearModal` (`widgets.hpp:317-419`) | All widget types needed exist |
| Sprite size | `tree.assets().spriteSize(tree.guiMain(n))` (`src/menu/src/main_page.cpp:33`) | To read native size of 18 at build time |
| `OptionsPage` logic | `options_page.cpp:166-229`: change handling for sfx, music, mute, shuffle, scroll speed, autosave, fullscreen, vsync, ui scale, minimap classic | Handling to keep; its layout part is menu-only |
| Esc + close + save-on-close wiring | `match_screen.cpp:311-313`, `panel_ui.cpp:660-664, 785-788`, `shell.cpp:245` | Keep as is |

### 2.3 Sprites (ADR-0003, imported at build time from the Remake install)

Needed: rxGuiMain **18** (parchment background) and rxGui **132** (trackbar thumb), **409** (fallback). `guiMain(n)` (GUIMain.rxx imported, `render/ui_atlas.hpp:39`) already
serves #4, 5, 6, 15, 17, 18 in menu, loading and popup code (`menu/src/menu.cpp:16`, `loading_screen.cpp:19`, `ui/src/popup.cpp:30`, `panel_ui.cpp:444`), and `gui(409)` serves the
message window. No new import is needed; if `guiMain(18)` is out of range `guiMain` returns the invalid id, which the menu already avoids by having it loaded (not verified in
the atlas; I read only the signature). I could not view the sprite pixels.

## 3. The "Goals" button and the objectives screen

- Button: `src/game/src/panel_ui.cpp:76`, `m_menuGoals = addButton(m_menuRoot, kMenuGoalsY, kGoalsText, true);` (text TX 447, `src/game/include/kr/game/goal_text.hpp:14`; member
  `panel_ui.hpp:548`).
- Handler: `panel_ui.cpp:883-884`, `click.control == m_menuGoals` -> `openMenuPage(MenuPage::Goals)`. This is the **only** place that opens the Goals page.
- Objectives screen it opens (keep): `m_goalsRoot` panel, title, headings, slots built at `panel_ui.cpp:78-96`; shown by `applyChrome` `:525`; sized in `relayout` `:498`;
  back-handled in `backMenuPage` `:666`; filled by `PanelUi::setGoalRows` (`:530`, called each frame at `match_screen.cpp:341-343` with `describeGoals`/`describeGoalsBanner`,
  `src/game/include/kr/game/goal_text.hpp:42,49`); tested by `tests/game/goal_text_test.cpp`. The `MenuPage::Goals` enum value and `m_goalsRoot` members remain referenced; with the
  button gone the page is unreachable (dead until it is reopened some other way, deviation #57 in `deviations.md:26`).
- Layout side effect: `kMenuGoalsY = kMenuSettingsY + step` (`panel_ui.hpp:212`) and `kMenuQuitY = kMenuGoalsY + kMenuButtonHeight + kMenuQuitGap` (`:215`). Removing the button
  must re-base Quit on Settings: `kMenuQuitY = kMenuSettingsY + kMenuButtonHeight + kMenuQuitGap`, which gives Remake's Quit at y160 (Settings 100 + 30 + 30), IGP:1392,1396.
  Delete `kMenuGoalsY`; keep `kGoalsText` (used at `panel_ui.cpp:81,536`).

## 4. Gap list and sizing

| # | Change | Files | Lines read/write |
|---|---|---|---|
| 1 | Replace the wall + 1024x768 page with a Remake form: dim bevel 10000x10000, `guiMain(18)` stretched 670x640 centred in the window (clamped to >= 0), items panel at (35,80), caption TX 1531 Outline centred at items-y -30; keep modal handling | `src/game/src/panel_ui.cpp` (`attachSettings`, `showSettings`; ~40 lines), optionally a shared `ui::addForm` in `src/ui/src/popup.cpp`/`popup.hpp` | read ~250 / write ~60 |
| 2 | New in-match options layout with Remake's six sections (positions in 1.3), Close button (TX 1117, 280x30 at y460), no resolution/VSync/UI-scale rows, no helmet decor. Prefer a separate in-match builder next to `OptionsPage` (or a `Kind` parameter) reusing its `update` logic; rows with no setting yet stay disabled placeholders as today | `src/menu/include/kr/menu/options_page.hpp`, `src/menu/src/options_page.cpp` (+ maybe new `ingame_options_page.*`) | read ~350 / write ~150 |
| 3 | Settings that exist in the main-menu page but not in Remake's form (fullscreen, VSync, UI scale, classic minimap) leave the form: **owner decision** where they live (main menu only?). Remake's in-match form has none of them | note for the brief | none |
| 4 | Remove the Goals button, its handler line, `kMenuGoalsY`; re-base `kMenuQuitY` | `panel_ui.cpp:76,883-884`, `panel_ui.hpp:211-215` | read ~60 / write ~8 |
| 5 | Esc and Back-saves wiring stays; text for the close button 232 -> 1117 | `options_page.cpp` | small |
| 6 | Tests: layout is visual, none required by CLAUDE.md; if the form logic changes handling of settings, a unit check of `update` is unchanged. Update `docs/design/ingame-menu.md:43-47` and deviation wording (Polish file) after the owner accepts | docs | ~10 |
| Total | | 4 source files, 1 maybe-new | **~660 read / ~230 write** (fits one sonnet slice, 150k budget) |

Open points for the brief: sprite 18's real look (compare with owner's screenshot; fallback 409 with margins 20/50/20); whether Key-bindings button opens anything (Remake opens a
second form) or stays a disabled placeholder; wrapped captions change Gameplay's height, so measure text, do not hard-code 205; at windows shorter than 640 px the form clamps to top 0
(CF:101-102) and clips at the bottom.
