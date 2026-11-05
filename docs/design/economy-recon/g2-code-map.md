# G2 code map (construction), pinned to main 7805f3f

Format: `path:lines — symbol — role — G2 impact`. Lines approximate where only a grep hit was read.

## Sim

- `sim/house.hpp:31-89` — `House` — finished house only: type, owner, x/y, damage, wareIn/Out, reservedOut, open/inTransitDemand, stock, worker, workState, workAnimStart, unstaffedTicks. No build state — G2 adds a build phase (plan/wood/stone/progress) here or a separate `BuildSite` pool.
- `sim/house.hpp:63-88` — `House::visit` — archive description, also the state hash — new fields need a `kWorldSaveVersion` bump.
- `sim/world_save.hpp:20` — `kWorldSaveVersion = 31` — bump per format change (G2: house build state, tasks, new overlay data).
- `sim/world.cpp:1211-1214` — `World::hashState` — hashes `visit(archive, *this)`, so the hash follows `visit`; no separate hash code.
- `sim/world.cpp:423-441` — `World::insertBuiltHouse` — only way a house enters; sets `TileLock::House` on plan tiles, updates passability, demand, `m_logisticsDirty`. Does not check place/heights/overlays. G2: construction completion calls it (or a "finish site" path), the placement check goes in the plan command.
- `sim/world.cpp:56-90` — `housesMatchTerrain` — load invariant: House lock exactly on plan tiles of the houses; a site that locks tiles must be in this check.
- `sim/world.cpp:614-629` — `World::houseAt` — resolves tile to house by "lock == House", then scans houses. Sites would need the same (or a second lock value).
- `sim/world.cpp:800-880` — `World::destroyHouse` — releases worker, closes deliveries, clears locks, unit eviction. G2: site cancel/destroy needs an analogue (return builder, drop reservations).
- `sim/world.cpp:925-984` — `World::tick` — order: trees, groups, units, houses, projectiles, commands, sweep, passability update, logistics. Build progress belongs in units/houses; new commands apply at step 8.
- `sim/terrain.hpp:19-26` — `TileOverlay` None, Dig1-4, Road (=5) — dig stages and road already exist as values.
- `sim/terrain.hpp:33-38` — `TileLock` None, House only — comment says Fenced/Digged join with construction. G2 adds them.
- `sim/terrain.cpp:53-60` — `setTileOverlay`/`setTileLock` — the only setters; sim code writes overlays nowhere during play (only mission import, `game/mission_terrain.cpp:378,536`). G2 must add sim-side writers plus a `TerrainDirty` rect and passability update.
- `sim/passability.cpp:113-141` — `computePassability` — `lockAllowsUnits(lock)` zeroes all masks; WalkRoad only for `Road`; `Dig4`/`Road` count as road-like (crabs) and `cropField` blocks wolf/crab. G2: define the walkability of Fenced/Digged sites and the Dig1-3 stages.
- `sim/passability.hpp:22,119` — `Passability::WalkRoad = 4`, `TileSurroundings::cropField` — road passability and the field flag. The sim derives fields from objects: no field state of its own (see Notes).
- `sim/walk_connect.cpp:35-38` — WalkRoad areas with 4-neighbours — a new road tile joins/splits areas; `World::roadConnected` (world.hpp:234) is the O(1) query.
- `sim/command.hpp:78-80` — `Command` variant (9 alternatives: 3 terrain, 6 group orders) — G2 appends `PlaceHousePlan`, `PlaceRoad`, `PlaceField`/`PlaceWine`, `Cancel*`, never reordering.
- `sim/command_codec.hpp:13-21` — `encodeCommands`/`decodeCommands` — the alternative index is in the format; new commands need codec cases (`sim/src/command_codec.cpp`).
- `sim/world.cpp:888-892,943-953` — `World::enqueue(hand, cmd)`; tick visits `m_pending`, calls `apply(hand, c)` for group orders and `apply(c, dirty)` for terrain — G2 needs a third `apply` form (hand + dirty).
- `sim/world.hpp:402-411` — `apply` overloads — add per new command.
- `sim/unit.hpp:527-528` — `UnitTask` = NoTask, VanishTask, MemberOrderTask, DieTask, GoHomeTask, WorkTask, DeliverTask — saved by index (append only, `world_save.cpp:49-56` visitAlternatives). G2: `BuildTask`/`DigTask`.
- `sim/unit_walk.cpp:260-346` — `World::updateUnit` — arrival, action, then `updateHouseAttack`, `updateGoHome`, `updateWork`, `updateDeliver` in that order; one more `updateBuild` goes there.
- `sim/unit.hpp:402-418` — `GoHomeTask`/`HomePhase` — homeless seek, walk, enter, rest; `citizen_home.cpp:86-126` (`updateHouses`/`seekHome` -> `assignWorker`) matches a free house by worker type. A builder has no home: it is matched to sites by a separate pass.
- `sim/unit.hpp:421-492` — `WorkTask`/`WorkPhase`/`FieldAction`/`FieldStep` — a worker's cycle inside its house with a field-work plan (chop/plant). Pattern to follow for dig/hammer steps: an outside plan with stand tile, leave/enter via door.
- `sim/unit.hpp:496-526` — `DeliverTask`/`DeliverPhase` — carrier goes source door -> target door; holds `EntityId<Delivery>`.
- `sim/delivery.hpp:14-34` — `Delivery` — source, ware, target are `EntityId<House>`; the target is a house only. A site cannot be a target: G2 changes `target` to a house-or-site reference or has the site occupy a `House` slot in build state.
- `sim/world.hpp:173-175` — `openDelivery`/`closeDelivery` — only writers of the reservations; demand model in `House::openDemand[slot]` per input slot (`world.cpp:473 updateInputDemand`), store = `kUnlimitedDemand`. A site demands wood/stone through the same counters (inputs not in `houseEconomy`).
- `sim/logistics.cpp:25`, `delivery_target.cpp`, `deliver.cpp:32` — `updateLogistics`, target choice, `updateDeliver` — match offers to demand, deliver on arrival; deliver code assumes a finished house with a door.
- `sim/world.hpp:181-196` — `assignWorker`, `releaseWorker`, `enterHouse`, `leaveHouse` — the worker link and the door step, reusable for a builder entering nothing (site has no interior): differs.
- `sim/world.cpp:762-768,1110-1130` — worker evict / `destroyHouse` interplay — tasks in flight when a house dies; same for sites.
- `sim/tree_growth.cpp:83-84` — Dig4/Road stop tree growth — G2 sites must not break this rule.

