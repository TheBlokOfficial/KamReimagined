# Remake minimap and tile ownership

Quick research, sessions 146-147, Remake r16397 reference copy `c24539f`. Paths under `kam_remake_ref\src`; `CV` =
`controls\KM_ControlsMinimapView.pas`, `VP` = `gui\KM_Viewport.pas`, `GP` = `gui\KM_InterfaceGamePlay.pas`, `MG` =
`minimap\KM_MinimapGame.pas`, `FW` = `game\KM_FogOfWar.pas`. Changelog after r16397 (`Changelog.txt:17-21`) has no
minimap, fog or alert entry. Not covered: `FindCornField`.

**Rendering.** One pixel per tile in an RGBA array, power-of-two texture (Internal; `minimap\KM_Minimap.pas:23-25`,
`CV:126-145`). Panel 176×176 at (10,10) of the main panel (`GP:850`). Aspect kept: the longer axis fills the panel,
the shorter is scaled and centred, non-integer stretch (Observable; `CV:97-113`). Updated every 10 ticks and on fog,
spectator or colour-mode change (Observable; `GP:4269-4271,1851,1945`).

**What it draws** (Observable; `MG:96-139`), by priority:

| # | Tile | Colour |
|---|---|---|
| 1 | Owned tile (house, road), not a corn or wine field | owner's flag colour |
| 2 | Owned road with a non-animal unit on it | unit owner's colour |
| 3 | Unit | animal: its minimap colour; other: owner's colour |
| 4 | Else | terrain `MainColor` of the base tile, lit and fogged |

Corn and wine fields are not drawn (:112-114). Fog value 0 is black. Rows 1-3 skip light and darkening.

**Player colours.** 26 entries in `common\KM_Defaults.pas:913-941`; grey-ish: Grey `#838383`, Light brown `#906666`,
White, Black `#1B1B1B`. Multiplayer teams: Red, Orange, Yellow, Neon green, Sky blue, Pink (:944-951).

**Tile ownership.** `TileOwner` (`terrain\KM_TerrainTypes.pas:116`) has no gameplay reader (winemakers, road and field
placement, walking, AI ignore it: `KM_Terrain.pas:2452-2488,4852-4863`). Read for the minimap, editor overlays, mission
save, hand deletion (:2353-2388) and script queries (`KM_ScriptingStates.pas:3703-3745`). Our `sim` stores no owner on
finished roads or fields; only plans carry a hand.

## View rectangle

Axis-aligned **rectangle** in tile space (no trapezoid, no iso skew), white `$FFFFFFFF`, 1 px, drawn over map and
alerts (Observable; `CV:249-300`). Hidden when its area is 0 (:273).

- **Rect** (`VP:281-287`): `L = round(posX - (clipW/2 - viewLeft + toolbarW)/zoomedCell) + 1`, `R` with `+`, `T/B =
  round(posY -/+ clipH/2/zoomedCell) + 1`, clamped to 1..map; `zoomedCell = CELL_SIZE_PX*zoom`; map area only. No
  top pad or tree margin (the render clip `VP:261-277` has them). Observable.
- **Outline** (`CV:275-298`): `zbRestricted` draws a closed `WriteOutline`; other modes (default `zbFull`,
  `settings\KM_GameSettings.pas:432`) draw 1-4 separate lines, an edge dropped where the camera view reaches past the
  map (`VP:291-301`). Observable.
- **Zoom modes** (`VP:201-246`): restricted keeps the whole view inside the map; full clamps the view to the map even
  if larger; loose lets the centre reach 0..map-1. Observable.

## Mouse input

- **Left press or drag** (`CV:178-198`): each press or move with left held sets the view **centre** to the tile (`GP:737-743`),
  clamped by the zoom mode; ignored in a cinematic. Tile = `trunc((x-left-offset)*(mapX+1)/paintW)`, clamped 1..mapX
  (`CV:154-158`). Observable.
- **Right click** (`GP:746-784`), SP/MP only (not replay or spectate), not while placing a beacon: a selected own army
  group that can take orders and `CanWalkTo` the tile gets a walk order (direction none) with its move voice; a selected
  Barracks, Town Hall or Woodcutters gets its rally or cutting point if a walking route exists from below its entrance,
  else the "cannot place" sound. Nothing else (no pan, no ping). Observable.
- **Wheel**: no handler on the minimap; it zooms the game map around the map cursor (`gui\KM_InterfaceGame.pas:564-590`).
  Observable.
- Disabled panel (cinematic, `GP:1519-1533`) gets a 50% dark bevel (`CV:333`).

