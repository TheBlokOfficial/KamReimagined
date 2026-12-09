# Single-mission minimap preview: recon (B-020 part)

Remake = `D:\Projekty\kam_remake_ref` (c24539f, r16397), behaviour only. Ours = `D:\Projekty\KamReimagined`.
Existing note that already covers the Remake side in prose: `docs/research/kam-remake/menu-single-map.md:102-106` (section 3.3).
Backlog row: `docs/backlog.md:40` (B-020, preview plus goal icons; this note covers the preview only).

## 1. Remake

### 1.1 Position, size, frame, background

- **Observable.** Left column, bottom-left of the description panel, 191x191, with a 4 px bevel frame around it. In page
  coordinates (Panel_Desc sits at PAD_SIDE=40, PAD_VERT=44): minimap box (44,376)-(235,567), bevel (40,372) 199x199.
  Background: the bevel is `TKMBevel` default (black, back alpha DEF_BACK_ALPHA, edge alpha DEF_EDGE_ALPHA); no sprite frame.
  Drawn tiles are sepia. Location and colour dropdowns sit to its right (descL = Right + 10).

`src/gui/pages_menu/KM_GUIMenuSingleMap.pas:217-222`
```
      //Minimap preview
      MinimapView := TKMMinimapView.Create(fMinimap, Panel_Desc, 4, 332, 191, 191, True);
      MinimapView.Anchors := [anLeft, anBottom];
      MinimapView.OnMinimapLocationClick := MinimapLocClick;

      descL := MinimapView.Right + 10;
```
`src/controls/KM_ControlsMinimapView.pas:74-82` (aWithBevel creates the bevel first, 4 px larger each side)
```
  if aWithBevel then
    fBevel := TKMBevel.Create(aParent, aLeft - 4, aTop - 4, aWidth + 8, aHeight + 8);
```
`KM_ControlsBase.pas:266-276`: bevel default `Color := COLOR3F_BLACK`; `Paint` = `TKMRenderUI.WriteBevel(AbsLeft, AbsTop, Width, Height, Color, EdgeAlpha, BackAlpha)`.
Our `addBevel` exists (`src/ui/include/kr/ui/widgets.hpp:325`) and is already used on this page (`single_map_page.cpp:94,135`).

- **Observable.** Aspect kept inside the square: longer map side fills it, shorter is centred; texture sampled nearest
  (`ftNearest`); one source pixel per tile. `KM_ControlsMinimapView.pas:97-113` (UpdateSizes), `:92` nearest texture,
  `:246-252` Paint (draws texture; bevel only when texture is 0).

### 1.2 Source of the image: rendered from the map's own data on selection, no stored thumbnail

- **Internal.** `TKMMinimapMission` parses `.dat` + `.map` with a purpose-built light parser each time; no snapshot file.
  `KM_MinimapMission.pas:48-64`
```
// Load map in a direct way, should be used only when in Menu
// aMissionPath - path to .dat file
procedure TKMMinimapMission.LoadFromMission(const aMissionPath: string; const aRevealFor: array of TKMHandID);
...
  fParser.LoadMission(aMissionPath, aRevealFor);
  Resize(fParser.MapX - 1, fParser.MapY - 1);
  for I := 0 to MAX_HANDS - 1 do
  begin
    HandColors[I] := fParser.PlayerPreview[I].Color;
    HandLocs[I] := fParser.PlayerPreview[I].StartingLoc;
    HandShow[I] := fParser.PlayerPreview[I].CanHuman;
  end;
```
- Data used (`src/mission/KM_MissionScript_Preview.pas`): from `.map` per tile only **base-layer terrain id and height**
  (`:71-102`, `fMapPreview[I].TileID := tileBasic.BaseLayer.Terrain; ...TileHeight := tileBasic.Height`): no transition
  layers, no objects/trees. From `.dat` only 17 commands (`:236-240`):
