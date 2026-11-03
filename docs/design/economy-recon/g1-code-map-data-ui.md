# G1 code map: data, mission loading, UI, render

pinned to main @ c6cb351 (2026-11-03). Scope: outside the sim core. Source: ADR-0015 pkt 1-2, 11, 12.

## Data and importers
- `src/data/include/kr/data/house_types.hpp:47-79` — `HouseBuildCost`, `HouseTypeDefinition`, `HouseTypeTable` — house type from houses.json (plan, mine, hiddenActions, cost only for the marketplace) — add inputs/outputs (ware ids), worker unit type; no stats yet
- `src/data/include/kr/data/house_types.hpp:88-91,103` — `parseHouseTypes`, `readHouseTypes`, `houseMaxHealthTable` — JSON loader pattern (`JsonError`, `readX(path)`) — template for `readWares`/`readWorkRecipes`; parser must read the new houses.json keys
- `src/data/include/kr/data/house_dat.hpp:42-62,76-114` — `HouseAction`, `HouseDatRecord`, `HouseDatFile` — houses.dat already holds `woodCost/stoneCost` (91-92), `workerWork/workerRest` (95-96), `wareInput/Output[4]` (97-98), `resProductionX` (99), `workerType` (102), `anims[Work1..5/Smoke/Idle]` (83) — nothing to import; add a getter combining it with houses.json plus Remake patches as overrides (e.g. fisherman, sprites-houses.md:255)
- `assets_src/houses/houses.json:3-31` — one line per house (sawmill 3, woodcutter 12, store 14) — add inputs, outputs, worker type per entry
- `assets_src/wares/wares.json` — new, 28 entries in original order (ADR pkt 2; L1) — name index 30+id, icon 351+id, food/arms groups
- `assets_src/houses/` (or `assets_src/economy/`) — new work-recipe file (ADR pkt 2) — cycle recipes, WorkCyc 15/12, AfterWorkDelay 20/0, 10 ticks before the fall (D5/D6)
- `assets_src/units/units.json:3-8` — serf (id 0), woodcutter (1), carpenter (5), all `kind: citizen`, `datRecord == id` — no change expected; D3 test maps house `workerType` onto these ids
- `src/data/include/kr/data/unit_types.hpp:51-71,110-115,141-155` — `UnitStatPatch`, `UnitTypeDefinition`, `UnitRules`, `UnitCombatTraits`, `unitCombatTraitsTable` — JSON holds ids and patches only; `unitCombatTraits` takes `Work` and `Die` counts from unit.dat — pattern for work/walk-with-load frame counts of the woodcutter
- `src/data/include/kr/data/unit_dat.hpp:60-96` — `UnitStats`, `UnitDatRecord::anim(action, dir)`, `serfCarry[28]` — stats and all 14 actions x 8 directions per unit — source of animation lengths; `serfCarry` = the serf's ware sprites (28 wares)
- `src/game/src/world_assembly.cpp:24-110` — `loadSimData` — reads every rule file, a bad file = start error; ends with `UnitDefinitions` — add reading wares.json and the recipe file
- `src/game/include/kr/game/world_assembly.hpp:29-36,78-79` — `SimData`, `buildWorld` — holder of the loaded tables, passed to `World` — new field(s) for wares and recipes (and a getter into `World`)
- `src/sim/include/kr/sim/unit.hpp:30-72` — `UnitDefinitions` (not saved, not hashed) — natural place (or a sibling struct) for the economy definitions handed to `World`

## Mission loading
- `src/game/src/mission_terrain.cpp:151-205` — `apply` — if-chain of commands; the rest are skipped silently — add `ADD_WARE`, `ADD_WARE_TO_SECOND` (L25) to the player's store
- `src/game/src/mission_terrain.cpp:267-293,297-304,340-368` — `addScriptHouse`, `addStore`, `placeHouse` — SET_HOUSE/SET_STOCK produce `MissionHouse{type,owner,x,y}` only — no change for occupancy (the worker is a separate unit)
- `src/game/src/mission_terrain.cpp:106-116,415-420` — `run`, `addRoad` — SET_STREET and 3 store tiles go to `m_roadsByHand`, then `Road` overlay (ownerless) — R1: the overlay already is the road; hand index is lost (no change unless roads need an owner)
- `src/game/include/kr/game/original_map.hpp:33-41,88-97,181-192` — `MissionHouse`, `OriginalMap`, `PopulatedIds` — result of the import — add a list of ware additions (hand, which store, ware, amount)
- `src/game/src/original_map.cpp:201-248` — `populateWorld` — houses (`insertBuiltHouse`), then units/groups in file order, then orders — then the ware additions into the stores (after the houses); `FindHome` runs in the first ticks, no occupation in the loader
- `src/sim/include/kr/sim/house.hpp:14-34` — `House{type,owner,x,y,damage}` + `visit` — only sim-side counterpart; the fields from ADR pkt 3, 12 go here (outside this map)

