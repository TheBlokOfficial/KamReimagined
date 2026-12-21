# Remake debug tools and ours

Inventory of KaM Remake r16397 debug toggles, overlays and visualisations, and of what our code has, to decide what to adopt for the map editor, the map generator and the AI. Paths are in `D:\Projekty\kam_remake_ref` (Remake) or the project root (ours). Observable = visible to the player, Internal = how Remake does it.

## 1. Remake

**How it is switched on (Internal).** Every toggle is a global variable in `src/common/KM_Defaults.pas:122-295` (`SHOW_*`, `OVERLAY_*`, `DBG_*`). `DEBUG_CFG` (`:65-68`) is true only in a Delphi Debug build and sets the defaults of some; the rest default to False. There is no command-line switch: `KM_Main.pas` reads `ParamStr(0)` only for the exe folder. The variables are set at run time by the VCL debug form `src/forms/KM_FormMain.pas`: `ControlsUpdate` (`:1543-1700`) copies each checkbox into its global, `ControlsRefill` (`:1435-1486`) the other way. The form is a Windows form around the render area, not part of the OpenGL UI.

**F11 (Observable, release build too).** Default key `kfDebugWindow` = F11 (`src/res/KM_ResKeys.pas:58`). `FormKeyDownProc` (`KM_FormMain.pas:603-616`) cycles menu bar only (Ctrl+F11), menu + panel, hidden, with no compile-time guard, so a player of the release build reaches it. The state is saved in the dev settings (`KM_SettingsDev.pas:13`). Display toggles are ignored in a multiplayer game or as a spectator unless `MULTIPLAYER_CHEATS` (false in release): `KM_Main.pas:774-779`, `KM_FormMain.pas:1560-1565`. The cheat keys (reveal map, victory, defeat, add scout; `KM_InterfaceGamePlay.pas:3568-3571`) work only with `DEBUG_CHEATS`, false in release until ticked in the Debug menu (`KM_FormMain.pas:846-850`, `KM_GameInputProcess.pas:1064-1071`).

**Where overlays are drawn (Internal).** `TKMRenderPool.RenderBackgroundUI` (`src/render/KM_RenderPool.pas:368-476`) tests each flag once per frame over the visible tile rect and calls `gRenderGameAux`/`gRenderAux`; text for the screen corner comes from `GetDebugInfo` (`KM_InterfaceGamePlay.pas:4381`, `KM_InterfaceGame.pas:299`). The AI paints its own data: `TKMAIFields.Paint` (`src/ai/KM_AIFields.pas:148-161`) calls influences, navmesh, Eye and Supervisor, each guarded by its `OVERLAY_*`. So every overlay reads live sim objects directly.

### Terrain and tiles (F11 unless noted)

| Toggle | Shows | Player reach |
|---|---|---|
| `SHOW_TERRAIN_PASS` (slider 1..N, `KM_FormMain.pas:1567-1570`) | Per-tile mask of one passability: walk, walk road, build, build no object, make roads, cut tree, fish, crab, wolf, elevate, worker, own, factor (`KM_Defaults.pas:558-594`) | F11 and the **map editor Extras panel** (`KM_GUIMapEdExtras.pas:78,140-147`) |
| `SHOW_TERRAIN_WIRES` | Triangle wireframe, height visible | F11 |
| `SHOW_TERRAIN_HEIGHT` | Height number per vertex | F11 |
| `SHOW_TERRAIN_IDS` / `SHOW_TERRAIN_KINDS` | Tile id with layer ids / terrain kind per corner | F11 |
| `SHOW_TERRAIN_OVERLAYS` | Tile overlay (road, dig) id | F11 |
| `SHOW_TERRAIN_TILES_GRID` | Tile grid | F11 and editor Extras (`:119,141`) |
| `SHOW_TILES_OWNER` | Owner hand of each tile | F11 and editor Extras (`:116,142`) |
| `SHOW_TILE_LOCK`, `SHOW_TILE_UNIT`, `SHOW_VERTEX_UNIT` | Tile lock (house, field, road work), unit on tile, unit on vertex (diagonal exchange) | F11 |
| `SHOW_JAM_METER` | Jam meter per tile (traffic) | F11 |
| `SHOW_UNIT_MOVEMENT` | Occupied tiles of moving units | F11 |
| `SHOW_WALK_CONNECT` | Id of the connected walk area per tile (flood fill) | F11 |
| `SHOW_TILE_OBJECT_ID`, `SHOW_TREE_AGE`, `SHOW_FIELD_AGE` | Object id, tree age, field age | F11 |
| `DO_DEBUG_TER_RENDER` + `DEBUG_TERRAIN_LAYERS` + `DBG_SKIP_TERRAIN_RENDER_ANIMS/LIGHT/SHADOW` | Draws only chosen terrain layers (base, 1, 2, 3), or without animation, light, shadow (`KM_FormMain.pas:1586-1609`) | F11 |
| `SHOW_BRUSH_APPLY_AREA` | Area a map-editor brush changes (`KM_RenderPool.pas:1607`) | Compile-time only |
| Visible layers `mlObjects/Houses/Units/Overlays/MiningRadius/TowersAttackRadius/UnitsAttackRadius/Defences/FlatTerrain` (`KM_Defaults.pas:835-847`) | Layer on/off; mining radius, tower and unit attack radius, defence positions, flat terrain | F11 and **editor Extras** checkboxes (`KM_GUIMapEdExtras.pas:85-114`) |

