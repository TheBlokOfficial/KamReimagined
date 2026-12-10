# Lobby random-map (RMG) settings panel (slice 7.1b-R, part 4; goes into slice L6)

Source: `D:\Projekty\kam_remake_ref\src\gui\pages_maped\terrain\KM_GUIMapEdRMG.pas` (checkout c24539f), cited `R:<line>`;
created by the lobby with `aMP = True` (`KM_GUIMenuLobby.pas:668`). Shown when map type "Random map" is picked
(`KM_GUIMenuLobby.pas:2054-2064`), hidden by Esc and when the page resets (`:933-935,1036-1037`). Tags: Observable unless
Internal. Status: PARTIAL, see the end. Control looks are in `controls.md`. All labels `fntMetal`, left, white; all
check boxes and track bars as in `controls.md` sections 1-2; text ids are `TX_MAPED_RMG_SETTINGS_*` names (English strings
not resolved yet, see end). Hints exist for every widget (name + `_HINT`).

## 1. Frame (MP variant)

Constants (R:157-181): OFFSET_1 10, WIDTH_Column 195, OFFSET_Column 9, WIDTH_TrackBar 186 (=195-9), column x: C1 9, C2 213, C3 417, C4 621; SIZE_Y 560; BOX_X 186, BOX_Y 20; PARAGRAPH_HEIGHT 30; bevel indent 4. Line step 20.

| Widget | Type | Rect (in Panel_RMG unless noted) | Notes |
|---|---|---|---|
| Panel_RMG | TKMPanel | x centred in the lobby panel, y = (parentH - 560) div 2, size sizeX x 560, `AnchorsCenter`; sizeX = 195*4+50 = 830 in MP | hidden at start; mouse wheel not captured (R:191,199-204) |
| dimming | TKMBevel | -2000,-2000,5000,5000 | default alphas (R:208) |
| frame | TKMImage rxGuiMain 15, stretched | -20,-50, 870 x 620 | `ImageStretch` (R:209-210) |
| column bevels | TKMBevel x4 | C1-4,60,195x420; C2-4,60,195x420; C3-4,60,195x420; C4-4,60,195x140; C4-4,210,195x140 (60+220+30-80=230? computed: y = 60+220+30-80 = 230, h = 170-30 = 140) | R:215-221; SIZE_Bevel_Y = 560-140 = 420; correct 5th bevel y is 230 |
| title | TKMLabel | x = 415 (sizeX div 2), y -10, centre, fntOutline | TX_MAPED_RMG_SETTINGS_TITLE (R:230) |
| settings panel | TKMPanel | 0,40,830 x 520; all rows below are in it | R:233 |

## 2. Rows (columnY starts 0; each `NextLine(n)` adds n before placing; MP specifics applied)

Column 1 (x 9): Locations check box (disabled in MP, label TX_..._LOCATIONS, 9,0,186x20) ; label Number of locations (9,30); TrackBar_Players 1..12 (9,50, w186); label Protected radius (9,70); TrackBar_ProtectedRadius 5..10 (MP min 5) (9,90); Connect locations check box hidden in MP; label Layout (9,110 in MP: step 30-20=10 from 100? see note) ; radio Layout at x+10, 4 items Rectangle/Vertical/Horizontal/Random, 186 x 80; Resources check box (disabled in MP); Mine fix hidden in MP; Stones label + track bar 200..3000 step 200 (x+10, w176); Gold label + bar 0..1000 step 50; Iron label + bar 0..1000 step 50; Initial resources label (shown in MP) + `TKMDropList` bsMenu fntMetal (x+10, w176, h20) rows Low(0), Medium(1), High(2), default Low, enabled in MP.

Exact y of rows after "Layout" depends on the `NextLine` accumulation (R:261-316); the implementer must replay the accumulation in code rather than copy numbers. Rules: a hidden row removes its own 20 px (`NextLine(columnY,-20)`).