## Panels
- `src/ui/include/kr/ui/house_panel.hpp:17-50` — `HousePanelModel`, `HousePanel` — name, flag, health bar; `apply(tree, texts, model, flagFrame)` — add ware rows (icon sprite id, count) and worker present/absent; warehouse needs its own model (28 icons with stocks)
- `src/ui/src/house_panel.cpp:9-14,28-58` — page boxes (180x70), constructor, `apply` — layout constants and controls; page grows for the rows; icon `tree.assets().atlas.gui(351+id)`
- `src/game/include/kr/game/house_panel.hpp:19-21`, `src/game/src/house_panel.cpp:10-28` — `housePanelModel` — fills the model from `World` (name from the script id, health) — read the house's slots, stock and worker
- `src/game/src/game_input.cpp:143-148`; `src/game/src/panel_ui.cpp:39,57,74-80` — model feed, `PanelUi::showHouse`/`relayout` — calls `housePanelModel` each frame, places the page at `kGroupPageX`, `top + kGroupPageOffsetY` — switch between the house and warehouse page by type (`store` script id 11)
- `src/game/include/kr/game/panel_layout.hpp:31-46` — `panelControlsTop`, tab constants — geometry the page sits in — no change (check the page fits in the height)
- `src/render/include/kr/render/ui_atlas.hpp:13-34` — `UiAtlasMap::gui(number)` — GUI.rxx sprite `n` = slot `n-1` — ware icon 351+id is available without changes

## Render
- `src/render/include/kr/render/world_sprite_layer.hpp:24-29,50-53` — `HouseDrawItem{type,owner,x,y}`, `collectHouses` — body + flags only — optional: ware stacks (`supplyIn/Out` in `HouseDatRecord`, 81-82) and Work/Smoke animation by the house state; needs `state` and ware counts in the item
- `src/game/include/kr/game/unit_sprites.hpp:69-79,131,171` — `WorldDrawList`, `drawnAction` — builds house/unit lists; unit action from the snapshot (`sim/snapshot.hpp:31 animId`, `StayAction::anim`, `unit.hpp:81-97`) — woodcutter work = `StayAction{anim=Work}`; carrying a log/plank needs a ware sprite or another action; units in a house (`insideHouse`) must be skipped
- `src/game/src/game_ui.cpp:43` — `GUI.rxx` loading — already provides the atlas

## Footnotes
(a) `units.json` has no defence or HP at all (only `statPatches`, `unit_types.hpp:24`). Stats of every type, civilians too, come from unit.dat: `UnitDefinitions::stats[type]` (`sim/unit.hpp:32`), used by `world.cpp:228` (starting HP) and `combat_fight.cpp:60` (defence). Their values for the 14 civilians are in the binary: not verified, a test on `KR_KAM_REMAKE_DIR` should pin them (W9). No change to units.json needed.
(b) Woodcutter frames: `UnitDatRecord::anim(Work/Work1/WalkTool/WalkBooty, dir).count` of record 1; extend `unitCombatTraits` (`unit_types.cpp:462`) or add a sibling table. Sawmill frames: `HouseDatRecord::anim(Work1..5).count`, already read. The time to enter/leave a house: no field is read by any importer; unit.dat `UnitStats` has x-fields of unknown meaning (`unit_dat.hpp:60`) and `canWalkOut`. Not verified; D5 treats it as data from unit.dat, so a research question (closest: stepTicks of the walk step to the entrance).
(c) Ware icons 351-378 = sprites of `GUI.rxx` (`economy-wares.md:124`), already loaded in `game_ui.cpp:43` and in the UI atlas (`ui_atlas.hpp:23`). `tools/asset_import` does not exist yet (Glob empty), so ADR-0003 pkt 7 applies: the game reads the .rxx at runtime. For the panel: `atlas.gui(351 + wareId)`, nothing to import.
(d) Loaders belong in `data` (deps: core only, `overview.md:41`): new `ware_types.hpp` and recipe header with `parse`/`read` in the `house_types.hpp` style. `game::loadSimData` (`world_assembly.cpp:24`) calls them and hands the result into `World` as a definition struct (not saved); `sim` (core, data) only receives it. overview.md:76-79 lists the files whose error stops the start: add the new ones there (kept-current document).
(e) Mission: `SET_HOUSE`/`SET_STOCK` give the house only (`placeHouse`, `populateWorld` 207-212); no workers are created. Units are `SET_UNIT*` from the mission (`mission_units.cpp`); occupancy is `FindHome` in the sim. Roads: `SET_STREET` and 3 tiles under the store become the `Road` overlay at the end of `run` (106-116), with no owner; ADR pkt 11 `WalkRoad` reads that overlay in `PassabilityCache`.

## Risks
- houses.dat `wareInput/Output` numbering and `workerType` (index into Remake's unit table) differ from our ids (`economy-house-data.md:9,13`); a mapping and the D3 test are needed. Slots in the dat are not read by Remake, the test only prints them.
- `ADD_WARE` is the only way to fill a store from a mission (L25); without it the G1 loop has no stock in the test missions.
- The panel and the render read `House` from `World` each frame; new fields in the item must stay small, because `collectHouses` takes the list per frame.
- A new file in `assets_src` must reach the build (copy rule next to `houses.json`); unverified in CMake, not checked here.