```
  ALLOWED_COMMANDS: array [0..16] of AnsiString = (
    '!SET_MAP', '!SET_MAP_COLOR', '!SET_RGB_COLOR', '!SET_AI_PLAYER', '!SET_ADVANCED_AI_PLAYER', '!CENTER_SCREEN',
    '!SET_CURR_PLAYER', '!SET_HUMAN_PLAYER', '!SET_USER_PLAYER',
    '!SET_STREET', '!SET_FIELD', '!SET_WINEFIELD', '!SET_STOCK',
    '!SET_HOUSE', '!CLEAR_UP', '!SET_UNIT', '!SET_GROUP');
```
- **Observable (what the pixels show).** Each tile gets an *owner* hand (`TileOwner`) from: house build-area footprint
  (`:150-159`), roads, fields, winefields (`:183-189`), stores (+3 road tiles, `:198-205`), non-animal units
  (`:191-196`), group members (`:207-217`). Owned tile = the hand's flag colour (`SET_MAP_COLOR` palette colour, or
  `SET_RGB_COLOR`; default `DEFAULT_PLAYERS_COLORS[I]`, `:161-165,252-253`), flat. `CENTER_SCREEN` gives the hand's
  starting location (`:167-168`); `CanHuman` from SET_HUMAN_PLAYER / SET_USER_PLAYER (`:170-176`).
- **Observable (reveal/fog).** Only tiles *revealed for the chosen location* are drawn; the rest are dark
  (`$E0000000`, i.e. ~88 % opaque black). Revealed = discs of radius `Sight` around that hand's houses/units/groups
  (`:128-139,153,195,215`) plus `CLEAR_UP` (`:219-228`; 255 = whole map). So the preview is the "dynamic fog" look of
  the chosen start, not the whole map.
  `KM_MissionScript_Preview.pas:118-139`
```
  function RevealForPlayer(aPlayerIndex: TKMHandID): Boolean; ...
  procedure RevealCircle(X,Y,Radius: Word);
  ...
    if not RevealForPlayer(fLastHand) then
      Exit;
    ...
    if (Sqr(X-K) + Sqr(Y-I)) <= Sqr(Radius) then
      fMapPreview[(I-1)*fMapX + K-1].Revealed := True;
```
- **Observable (pixel formula).** `KM_MinimapMission.pas:66-94`
```
procedure TKMMinimapMission.DoUpdate(aRevealAll: Boolean);
...
        if not aRevealAll and not Revealed then
          fBase[N] := $E0000000
        else
          if TileOwner <> HAND_NONE then
            fBase[N] := HandColors[TileOwner]
          else
          begin
            //Formula for lighting is the same as in TTerrain.RebuildLighting
            x0 := Max(K-1, 1);
            y2 := Min(I+1, fMapY);
            light := Round(EnsureRange((TileHeight - (fParser.MapPreview[K,y2].TileHeight + fParser.MapPreview[x0,I].TileHeight)/2)/22, -1, 1)*64);
            fBase[N] := Byte(EnsureRange(gRes.Tileset[TileID].MainColor.R+light, 0, 255)) + ...G... shl 8 + ...B... shl 16 or $FF000000;
```
  (`MainColor` = tileset tile's main colour; our `meanTileColors` is the analogue, `src/game/src/minimap.cpp:207-228`.)
- **Observable (sepia).** `KM_Minimap.pas:95-123`: per pixel
  `R2=min(round(.393R+.769G+.189B),255)`, `G2=min(round(.349R+.686G+.168B),255)`, `B2=min(round(.272R+.534G+.131B),255)`,
  each then `Mix(x2, x, SEPIA_VAL)` with `SEPIA_VAL = 0.4` (the helper's argument order decides if 40 % sepia or 60 %;
  verify against a screenshot before pinning), alpha forced to `$FF`. Applied to every pixel including the `$E0` dark
  ones (`Update`: `DoUpdate; if fSepia then ApplySepia; UpdateTexture`, `:126-139`). Sepia is on for all menu pages
  (`TKMMinimapMission.Create(True)`, `SingleMap.pas:124`).
- **Markers.** `MinimapView.ShowLocs := DropBox_Loc.Count > 1` (`SingleMap.pas:532`, default false). Painted when on
  (`ControlsMinimapView.pas:303-331`): allied hands joined by white lines, a circle of radius `fLocRad = 8` in the
  hand's colour at `HandLocs`, then the 1-based hand number in `fntOutline` centred (`T.Y - 6`); only `HandShow` (= can
  be human) hands with a non-zero start. Click inside a circle picks that location
  (`MouseUp :216-229`; handler `SingleMap.pas:837-844`: `fSingleLoc := aLoc; DropBox_Loc.SelectByTag; Update(True)`).
  Single-map `HandTeam` is never set, so no alliance lines on this page.

### 1.3 Timing

- **Internal.** Synchronous on the UI thread, no async. Recomputed in `Update` (`SingleMap.pas:655-700`): guarded by
  `fUpdatedLastListId = mapId and not aForceUpdate`, so once per selection change, again when the location changes
  (`MinimapLocClick` forces) and on colour change. Map file is re-parsed each time. `fMaps.Lock` is held only because the map
  list can be rescanned by a thread; the preview itself is not threaded.
