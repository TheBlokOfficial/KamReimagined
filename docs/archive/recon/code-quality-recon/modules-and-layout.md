# Modules and layout recon (code-quality audit)

Scope: `src/` include graph, header fan-in, folder layout, architecture docs. Measured 2026-11-20 with Grep on `#include` lines; file internals not reviewed. Counts are files in `src/` (tests excluded) unless noted.

## 1. Actual vs intended dependencies

**Verified clean.** Zero upward or sideways includes: core includes nothing; data includes only core; sim only core+data (0 hits for render/ui/game/platform); platform only core; render never includes ui/game; ui never includes sim/game; app includes no sim/render/ui/platform. The CMake DEPS in `src/*/CMakeLists.txt` match the table in `docs/architecture/overview.md:37-49` (core -; platform core; data core; sim core data; render core platform data sim; ui core platform data render; game core platform data sim render ui). The layering is real and enforced by CMake; this is not a problem area. (Severity: none.)

**Not a bucket by dependency, but a bucket by content (medium).** `game` is the only module with a broad DEPS list (6 modules), as designed. But its 54 files hold more than composition: `original_map`, `mission_terrain`, `mission_units`, `world_assembly`, `scenario`, `scenario_expect` (map/mission import and test-scenario runner, the overview itself says these move to an importer, `overview.md:72-75`); presentation logic (`house_panel`, `group_panel`, `panel_layout`, `panel_ui`, `game_ui`, `unit_sprites`, `projectile_sprites`, `ground_decals`, `build_cursor`); input/camera (`game_input`, `camera`, `unit_pick`); orders (`group_march`, `group_attack`); loop (`fixed_step_loop`, `game_speed`, `application`). 29 of 54 game files include `kr/sim/` (list: `grep kr/sim src/game`), and `ui` has its own `house_panel`/`army_panel`, so panel code is split across two modules with the same names. Direction: carve out `game` content into (a) map/mission import + scenario runner (a `content`/`import` layer above sim+data, no render/ui; also what headless tests/tools need), (b) HUD glue next to `ui`, (c) thin `game` shell.

**DEPS broader than needed (low).** `ui` DEPS `platform`+`render`, but only 2 ui files (`widgets.hpp` 3 includes, `army_panel.hpp` 1) include render/platform, 4 includes in total. `ui` also lists `data`. Harmless; consider whether ui should depend on render at all (a narrow "draw list/font" interface would let ui be tested without GL). `render` DEPS sim is justified but see section 2.

**No hub other than game.** Only `game` has fan-out > 3. `app` is 1 file, correctly thin. `audio`/`net` do not exist yet.

## 2. Header fan-in and reach into sim internals

Counts are files in `src/` that include the header (production only):

| Header | Fan-in | Lines | Note |
|---|---|---|---|
| `kr/sim/world.hpp` | 52 | 1366 | 36 sim `.cpp`, 9 game files, 1 render header; itself includes 26 sim + 5 data headers |
| `kr/sim/direction.hpp` | 27 | small | leaf type, fine |
| `kr/sim/terrain.hpp` | 23 | 280 | 7 render headers, many game |
| `kr/sim/unit.hpp` | 16 | 970 | pulled in by `world.hpp` to everything |
| `kr/sim/entity_id.hpp` | 16 | small | leaf, fine |
| `kr/sim/house.hpp` | 13 | 305 | render `world_sprite_layer.hpp` |
| `kr/core/fixed.hpp` | 12 | | leaf, fine |
| `kr/core/binary_stream.hpp` | 11 | | leaf, fine |
| `kr/sim/command.hpp` | 10 | | the intended write path, fine |
| `kr/sim/{entity_id,command,direction,pool,group}` combined | 62 includes in 41 files | | |

**World is the god class (high).** `world.hpp` (1366 lines) transitively drags `unit.hpp` (970), `house.hpp`, `terrain.hpp`, `projectile`, `plan`, `pathfinder`, `occupancy`, etc. Its members are defined across 33 `sim/src/*.cpp` files (338 `World::` definitions; `world.cpp` 2532 lines with 102 of them, `unit_interaction.cpp` 29, `group_order.cpp` 30, `unit_walk.cpp` 22). So the split into files is cosmetic: every file is "the whole world" and sees all state. This is the main cause of "one file pulls in everything". Direction: separate state (World data structs) from systems (free functions or small system classes taking only the slices they need, e.g. `Economy&, const Terrain&`), keeping World as the owner/facade; the ordering lives in one place.

**Outer modules reach into sim state, not a read interface (medium-high).** The overview says render/audio/ui read through "read-only views" (`overview.md:54-56`); in code there is no `WorldView`: `render/terrain_appearance.hpp` (public header) includes `kr/sim/world.hpp`; render headers include `terrain`, `terrain_dirty`, `direction`, `house`, `stone_dig`; 10 game public headers (`scenario`, `world_assembly`, `unit_sprites`, `group_panel`, `house_panel`, `unit_pick`, ...) and `game_session.hpp`, `game_input.hpp`, `build_cursor.hpp`, `ground_decals.hpp` include sim headers. `application.cpp` (985 lines) has 27 `kr/` includes. A real narrow read API would cut the compile-time and conceptual coupling. Direction: a `sim` read facade (const queries for render/HUD: terrain grid, unit draw state, house draw state, selection info) in one small public header, and mark everything else in `include/kr/sim` as internal (or move it to `src/`; 42 headers are currently all public, many are system internals such as `combat_fight`, `group_lanes`-style, `walk_connect`, `occupancy`).