## Colours and fog

- **`MainColor`** is per base tile **type** (256 `rxTiles` sprites), no data file: mean RGB of all sprite pixels,
  rounded, computed at load (`res\KM_Resource.pas:187-188`, `res\KM_ResSprites.pas:1234-1261`). Only
  `BaseLayer.Terrain` is read (`MG:135`); overlays and transitions ignored. Internal.
- **Animals**: hard-coded table by unit type (`res\KM_ResUnits.pas:410-419`, "can be tweaked"), literals `$BBGGRR`
  (pixel array is ABGR, `MG:136-138`): Wolf `B0B0B0`, Fish and Watersnake `B08000`, Seastar and Duck `80B0B0`, Crab
  `00B0B0`, Waterflower `B080B0`, Waterleaf `00B000`. Observable.
- **Light** is per tile from one vertex, `RenderLight` at the tile's own (X,Y) (`MG:133`) =
  `clamp((h(X,Y) - (h(X,Y+1)+h(X-1,Y))/2)/22, -1, 1)`; water tiles `clamp(l*1.3+0.1, -1, 1)`; map-edge vertices `-1`
  (`terrain\KM_Terrain.pas:4551-4575`, `Defaults.pas:19`). Observable.
- **Pixel** (`MG:130-138`), per channel clamped 0..255: `c = MainColor + light`, `light = round(RenderLight*64) -
  (255 - fow)`; on the outer ring `light = 255 - fow`. Additive grey, ±64 from relief, not a multiply. Observable.
- **`fow`** = max over the tile's four corner vertices, 0 outside 1..map-1 (`FW:414,457-474`); 0 means black.
  Vertex `F` 0..255 (`MIN 80, ACT 160, MAX 255, DEC 12`, `FOW_PACE 10`; `Defaults.pas:531-535,18`):
  - **Static fog** (default, `game\KM_GameParams.pas:130`): `F>=80` gives 255 else 0 (`FW:395-398`), never decays. So
    **explored-not-visible tiles look identical to visible ones** on the minimap: black or lit only. Observable.
  - **Dynamic fog** (MP server option, `KM_GameApp.pas:1201`): `F>=160` gives 255 else `F*256/160`; F drops 12 per 10
    ticks outside sight (`FW:389-393,554-594`), so remembered tiles darken gradually toward black. Observable.

## Other content

| Item | Finding | Tag |
|---|---|---|
| Alerts | After the map, under the rect, at the tile with inset 4: `rxGui` picture tinted team colour, alpha a 1 s triangle wave in wall-clock time (`CV:254-267`) | Observable |
| Beacon | `rxGui` 54, always shown until expired: 80 ticks, max 5 per owner, 400 ms cooldown (`notifications\KM_Alerts.pas:12-13,114,152-176,294-328`, `Defaults.pas:353`) | Observable |
| Placing | Key `kfBeacon` arms it (cursor, `ClickableOnce`); next minimap click or map click places it, right click cancels (`GP:2245-2267,3328-3336,3888`). Default key not found | Observable |
| Fight alert | `rxGui` 53, 50 ticks, merged per owner+asset within 12 tiles; hidden 20 updates after the camera sees it, then repeats with voice every 20-40 updates (update each 10 ticks) (`KM_Alerts.pas:195-257,346-364,411-427`) | Observable |
| Map edge | No frame; the outer ring uses the edge light rule above | Observable |
| Colour mode | `pcmDefault` flag colour; `pcmAllyEnemy` self red, ally yellow, enemy cyan (`Defaults.pas:1071-1073`, user-set); `pcmTeams` team colour (`hands\KM_Hand.pas:1020-1036`). Toggle: key `kfPlayerColorMode` cycles all three (`GP:3433-3437`), radio in game Options (`gui\pages_common\KM_GUICommonOptions.pas:467-473`) and replay panel (`GP:1183-1191`); refreshes at once (:798-812). Global setting | Observable |
| Start markers | Numbered circles only in lobby, RMG and single-map screens (`ShowLocs`), not in game (`MG:43-48`) | Observable |

## Panel surroundings

Main panel (`GP:847-853`): `Sidebar_Top` `rxGui` 407 at (0,0) 224×200, `Sidebar_Middle` `rxGui` 554 at (0,200) 224×168
(hidden without the swords row, :984,995), minimap 176×176 at (10,10) over the top frame, no extra bevel; controls
panel below (:995). Speed clock (`rxGui` 556+, 16 frames) at (232,8) 67×65 beside it (:855-870). Non-square maps leave
bands where the sidebar graphic shows. Observable.