`SingleMap.pas:693-700`
```
    //Set default colour for this location
    DropBox_Color.List.Rows[0].Cells[0].Color := fMaps[mapId].FlagColors[fSingleLoc];
    if DropBox_Color.ItemIndex = 0 then
      fSingleColor := fMaps[mapId].FlagColors[fSingleLoc];

    //Refresh minimap with selected location and player color
    fMinimap.LoadFromMission(M.FullPath('.dat'), [TKMHandID(fSingleLoc)]);
    fMinimap.HandColors[fSingleLoc] := fSingleColor;
    fMinimap.Update;
```
  The chosen player colour replaces only the chosen hand's colour (`HandColors[fSingleLoc]`).

### 1.4 No map selected / errors

- **Observable.** No selection or an invalid row: `MinimapView.Hide` (bevel is a separate control created first with
  `fBevel`; `TKMMinimapView` hides only itself, the bevel stays, `SingleMap.pas:417-424`, `ResetUI :587`). A selected map shows it
  (`:456`). A map with no human-capable location (`fSingleLoc = -1`) hides it and Start stays disabled
  (`:685-690`). `Paint` draws nothing if `MapX*MapY = 0` (`ControlsMinimapView.pas:246`); with texture 0 it draws a bevel.
- **Internal.** No try/except around `LoadFromMission`; a parse failure raises (`'Map file couldn''t be found'`,
  `Script is empty`). The list only holds maps whose .dat/.map exist (`IsValid`), so the case is not reached in practice.
  Unverified whether the bevel (`fBevel`) is hidden together with the view (not found: `TKMMinimapView` has no Hide override
  in the part read; `SetAnchors` forwards anchors only). Mark as **unverified**; check in game or in `KM_ControlsMinimapView.pas` top 1-60.

### 1.5 Other pages (same machinery)

All use `TKMMinimapMission.Create(True)` / `TKMMinimapView(..., True)` (bevel):
`GUIMenuLobby.pas:252,592` (191x191 at (39,4) in the setup panel; `ShowLocs := True`; reveal for all human-usable locs,
`:2658-2659`, `Update(not BlockFullMapPreview)`: author may force a full-map preview); `GUIMenuMapEditor.pas:166,298`
(191x191 at (4,4)); `GUIMenuLoad.pas:86,122` (191x191 at (630,555), but fed from the **save's stored minimap**:
`LoadMinimap(fMinimap)`, `:198`; Hide by default, Show on success) and `GUIMenuReplays.pas:134`. The campaign map
page uses no minimap (background picture, `docs/research/kam-remake/campaign-ui.md:13-14`). In-game and map editor use
`TKMMinimapView` over `TKMMinimapGame` (`InterfaceGamePlay.pas:850`, `InterfaceMapEditor.pas:232`) and the RMG page a 192x132 one.
Only Load (saves) uses a stored image; maps never do.

## 2. Ours

### 2.1 Page code

- `src/menu/src/single_map_page.cpp` (461 lines), header `src/menu/include/kr/menu/single_map_page.hpp` (99).
  The space is deliberately empty: `single_map_page.cpp:111-112`
```
        // Remake's coordinates, relative to the description panel; the minimap's space to the left stays
        // empty until it is built.
```
  Selection flow to hook: `update()` (`:389-400`) on a list select calls `showLocations` then `showSelection`;
  location change `:407-412`; colour change `:413-420`; `restoreSelection :167-183` on open. `selectedMapPath()` `:452`.
  Per entry we already have `content::MapEntry` (`src/content/include/kr/content/map_catalog.hpp:27-36`): `mapPath`,
  `sizeX/sizeY`, and `MapLocations` (canBeHuman, colour kind/palette index) but **not** start positions
  (`CENTER_SCREEN`), tile owners or reveal data. `readMapLocations` takes the already parsed command list
  (`map_locations.hpp:49`); the catalogue scan parses the .dat once and drops the commands
  (`src/content/src/map_catalog.cpp:108-129`), so the preview re-reads the .dat via `data::readMission`
  (`mission_script.hpp:71`) as Remake does.
- Colour helpers on the page already resolve a location's colour: `locationColor` (`single_map_page.cpp:261-274`) and the
  chosen colour `m_chosenColor`.

### 2.2 Our minimap and the dependency graph

