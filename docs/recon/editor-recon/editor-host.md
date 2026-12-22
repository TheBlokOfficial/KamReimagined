# Recon: hosting the map editor in the game (queue item 19)

Input to the editor design note. Code pinned to `d03b9000`. "Inference" marks what was not verified by reading or
running. Decisions it builds on: [editor-generator.md](../../design/editor-generator.md) "Editor".

## Conclusions

- Terrain view, camera, picking, map objects and minimap terrain need no match: they read `sim::TerrainView`.
- `MatchScreen`, `GameSession` and `GameInput` are not reusable as hosts. The editor gets its own screen over the
  same parts, after small seams.
- Recommended variant: **(c)**, a map document that owns the data and derives a display `World` from it.
- "Try map" transitions already work. Missing: something to save and the editor's re-upload on return.
- There is no `.map` or `.dat` writer (`src/data/include/kr/data/map_file.hpp:130-139` only reads).

## 1. What is coupled to a running match

`MatchScreen` couples through `GameSession` (world, host, turns, fog, sim events) and `GameInput`. Its frame is
input, simulation, status, events, cursor, render (`src/game/src/match_screen.cpp:221-251`).

| Part | Verdict | Evidence and seam |
|---|---|---|
| `Camera`, `cameraMap`, `updateCamera`, `placeCamera`, `visibleTiles` | as is | `src/game/include/kr/game/camera.hpp:31-151` |
| `MapRect` / `mapRect` | as is | `src/game/src/map_view.hpp:15-24` |
| Map rect with the panel width | seam | `makeMapRect` is file-local (`match_screen.cpp:54`): move `MapRect makeMapRect(platform::FramebufferSize, bool hasUi, int scale)` to `map_view.hpp` |
| Picking | as is | `render::pickTerrain(view, camera, size, point)` (`game_input.cpp:1107`) |
| Pointer to map point | seam | private static (`game_input.cpp:1089-1098`): move `std::optional<render::ScreenPoint> mapPoint(platform::PointerPosition, const MapRect&)` to `map_view.hpp` |
| `TerrainRenderer` | as is | `setTerrain(view, seed, saved)`, `update(view, dirty)`, `draw`, `drawHighlight`, `drawTileOutlines` (`src/render/include/kr/render/terrain_renderer.hpp:105-147`). Owned by `Shell` (`shell.hpp:202`); `setTerrain` resets fog to visible (`:128`) |
| Field and wine grounds | as is | `setFieldGrounds`, `setWineSoilTile` (`game_session.cpp:58-59`) |
| Map objects (sprites) | as is | `WorldSpriteLayer::beginFrame(view, camera, size, tick)` then `finishFrame` draws from a `TerrainView` (`game_session.cpp:483-490`); set `setFogTexture(terrain.fogTexture())` |
| Houses, units, flags | needs a `World` | `buildWorldDrawList(const sim::World&, ...)` (`src/game/include/kr/game/unit_sprites.hpp:101-104`; houses at `unit_sprites.cpp:597`). A default `WorldDrawFilter` shows all (`:29-35`). No fog, no ticks needed (inference) |
| Road and field decals, plan tablets | tied | need hand, pending plans, fog (`game_session.cpp:428-439,516`). Editor places finished things, so tablets are not needed; decals need a seam (not read in full) |
| Minimap, terrain | as is | `renderMinimap(terrain, looks, colours, shading, fit)` with empty fog (`src/game/src/minimap.hpp:108-131`), `fitFrame` (`:54`) |
| Minimap, houses and units | needs a `World` | `Minimap::rebuild(world, seen, ...)` (`:183`); pass `world.terrainView()` as `seen`, set fog off in `MinimapObjects::unfiltered` (seam: `rebuild` has no such argument) |
| Minimap click to camera | seam | inside `GameInput` (`game_input.cpp:350-364`): extract over `minimapAimTile` (`minimap.hpp:65`) |
| Hover, selection, cursors | tied | `GameInput::update(..., GameSession&, ...)` (`game_input.hpp:72-74`), `updateSelection` (`:227`). Hit test `unitAt` lives in `GameSession` over its draw list (`game_session.cpp:340-348`); `pickUnit` itself is free |
| `ui::BuildPanel` | as is | knows only a model (`src/ui/include/kr/ui/build_panel.hpp:16-65`). `game` fills it; the model code is in `GameInput::showBuild` (`game_input.hpp:198`), so the editor fills its own |
| Unit and group panel models | as is for reading | `groupPanelModel(world, selection, localHand, ...)`, `unitPanelModel` (`src/game/include/kr/game/group_panel.hpp:68-74`); pass the owner as `localHand`. Button actions yield `sim::Command` (`:80`): editor must handle them as document edits |
| House panel model | as is for reading | `housePanelModel(world, queue, house, localHand, ...)` (`src/game/include/kr/game/house_panel.hpp:51-55`) with an empty queue. Its actions are commands too |
| `PanelUi` (side panel as a whole) | seam | has `showBuild/showHouse/showGroup` (`panel_ui.hpp:440-448`), `update` (`:629`), `setMinimapEdges` (`:639`), but also match pages, chat, saves (`:471-583`). Needs an editor mode selecting tabs and menu buttons (signature is for the design). `MatchScreen::onLeave` resets it (`match_screen.cpp:199-205`), so the editor configures it again in `onEnter` |
| `TerrainEditor` (dev brush) | tied to ticks | yields one command per tick (`terrain_editor.hpp:37-38`). Reuse `kPaintKinds`, `kHeightStep` (`:19-25`) and the held-vertex rule, not the class |

