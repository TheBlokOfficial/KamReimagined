# Construction rendering in KaM Remake (r16397)

Sources: `src/render/KM_RenderPool.pas` (RP), `src/render/KM_RenderTerrain.pas` (RT), `src/hands/KM_Hand.pas`, `src/terrain/KM_Terrain.pas`, `src/houses/KM_Houses.pas`, `src/hands/KM_HandConstructions.pas`, `src/units/tasks/KM_UnitTaskBuild.pas` (all under `D:\Projekty\kam_remake_ref`). Changelog top section (`Changelog.txt:17-47`): the only construction-related entry is "Fixed fences not disappearing when building progress is added by a script" (`:29`, r16397) and does not change rendering. Nothing after r16397 touches this area. Cross-refs: `house-render.md`, `tile-overlays.md`, `sprites-houses.md`, `gui-gameplay-layout.md`. Tags: **O** Observable, **I** Internal.

## 1. Placement preview (cursor)

Entry: `RenderForegroundUI` (RP:1649-1727), drawn after the world, per `gCursor.Mode`. No ghost house sprite is drawn in house mode. **O**

| Mode | Valid | Invalid | Src |
|---|---|---|---|
| House (`cmHouses`) | per build-area tile: cyan wire square (`icCyan`=$FFFFFF00, RGBA bytes) on plain tiles, GUI sprite 481 (`TC_ENTRANCE`) on the entrance tile | GUI 479 (`TC_BLOCK`, red X) per blocked tile; 480 (`TC_BLOCK_MINE`) for gold/iron mine tiles; 482 (`TC_BLOCK_ENTRANCE`) on a blocked entrance tile | RP:1461-1476, Defaults:714-718, Terrain:3048-3114 |
| Road / corn / wine | cyan wire square on the cursor tile | GUI 479 on the cursor tile (also when the drag is in erase mode) | RP:1680-1693 |
| Erase (in-game) | cyan wire square if tile has own fake field plan, own house plan or own house | GUI 479 | RP:1670-1679 |
| Any mode except houses, tile under fog (revelation 0) | n/a | GUI 479 | RP:1662-1664 |

- Marks come from `GetHouseMarks`: build area is the 4x4 `BuildArea` mask, tile = `(loc.X+K-3-EntranceOffsetX, loc.Y+I-4)`; a cell value 2 is the entrance, 1 plain. **O**
- Terrain tile is OK if `tpBuild` passable (mines: `CanPlaceIronMine`/`CanPlaceGoldMine`). A blocked tile also paints GUI 479 on every neighbouring tile (8-neighbourhood) that is `tlFenced/tlDigged/tlHouse`. **O** (Terrain:3083-3095)
- Hand layer then forces 479/482/480 on tiles that are unrevealed (fog), hold an own or allied field or house plan, and 479 on neighbours (8-neighbourhood) of an allied/own house plan. The first-storehouse placement uses initial revelation instead of current. **O** (Hand:1906-1948)
- Wire squares: `RenderWireTile`, default line width, inset 0. Sprites placed with `RenderSpriteOnTile`: tile centre plus pivot, on terrain height, skipped under fog (RP:1435-1446). **I**
- Wire outline (TC_OUTLINE=0) marks are never replaced by a block mark on the same tile (`MarkPoint` skips duplicates; `BlockPoint` replaces). **I**

## 2. Plans and sites in the world

Draw order inside the terrain pass (RP:314-324): base terrain, then `RenderFences` (fences from terrain state), then `RenderPlayerPlans` (field markups, house plan ropes). Sprite pass later: tablets (RP:504-516), then houses/units. Both fence and plan layers draw only when the "overlays" layer is on. **I**

| Thing | Drawn as | Visibility | Src |
|---|---|---|---|
| House plan (placed, no worker yet) | Rope outline: rope textures GUI 105 (N/S edges) and 117 (E/W edges) on every boundary edge of the build area, drawn on top of fog | Owner and allies only; replay/spectator: all hands (or the followed hand) | RT:891-902, 1353; RP:1345-1381 |
| House plan tablet | GUI sprite `TabletIcon` of the house type (per-house id, see `gui-gameplay-layout.md`/house data) at (loc.X+EntranceOffsetX, loc.Y), as a regular sprite (sorted with objects), offsets `-0.25` x, `-0.55` y relative | Owner and allies | RP:698-712, 504-516; Hands:921 |
| Site being dug (worker digging cells, `tlFenced` then `tlDigged`) | Wood fence ("WIP planks") on the outer edge of fenced/dug tiles: GUI 463 (N/S), 467 (E/W); edges between two fenced/dug tiles are omitted, so the fence is the outline of the whole region | Everybody who can see the tile (normal fog rule `TileHasToBeRendered`), not only owner | RT:864-887, 1352; Terrain:5007-5057 |
| Road plan | markup texture GUI 105 as two quads per tile (not the fence), same sprite as the house-plan rope; see `tile-overlays.md` | Owner and allies, on top of fog; includes "fake" (just-clicked, pre-network) plans, and hides locally deleted ones | RT:1412-1439; RP:1366; HandConstr:437-457 |
| Corn plan | markup GUI 107 (same quad layout) | same | RT:1414 |
| Wine plan | markup GUI 108 | same | RT:1414 |
| Field/wine built (tile state) | permanent fence: corn GUI 461/465 (stones), wine 462/466 (wood), only on edges to non-field tiles | Everybody (fog rule) | RT:1354-1355; Terrain:5011-5014, 5029-5033 |