Column 2 (x 213): Obstacles check box (disabled in MP); Size bar 1..20; Density 1..20; Variance 1..10; "Ratio of biomes" label (30 gap); five bars 0..10 at x+10 w176: Empty gold, Empty iron, Swamp, Wetland, Water (R:322-371).

Column 3 (x 417): Biomes check box (disabled in MP); "Type of biome" label; radio with one disabled item Grass (selected, info only); check boxes Ground, Snow, Sand (x+10); label First layer + bars Step 1..10, Limit 1..10 (x+10 w176); label Second layer + bars Step 3..10, Limit 1..10 (R:375-421). The debug check boxes exist only in a debug build.

Column 4 (x 621): Height check box (disabled in MP); hidden in MP: Hide rough transitions, Smooth peaks (label+bar), Inaccessible places label, Block walking, Change texture; shown: Step bar 1..5 (7-2), Slope bar 0..50 step 10, Height bar 0..70 step 10; then Objects check box (disabled in MP) at +40; Animals hidden in MP; Density bar 0..10, Forests density bar 0..8, Trees in forest bar 1..30 (R:438-527). The Objects block shares column 4 in MP (columnX not reset).

Minimap (MP only): `TKMMinimapView` at column 4, 192 x 132, showing locations, below the Trees bar (+30) (R:529-534); refreshed after generation (R:791-801).

Bottom row (columnY = 460 in the settings panel): label Map size (C1, 460); `TKMDropList` bsMenu fntMetal at (9,475,100x20) rows 128x128 .. 256x256 (five, step 32), default 192x192 (index 2); label Seed (119,460); `TKMNumericEdit` seed at (119,475) range Integer, random initial value, not auto-focusable (R:537-571).

Buttons (in Panel_RMG, bsMenu, h30, y = 510): "New random seed" (x = 830-160-380 = 290, w200), "Generate map" (x = 830-170-... = 500, w160), "Close" (x = 670, w150), texts TX_MAPED_RMG_SETTINGS_NEW_RANDOM_SEED, _GENERATE_MAP, TX_MAPED_CLOSE (R:588-599). With `columnX = sizeX - 160 = 670`: new seed at 670-320-60 = 290; generate at 670-160-10 = 500.

## 3. Behaviour

- Generate (host only): in the lobby without a running game, a fake map-editor game is created with the chosen size (default 192), settings are read from the widgets, the generator runs in "MP" mode and the map is saved under `MAPS_MP_FOLDER_NAME\MAPS_RMG_NAME\MAPS_RMG_NAME.dat`; then `OnNewMap` makes the lobby select that map (`KM_GUIMenuLobby.pas:2082-2090`) (R:716-757). Internal.
- New random seed: sets seed to `Random(High(Integer))` (not the game RNG, so no sync effect) and generates at once (R:624-630).
- Defaults of the settings come from `TKMRandomMapGenerator` (`terrain/KM_RandomMapGenerator.pas:259-326`: Players 1, Layout 3 (random), ProtectedRadius 6, Stone 0, Gold 0, Iron 250, Obstacle density 20/size 20/variance 10, layer steps 5/limits 6, height step 6, slope 100, height 100, smooth peaks 5, hide transitions True); NOTE: MP caps (slope max 50, height max 70, step max 5, forests max 8) are below those defaults, so the track bars clamp the defaults on creation (Internal, inferred from R:452-519; unverified).
- Close hides the panel; Esc hides it (lobby). Settings are not otherwise persisted by this panel (R:616-621 comment: saved on close, no code).

## 4. Remaining

- English texts (`TX_MAPED_RMG_SETTINGS_*`) not resolved to strings; ids live at `KM_TextIDs.inc:1474-1577`.
- Row y values for column 1 after Layout were not replayed numerically.
- Gap whether the host-only/guest rule hides the panel from guests (the panel is created for both; `SelectRMGMap` returns for non-host, `KM_GUIMenuLobby.pas:2085`). Guests see only "Randomly generated map" label.
- Map `.dat` file layout, generator algorithm: out of scope.