Pause sources, outcome, autosave, alerts, notices, chat, desync, sounds of events: match only
(`match_screen.cpp:375-458, 743-945`); the editor hosts none.

## 2. What the editor edits

Facts that bear on all three:

- `World` already offers terrain writes without ticks: `terrainState()` "for mission setup and the editor" and
  `commitTerrainEdits()` returning the dirty rect (`world.hpp:274-278`, `terrain_state.hpp:36-70`).
- It offers inserts (section 3) but no silent removal: `destroyHouse` leaves ruins and evicts (`world.hpp:704-715`),
  `kill` leaves a corpse (`:690-694`), `removeUnit` is private (`:1495`).
- A map holds more than a `World`: look (`OriginalMap::look`), player colours, camera starts, AI setups, mission
  commands (`src/content/include/kr/content/original_map.hpp:169-198`); the full layer stack lives only in the file
  and the editor (editor-generator.md:23). The generator outputs a map document (editor-generator.md:47).
- A loaded mission alters terrain: entrance road, objects removed, flattening
  (`src/content/src/mission_terrain.cpp:529-545`). Saving such terrain and applying the mission again would alter it
  twice (inference). So a `World` built from a map is not a source to save from.

| Criterion | (a) paused `World`, edit functions | (b) document, renderer reads a view | (c) document, derived `World` for display |
|---|---|---|---|
| Determinism safety | new removal and move functions in `sim`: a back door the match must never call | none in `sim` | none new; display world is never ticked or saved; uses the inserts mission load uses |
| Code reuse | terrain and sprites whole; panels whole | terrain only; houses, units, panels need second implementations | as (a) |
| Undo | needs inverses of World edits, or whole `saveWorld` snapshots | plain data: old values per stroke | as (b), then refresh |
| Save | cannot: World lacks map data and holds mission-altered terrain | writes the document | as (b) |
| Large maps | dirty rect | dirty rect | terrain: dirty rect mirrored into the world; entity delete means rebuild (cost unmeasured) |
| New code | medium (removal in `sim`, export from World) | largest (second draw and panel path) | medium (document, apply to world, writer) |

Measured refresh costs (`docs/design/terrain-state.md:182-189`): renderer call 1.2 ms at 256, 20 ms at 1024 for a
full-map rect; passability relabel 1.6 ms and 24 ms. At 1024 a stroke should settle on mouse-up.

**Recommendation: (c). Runner-up: (a).** Deciding reason: saving needs a document that is not the `World` anyway, and
with it (c) keeps (a)'s reuse of drawing and panels without adding edit functions to the sim.