### Units, houses, entities

| Toggle | Shows | Player reach |
|---|---|---|
| `SHOW_UNIT_ROUTES`, `SHOW_UNIT_ROUTES_STEPS` | Pathfinding route of every unit, with step numbers (`KM_RenderAux.pas:638`) | F11 |
| `SHOW_UIDs`, `SHOW_SELECTED_OBJ_INFO` | UID over units, groups, houses; text block with UID, order, action of the selection | F11 (UIDs also in MP replays and spectating, `KM_InterfaceGamePlay.pas:3194`) |
| `SHOW_POINTER_DOTS`, `SHOW_POINTER_COUNT` | Pointer count dots / totals | Compile-time only / F11 |
| `SHOW_GROUP_MEMBERS_POS`, `SHOW_ATTACK_RADIUS`, `SHOW_PROJECTILES` | Group member slots, attack radius, projectile trajectory | Compile-time only |
| `SHOW_GROUND_LINES`, `SHOW_SEL_BUFFER`, `DBG_HOUSE_BUILDING_STEP` | Z-order ground line, selection picking buffer, forced house build step (slider) | Compile-time only; selection buffer and step slider in F11 |
| `DBG_KILL_UNIT_BUTTON`, `DBG_KILL_GROUP_BUTTON`, `DBG_ALLOW_SELECT_ALL`, `SHOW_UNITS_IN_HOUSE` | Kill button, select enemy entities, show units inside houses | Debug build only (`DEBUG_CFG`), the last in F11 |
| Find object by UID (`gbFindObjByUID`) | Highlights an entity chosen by UID (`HighlightDebug*`, `KM_RenderPool.pas:403-406`) | F11 |
| `Debug_ShowLogistics` menu | Window of the serf logistics offers and demands | F11 menu |

### AI (F11 "AI" section, `KM_FormMain.pas:1660-1686`)

| Toggle | Shows |
|---|---|
| `OVERLAY_DEFENCES`, `_A` | Defence positions and perimeters (animated variant); also `mlDefencesAll` in the editor (`KM_ArmyDefence.pas:539`) |
| `OVERLAY_NAVMESH` + `OVERLAY_HIGHLIGHT_POLY` | Navigation mesh, one polygon highlighted |
| `OVERLAY_OWNERSHIP`, `OVERLAY_INFLUENCE`, `OVERLAY_AVOID`, `OWN_MARGIN/OWN_THRESHOLD` | Influence and ownership maps, avoidance map (`KM_AIInfluences.pas:787-807`) |
| `OVERLAY_AI_BUILD`, `_COMBAT`, `_PATHFINDING` | Build progress, combat marks, pathfinding of the new AI |
| `OVERLAY_AI_EYE`, `_SOIL`, `_FLATAREA`, `_ROUTES` | What the AI "sees": buildable ground, soil, flat areas, routes to resources (`KM_Eye.pas:1234-1282`) |
| `OVERLAY_AI_SUPERVISOR` | Supervisor state and a text status (`KM_Supervisor.pas:1252`, `KM_InterfaceGamePlay.pas:4410`) |
| `OVERLAY_AI_VEC_FLD_ENEM/ALLY`, `_CLUSTERS`, `_ALLIEDGROUPS` | Army vector fields, enemy clusters, allied groups |
| `SHOW_AI_WARE_BALANCE`, `SHOW_ARMYEVALS`, `DBG_SHOW_ENEMIES_STATS` | Text: produced minus consumed per ware, army evaluation, enemy stats |

### Fog, performance, network, others

- Fog: no fog overlay; the editor Extras panel has a "player FOW" drop list, hidden because it does not work (`KM_GUIMapEdExtras.pas:124-134`).
- Counters (text block, F11): `SHOW_FPS`, `SHOW_GAME_TICK`, `SHOW_SPRITE_COUNT`, `SHOW_VIEWPORT_INFO`, `SHOW_CMDQUEUE_COUNT`, `SHOW_NETWORK_DELAY`, `SHOW_NET_PACKETS_STATS`, `SHOW_GIP`, `SHOW_HANDS_INFO` (`KM_InterfaceGamePlay.pas:4381-4460`). Timers `DBG_PERFLOG` (`KM_RenderPool.pas:310`) and `DBG_RNG_SPY` are compile-time, not in release.
- Other F11 tools: super speed x300, pause or save point before a tick, custom seed, whole-map screenshot, RNG and command logs, scripting debug, UI bounds and ids. `DBG_SLOW_*` and `DBG_EXPORT_*` are compile-time and irrelevant.

## 2. Our code