- `src/game/src/minimap.{hpp,cpp}` (216 + 577 lines) is game-private (not under `include/`), and **sim-bound**: `renderMinimap(const sim::TerrainView&, TileLook, ...)`, `paintHouses/Units(... const sim::World&)`
  (`minimap.hpp:137-166`). It cannot serve a map that is not a running `sim::World`. Reusable pure pieces (all plain data):
  `meanTileColors` (`:96`), `lightColour` (`:135`, the same `colour + round(light*64)`), `fitFrame`/`MinimapFit` (`:62-70`),
  `kindColors`. Their definitions live in game, so the menu cannot call them.
- After P0 the panel part is a ui widget: `ControlKind::Minimap`, `UiTree::addMinimap(Box, ControlId)`
  (`src/ui/include/kr/ui/widgets.hpp:384`, `widgets.cpp:210-212,1345-1350`): `list.image(box)` stretches the renderer's
  **single dynamic image** over the box (square, nearest), then draws view edges from `m_minimapEdges`. The dynamic image is one slot,
  `UiRenderer::setDynamicImage(w, h, rgba)` (`src/render/src/ui_renderer.cpp:525-546`), fed by `GameUi::setMinimapImage`
  which only accepts `side == minimapImageSize()` = 176 * rasterFactor (`game_ui.cpp:257-263`, `game_ui.hpp:98-105`).
  In the menu nothing sets it; `GameUi::drawMenu` (`game_ui.cpp:307-311`) just draws the list. The image is idle while a menu shows (the HUD
  minimap is only fed in a match, `match_screen.cpp:675`).
- Dependency rule, `docs/architecture/overview.md:54-55` (module table):
  `menu`: DEPS `core platform data render ui content` ("niczego nie czyta ze stanu symulacji"); `game` may use all. Actual
  `src/menu/CMakeLists.txt:2`: `DEPS core platform data render ui content`. So **menu must not use `game`'s minimap nor `sim`**; it may
  use `data` (map/mission parsers, `house_dat.hpp`, `unit_dat.hpp`) and `content`. Menu does not hold the tileset: colours reach it by
  constructor argument like `importData` (`menu.hpp:46-51`); the game builds them already (`startup_assets.cpp:171-174`).
- Cost of reading a map for a preview: `data::readMap` parses the whole file into `MapFile{tiles: vector<MapTile>}`
  (`map_file.hpp:82-97,135`); a MapTile is ~30 bytes with 3 layers, max 256x256 = 65 k tiles ~ 2 MB, parse of the
  fixed-size-ish records is a few ms (**unmeasured estimate**; nothing here is run). The .dat is small text. One
  render pass is O(tiles) + O(objects): trivial at click rate. `readMapSize` (header only) is what the catalogue uses today
  (`map_catalog.cpp:109`), so a preview adds the full parse once per selection/location change; cache the last map's
  parse (key: path) so location/colour changes re-run only the cheap .dat pass.

### 2.3 Who owns what (proposal, no change to the module graph)

| Piece | Module | Why |
|---|---|---|
| Pure generator `renderMapPreview(MapFile, commands, hand, colours, ...) -> RGBA` (terrain light, owner tiles, reveal, sepia) | `content` (`src/content/src/map_preview.cpp`) | content already depends on core, data, sim; unit-testable headless; the menu already depends on content |
| Tile main-colour table, house footprint/sight, unit sight passed in | built by `game` at startup, handed to `Menu` ctor | same way `importData` is passed; no new edge |
| Page: bevel + minimap widget, selection hook, markers | `menu` | page code |
| Upload of the image to the renderer | `game` (`GameUi::drawMenu` / a `setPreviewImage`) | only `game` owns `UiRenderer`; menu exposes `previewImage()` (side, rgba, generation) |

**Needs a module-dependency change: no.** `content` -> `menu` -> `game` edges already exist. Two items the owner
may want to decide: (a) the generator needs house build areas and unit sight, which sit in data
(`house_dat.hpp` has a 10x10 `buildArea` "ignored by KaM Remake, which uses PlanYX"; Remake's preview uses the
footprint `BuildArea` 4x4 from `gRes.Houses`), so the footprint table must come from the same source the sim uses for house
footprints (the slice must locate it; not mapped here); (b) the dynamic image is one shared slot sized for the HUD
minimap, so `setMinimapImage`'s fixed-size check needs relaxing to a second size (191 * raster) for the menu, or the preview should
use a distinct image slot.

## 3. Fix plan and room for the owner's direction

