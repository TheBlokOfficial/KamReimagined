# UD map: players and minimap (owner-remarks rows 14-18)

Researched 2026-12-22 on `main` at `e7b25d9e`. `R:` = `D:\Projekty\kam_remake_ref\src` (r16397, read only). Sizes are estimates.

## 14. Start marker

**Remake (observable)**
- Start screen: GUI sprite 391, tinted with the player's flag colour, on the tile (`R:\maped\KM_MapEditor.pas:1151`), for every player with assets (`:1143-1144`), plus a flat rectangle in that colour from (x-3, y-2.5) to (x+2, y+1.5) (`:1148-1150`).
- While placing: only a ghost of 391 follows the pointer, no tile outline (`R:\render\KM_RenderPool.pas:1504`, `:1724`). A red X shows on unrevealed tiles (`:1662-1664`).
- Placement: x = tile - 0.5 + pivot.x/40, y = lifted height at the tile centre - pivot.y/40 (`R:\render\KM_RenderPool.pas:1442-1445`). The button icon is 391 too (`R:\gui\pages_maped\player\KM_GUIMapEdPlayerView.pas:57`).
- Fog reveal marker: sprite 394 in the flag colour plus a circle of the reveal radius (`R:\maped\KM_MapEditor.pas:1126-1130`; ghost `R:\render\KM_RenderPool.pas:1486-1492`); button icon 394 (`KM_GUIMapEdPlayerView.pas:46`).

**Ours**
- Banner: sprite 249, team tinted (`src/game/src/editor/players_page.cpp:223`, `:230-247`), only while the players page is shown (`src/game/src/editor/side_column.hpp:61-66`).
- Tile outline: `StartTool::drawCursor` (`players_page.cpp:92-97`); it is the only pointer mark here (`src/game/src/editor_screen.cpp:619-632`).
- We have no editing or drawing of reveals (`clearUps`).

**Change** (read ~300, write ~25)
1. `players_page.cpp:223` 249 -> 391; keep `spriteWithTeam` and the placement formula.
2. Delete the `StartTool::drawCursor` override (`players_page.cpp:92-97`, `players_page.hpp:24`); the base does nothing (`map_tool.hpp:68-70`).
3. Ghost as Remake: pass the hovered tile (when picking) through `addMapSprites` to `addStartFlags` (`editor_screen.cpp:616-618`).