Shape:

- Document: terrain layers, look, the entity lists already typed as `MissionHouse`, `MissionUnit`, `MissionGroup`,
  alliances, colours, camera starts (`original_map.hpp:44-198`). `OriginalMap` is close to it, but holds
  mission-altered terrain, so the document needs the unaltered layers.
- Terrain brush: write the document, mirror into the display world's `terrainState()`, `commitTerrainEdits()`,
  `TerrainRenderer::update(view, rect)`.
- Add entity: insert into document and display world. Delete or move: rebuild the display world
  (`content::makeRulesWorld` / the `makeWorld` path, `world_assembly.cpp:498-505`). If too slow, add removal later.
- Placement: the document and its file code belong below `game` (`content`, deps core, data, sim); the screen stays in
  `game`. A separate `editor` or map module needs an ADR (`docs/architecture/overview.md:61,87-88`).
- The own format and `WorldBuilder` belong to this phase (`docs/design/core-split.md:80-81`, `overview.md:89-94`).

## 3. How placing works at mission load, and what an editor can call

`assembleMatch` reads `.dat` and `.txt` beside the map (`src/content/src/match_assembly.cpp:168-171`), `loadMapFile`
yields `OriginalMap`, `buildWorld` calls `populateWorld` then goals, events, chart period, fog
(`world_assembly.cpp:502-550`). `populateWorld` order (`original_map.cpp:513-605`): alliances, locks, unlock rules,
houses with wares and recruits, fields, `finishSetup()`, units and groups in script order, march orders.

| Thing | Call | What it does not do |
|---|---|---|
| Finished house | `World::insertBuiltHouse(type, owner, x, y)` (`world.hpp:396`) | no place check, heights, road or object removal (`:390-395`). Import does those on `Terrain` first (`mission_terrain.cpp:529-545`, inside an internal class: extract for reuse). The overlap guard `fitsUnlocked` is file-local (`original_map.cpp:44`) |
| Place check | `sim::checkHousePlan(world, inputs, hand, type, x, y)` (`build_query.hpp:84-86`) | judges a plan through a hand; behaviour in a world without started fog is unverified. `cursorOverlay` draws its marks (`game/src/build_cursor.hpp:30`) |
| Unit | `World::insertUnit(type, owner, tile, direction, condition, fishCount)` (`world.hpp:673`) | refuses taken tiles, ignores passability |
| Group | `World::insertGroup(owner, direction, unitsPerRow, members)` (`:678`) | all or nothing; the editor computes member tiles (formation helper not looked up) |
| Start wares | `addStoreWares`, `addInputWares`, `addOutputWares`, `placeRecruit` (`:402-417`) | start wares are stock of a placed storehouse, not of a hand |
| Road | overlay write on `Terrain` | |
| Field | `insertMissionField(tile, kind, stage)` (`:317`) | |
| Hand | no object: an owner index on entities, plus `setAlliance`, `setHandController`, colour, `centerScreens` | human or AI and playability come from the mission and `.txt` |

The editor calls the same inserts on the display world. It must record every entry in the document, since the world
cannot be exported back (ids, slots, clamped wares).

## 4. Try map and return

In place today:

- Quick play sends `Transition::playMap` with `mapPath` and dynamic fog (`src/game/src/editor_screen.cpp:105-109`).
- `ScreenFlow` queues `FromMap{origin = Editor}`, keeps the editor under the match and shows loading on it
  (`screen_flow.cpp:72-77`); a failed launch shows the error there and keeps the lobby (`:113-131`).
- `destinationOf(Editor)` returns to the editor (`match_origin.hpp:16-20`; `screen_flow.cpp:89-111`); restart and
  load-save keep the origin (`:23-25,35-37`). The panel offers "return to editor" (`match_screen.cpp:179,664-665`).

Needed:

1. A file holding the edit. The launcher loads from disk, and restart and saves reuse the path
   (`match_launcher.hpp:40-51`; `match_assembly.cpp:253`). Write a scratch copy (map plus `.dat`, `.txt`, `.libx`)
   and play it, so the player's map is not overwritten. The alternative, handing an in-memory map to `assembleMatch`,
   breaks restart and saves.
