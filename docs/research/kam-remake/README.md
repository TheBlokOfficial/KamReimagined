# KaM Remake research

Notes on the behaviour of the reference [KaM Remake](https://github.com/reyandme/kam_remake), cited as `path:line` in the reference copy `D:\Projekty\kam_remake_ref` (checkout `c24539f`, read-only, never built or modified), with findings tagged Observable (visible to the player) or Internal (how Remake does it). The behaviour reference is release r16397 ([ADR-0003](../../decisions/0003-asset-pipeline.md)); changes after it are in the top of the reference `Changelog.txt` and count only once adopted. Some older notes are in Polish. Slice codes (E, G, Q, R, S, C) refer to the roadmap slices the note was written for.

| Note | Area | Covers |
|---|---|---|
| [architecture.md](architecture.md) | General | Code structure audit: modules, global state, coupling, what to avoid and keep |
| [data-formats.md](data-formats.md) | General | Asset formats for loaders: sprites, palettes, terrain, maps, missions, definitions, sounds, saves |
| [asset-inventory.md](asset-inventory.md) | General | What assets exist on disk and where to read them from (for ADR-0003) |
| [original-assets.md](original-assets.md) | General | What the original KaM installation alone provides and what it lacks |
| [asset-provenance.md](asset-provenance.md) | General | Which r16397 inputs we read are missing from the original install (public-release question); partial |
| [simulation.md](simulation.md) | General | Tick, determinism, multiplayer, entities, economy, pathfinding, combat, rendering, scripts overview |
| [game-speed.md](game-speed.md) | General | Game speed control (F5-F8) |
| [camera.md](camera.md) | General | Camera: zoom, bounds, keys, scrolling |
| [sound.md](sound.md) | General | Sound and music |
| [minimap.md](minimap.md) | General | Minimap and tile ownership |
| [pathfinding.md](pathfinding.md) | General | Unit pathfinding |
| [ai-army-behaviour.md](ai-army-behaviour.md) | AI | Computer player army behaviour at runtime |
| [ai-mission-settings.md](ai-mission-settings.md) | AI | `SET_AI_*` mission settings across the 34 campaign missions |
| [ai-no-build.md](ai-no-build.md) | AI | Classic AI with `SET_AI_NO_BUILD` and which AI slices the campaigns need |
| [ai-town-building.md](ai-town-building.md) | AI | Classic AI town building and army supply |
| [campaign-data.md](campaign-data.md) | Campaign | TSK and TPR campaign data, progress and mission start |
| [campaign-house-locks.md](campaign-house-locks.md) | Campaign | House locks set by TSK and TPR scripts |
| [campaign-scripts-difficulty.md](campaign-scripts-difficulty.md) | Campaign | TSK and TPR scripts and difficulty handling |
| [campaign-ui.md](campaign-ui.md) | Campaign | Campaign screens in Remake r16397 |
| [campaign-ui-widgets.md](campaign-ui-widgets.md) | Campaign | Every widget on the campaign screens |
| [mission-end.md](mission-end.md) | Mission | Single-player mission end |
| [mission-goals.md](mission-goals.md) | Mission | `ADD_GOAL`, `ADD_LOST_GOAL`, victory and defeat |
| [mission-messages.md](mission-messages.md) | Mission | Mission messages and in-game alerts |
| [mission-script-timing.md](mission-script-timing.md) | Mission | Timing of mission script commands |
| [mission-matrix/README.md](mission-matrix/README.md) | Mission | Index and method of the per-mission command matrix |
| [mission-matrix/tsk-01-10.md](mission-matrix/tsk-01-10.md) | Mission | Mission matrix: The Shattered Kingdom 01-10 |
| [mission-matrix/tsk-11-20.md](mission-matrix/tsk-11-20.md) | Mission | Mission matrix: The Shattered Kingdom 11-20 |
| [mission-matrix/tpr-01-07.md](mission-matrix/tpr-01-07.md) | Mission | Mission matrix: The Peasants Rebellion 01-07 (partial) |
| [mission-matrix/tpr-08-14.md](mission-matrix/tpr-08-14.md) | Mission | Mission matrix: The Peasants Rebellion 08-14 |
| [combat-alliances.md](combat-alliances.md) | Combat | Hand alliances: mission command, default relations, symmetry |
| [combat-archer-house-route.md](combat-archer-house-route.md) | Combat | Target of an archer's march when attacking a house (`Route_Make`) |
| [combat-fight.md](combat-fight.md) | Combat | Single fight: action, damage, HP, death |
| [combat-group.md](combat-group.md) | Combat | Group-level combat |
| [combat-house-attack.md](combat-house-attack.md) | Combat | A unit attacking a house |
| [combat-projectiles.md](combat-projectiles.md) | Combat | Projectiles: flight, accuracy, hit |
| [combat-tiebreaks.md](combat-tiebreaks.md) | Combat | Ties and details: standard bearer, nearest member, projectile hit test, archer enemy search |
| [combat-ui-hp-owner.md](combat-ui-hp-owner.md) | Combat | Unit HP bar and the "Owner" tooltip (C11b) |
| [combat-warrior.md](combat-warrior.md) | Combat | Warrior in combat: detection, target, chase, disengage |
| [fog-of-war-model.md](fog-of-war-model.md) | Fog of war | Simulation model of fog of war |
| [fog-of-war-player.md](fog-of-war-player.md) | Fog of war | Fog of war as the player sees it |
| [unit-animal-movement.md](unit-animal-movement.md) | Unit | Movement of animals (wolf, fish, water creatures, duck) |
| [unit-group-orders.md](unit-group-orders.md) | Unit | Group movement orders |
| [unit-group-walk-start.md](unit-group-walk-start.md) | Unit | Group march start and shape of member routes |
| [unit-placement.md](unit-placement.md) | Unit | Units and groups from mission commands (`SET_UNIT`, `SET_GROUP`): parameters, layout, initial state |
| [unit-render.md](unit-render.md) | Unit | Drawing standing and walking units (group flag, animals) |
| [unit-walk.md](unit-walk.md) | Unit | Unit walking (`WalkTo`) |
| [unit-walk-animation.md](unit-walk-animation.md) | Unit | Tick-by-tick walk animation positioning, Remake vs ours |
| [animation-interpolation.md](animation-interpolation.md) | Unit | Interpolated (smoothed) animations |
| [economy-house-data.md](economy-house-data.md) | Economy | House data used by the economy (E1) |
| [economy-wares.md](economy-wares.md) | Economy | Wares: list, market prices, armament costs, icons |
| [economy-work-plan.md](economy-work-plan.md) | Economy | Citizen work plan in a production house (E3) |
| [economy-work-task.md](economy-work-task.md) | Economy | Citizen work task cycle: leave, work, return, store, rest |
| [economy-house-wares.md](economy-house-wares.md) | Economy | A house accepting and releasing wares (E6) |
| [economy-house-demand.md](economy-house-demand.md) | Economy | House demand and house state update (E7) |
| [economy-logistics-offers.md](economy-logistics-offers.md) | Economy | Serf logistics: offers and demands (E8) |
| [economy-logistics-assign.md](economy-logistics-assign.md) | Economy | Assigning deliveries to serfs and abandoning them (E10) |
| [economy-logistics-cost.md](economy-logistics-cost.md) | Economy | Cost of an offer-demand pair in serf logistics |
| [economy-delivery-task.md](economy-delivery-task.md) | Economy | Serf delivery task (E11) |
| [economy-citizen-home.md](economy-citizen-home.md) | Economy | A citizen taking a workplace house (E5) |
| [economy-house-go-in-out.md](economy-house-go-in-out.md) | Economy | Entering and leaving a house (`GoInOut`) and woodcutter animations |
| [economy-house-panel-layout.md](economy-house-panel-layout.md) | Economy | House panel (G1-10a): ware rows and storehouse panel |
| [economy-store.md](economy-store.md) | Economy | Storehouse: capacity, flags, destruction (E18) |
| [economy-trees.md](economy-trees.md) | Economy | Trees in the economy (felling, planting) and fish |
| [economy-woodcutter-render.md](economy-woodcutter-render.md) | Economy | Woodcutter rendering: chop and plant frames, falling tree, hand layer |
| [economy-fisher-trip.md](economy-fisher-trip.md) | Economy | Fisherman trip: in-house steps, failed catch, catch tick sequence (G3 #11) |
| [economy-construction-assign.md](economy-construction-assign.md) | Economy | Construction jobs and builder assignment |
| [economy-construction-hit-ticks.md](economy-construction-hit-ticks.md) | Economy | Builder hit ticks (S13, G2-14c) |
| [economy-construction-house.md](economy-construction-house.md) | Economy | House construction and repair (E14) |
| [economy-construction-placement.md](economy-construction-placement.md) | Economy | Plan placement and house locks (E15) |
| [economy-construction-road-field.md](economy-construction-road-field.md) | Economy | Road, corn field and wine field worker tasks |
| [economy-construction-render.md](economy-construction-render.md) | Economy | Construction rendering |
| [economy-plan-markup-geometry.md](economy-plan-markup-geometry.md) | Economy | Plan markup and fence geometry (G2-17) |
| [economy-g3-deposits.md](economy-g3-deposits.md) | Economy | Workers on depleting terrain resources (E16a) |
| [economy-g3-fields.md](economy-g3-fields.md) | Economy | Farmer and winemaker fields (E16b) |
| [economy-g3-food-houses.md](economy-g3-food-houses.md) | Economy | Food and animal houses: mill, bakery, swine, stables, butchers, tannery |
| [economy-g3-war-houses.md](economy-g3-war-houses.md) | Economy | War-industry houses and ware orders (E23) |
| [economy-g3-gaps.md](economy-g3-gaps.md) | Economy | Remaining G3 gaps |
| [economy-g4-barracks.md](economy-g4-barracks.md) | Economy | Barracks and recruits |
| [economy-g4-condition.md](economy-g4-condition.md) | Economy | Unit condition, starvation, thoughts |
| [economy-g4-inn.md](economy-g4-inn.md) | Economy | Inn and going to eat |
| [economy-g4-people-ui.md](economy-g4-people-ui.md) | Economy | People UI: school panel, inn panel, thought bubbles |
| [economy-g4-rally-flag.md](economy-g4-rally-flag.md) | Economy | Barracks rally point flag |
| [economy-g4-school.md](economy-g4-school.md) | Economy | School |
| [economy-g4-warrior-food.md](economy-g4-warrior-food.md) | Economy | Warrior hunger and feeding by serfs |
| [economy-g5-barracks-armor-panel.md](economy-g5-barracks-armor-panel.md) | Economy | G5 leftovers: barracks TakeOut rules, armor workshop toggle, panel states |
| [economy-g5-distribution.md](economy-g5-distribution.md) | Economy | Ware distribution ratios |
| [economy-g5-house-panel.md](economy-g5-house-panel.md) | Economy | Full house panel |
| [economy-g5-market.md](economy-g5-market.md) | Economy | Market |
| [economy-g5-stats.md](economy-g5-stats.md) | Economy | In-game statistics page |
| [economy-g5-townhall-gold.md](economy-g5-townhall-gold.md) | Economy | Town hall gold limit and acceptance |
| [house-placement.md](house-placement.md) | House | Mission-placed house (`SET_HOUSE`): parameters, footprint, terrain effects |
| [house-render.md](house-render.md) | House | Drawing a finished house on the map |
| [house-unlock.md](house-unlock.md) | House | House unlock tree |
| [gui-build-menu.md](gui-build-menu.md) | GUI | Build menu and build cursor modes |
| [gui-fonts.md](gui-fonts.md) | GUI | Font loading and text drawing |
| [gui-gameplay-layout.md](gui-gameplay-layout.md) | GUI | In-game side panel layout and UI scaling to resolution |
| [gui-ingame-menu.md](gui-ingame-menu.md) | GUI | In-game menu, pause, in-match save and load |
| [gui-selection-orders.md](gui-selection-orders.md) | GUI | Selection and mouse orders in game |
| [gui-texts.md](gui-texts.md) | GUI | UI texts and unit names |
| [gui-unit-panel.md](gui-unit-panel.md) | GUI | Unit and group panel |
| [gui-widgets.md](gui-widgets.md) | GUI | Drawing UI widgets and cursors |
| [menu-load-save.md](menu-load-save.md) | Menu | Load game screen, save metadata, in-game save naming |
| [menu-options.md](menu-options.md) | Menu | Options screen and settings storage |
| [menu-shell.md](menu-shell.md) | Menu | Menu shell |
| [editor-navigation.md](editor-navigation.md) | Menu | Map editor navigation: menu page, new/open, save, quit, quick play, return to editor |
| [match-lobby.md](match-lobby.md) | Menu | Multiplayer lobby, slot types, start validation, start presets, peacetime (phase 7, lobby half) |
| [menu-single-map.md](menu-single-map.md) | Menu | Single-player map list screen |
| [match-end.md](match-end.md) | Match | Match end: victory and defeat in skirmish and MP, results screens, return to lobby, disconnect (P7-R(b)) |
| [match-network.md](match-network.md) | Match | In-match MP features: chat, pause and speed, ping, desync, disconnect and reconnect, host migration, replays, spectators, server (P7-R(c), partial) |
| [match-reconnect.md](match-reconnect.md) | Match | Return to a running MP match: auto-reconnect sequence, command resync, wait overlay, drop by host, limits, failures, widget list (stage 8.8) |
| [map-transfer.md](map-transfer.md) | Menu | Map download in the multiplayer lobby: who sends, what each player sees, name clash, cancel |
| [match-save-lobby.md](match-save-lobby.md) | Match | MP save and autosave, loading a save from the lobby (slot matching), the vote to return to the lobby (stage 8.9) |
| [mp-save-absent-humans.md](mp-save-absent-humans.md) | Match | A saved human hand nobody takes at start: no controller, goals aimed at it disabled, no lobby check (slice 8.9j) |
| [match-chat.md](match-chat.md) | Match | In-match chat: shared lobby/match history and its lifetime, input, recipients, sounds, unread counter, widget table (stage 8.10) |
| [replays.md](replays.md) | Match | Replays: recording as saves, log and checkpoint files, replays menu, viewer controls, seek by checkpoints, end of log, desync (stage 8.7) |
| [replays-ui.md](replays-ui.md) | Match | Replays: widget lists for the replay bar, bar drawing, end-of-log panel and the Replays menu page (stage 8.7) |
| [map-file.md](map-file.md) | Map | `.map` file read byte by byte |
| [map-objects-render.md](map-objects-render.md) | Map | Drawing map objects: trees, stones, bushes, corn, vines |
| [tile-overlays.md](tile-overlays.md) | Map | Tile overlays: roads, digging stages, fields |
| [terrain.md](terrain.md) | Terrain | Terrain (answers for ADR-0004): logical cell, corner heights, passability |
| [terrain-pace.md](terrain-pace.md) | Terrain | Terrain scan phase (`TERRAIN_PACE`) and `JamMeter` |
| [terrain-addn-conversion.md](terrain-addn-conversion.md) | Terrain | Tile to vertex-kind conversion: `GenerateAddnData`, `ADDN/TILE` chunk |
| [terrain-mask-selection.md](terrain-mask-selection.md) | Terrain | Choosing tile look from four corner kinds: Combo vs mask layers |
| [terrain-mask-sprites.md](terrain-mask-sprites.md) | Terrain | Transition sprites: base tile AND mask, `genInfo` mapping |
| [terrain-render-layers.md](terrain-render-layers.md) | Terrain | Drawing a terrain tile: layers, blending, animations, water light |
| [terrain-tiles.md](terrain-tiles.md) | Terrain | Tile identity: `tiles.json` flags, terrain kinds, editor brushes, stone mining, role of height, random map generator |
| [terrain-resources.md](terrain-resources.md) | Terrain | Deposits, fields and terrain flattening under a house (Q1, Q2, Q7) |
| [map-composition.md](map-composition.md) | Terrain | Composition of 18 hand-made multiplayer maps: starts, separators, crossings, landmarks |
| [mountain-shape.md](mountain-shape.md) | Terrain | Folds, outline and ore stages of hand-made mountains, with a generator recipe |
| [bridges-waterfalls.md](bridges-waterfalls.md) | Terrain | Tiles, sizes and heights of hand-made bridges, waterfalls and walls |
| [water-flow.md](water-flow.md) | Terrain | Water flow direction: tile rotation and animation, carrying a direction from the generator, waterfall, swamp and sea |
| [editor-panels.md](editor-panels.md) | Editor | What the pages of Remake's map editor show, from the owner's screenshots; what is worth taking |
| [editor-town.md](editor-town.md) | Editor | Every tab and sub-tab of the editor; placing houses and units, locks, editing what is placed |
| [editor-brush-options.md](editor-brush-options.md) | Editor | Options of the terrain brush: masks, random elements, objects, deposit amount, water direction, and what they would mean for us |
| [debug-tools.md](debug-tools.md) | General | Remake debug panel (F11), `SHOW_*` / `OVERLAY_*` toggles and overlays by group, what ours has, what to adopt for editor, generator and AI |
| [sprites-houses.md](sprites-houses.md) | Sprites | House sprites (`Houses.rxx`): semantic names for the importer |
| [sprites-mapelem.md](sprites-mapelem.md) | Sprites | Map object sprites (`Trees.rxx`) and `mapelem.dat`: semantic names |
| [sprites-units.md](sprites-units.md) | Sprites | Unit sprites (`Units.rxx`): semantic names from `unit.dat` |
| [sprite-soft-shadows.md](sprite-soft-shadows.md) | Sprites | Sprite soft shadows, Remake vs ours |