### 3.1 Match Remake now (3 slices)

1. **Generator** (`content/map_preview.{hpp,cpp}` + test): input = `MapFile` (base terrain id + height), the .dat command
   list, per-tile colour table, hand to reveal for, own colour; output = tile-resolution RGBA (`sizeX-1` x `sizeY-1`,
   Remake `Resize(MapX-1, MapY-1)`), plus the start positions/colours/can-human list. Behaviour 1:1 with section 1.2
   (17 commands, owner tiles, reveal discs, `$E0000000`, light formula, sepia). Test: a tiny .map/.dat fixture;
   determinism not required (menu only), but pin the light and sepia numbers.
2. **Page integration**: add bevel `(kPadSide, kPadVert+328)` 199x199 and `addMinimap` 191x191 at
   `(kPadSide+4, kPadVert+332)`; call generator in `showSelection`/location/colour changes; hide the widget (keep or hide the bevel per 1.4)
   for no selection or no human location; `Menu` exposes the image; `Shell/GameUi` uploads it; relax the size check.
3. **Markers and click**: circles with numbers at start positions when more than one location, click picks the
   location. Needs a ui draw primitive (circle) or sprites plus labels (`fntOutline`); the circle is a new drawing
   element, so ask the owner whether a pixel circle drawn into the image suffices (no new graphics asset; CLAUDE.md "Never").

### 3.2 Room for the future (thumbnail per map, author override, hidden start under dynamic reveal)

- Keep the preview behind one seam: `MapPreview { width, height, rgba, startLocations[] }` returned by a
  `MapPreviewSource` (menu asks for `(map entry, location, colour)`). Today the source is the live generator (3.1.1).
  Later sources slot in without touching the page: (a) a stored thumbnail per map (file beside the `.map`, fixed
  size and aspect, written by the editor on save through the same generator at a fixed reveal), (b) an author picture that
  overrides it. Page code only draws the returned image; the thumbnail format is fixed-size/aspect, so the widget then
  needs no fit logic.
- Hiding the player's start under dynamic reveal: Remake already draws only the area revealed for the chosen hand
  (1.2) and hides everything else; the home start is *revealed* by design. A future option is a generator flag "reveal
  nothing / only coarse region" and `ShowLocs` off for the chosen hand; it is a parameter of the generator, not a
  structure change. For a stored thumbnail, the reveal choice must be baked per location or the thumbnail must be reveal-free
  (whole map, no owners), which differs from Remake; this is the owner's design call.
- Remake itself has precedent for "author controls the preview": `BlockFullMapPreview` in the lobby
  (`GUIMenuLobby.pas:1919,2659`), and `Load` shows a stored image (`GUIMenuLoad.pas:198`).

## 4. Sizes for the implementation slice (read/write, lines; sonnet 150k = ~88k fixed + ~40k build, ~22k left)

Measured file lengths: `single_map_page.cpp` 461, `single_map_page.hpp` 99, `menu.cpp` 263, `menu.hpp` 155,
`game_ui.cpp` 364 (only ~40 lines read), `game_ui.hpp` 172 (~30 read), `shell.cpp` 848 (~60 read around `openMenu`
`:526`), `map_catalog.cpp` 135, `map_locations.cpp` 93, `map_file.hpp` ~140, `startup_assets.cpp` 212 (~60 read).
The whole thing in one agent does not fit the ~22k line budget with context to spare. Cut along seams:

| Slice | Read | Write | Fits |
|---|---|---|---|
| S1 generator + test (content) | ~450 (map_file.hpp 140, map_locations.cpp 93, mission_script.hpp 73, minimap.cpp excerpts ~120, this note) | ~330 (cpp ~220, hpp ~50, test ~60) | yes |
| S2 page + Menu + upload | ~900 (page 560, menu 420 of 418 touched parts, game_ui/shell excerpts ~130) | ~140 | yes, tight |
| S3 markers + click (+ ui primitive if chosen) | ~600 | ~160 | yes |

Estimates by line count; no code was run. Risk: S1's house footprint and unit-id to type mapping source (not located
here); if it is not in `data`, S1 grows by ~150 read.

## 5. Unverified / not done

- Whether the bevel hides with the view (1.4); sepia mix direction (1.2). Remake was not run (forbidden).
- House footprint (`PlanYX`/`BuildArea`) source in our data; original unit/house id to type tables for the .dat's numeric ids
  (`original_map.cpp` has them in 604 lines of mission loading; not read in full).
- No timing was measured.