| What | Where | Switched on |
|---|---|---|
| Title bar status: FPS, tick, hovered tile | `src/game/src/match_screen.cpp:133-150`, `editStatus` `:34-50` | Always |
| Terrain editor: height and kind painting, mode/kind/vertex/height in the title | `src/game/include/kr/game/terrain_editor.hpp:32`, `src/game/src/terrain_editor.cpp`, `game_input.cpp:918-957`, `match_screen.cpp:971` | `--terrain-editor` (`command_line.cpp:205`, `application.hpp:74-76`); commands go through the sim as `sim::Command` |
| Hover highlight of the picked tile/vertex | `terrain_renderer.hpp:141` (`drawHighlight`), picking `render/src/terrain_picking.cpp` | Hover is always on; drawn with the editor |
| Fog animation variants, temporary | `src/game/src/fog_debug_animation.hpp/.cpp`, keys `match_screen.cpp:663-676` | F9 panel in the title, F10, F11 cycle; marked TEMPORARY |
| F12 dev return to the menu | `match_screen.cpp:677-679`, `shell.cpp:370` | F12, developer mode only |
| Developer vs player mode | `command_line.cpp:201`, `main.cpp:64-67`, `shell.cpp:1493` | `--dev` / `--player`, `KR_PLAYER_BUILD`, Options |
| Crash-handler test | `src/app/src/main.cpp:16-52` | `--crash-test=`, not in release |
| Other CLI options | `command_line.cpp:128-218`: `--frames`, `--seed`, `--map-seed`, `--map-size`, `--map`, `--scenario`, `--smooth-units`, `--dynamic-fog`, `--unlock-campaigns`, `--lang`, `--hand` | Command line |
| Sim data an overlay could read | `TerrainView` (heights, kinds), `Passability` and `PassabilityRules` (`sim/passability.hpp:19,71`), `PassabilityCache` and `TileRect` (`walk_connect.hpp:44,56`), occupancy (`occupancy.hpp`), `FogView` | Not drawn anywhere |
| Minimap with its own colour tables and layer mask | `src/game/src/minimap.hpp:125-173` | Player feature, takes `MinimapColours`; no debug layer |

Not found: passability, route, tile-flag, jam, AI or noise overlays, a debug panel in the OpenGL UI, a line or text gizmo renderer in `src/render/include`, a logger-driven stats counter beyond the title. Gap against Remake: nearly everything in section 1.

## 3. Recommendation

**Value by consumer.**

- Editor: passability by type, tile grid, tile owner, terrain kind and height numbers (corner kinds), wire frame, tile flags, mining/attack radius, defence positions, flat terrain. These Remake already puts in the editor Extras panel (player reach); same set is needed for a generator preview and review.
- Generator: the same layer set plus a **scalar field overlay** (heights, temperature, moisture, rivers mask, start positions) as tile colours in the main view and on the minimap through a debug `MinimapColours`-style tint. Remake has nothing like it (Internal: its random map generator draws no stages), so this is ours to design. Needed layers: the final kinds, heights with the flat-water convention, and the passability results (is every start connected: `SHOW_WALK_CONNECT` is the check).
- AI: unit route, tile unit/lock/vertex unit, jam meter, walk connect, UIDs and a selected-object text, defence positions, influence/ownership, "Eye" layers (buildable ground, flat areas, routes to resources), ware balance text, army evaluation. These have the highest value because AI faults are invisible in play.

**Architectural shape.** Remake's global booleans read live objects from the render pass; that breaks the rule that sim knows nothing of rendering and that nothing outside state affects determinism. Suggested shape for us:

1. A `DebugLayers` set (bit flags, plain values, not in the sim state, not saved or hashed), owned by `game` and changed by hotkeys or a panel; command-line `--debug-layer=` as a developer start option only.
2. **Providers** in the module that owns the data expose read-only views: `sim` returns `TerrainView`, passability masks, `WalkConnect`, occupancy, jam, routes (`PlayerView`); `ai` publishes its own `DebugView` (defence positions, influence, plan targets) through the same read-only path `ai` already uses, so the boundary test (`ai.boundary.no_world_include`) stays valid.
3. `game` converts a view into a neutral **overlay draw list** (tile quads with RGBA, lines, text at tile) per frame for the visible rect; `render` draws that list (the sprite/ui draw lists already work this way) and knows no layer meanings. The minimap takes the same tile colour field.
4. The generator emits its intermediate fields as plain arrays in its own module (`content` or a new `mapgen`), and the same overlay path draws them; the editor and the generator share the layer set and the panel.
5. Panel: reuse the existing `ui` widgets (checkbox list, slider for passability) rather than a separate window; show it by one key, available in developer mode only, hidden in a player build, and always off in multiplayer.
6. Events: for time-based data (route of one unit, AI decisions) the sim reports through events; a debug sink stores the latest per entity. Do this only when the AI work needs it.

**Order.** (1) overlay draw list with passability, grid, height and kind numbers; (2) panel and minimap tint; (3) walk connect, jam, tile unit; (4) AI layers with the AI. Do not copy UI bounds, slow-IO, exports, 3D sliders, cheat keys.

**Not verified.** Controls were read from the code that handles them, not the `.dfm`; where every `SHOW_*` is drawn was checked only for the cited ones.