## 3. Folder layout

Flat folders: sim 97 files (53 `.cpp` + 42 public headers + private), data 70 (32 `.cpp`), game 54 (26 `.cpp`), render 29, ui 15. For a project this size 50-100 files per module in one directory is common in small/medium C++ code bases but is at the upper edge, and here the names alone show clear subsystems; the real cost is discoverability (an agent must read the list to know where "inn", "market" or "pathfinder" live) and the lack of any enforced internal layering. The public-header layout `include/kr/<module>/*.hpp` is standard.

**Proposed grouping (names only).**
- `sim`: `terrain/` (terrain, terrain_kind, terrain_generator, terrain_dirty, terrain_flatten, stone_dig, ore_dig, tree_growth, field_growth, passability, placement, build_query); `nav/` (pathfinder, walk_area, walk_connect, occupancy, jam_meter, group_lanes, abandon_walk, animal_steer, unit_walk); `economy/` (delivery, delivery_target, deliver, logistics, house_work, plan, plan_kind, market, inn, school, barracks, citizen_home, hand_stats); `construction/` (build_task, build_assign, build_dig, build_field, build_hit, house_cells); `combat/` (combat_*, group_*, projectile, house_attack, storm, formation_assignment); `entity/` (unit, unit_death, unit_interaction, house, entity_id, pool, direction); `core/` (world, world_event, world_save, snapshot, command, command_codec, rng_domain).
- `data`: `formats/` (rxx_file, fntx_file, libx_file, map_file, house_dat, unit_dat, anim_loop, palette, zlib_inflater, json, kam_tiles, scenario_file, mission_script); `rules/` (combat_rules, movement_rules, work_plans, house_types, unit_types, ware_types, ware_distribution, market_ratios, deposit_table, build_menu, map_object_rules, map_elements, terrain_kinds); `look/` (tile_look*, tile_overlays, terrain_transitions, player_colors, color, market_look, scenario_palette, localized_texts).
- `game`: `app/` (application, game_session, game_speed, fixed_step_loop, data_file_policy, hand_name); `content/` (original_map, mission_terrain, mission_units, world_assembly, scenario, scenario_expect, terrain_editor); `input/` (game_input, camera, unit_pick, build_cursor, group_march, group_attack); `hud/` (game_ui, panel_ui, panel_layout, house_panel, group_panel, unit_sprites, projectile_sprites, ground_decals, map_view).

**Cost.** Mechanical: `kr_add_module(... SOURCES ...)` paths change (one list per module), include paths become `kr/sim/economy/market.hpp` (touches ~every sim/game/render include, scriptable, one big mechanical commit) or keep a flat public path and only move `.cpp`/private headers into subfolders (zero include churn, no CMake mechanics beyond the SOURCES list; weaker signal). Merge conflicts with in-flight branches; git history via `git mv`. **Buys:** discoverable layout, a place to state per-folder rules (e.g. `terrain/` includes nothing from `economy/`), and a basis for later splitting into real CMake targets (`sim_terrain`, `sim_nav`, ...) which would enforce internal layering the way CMake already enforces module layering. Layout changes alone do not fix the World coupling (section 2); do that first or together, otherwise subfolders are decoration. Splitting `game` into more modules (content/import, hud) is the larger payoff than splitting sim.

## 4. Holistic design docs

Present: `docs/architecture/overview.md` (module layers, flow rules: commands down, events/read-only views up, fixed 10 Hz tick, stable UID plus generational handles) and ADRs 0002 (simulation core; task/action two-layer behaviour, `0002-simulation-core.md:100`), 0009/0011/0015-0021 (movement, combat, economy slices) and per-feature design notes in `docs/design/`. Per-slice recon exists (`docs/design/*-recon/`).

**Missing (high for agent efficiency).** Verified by grep: no document states the tick order of systems inside `World` (grep for "tick order/update order/krok ticku" matched only per-slice mentions in ADRs and research); no ownership map (which struct owns units, houses, deliveries, plans, occupancy; who may write them); no description of inter-system communication (direct `World::` calls across 33 files vs events via `world_event.hpp`); no map "feature -> files" for sim; no rule for what belongs to `game` vs `data` vs `sim` for loaders/importers (overview only notes the future move); no stated public-vs-internal header policy; `overview.md` still lists `audio`/`net` and says "views read-only" without naming the view type. Also overview.md is Polish and dated 2026-10-30 (phase 3), while code is much further along. Direction: one `docs/architecture/sim.md` (about 2 pages): state ownership table, ordered tick pipeline with one line per phase, system interaction rules, and a feature -> file index; plus update the module table for the content/HUD questions above.

## Real problems vs mere size

- Real: World god class and all-public sim headers (high); no read facade, render public header includes `world.hpp` (medium-high); `game` as content bucket and duplicated panel names in `ui`/`game` (medium); missing sim architecture doc (high for agents).
- Mere size: 97/70/54 files per module is not wrong per se; a flat 1000+ line file matters only where it is a shared header (`world.hpp` 1366, `unit.hpp` 970) or a file with many responsibilities (`world.cpp` 2532, `application.cpp` 985; internals left to other slices).
- Not a problem: dependency direction, DEPS lists, leaf-type fan-in (`direction`, `entity_id`, `fixed`).

Not verified: transitive include closure sizes (no compiler run), exact line counts of all headers, whether tests include sim internals, whether `ui` depends on `data` in code.
