# Remake options screen and settings storage

Sources: `src/gui/pages_menu/KM_GUIMenuOptions.pas` (MO), `src/gui/pages_common/KM_GUICommonOptions.pas` (CO), `src/gui/pages_common/KM_GUICommonGameOptions.pas` (GO), `src/settings/KM_GameSettings.pas` (GS), `KM_MainSettings.pas` (MS), `KM_Settings.pas`, `KM_GameAppSettings.pas`, `KM_KeysSettings.pas`, `src/common/KM_Defaults.pas` (D), `KM_TextIDs.inc` (T; strings are in its trailing comments). All under `D:\Projekty\kam_remake_ref\`. Changelog top after r16397 has no settings or options entry (`Changelog.txt:17-21`), so everything is r16397 behaviour. Coordinates are px in a 280-wide block; menu design size 1024x768 (D:25).

## 1. Options layout

**Structure.** [Internal] One shared panel class serves both the menu page and the in-game window; a flag (menu / game) selects the controls (CO:14, 150-224). MO is a thin wrapper: Back goes to main menu, Esc does the same unless the key-binding dialog is open (MO:76-87).

**Menu page.** [Observable] Panel 880 wide, centred, 3 columns at x = 0 / 300 / 600 (CO:152, 183-204). Decorative image (sprite 6, rxGuiMain, 269x383) at fixed (705,220) (CO:174). Back button 280x30 at the bottom under the language list, caption "Back to Menu" (T:251).

**Game window.** [Observable] A yellow form 600x510 with a close key (Esc) (GO:44-52), 2 columns at x = 0 / 300 (CO:206-223), button caption "Close" (T:1312, CO:161). Opened and refreshed on show.

Controls (all rows: M = menu page, G = in-game window). Trackbars are integer 0..20, step 1 (`OPT_SLIDER_MIN/MAX`, KM_InterfaceTypes.pas:39-40).

| Group (col, order) | Control | Type, range | Default | Where | LIBX id, English | Source |
|---|---|---|---|---|---|---|
| Resolution (M col1 #1) | Fullscreen | checkbox | off | M | 308 "Fullscreen" | CO:270, MS:98 |
| | Resolution | dropdown "WxH" from the display modes list | max(1024x768, screen) | M | 240 header "Resolution:" | CO:273, MS:100 |
| | Refresh rate | dropdown "N Hz", list depends on the chosen resolution | 60 | M | no label | CO:276, MS:102 |
| | Apply | button, enabled only when mode differs from the current one | n/a | M | 309 "Apply" | CO:279, 795 |
| Graphics (M col1 #2; G col1 #1) | HD movements | checkbox, hint 1518 | off | M,G | 1516 "HD movements" | CO:294, GS:492 |
| | HD animations | checkbox, hint 1528; disabled unless HD movements is on | off | M,G | 1526 "HD animations" | CO:298, GS:493 |
| | Vertical Sync | checkbox | on | M only | 307 "Vertical Sync" | CO:306, MS:99 |
| | High shadow quality | checkbox | on | M only | 311 "High shadow quality" | CO:309, GS:406 |
| | Brightness | trackbar 0..20 | 1 | M,G | 306 "Brightness" | CO:314, GS:405 |
| Video clips (M col1 #3; G col1 #3) | Enable | checkbox | off | M,G | 1399 "Enable" | CO:334, GS:421 |
| | Stretch | checkbox, greyed when video off | on | M,G | 1400 "Stretch" | CO:336, GS:422 |
| | Show at startup | checkbox, greyed when video off | on | M,G | 1401 "Show at startup" | CO:338, GS:423 |
| | Volume | trackbar 0..20, greyed when video off | 20 (1.0) | M only | 1402 "Volume" | CO:343, GS:424 |
| | Test video | button, plays 4 clips | n/a | M only | 1403 "Test video" | CO:347, 824-831 |
| | (whole panel) | header 1398 "Video clips:"; panel hidden when the video player is disabled or the build has no videos | | M,G | | CO:357-361 |
| Sound (M col2 #1; G col1 #2) | SFX volume | trackbar 0..20 | 10 (0.5) | M,G | 118 "SFX" | CO:374, GS:411 |
| | Music volume | trackbar 0..20, greyed when music disabled | 10 (0.5) | M,G | 121 "Music" | CO:375, GS:416 |
| | Disable music | checkbox (stored inverted as MusicEnabled) | music on | M,G | 304 "Disable music" | CO:376, GS:415 |
| | Shuffle tracks | checkbox, greyed when music disabled | off | M,G | 593 "Shuffle tracks" | CO:377, GS:417 |
| | (header) | | | | 303 "Sound:" | CO:371 |
| Controls (M col2 #2; G col2 #1) | Scroll speed | trackbar 0..20; stored value = position x 2.5 | stored 5, so position 2 | M,G | 591 "Scroll speed" | CO:396, 585, 664; GS:439 |
| | Key-bindings | button, opens the hotkey dialog (own panel over the options) | n/a | M,G | 838 "Key-bindings" | CO:401, 937 |
| | (header) | | | | 301 "Controls:" | CO:393 |
| Gameplay (M col2 #3; G col2 #2) | Autosave | checkbox | on | M, G (not replay) | 123 "Autosave" | CO:437, GS:443 |
| | Autosave at game end | checkbox | off | same | 1221 "Autosave at game end" | CO:440, GS:444 |
| | Make replay savepoints | checkbox | on | same | 1429 "Make replay savepoints" | CO:444, GS:450 |
| | Save ware distribution between games | checkbox | off | same | 1600 | CO:448, GS:476 |
| | Show beacons (spectator) | checkbox, hint 1093 | off | G, only when spectating MP | 1092 "Show beacons" | CO:454, GS:480 |
| | Players colors | 3-way radio: Default / Ally / Enemy / Teams (1249-1251, hints 1252-1254), caption 1248 | Default | G only | 1248 | CO:467-476, GS:456 |
| | (header) | | | | 302 "Gameplay:" | CO:430 |
| Replay (M col2 #4; G only in replay) | Pause at peacetime end | checkbox; in a replay enabled only for an MP replay in peacetime | off | M, G replay | 1034 | CO:502, 645; GS:501 |
| | Show beacons (replay) | checkbox | off | G replay only | 1092 | CO:509, GS:502 |
| | (header) | | | | 1103 "Replay:" | CO:499 |
| Mods (M col2 #5; G col2 last) | Snow houses | checkbox | on | M,G | 1405 "Snow houses" | CO:535, GS:491 |
| | (header) | | | | 1404 "Mods:" | CO:532 |
| Language (M col3 only) | Language list | radio group, one row per installed locale, 20 px per row, with 16x11 flag at left (flag is clickable) | `eng` | M only | 310 "Language:" | CO:548-563, D:10 |
| | Load Asian fonts | checkbox; forced on and disabled for locales that need full fonts | off | M only | 830 "Load Asian fonts" | CO:569, 604-605, GS:407 |

[Observable] Block order in column 1 of the menu: Resolution, Graphics, Videos; column 2: Sound, Controls, Gameplay, Replay, Mods; column 3: Language (CO:186-204). Group spacing is 18 px (`BLOCK_SPAN`, CO:135); Gameplay panel height depends on how many text lines the long labels wrap to (CO:414-426). Panel pixel heights depend on that wrapping, so they are not fixed numbers.

**Differences menu vs game.** [Observable] Menu only: Resolution block, VSync, shadow quality, video volume and test button, Language and fonts. Game only: players colour mode, spectator and replay beacons. Replay-only panel shows in the menu and in replays, not in a normal game (CO:490). Gameplay block is hidden for replay viewing except its beacons/colour rows (CO:435, 461). Graphics block order in the game window is Graphics, Sound, Videos (CO:211-213), not the menu order.

**When values apply.** [Observable] No OK/Cancel: every control writes the setting and acts at once through one common change handler (CO:649-762), with these exceptions.

| Setting | Effect timing | Source |
|---|---|---|
| SFX and music volume, music on/off, shuffle | immediate (player and music engine updated; re-enabling music reshuffles) | CO:674-675, 750-758 |
| VSync | immediate | CO:703 |
| Fullscreen, resolution, refresh rate | only on the Apply button; Apply is disabled until something differs; render context is re-created | CO:792-821 |
| Language | immediate: whole interface is rebuilt, returns to options page | CO:717-722 |
| Load Asian fonts | immediate if full font set not yet loaded (interface rebuilt) | CO:705-715 |
| High shadow quality | stored at once; game graphic resources are reloaded when leaving the page if it changed | CO:948-950 |
| Other checkboxes and sliders | stored in memory at once, used immediately | CO:658-748 |
| File write | on Back / Close (shared handler, menu and game) and on app exit | CO:946, Settings.pas:67 |

[Internal] Disabling logic: HD animations greyed with HD movements off, and the effective value of animations is `HDMovements and HDAnimations` (GS:275). Brightness is clamped 0..20 (GS:281). Hotkeys for volume steps exist in game, each step 1/20 (KM_InterfaceDefaults.pas:256-277).

**Hotkeys dialog.** [Observable] Opened by Key-bindings; has OK (839), Cancel (991), Reset (844), Clear key (992) buttons and Function/Key columns (T:346-353). Key layout is out of this slice's scope.

## 2. Settings storage

| Item | Finding | Source |
|---|---|---|
| File | single XML `KaM Remake Settings.xml`, root element `Root`, holds main, game and hotkey settings together | D:8, GameAppSettings.pas:129-132, KM_IoXML.pas:166 |
| Location | `<Documents>\My Games\Knights and Merchants Remake\` (shared); beside the exe only in debug builds (`DBG_USE_KMR_DIR_FOR_SETTINGS = DEBUG_CFG`) or when the feature flag is off | Settings.pas:132-138, D:7,83,125, FileIO.pas:541-548 |
| Sections | `Main` (GFX, Window, Misc), `Game` (GFX, SFX, Music, Video, GameCommon, Campaign, Replay, MapEd, Multiplayer, Misc, Menu, Debug), `Hotkeys` | MS:94-122, GS:401-525, KeysSettings.pas:59 |
| Format | attributes on child nodes, e.g. Main/GFX has FullScreen, VSync, ResolutionWidth, ResolutionHeight, RefreshRate, FPSCap; Game/Music has Enabled, Volume, Shuffle | MS:148-154, GS:615-622 |
| Per-machine | Main section: FullScreen, VSync, Resolution (W, H, refresh), FPSCap (default 60, clamp 10..1000), window left/top/width/height/state/position, NoRenderMaxTime (default 1000 ms, below 10 means off). Not per-profile: Remake has one settings file for all, so every "per-game" value is just a global preference | MS:98-125, D:21-23 |
| Everything else | Game section, one global set (not per savegame, not per profile) | GS:401+ |
| Save timing | file is loaded and re-saved in the constructor ("so players can customise after problems"), saved on Back/Close, and in the destructor on exit; written whole each time (section cleared and refilled); save is retried several times if the file is locked; failure raises an error | Settings.pas:51-61, 95-115 |
| First run | file missing: loader keeps an empty document and every read falls back to its default (table above), then the file is written at once | KM_IoXML.pas:170-172, Settings.pas:57-60 |
| Resolution validation | after load, an invalid stored resolution is replaced by the nearest valid one; if still invalid, fullscreen is forced off; window position invalid on current monitors resets window to defaults | KM_Main.pas:303-321, MS:109-119 |
| Missing key | per-attribute default, so an older or partial file works | all `.Attributes[...]` reads |
| Clamps on load | brightness 0..20, volumes 0..1, autosave frequency 300..6000 ticks (default 600) and count 1..50 (default 5), checkpoints freq 3000..72000 ticks (default 9000) and limit 0..60 (default 30), replay savepoint freq 300..36000 (default 3000) | GS:281-295, 770-811, D:322-348 |
| Corrupt file | unverified: Remake has no handler of its own in the load path; the XML parser's exception behaviour was not read (the XML unit wraps the Delphi/FPC library), a general crash handler exists at KM_Main.pas:203. Wrong values inside a valid file are clamped or default, bad colour hex falls back to default | Settings.pas:84-92, GS:458-471 |

[Internal] Other game-section values stored but not shown on the options page (relevant only if they matter later): speed levels (Medium 3, Fast 6, VeryFast 10), pace 100 ms (changeable only in debug builds), default zoom 1, zoom behaviour, show game time/speed, player colours, ware distribution string, day game counter, last campaign difficulty, menu memory (last selected map etc.), multiplayer name and last server (GS:431-523).

## 3. Classification and ordering

| Setting | Class | Needed before audio? |
|---|---|---|
| Fullscreen, resolution, refresh rate, VSync, window geometry, FPS cap | display | yes (window creation) |
| Brightness, HD movements, HD animations, shadow quality, snow houses | display | yes, but HD movements and animations only matter once the renderer has interpolation |
| Language, Asian fonts | other (text and fonts) | yes if the screen is localised; fonts need the locale first |
| Scroll speed | input | yes |
| Key-bindings | input | yes, but its dialog is a separate larger slice |
| SFX volume, music volume, disable music, shuffle | audio | no: only stored values; they have no effect before an audio device exists |
| Video enable, stretch, startup, volume, test | audio and display (video playback) | no, and the panel can stay hidden (Remake hides it when no player is available, CO:357-361) |
| Autosave, autosave at game end, replay savepoints, save ware distribution, replay autopause, beacons, players colour mode | gameplay | no: need saves, replays or multiplayer to exist; show them when their feature exists |

[Internal] Suggested order from the data above: a settings file with the Main and Game sections and defaults first; then the page with display, input, language rows; audio rows added with the audio slice (the stored values can already be saved and shown greyed or hidden); gameplay rows added with saves, replays and lobby.

## Attention

- No OK/Cancel in Remake, so Back and Esc never revert changes; only the resolution block needs Apply.
- One XML file holds per-machine and per-user data together, so a sync of settings to another PC would carry resolution too.
- Corrupt-file behaviour could not be confirmed from the sources read.