## Data and mission

- `assets_src/houses/houses.json:3-31` — 29 types with plan, inputs, outputs, worker; `woodCost`/`stoneCost` only on marketplace (line 31); `data/house_types.hpp:57-60,80` `HouseBuildCost cost`. Costs for the other types come from houses.dat.
- `data/house_dat.hpp:76-100` — `HouseDatRecord` — `woodCost`, `stoneCost` (91-92), `buildSupply` offsets (94), `woodPic`/`stonePic` (77-78), `woodPal`/`stonePal` order sprites, `woodPicSteps`/`stonePicSteps` (84-85), `entranceOffsetX`. All parsed (`data/src/house_dat.cpp:27-50`); no consumer reads cost, steps or buildSupply yet.
- `data/house_types.hpp:42-50` — plan 4x4, position tile `[3][2]`, 0/1/2 (entrance 2) — footprint and door of a plan.
- `assets_src/units/units.json:12` — `builder` id 9, citizen, datRecord 9, walk. Present in data only; no `UnitType::Builder` constant or sim code (grep for "builder" in `src/` empty). Animations come from `units.dat` through `data/unit_dat.hpp`.
- `assets_src/terrain/overlays.json`, `data/tile_overlays.hpp`, `render/tile_overlays.cpp:11-56` — the Dig1-4/Road tile pictures. Already drawn.
- `game/mission_terrain.cpp:171,196-207,293,378,536` — `SET_HOUSE`, `SET_STREET`, `SET_FIELD(_STAGED)`, `SET_WINEFIELD(_STAGED)`; roads written as overlay `Road`; fields as map objects (Corn/Wine, `objects.fields.corn/wine`) plus a Dig overlay kept (`:495`); `FieldType` in the mission code only, so field rules (`isField` :468-474) are not in sim.
- `game/src/original_map.cpp:208` — calls `insertBuiltHouse` for the mission houses.
- Build sprites in importer: the House draw uses `Houses.rxx` ids `woodPic`/`stonePic` (research `construction-render.md:51`: `WoodPic+1`/`StonePic+1`; supply wood `260+n-1`, stone `267+n-1`). The `*Pal` order sprites are not in the RXX (`sprites-houses.md:47`), so the reveal mask must be generated from sprite alpha (unverified, `construction-render.md:56`). I did not check the importer for these ids.

