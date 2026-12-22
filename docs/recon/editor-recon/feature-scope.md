# Map editor: feature scope facts

For the owner's decision on editor contents. Binding frame: editor v1 holds only what the generator and the AI need
(terrain, deposits, player setup, saving, test match); anything else needs a use in those phases first
([ADR-0054](../../decisions/0054-scope-of-1-0.md), lines 18-19). Owner ideas: [editor-generator.md](../../design/editor-generator.md).

Paths are under `D:\Projekty\kam_remake_ref\src` (checkout `c24539f`, r16397). `maped\` below means `gui\pages_maped\`.
All inventory rows are **Observable**. Inventory comes from widget declarations and unit headers, not from a full read of
every page; default key bindings were not read.

## 1. KaM Remake editor inventory

### Shell of the editor
- Five tabs: terrain, village, player ("visual"), mission, menu; 12-player selector (`gui\KM_InterfaceMapEditor.pas:240-312`).
- Undo, redo, history list with jump-to; Ctrl+Z, Ctrl+Y, Ctrl+Shift+Z (`gui\KM_InterfaceMapEditor.pas:254-371, 1115-1121`).
- Change-owner tool (paint bucket) and universal eraser (`gui\KM_InterfaceMapEditor.pas:276-284`; `maped\KM_MapEditor.pas:536-696`).

### Terrain (six sub-tabs, `maped\terrain\KM_GUIMapEdTerrain.pas:18`)
- Terrain brush: surface kinds with automatic transitions, size, circle/square (`maped\terrain\KM_GUIMapEdTerrainBrushes.pas:162-189`).
- Magic brush (re-blends), blending level, transition masks (`...TerrainBrushes.pas:129-214`).
- Brush options: random elements, override custom tiles, add matching objects (`...TerrainBrushes.pas:217-227`).
- "Fix terrain" whole-map repair with confirm (`...TerrainBrushes.pas:229-250`).
- Heights: size, slope, speed; raise/lower, roughen, raise all, set constant level (`maped\terrain\KM_GUIMapEdTerrainHeights.pas:76-123`).
- Single tiles: tile number and palette, random rotation, rotate, eyedropper, "magic water" (`maped\terrain\KM_GUIMapEdTerrainTiles.pas:133-222, 514-524`).
- Overlays: paint none, dig stages 1-4, road (`maped\terrain\KM_GUIMapEdTerrainOverlays.pas:46-48`).
- Objects: list and full palette, erase, "block" object (`maped\terrain\KM_GUIMapEdTerrainObjects.pas:199-284`).
- Selection: copy, paste, apply/cancel; paste layers terrain, heights, objects, overlays (`maped\terrain\KM_GUIMapEdTerrainSelection.pas:57-82`).
- Selection flip horizontal and vertical (`...TerrainSelection.pas:94-98`). No rotate or live symmetry found.
- "Smooth coal" on a selection (`...TerrainSelection.pas:108`).
- Random map generator popup: player count, protected start radius, connect starts, layout, stone/gold/iron amounts, obstacles, biomes, heights, forests, objects, animals, seed, presets (`maped\terrain\KM_GUIMapEdRMG.pas:238-596`).

### Village (per player)
- Place finished houses; road, field, vineyard; cancel tool (`maped\town\KM_GUIMapEdTownHouses.pas:63-93`).
- Place citizens, warriors with group count and columns, animals, fish with count (`maped\town\KM_GUIMapEdTownUnits.pas:63-132`).
- Selected house: delivery mode, repair, worker, health, store and barracks stock, woodcutter point, rally points (`maped\KM_GUIMapEdHouse.pas:135-276`).
- Selected unit or group: condition, fish count, rotate, formation, size, feed, order with target (`maped\KM_GUIMapEdUnit.pas:83-146`).
- AI script: auto build, auto repair, serfs and workers, army type, equip rates, fast equip, start position (`maped\town\KM_GUIMapEdTownScript.pas:60-123`).
- AI defence: positions on map, auto defence, recruit delay and count, soldier cap, defend allies, range, formations (`maped\town\KM_GUIMapEdTownDefence.pas:84-143`).
- AI attacks: auto attack, list of scripted attacks (delay, size, types, target) (`maped\town\KM_GUIMapEdTownOffence.pas:57-73`; `...TownAttackPopUp.pas:87-137`).
- Defence marker: group type, position type, radius, priority, facing (`maped\KM_GUIMapEdMarkerDefence.pas:64-92`).

### Player
- Goals: add, delete, type and condition (`maped\player\KM_GUIMapEdPlayerGoals.pas:61-63`; `...GoalPopUp.pas:68-88`).
- Colour, including a colour code (`maped\player\KM_GUIMapEdPlayerColors.pas:80`).
- Block houses, units, trade wares (`maped\player\KM_GUIMapEdPlayerBlock{House,Unit,Trade}.pas`).
- Start camera position, fog reveal markers with radius, reveal all (`maped\player\KM_GUIMapEdPlayerView.pas:46-60`; `maped\KM_GUIMapEdMarkerReveal.pas:58`).

### Mission
- Mode (build / fight), default AI setup for multiplayer (`maped\mission\KM_GUIMapEdMissionMode.pas:85-116`).
- Parameters: descriptions, coop, special, playable as SP, random, lock colour/team/peacetime/preview, difficulties (`...MissionMode.pas:149-200`).
- Alliances matrix (`maped\mission\KM_GUIMapEdMissionAlliances.pas:81`).
- Players: allowed types per location (human, classic AI, advanced AI), per-player MP setup, delete player (`maped\mission\KM_GUIMapEdMissionPlayers.pas:121-160`).

### Extras panel
- Passability layer slider; show objects, houses, units, overlays, deposits, mining radius, tower and unit range, defences, flat terrain, tile owners, grid, fog of a player (`maped\KM_GUIMapEdExtras.pas:78-124`).

### Menu, save, try
- New map 32-256 by dimension, map list with filters, preview, rename, delete ([editor-navigation.md](../../research/kam-remake/editor-navigation.md), Q2).
- Resize by four edge offsets, saves at once (`maped\menu\KM_GUIMapEdMenuResize.pas:76-100`).
- Save / save-as with SP or MP kind and overwrite check; Ctrl+S; load; quit warning, no dirty flag (editor-navigation.md, Q5-Q6).
- Quick play: pick location, AI type, difficulty; plays the saved file; "Return to MapEd" (editor-navigation.md, Q7).
- Validation: only a silent fix of the default human player, and "playable" = a human location with assets (`maped\KM_MapEditor.pas:275-332`). No connectivity, resource or fairness check found.
- Map attachment files are copied and renamed on save-as (`maped\KM_MapEditor.pas:350-389`).

### Shortcuts
- Bindable keys for tabs, sub-tabs, sub-tab actions, save, extras, eraser, paint bucket, history, flat terrain, grid (`gui\KM_InterfaceMapEditor.pas:961-1121`; `gui\KM_InterfaceDefaults.pas:131-134`).
- Brush size, slope, speed by Ctrl/Alt/Shift + wheel (`maped\terrain\KM_GUIMapEdTerrainHeights.pas:79-91`).

## 2. What other editors offer (skirmish only)

Web facts from search excerpts read 2026-12-22; pages were not opened, so treat as leads.

- StarCraft II community analyser: resources per base, base classification, shortest paths, openness, positional balance ([SC2 Map Analyzer](https://www.curseforge.com/sc2/assets/sc2-map-analyzer)). It is a third-party tool: the need was not met inside the editor.
- Warcraft III: one-click "Test Map" from the editor toolbar ([Blizzard walkthrough](https://news.blizzard.com/en-gb/article/23395649/iii)); mapping guides ask for equal mine amounts and build space per base ([Hive Workshop](https://www.hiveworkshop.com/threads/how-to-create-melee-maps.187652), [reasons guide](https://www.hiveworkshop.com/threads/melee-mapping-the-reasons-behind-common-aspects-of-competitive-1v1-maps.304710)).
- StarCraft II: symmetry treated as central to melee balance; pathing blocker painting ([tutorial](https://code.tutsplus.com/starcraft-ii-level-design-introduction-and-melee-maps--gamedev-3304t)).
- Supreme Commander (FAF editor): symmetry settings for markers and objects; diagonal mirroring leaves decals wrongly rotated, rotation is advised ([FAF troubleshooting](https://wiki.faforever.com/en/Development/Mapping/faf-map-editor-troubleshooting)).
- OpenRA: community "Mirror" tool for half a map ([forum](https://forum.openra.net/viewtopic.php?p=307887)).
- Widelands: users asked for mirror-paste and "build one part, complete by symmetry" ([thread](https://widelands.org/forum/topic/1634)); a proposal to show reachability for balancing ([bug 1278079](https://bugs.launchpad.net/widelands/+bug/1278079)); some prefer balanced asymmetric maps ([thread](https://www.widelands.org/forum/post/9407)).
- Age of Empires II DE: a request that the editor handle player count and teams properly instead of assuming 8 ([forum](https://forums.ageofempires.com/t/a-few-ways-to-improve-the-scenario-editor/61767.md)); built-in random-map generation inside the editor ([support](https://support.ageofempires.com/hc/en-us/articles/11393047456020-Using-Random-Map-Generation)).
- Northgard: editor changes elevation and barriers between zones, edits start zones, shares via Workshop ([announcement](https://www.moddb.com/news/major-update-northgard-map-editor)).
- Not verified: symmetry or balance tools in AoE II DE, Stronghold, Settlers or Northgard editors; nothing conclusive found.

## 3. Comparison

"Who": R = KaM Remake, SC2, WC3, FAF, OR = OpenRA, AoE2; "-" = none verified. Value is for a skirmish map. Cost is my
estimate (inference; our code was not read): S under one slice, M one to two, L several.

| Function | Who | Value | Cost | Proposal | Reason |
|---|---|---|---|---|---|
| New / open / save / save-as, unsaved warning | R, all | high | S-M | v1 | nothing works without it |
| Terrain kind brush with auto transitions | R | high | L | v1 | core of map making; transitions also feed the generator |
| Height raise, lower, flatten, smooth | R | high | M | v1 | passability and buildability depend on it |
| Deposits (stone, coal, iron, gold, fish) | R, WC3 | high | M | v1 | named in ADR-0054 |
| Trees and objects, with erase | R | high | S-M | v1 | wood supply and chokepoints |
| Undo / redo | R | high | M | v1 | cheap only if designed in from the start |
| Player setup: count, colour, start view, teams, allowed type | R, AoE2 | high | M | v1 | named in ADR-0054 |
| Start base: houses, stock, roads, fields, units | R | high | M | v1 | a skirmish location is its starting assets; game panels reused |
| Test match and back to editor | R, WC3 | high | S-M | v1 | named in ADR-0054 |
| Validation on save (connectivity, start assets, deposits per player) | - (R: almost none) | high | M | v1 basic | the generator needs the same checks |
| Overlays: passability, buildability, grid, deposits, mining radius | R | high | M | v1 subset | already planned as `overlay` module |
| Resource and build-area counters per player | SC2 (3rd party) | high | S-M | v1 | cheapest balance check |
| Symmetry / mirroring while painting | FAF, OR (asked in Widelands) | high | M-L | decision 2 | fairness by construction |
| Barrier zone (peacetime) | own idea, B-088 | medium | M | decision 3 | no AI or generator need yet |
| Copy / paste, flip | R | medium | M | later in 10 | partly replaced by symmetry |
| Forest brush with density, random fill | owner idea, R (RMG) | medium | S-M | later in 10 | speeds work, not required |
| Balance analysis: paths, distances, openness | SC2 (3rd party) | medium | M-L | with generator (11) | it is the generator's validation |
| Generator inside the editor, layers, lock | R, AoE2 | high | L | phase 11 | own phase |
| Resize map | R | low | M | later in 10 | pick size at creation |
| Single-tile placement, palette, rotate | R | low | M | later in 10 | only hand polish; brush covers function |
| AI defence positions, formations, scripted attacks | R | low | L | never (if phase 12 AI is autonomous) | the AI should decide itself |
| Classic-AI parameters | R | low | M | after 1.0 | campaign-style tuning |
| Goals editor | R | low | M | after 1.0 | skirmish uses the default win rule |
| Blocked houses, units, trade | R | low | S-M | after 1.0 | variants, not balance |
| Fog reveal markers | R | low | S | after 1.0 | scripted missions |
| Mission texts, difficulties, attachments, scripts | R | low | M | after 1.0 | campaigns |
| Templates / presets | owner idea (biomes) | low | S-M | with generator | generator parameters do it |
| Map sharing service | Northgard | low | L | after 1.0 | LAN play; files suffice |
| Raw tile-number tricks, "magic water", "smooth coal", tile overlays dig stages | R | low | S | never | workarounds our layered terrain removes |

## 4. Owner decisions

1. **Start of a player: free base or fixed standard start?** Recommendation: free placement of houses, stock, units,
   roads and fields with the game's panels (already the owner's idea), plus a "copy this start to another player"
   action later. Alternative (only a start point, game spawns a standard base): smaller editor, but no custom or
   imported-style starts and variety between maps drops.
2. **Symmetry in v1?** Recommendation: yes, as a painting mode (2- and 4-way mirror/rotation for terrain, heights,
   deposits, objects), designed with the generator, which has a symmetry parameter. It needs the ADR-0054 test: the use
   is fair maps and the generator. Cost of adding it: M-L and care about the fixed triangle diagonal, which mirrored
   heights will not follow identically (inference from editor-generator.md, lines 55-57). Alternative (later flip-paste):
   hand-made maps before the generator are unfair or slow to balance.
3. **Barrier zone for peacetime (B-088) in the editor v1?** Recommendation: no; reserve room in the map format only.
   Alternative: M in editor plus sim, lobby and AI work that nothing in phases 10-12 needs.
4. **Imported Remake maps: editable?** Recommendation: yes, open and save as our format; they are test material and
   content at once. Risk: data the editor does not show (scripted AI, goals) must be preserved or dropped with a
   warning; preserving unseen data costs S-M. Alternative (only our new maps): simpler, but no ready maps to start from.
5. **AI setup in the map?** Recommendation: none beyond which locations may be AI; the phase 12 AI reads the terrain.
   Alternative (defence positions and attacks as in Remake): L, and every map needs hand tuning.
6. **Freedom of terrain editing.** Recommendation: kind brush with automatic transitions only, no single-tile painting
   in v1. Alternative (tile palette): more decorative control, M extra, and hand-picked tiles must survive regeneration
   and mirroring.