- Digging order (Observable): worker walks to a cell, 4 passes of dig animation (`SetActionLockedStay(11, uaWork1)` x4 phases 3-6), flattens terrain on phases 4-6, sets the cell `tlDigged` and removes objects; the entrance cell becomes road. After the last cell the worker walks out and the house is "ready to build". `KM_UnitTaskBuild.pas:726-756`. **O**
- Plan to site: the plan is cancelled and the house object is created (`AddHouseWIP`) at phase 1 (UnitTaskBuild:705-716), fences start as `tlFenced` for the whole footprint (Terrain:4641), so the fence appears before digging. **O**
- Plan rope removed when the house object appears; fence set persists through wood phase; when stone starts the tile lock becomes `tlHouse` (UnitTaskBuild:877-878), which is not a fence kind, so the fence vanishes at the wood-to-stone switch. **O** (inferred from `GetFenceType` Terrain:5017 listing only fenced/digged)
- Build state `hbsNoGlyph`: house renders nothing (no sprite) (Houses:2402). **O**

## 3. House under construction

`TKMHouse.Paint` (Houses:2395-2431), `AddHouse` (RP:760-824), `RenderSpriteAlphaTest` (RP:1246-1342).

Progress formula (units: 5 per hammer hit, 50 per ware; `fBuildingProgress`): **O**
- Wood: `woodStep = progress / 50 / WoodCost`; stone: `stoneStep = (progress/50 - WoodCost) / StoneCost`; wood state draws `AddHouse(wood=woodStep, stone=0)`, stone state `AddHouse(1, stoneStep)`. Wood to stone when `progress = WoodCost*50`, done at `+StoneCost*50` (Houses:1254-1260).
- One ware = 10 hammer hits = 1/WoodCost of the wood fraction (steps in jumps of 5/(50*cost)).
- Hit timing (worker, 5 hits per spot then moves): `KM_UnitTaskBuild.pas:866-899`, `IncBuildingProgress` called at phase 3 of the swing, i.e. on hammer impact. **O**

Layers (back to front, sprite pass; sprites ids from `sprites-houses.md`): **O**
1. Wood sprite `WoodPic+1` (rxHouses), revealed by `woodStep`.
2. Stone sprite `StonePic+1`, revealed by `stoneStep`, over the wood. While stone < 1 the wood sprite is still drawn fully, minus stone-covered pixels.
3. Build supply sprites (delivered, unused wares): wood ids `260 + count - 1`, stone ids `267 + count - 1` (rxHouses), position = house loc + per-house `BuildSupply[kind, count].MoveX/MoveY` (px/40), y reduced by terrain height (RP:716-743). Drawn from the first moment, also when progress is 0.
4. When both steps are 1, only the stone sprite is drawn (no alpha test); normal finished-house drawing starts (`house-render.md`). Snow: only fully built.

Reveal mechanism: not a geometric clip. Each house sprite has an alternate "Alt" texture whose alpha channel encodes the build order; pixel visible if `mask alpha > 1 - progress` (`glAlphaFunc(GL_GREATER, 1 - progress)`), written to a stencil buffer, then the real sprite is drawn only where stencil = 1. With wood+stone together the stone mask uses `GL_DECR`, so wood is drawn only where stone is not yet drawn. **I** (RP:1265-1339). Exact reveal direction is therefore in the asset masks (Alt textures from the rxHouses data), not in code: **unverified**, needs an asset check (generate masks from sprite alpha data).
- `progress = 0` draws nothing for the house sprite (skipped, RP:1253) but supply still draws. **O**
- Fog: skipped if tile vertex revelation under minimum (RP:1257).
- Other elements: no house flag, no work animation, no smoke, no ware stacks while under construction (those are in the `else` branch of Paint). **O** No health bar logic here. Selection outline via `RenderHouseOutline` (RP:1407-1432) applies to sketches too: line loop of the house outline, colour per entity (default cyan). **O**
- Worker: hammer animation `uaWork` (5-frame start, 6-frame hit/end, phases 2-3), facing the house (`Direction := fBuildFrom.Dir`), standing on a random cell around the house; repair uses the same. Dig is `uaWork1` (11 frames per phase). Unit sprite ids are in the unit tables, not decided in the render file. **O**