## UI, render, game

- `game/panel_layout.hpp:39-46` — `kTabCount = 4`, tab sprite/hint/box constants; `panel_ui.hpp:20-23 tabBox`, `panel_ui.cpp:19,53` — four tab buttons exist, but the only page content is the group/house pages (`PanelUi::showGroup/showHouse`, `panel_ui.hpp:54-58`). No Build page: G2 adds `ui::BuildPanel` (like `ui/house_panel.hpp`) and a page switch.
- `game/game_input.cpp:101-128` — `GameInput::updateUi` — a tab click resets selection (`tabClicked`); no tab state kept. G2 needs a `m_tab` and the build mode here.
- `game/game_input.cpp:151-231` — `updateWorld`/`updateSelection`/`updateMarch` — `session.enqueue(localHand, cmd)` at 117, 214, 227. Placement mode takes the left click before selection.
- `game/game_session.hpp:59` — `GameSession::enqueue` -> `World::enqueue`; `application.cpp:508` other call.
- `game/panel_layout.hpp:63-77` — `CursorKind` Default, Scroll0-7, Drag, Info, Attack; `panel_layout.cpp:5 cursorSpec`, `game_ui.cpp:134-190` builds them from GUI.rxx. No build cursors (road/field/wine/erase, house-plan ghost): extend the enum.
- `render/world_sprite_layer.hpp:26-36` — `HouseDrawItem` (type, owner, x, y, state, work, workStep, wareIn/Out) — finished houses only; add build progress fields.
- `render/world_sprite_layer.cpp:143-194` — `collectHouses` — layers: `stonePic` body, ware piles, work/smoke animations; sort key (75-83) already uses `woodPic`. G2 adds the construction layers (wood/stone reveal, supply piles).
- `game/unit_sprites.cpp:390-401` — `addHouses` in `buildWorldDrawList` — builds `HouseDrawItem` from `World::houses()`; sites must be added here (or by a second list), plus fog filter.
- `render/tile_overlays.cpp`, `render/terrain_shaders.hpp:39,95` — overlay layer: R16UI texture; dig stages and road are drawn; the dirty rect re-upload follows `TerrainDirty` (`sim/terrain_dirty.hpp`).
- `ui/house_panel.hpp`, `game/house_panel.cpp:83` — the house page model — shows worker; a site page does not exist.

## Notes

- **Tile lock invariant** ("tile House <=> a house covers it", `world.cpp:616`, `housesMatchTerrain`, `insertBuiltHouse`, `destroyHouse`): site tiles need either the same lock (site as `House` in a build state) or new lock values with matching load check and `houseAt`.
- **`houseAt` is a linear scan** over houses (`world.cpp:620`), called per frame by input; many sites make it hot. Keep a tile-to-id index if G2 adds sites.
- **Demand target limitation**: `Delivery` and `openDemand` assume `EntityId<House>` and an input slot of a `houseEconomy` row; the site inputs (wood, stone) have no slot, so G2 must decide: site as a House with a build-input row, or a new demand kind. This choice also fixes `destroyHouse`, save and the invariant `deliveriesMatchHouses` (world.hpp:437).
- **No sim writer for overlays, roads, fields**: only mission import mutates them; no field growth/stage code in sim (corn stages are map objects, `tree_growth.cpp` handles trees only). Farm output, `FieldAction` ("Plant" is for trees) and the field state are G3-adjacent but the plan/dig step of fields and wine is G2.
- **Determinism**: build progress in ticks/ints; the worker choice (nearest builder, free site) must iterate pools by slot, not by address.
- **Save/hash**: every new state field goes into `visit` so it enters both save and hash; unit tasks are saved by variant index, so append only.
- **WalkRoad**: Road overlay sets it, and a new road splits/joins walk areas; the `m_tickDirty` + `m_passability.update` path in `tick()` already covers command writes (lines 957-964) — use the dirty rect for overlay changes too.
- **Gaps**: no builder unit type or task, no build costs consumed anywhere, no placement check (`CanPlaceHouse`) in sim (only `mission_terrain.cpp:293` for scripts), no build UI or cursor, no construction render, no sprite check for the `Alt`/mask reveal in the importer. Not read: `data/unit_dat` builder animation rows, importer code for Houses.rxx.