2. Events and unlock files are looked up by campaign folder and map name (`original_map.hpp:266-270`): a renamed or
   scratch copy loses them.
3. On return the editor's `onEnter` re-uploads its terrain, looks and grounds, as `GameSession::bindRenderers` does
   (`game_session.cpp:57-69`), sets team colours and reconfigures the panel. The document, camera and tool survive in
   the suspended screen.
4. Unsaved edits are safe under the match: the screen is suspended, not destroyed. Quitting the game from the match
   loses them (inference), an argument for an editor autosave.

## 5. The current editor page and screen

- Menu page: new map (width, height) or load a listed map; yields `EditorSource{mapPath, multiplayer, width, height}`
  (`src/menu/src/map_editor_page.cpp:498-509`, `menu/include/kr/menu/main_page.hpp:18-22`).
- `EditorScreen`: title, name or size, Quick play, Quit, loading and error views (`editor_screen.cpp:17-69`). Esc
  quits without asking (`:91-104`). It reads nothing from the map; Quick play plays the file as on disk and is off for
  a new map (`:33`, `editor_screen.hpp:17-20`).

Missing before an editor screen can open:

1. Access to renderers, assets, minimap tables and a clock: `makeEditor` passes only window, UI and source
   (`shell.cpp:1394-1396`). Pass a context like `LaunchContext` (`match_launcher.hpp:75-90`).
2. Loading the source into a document, with its error path; creating a flat map for `width x height`
   (`sim::Terrain(w, h)` is flat grass, `terrain.hpp:167-169`).
3. A frame with map rect, camera, pick, draw, minimap and side panel.
4. A writer and a save name. Dirty flag.

## First thin slice

Open an existing map, move the camera, paint trees (one map object) and erase them, save, play, return.

Why objects: one byte per tile. Painting kinds in a `.map` needs the tile ids rewritten too, because a tile keeps its
file look while its saved corner kinds match (`original_map.hpp:245-248`); heights are rescaled on import
(`:242-248`, `map_file.hpp:69-71`) and may not round-trip.

1. Editor context from `Shell`; move `makeMapRect` and `mapPoint` to `map_view.hpp`.
2. Document: `data::MapFile` as the saved truth, `sim::Terrain` from
   `loadOriginalMap(map, transitions, emptyMission, rules)` for display (this overload sets tile bases and deposits
   without mission effects, inference from `original_map.hpp:280-306`).
3. Draw terrain and objects only, no `World`, no houses or units yet (they appear in Try). Camera, hover outline.
4. Brush: set the object in both `MapFile` and `Terrain`, `renderer.update` if needed (objects are collected per
   frame).
5. `data::writeMap` (KaM Remake format) with a round-trip test; copy the mission files beside it.
6. Quick play saves the scratch copy and sends it.

Limits: objects painted where the mission puts a house or road disappear in the match. The slice does not commit to
`.map` as the editor's format; queue item 17 decides that. Slice 2 adds the display `World` (houses and units shown),
slice 3 the build panel.

## Owner questions

| Question | Recommendation |
|---|---|
| May the first slice save in KaM Remake's `.map`, with the own format later? | Yes: it proves the whole path without the format design |
| Does Save ever overwrite a map that shipped with the game? | No: save under a new name among the player's maps |
| Must the player save before Try? | No: Try plays a scratch copy; Save stays explicit |
| Do houses in the editor obey the game's placement rules? | Yes: same cursor marks, no overlapping or impossible places |
| Ask before quitting the editor? | Only with unsaved changes (Remake asks every time) |
| What does the editor's side panel hold at first? | The game panel with tabs Terrain, Houses (build panel), Units, Players, Menu; minimap on top |

## Not checked

`PanelUi` internals beyond its public methods, `ground_decals`, the launcher's handling of `Editor` origin beyond the
header and `Shell::launch`, how a multiplayer map plays when tried without lobby slots, display-world build time,
minimap rebuild time at large sizes. Nothing was built or run.