Not verified: how 391 looks and whether our pivot sign fits it (ours adds `pivotY`, Remake's formula subtracts it in its own coordinates); check by eye. The rectangle was not asked for: recommend leaving it out.

## 15. Lobby markers on the editor minimap

**Where they are**
- Drawing is already generic, in `content`: `drawMapPreviewMarkers` (white team lines, discs, numbers) (`src/content/src/map_preview.cpp:792-820`), `teamLinks` = spanning tree per team (`:742-790`); API `src/content/include/kr/content/map_preview.hpp:84-159`.
- Only the marker list is lobby code (`src/menu/src/lobby_setup_panel.cpp:331-369`); the call is `GameUi::drawMenu` with the Outline font and atlas set (`src/game/src/game_ui.cpp:362-372`).
- Lobby positions: `CENTER_SCREEN` of each human-capable location, none at (0,0) or without one (`lobby_setup_panel.cpp:333`; `map_preview.cpp:64-66`, `:131-134`). There is no fallback. Remake's preview uses the same point (`R:\minimap\KM_MinimapMission.pas:60-62`).

**Share** (read ~500, write ~60)
1. Add to `GameUi` a method wrapping `drawMapPreviewMarkers` with its font, atlas set and `rasterFactor` (as `game_ui.cpp:367-369`).
2. In `MinimapView::handle` (`src/game/src/editor/minimap_view.cpp:34-40`) build markers from the document: each player with a start -> `{tile = start, color = playerColors[p], location = p, alpha 255, team}` (`PlayerSettings`, `src/mapdoc/src/players.cpp:129-134`). Draw over a square `MapPreviewImage{side, side, rgba}` with `source.width/height` = map tiles. No change to `content`.
3. Refresh trap: a new start or team does not raise `m_mapChanges` (`editor_screen.cpp:536-539` counts only colours, terrain and entities), and the image is redrawn only then (`minimap_view.cpp:34`, `minimap_refresh.hpp:16-23`). Keep the last marker list and redraw when it differs.

Positions: the player's start; without one, no circle (as the lobby; a storehouse fallback would show a start the map does not have). The lobby skips non-human locations; recommend the editor shows every player with a start.

## 16. Citizens on the minimap

- **No switch was found**, contrary to the remark "the switch exists, off". The filter is hard-coded: `!sim::isWarrior(...) || unit.insideHouse` (`src/game/src/minimap.cpp:403-406`). The layer switch `Minimap::setLayers` (`minimap.hpp:214-215`) has no caller, and the units layer is on by default (`:225`). No key in the settings file or `assets_src/ui/minimap.json` mentions citizens.
- Remake shows them: any unit tile takes its owner's colour, also on an owned road (`R:\minimap\KM_MinimapGame.pas:105-124`).
- Change: replace the `isWarrior` test with "not an animal" (animals have their own layer, `minimap.cpp:374-385`); drop the comment; update deviation 66 (`docs/design/deviations.md:32`, Polish) and `docs/design/minimap.md:53`.
- Effect: one `Minimap` class serves match, spectating and editor (`match_screen.cpp:1033-1042`, `minimap_view.cpp:37`). Own and allied citizens always show, enemy ones on visible tiles (`minimap.cpp:408-410`); spectator and editor show all. Nothing in settings, save or hash.
- Cost: read ~60, write ~5. Units paint over roads (`minimap.cpp:457-461`), so busy roads will be covered, which was the reason for the deviation.

## 17. Road ownership

**Remake**
- Owner is per tile (`TileOwner`, for houses, roads, fields: `R:\terrain\KM_TerrainTypes.pas:116`), set when a road is laid (`R:\terrain\KM_Terrain.pas:2222`, `:2410-2414`) and painted in the flag colour on the minimap (`R:\minimap\KM_MinimapGame.pas:105-115`) and the menu preview (`R:\mission\KM_MissionScript_Preview.pas:183-189`).
- Script roads have the mission's player (`R:\mission\KM_MissionScript_Standard.pas:456`); roads saved as neutral overlay in `.map` have none (`R:\terrain\KM_TerrainUtils.pas:86-91`).
- Land is cleared only by the map editor's player removal (`R:\maped\KM_MapEditor.pas:616` -> `R:\hands\KM_HandsCollection.pas:357`); no defeat path calls it, so a beaten player's roads keep their colour.

**Ours**
- No per-tile owner exists: `FieldEntry` has none (`src/sim/include/kr/sim/world.hpp:58-65`), `MissionField` has none (`original_map.hpp:158-164`). Plans have `hand` (`plan.hpp:36-38`) but die when work starts (`build_field.cpp:52-65`).
- Roads are written at: builder's last step (`build_field.cpp:257`, owner = the builder), house site entrance (`build_dig.cpp:99`), `world_houses.cpp:613`, mission import (`mission_terrain.cpp:703-705` knows the player, `:821-823` drops it), neutral map overlays (`original_map.cpp:207`, `kr_map.cpp:244`), scenarios (`scenario_build.cpp:120-126`).
- Minimap paints one `roadColor` (`minimap.cpp:387-399`).

**Behaviour:** none. No command removes a finished road in our sim (none of the overlay writes above is a removal order); Remake's in-game erase targets plans and own houses only (`R:\render\KM_RenderPool.pas:1670-1678`). The owner is for colour only.

**Cheapest correct variant**
- One byte per tile in `Terrain`, beside `m_overlays`: array, setter, view, save, hash (`src/sim/src/terrain.cpp:87-97`, `:145-171`, `:191`). Set it at the three sim sites and in the mission import. Never clear it: the minimap reads it only where the seen overlay is a road, so fog memory (`SeenTile`, `fog.hpp:78-90`) needs no new field.
- Colour: `ownerColour(owner)`, else `roadColor` (`minimap.cpp:353-355`, `:395`).
- State: 1 byte per tile. `kWorldSaveVersion` 95 -> 96 (`world_save.hpp:20`, history in `tests/sim/world_save_test.cpp`). The state hash changes, so recorded hashes are renewed (`tests/content/mission_golden_hashes.hpp`, `terrain_work_golden_hashes.hpp`). It must be saved and hashed; a game-side table would be lost on load.
- Map format: unchanged in this variant. Roads of a `.krmap` stay neutral, including maps saved by our editor. Persisting them needs a new map layer or list, mapdoc undo and player removal/renumbering (`players.cpp:229-235`), about +100-150 written.
- Size: read ~1500 / write ~100 (with tests). If owners live in the imported terrain while the editor removes a player, check that stale owners cannot colour a road (not traced).

Recommendation: take it (cheap, no behaviour), variant without the map format; accept neutral roads on `.krmap` until roads can be placed in the editor, and add the owner to the format then.

## 18. Explored circle around the storehouse

**Answer: not a bug. The mission asks for it, and the editor does not show the command.**
- "The River" has `!CLEAR_UP 126 129 10` (`D:\Gry\KaM Remake Beta r16397\Maps\The River\The River.dat:10`). Its player 0 storehouse is at [127,128] and the imported copy holds `{"player":0,"at":[126,129],"radius":10}` (`build/debug/src/app/Maps/The River 2/The River 2.krmap:30`, `:569`). The command is common in shipped maps.
- Import and use: `mission_terrain.cpp:656-670`, then `world_assembly.cpp:533-541` explores the disc (`fog.cpp:240-270`).
- It stays grey because our storehouse sees nothing: a house sees only with its worker inside (`fog.cpp:391-403`; `docs/design/fog-of-war.md:37-43`, owner's decision of 2026-12-03). Serfs and builders see 4 tiles.
- Remake: the same command reveals the disc (`R:\mission\KM_MissionScript_Standard.pas:354`); a completed house also reveals on activation and, in dynamic fog, again about every second with its own sight (`R:\houses\KM_Houses.pas:689-694`, `:2204-2211`), so the storehouse's surroundings stay visible there.

So: the circle is a taken-over mission rule, the grey is our deliberate difference. Recommendation: no code change; tell the owner. If they dislike it, the lever is house sight (their decision), not the reveal. Editing and showing reveals in the editor (marker 394, section 14) is a later feature.

Not verified: that the owner saw this on "The River" (inferred from row 10). On another map, grep its `.dat` or `.krmap` for `CLEAR_UP` / `clearUps`.