## For the design

G2 must keep:
- No ghost sprite while placing: cyan wire squares plus GUI 481 on the entrance, 479/480/482 on blocked tiles, plus 479 on neighbours of an obstacle; 479 on a fogged cursor tile.
- Plans visible only to owner (and allies) and drawn over fog; fences visible to anyone who sees the tile.
- Plan ropes (GUI 105/117 per outline edge), the tablet sprite on the plan, wood fences (463/467) over dug region outline, removal at the wood-to-stone switch.
- Wood/stone as two reveal masks driven by the 5/50 progress formula; supply sprites 260.. and 267.. drawn from the start; no flag/animation until done.
- Field and road plan quads (105/107/108), erase mode cyan/479.

## 4. Build reveal mask

Paths under `D:\Projekty\kam_remake_ref`. Detail of the formula is also in `sprites-houses.md` (Polish, section on the body mask).

**Source (Internal).** The Alt texture is not computed in the game. It is the per-pixel 1-byte `Mask` of the house body sprite, stored in the rxx: flag byte `HasMask`, then width*height mask bytes (`src/res/KM_ResSprites.pas:828-830`). The Alt texture is the second atlas ("Mask" type) built from that array (`KM_ResSprites.pas:262`, `:1349-1350`; `Alt` comment at `:234`).
- The mask is baked offline by the RXX packer for `rxHouses` only: `AdjoinHouseMasks`, then `GrowHouseMasks` (`Utils/RXXPacker/KM_RXXPacker.pas:117-123`).
- `AdjoinHouseMasks` (`src/res/KM_ResSpritesEdit.pas:403-443`): per house, two layers, wood (`WoodPic`, steps sprite `WoodPal`, `WoodPicSteps`) and stone (`StonePic`, `StonePal`, `StonePicSteps`). For each pixel of the steps sprite (a separate original sprite, aligned by pivot difference), `Alpha` = low byte of its decoded colour (its palette index, i.e. a build-step number `v`); `Mask = 255 - Round(v / Steps * 255)`. The steps sprite is then emptied (`Flag := 0`, `:441`), so it is absent from the rxx.
- `GrowHouseMasks` (`:447-478`): every mask pixel = 255 takes the minimum of its 4 neighbours, one pass in the shadow direction (x+, y-). Reason: blurred shadow edges. Pixels outside the steps sprite stay 0 in the array (not assigned) and are still shown only where the sprite itself has colour.
- For house body ids > 400 the same array also carries team-colour mask values (`:149-167`); see `sprites-houses.md` risk note.

**Reveal shape (Observable, partly unverified).** Pixel with step number `v` shows once `progress > v/Steps` (`GL_GREATER` against `1 - progress`, `KM_RenderPool.pas:1265-1339`). So pixels with low `v` appear first, high `v` last, in `Steps` discrete bands; the order is whatever the original artists painted in the steps sprite, not a code rule. Wood and stone use the same rule with their own sprite and step count; stone is drawn over wood and removes it where revealed (section 3). Whether "low v" is the bottom (foundation first) is the expected but **unverified** result: it needs a look at the decoded steps sprites; they exist only in the original `.rx`, not in the installed `Houses.rxx` (`D:\Gry\KaM Remake Beta r16397\data\sprites\` has `Houses.rxx`, `Houses.rxa`, `Houses_a.rxx`; no separate mask file).

**Our importer.** The rxx reader reads the mask byte array generically as `teamMask` (`src/data/src/rxx_file.cpp:170-179`, `src/data/include/kr/data/rxx_file.hpp:61-63`) and the atlas uploads it as an R8 texture (`src/render/src/sprite_atlas_gl.cpp:40-42`). No build-mask handling, no `WoodPicSteps` use, no `build_mask` output: absent in `src/data`, `src/render`, `tools`. The needed data is already in the rxx; only interpretation is missing: decoded `v = (255 - mask) * Steps / 255`, or use the mask directly as alpha threshold: visible if `mask/255 > 1 - progress`.

Open questions:
- Reveal direction per house (which part first) is in the mask values; verify by dumping masks of a few houses (e.g. Sawmill) as PNG. Mechanism and source are settled (section 4).
- Whether the render-only fence removal at `tlHouse` matches the original (inferred).
- Allied visibility only matters for multi-player; single-player can skip allies.
- Real-time sprite sorting of tablet versus house sprite is decided by the render list sort (`gX,gY` ground key at RP:791-792).
- Screenshots of the original not available: colour of the wire is from code ($FFFFFF00).
