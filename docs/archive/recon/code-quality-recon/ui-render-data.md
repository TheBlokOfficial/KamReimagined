# Code quality recon: ui, render, data

Scope: `src/ui`, `src/render`, `src/data` (not `scenario_file.*`). Read-only; evidence is `path:line` from outlines and excerpts, not whole-file reads. Severity: high / medium / low. Size alone is not a finding.

## 1. ui

**Verdict.** A real, reusable widget layer exists (`widgets.hpp`: `UiTree` with `Control` kinds Panel/Image/Button/Bevel/Label/PercentBar/ImageStack/Frame/TrackBar, hit-test, click/track-bar update, draw into `render::UiDrawList`) plus `panel_kit.hpp` and `text_layout.hpp`. Panels (`house_panel`, `army_panel`, `build_panel`, `stats_panel`, `ratios_panel`) sit on it. Game logic is NOT mixed in.

**ui includes no sim header** (Grep of all includes in `src/ui`: only `kr/data`, `kr/platform`, `kr/render`, `kr/ui`). Matches overview.md:45 (ui: core, platform, data, render). Verified.

**Two house_panel files are a clean model/view split.** `ui/house_panel.hpp:140-174` defines `HousePanelModel` (final strings, sprite ids, optionals per page type) and `HousePanelAction`; header comment says `game` fills it. `game/src/house_panel.cpp:187` `housePanelModel(const sim::World&, ...)` reads sim and builds the model (sim types/TX ids stay in game; includes `kr/sim/house_animation.hpp`, `game/src/house_panel.cpp:4`). `ui` only maps model to controls (`ui/src/house_panel.cpp:364` `apply`, `:679` `actionOf`). Keep this pattern; it is the best-shaped seam in the slice.

Findings
- **Medium: `HousePanel` is a god class by page type.** One class holds ~70 `ControlId` members for seven pages (ordinary, store, site, school, barracks, market, woodcutter, plus confirm-demolish) (`ui/house_panel.hpp:210-324`). Ctor `ui/src/house_panel.cpp:176-359` (~180 lines), `apply` `:364-678` (~315 lines) with `if (confirm)/site/school/...` visibility juggling (`:383-440`). `HousePanelModel` is a bag of `optional<XPage>` (`:158-171`), i.e. a hand-made variant. Adding a house page means touching header, ctor, apply and actionOf. Direction: one small sub-panel class per page (`SchoolPage`, `BarracksPage`, `MarketPage`, `SitePage`, `StorePage`) each with build/apply/actionOf, owned by a thin `HousePanel` that picks the page from a model variant. Panels already hold ids only, so this is mechanical.
- **Medium: layout is pixel constants in C++** (`ui/src/house_panel.cpp:10-67` and on; ~65 numeric constants in this file, 82 in ui/src). GUI sprite ids (`kWoodIcon = 655`, `kRefusedIcon = 49`, `:51-65`) and TX ids (also `game/src/house_panel.cpp:19-24,48-50`, 27 `Text/Icon = N` constants in ui, 7 in game) are code literals. CLAUDE.md says game data lives in data files; layout/ID tables are arguably UI data. Direction: a `ui_layout.json` (boxes, icon and text ids by name) read through the existing `json_fields` helpers, or at least one `ui_ids.hpp` constants header so ids are not scattered. Low risk, but only worth it if layouts keep changing; do not build a layout engine.
- **Low: `Control` is a fat tagged struct** (`widgets.hpp:96-150`): every kind carries every field (TrackBar, ImageStack, bevel alphas...). `UiTree` mixes storage, input (`update`, track bar math `:230-239`) and drawing (`draw*` `:241-249`) in one class; `widgets.cpp` is 613 lines for that reason, not due to bad code. Acceptable now; split `widgets.cpp` into `ui_tree.cpp` (tree/hit-test/input) and `ui_draw.cpp` (draw*) at no API cost.
- **Low: `mutable` caches in `HousePanel`** (`house_panel.hpp:306,311`) so a const `apply` can write state; ordinary smell, tied to the const-apply convention.

## 2. render

**Plumbing vs what to draw.** Mostly good. GL helpers are separate and private: `gl_handles.hpp`, `gl_program.{hpp,cpp}`, `sprite_atlas_gl.{hpp,cpp}` (in `src/`, not public). CPU-side decision code is separate and GL-free: `terrain_appearance.cpp` (tile look selection from corner kinds; no GL), `terrain_atlas`, `tile_overlays`, `ui_draw_list`, `ui_atlas`, `map_object_layer`, `world_sprite_layer.cpp` (collect, sort, `SpriteSorter` `:336`). Renderer files then pack/upload and draw. Keep this.

**Sim access is read-only views, as overview.md:43 allows.** Public headers use `sim::TerrainView`, `sim::TerrainDirty`, `sim::FieldEntry`, `sim::HouseWorkState/BuildState` (`world_sprite_layer.hpp:33,42,98,153`; `terrain_appearance.hpp:105-173`). No `sim::World` calls in render sources (Grep). Findings:
- **Medium: `terrain_appearance.hpp:9` includes `kr/sim/world.hpp`**, the heaviest sim header, though only views/field entries are used. It couples render rebuilds to World changes and pulls the whole sim graph into every render TU. Direction: include only the narrow headers (`terrain.hpp`, a `field_entry` header); if `FieldEntry` lives in world.hpp, move it to its own header.
- **Medium: sim rules inside render.** `terrain_appearance.cpp:3,466,484` calls `sim::decodeDeposit` and `sim::stoneGroundOfCorners` (`kr/sim/stone_dig.hpp`) to choose a tile look. This is derived game rules in the presentation layer; if the stone-dig ground rule changes, render must follow. Direction: sim exposes the resolved ground in the view (or `data` owns the pure function); low-moderate cost. Also `world_sprite_layer.hpp:4-6` pulls `data/house_dat`+`house_types` and keeps `HouseDrawItem` (`:33,42`) as a clean DTO; good.
- **Low: `render` public headers depend on each other in a chain** (`sprite_renderer.hpp:5` includes `terrain_renderer.hpp`; `ui_renderer.hpp:4` includes `terrain_renderer.hpp`, probably for `Viewport`). A shared `render/viewport.hpp` removes it so UI rendering does not depend on the terrain renderer.

**Shaders as C++ string headers: fine.** `terrain_shaders.hpp:3-4` states the reason (small, tied to uniform layout, ship no loose files). Raw literals `R"glsl(...)glsl"` with a preamble generated from C++ constants (`terrain_renderer.cpp:43-52`) keep C++/GLSL constants single-sourced, which is better than loose files. Inconsistency is the only issue: terrain shaders are in a header, sprite shaders inline in `sprite_renderer.cpp:18-190`, UI shaders inline in `ui_renderer.cpp:22+`. Low: move all to `shaders/*.hpp` (or one `.glsl` file turned into a header by CMake if editor support matters; not needed now).

**Duplication between renderers: real but moderate.**
- `#version 460 core` preamble defined three times (`sprite_renderer.cpp:18`, `ui_renderer.cpp:22`, `terrain_renderer.cpp:44`).
- The `glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS)` check followed by "too many pages" error repeated in all three (`sprite_renderer.cpp:353`, `ui_renderer.cpp:394`, `terrain_renderer.cpp:309`).
- Texture creation/parameter boilerplate: `createDataTexture` (`terrain_renderer.cpp:81`) is local though sprite and UI atlas upload do the same in `sprite_atlas_gl.cpp`. UI renderer includes `sprite_renderer.hpp` (`ui_renderer.cpp:6`) so some sharing exists.
- Direction (Medium value, low risk): extend `gl_program`/`gl_handles` with `gl_texture.hpp` (data texture, array texture, uploadRect) and `gl_limits.hpp`; shared `shaderPreamble`. Not a framework; three free functions.

**Size notes (not problems):** `terrain_renderer.cpp` has an `Impl` with many upload methods (`:188-300`) and `draw` (`:434-516`); `sprite_renderer.cpp` 452 lines is half shader text. `terrain_appearance.cpp` mixes four jobs (pack/unpack `:125-141`, `TerrainStyle` lookup `:160-440`, tile look computing `:450-540`, field/wine overlay `:540-600`); medium-low: split into `tile_look_pack`, `terrain_style`, `field_grounds`.

## 3. data

**These are loaders for data files, not code tables.** Matching JSON exists for every module under `assets_src/` (houses.json, units.json, work_plans.json, combat.json, wares.json, movement.json ...). Hard-coded arrays in the four files are only name-to-enum maps for parsing (`unit_types.cpp:22-29`, `work_plans.cpp:22-31`, `house_types.cpp:80`, `combat_rules.cpp:21`), not stats. No CLAUDE.md violation found. (Not verified: whether `kHouseStepNames` etc. match the enum order by static_assert; spot check recommended.)

**Shared helper already exists and works.** `data/src/json_fields.hpp` (217 lines): `checkKeys`, `requireMember`, `readInteger/Member` with range, `readName(Member)`, `readKeyMember`, `readKeyList`. Parsers are chains of `if (!read...) return false;` with located errors (`house_types.cpp:383-394`). Keep. `parse*`/`read*` pairs separate text parsing from file reading, good for tests.

Repetition worth removing
- **Medium: `checkUnique` and `orderById` copied per table**: `house_types.cpp:406,426`, `unit_types.cpp:144,168`, `ware_types.cpp:61` (orderById; entries/ids/dense-id rules are identical in intent). Direction: one template `orderById<T>(entries, items, "house", error)` and `checkUniqueKeys` in `json_fields.hpp`, parameterised by id/key/scriptId accessors. Saves ~120 lines and keeps error messages uniform. Also protects the invariant "ids are saved in game state".
- **Medium: `read<X>(path)` wrapper copy-pasted in 20 files** ("cannot read the file", sets `error.file`; e.g. `work_plans.cpp:398-409`). Direction: `template<class R> R readFromFile(path, parseFn)` in `json_fields.hpp`, or a `readJsonTable(path, parse)` helper. Low risk.
- **Low: optional-member pattern** (`entry.find(x); if (!valid) return true; ...`) repeats in `readMine`, `readHiddenActions`, `readCost` (`house_types.cpp:59,84,113`). A small `optionalMember(entry, key, fn)` helper would cut it; only do alongside the two above.
- **Low: `house_types.cpp` is a chain of ~20 `readX` and cross-file validation** (`resolveReleasedBy`, `checkReleaseTree` `:456-501`); the size is the schema's, not bad design. `kActionNames` (house actions), `kHouseStepNames` (`work_plans.cpp:22`) and unit `kActionNames` duplicate "work1..work5" tokens by design (different enums); fine.
- **Low: `json_fields.hpp:7` includes `unit_types.hpp`** only for `kUnitGroupTypeCount`/`kGroupNames` (`:143`); a generic helper header depending on one table is a small upward leak. Move `kGroupNames` next to `UnitGroupType`.

## 4. Target shapes, cost, risk

**ui** (keep `include/kr/ui/` flat public API)
- `src/widgets/`: `ui_tree.cpp` (tree, hit test, update), `ui_draw.cpp` (draw*), `panel_kit.cpp`, `text_layout.cpp`
- `src/house/`: `house_panel.cpp` (thin dispatcher), one file per page (`store_page`, `site_page`, `school_page`, `barracks_page`, `market_page`, `woodcutter_page`), shared `house_line.cpp`
- optional `ui_layout.json` + loader for boxes/icon/text ids
- Cost: house split ~1-2 sessions; layout-to-data 1-2 sessions. Risk low (model/action API unchanged, game side untouched). Do the house split only when the next house page is added; do not do it speculatively.

**render**
- `src/gl/`: `gl_handles`, `gl_program`, `gl_texture`, `gl_limits`, `shader_preamble`
- `src/shaders/`: `terrain.hpp`, `sprite.hpp`, `ui.hpp`
- `src/terrain/`: `terrain_renderer`, `terrain_atlas`, `terrain_picking`, `tile_overlays`, `terrain_style`, `tile_look_pack`, `field_grounds`
- `src/sprites/`: `sprite_renderer`, `sprite_atlas_gl`, `world_sprite_layer`, `map_object_layer`
- `src/ui/`: `ui_renderer`, `ui_atlas`, `ui_draw_list`; `viewport.hpp` public
- Cost: GL helper extraction ~1 session, folders and appearance split ~1 session. Risk low; narrow the `sim/world.hpp` include first (cheap, high payoff). Moving stone-dig logic out of render touches sim, so it needs its own slice and a decision (sim vs data owner).

**data**
- `src/json/`: `json.cpp`, `json_fields.hpp` (+ `ordered_table.hpp` for checkUnique/orderById, `file_read.hpp` for `read*`)
- `src/tables/` (JSON-backed): house_types, unit_types, ware_types, work_plans, combat_rules, movement_rules, build_menu, market_*, ware_distribution, terrain_*, deposit, map_object_rules, tile_overlays, player_colors
- `src/formats/` (binary): rxx, fntx, libx, palette, house_dat, unit_dat, map_file, map_elements, zlib_inflater
- Cost: helper extraction ~1 session, folders only are cheap. Risk low (parsers covered by existing tests; error messages must stay byte-identical where tests compare them).

**Stays as is:** ui model/view seam with `game`; no sim include in ui; render's read-only `TerrainView` access and `HouseDrawItem` DTO; GL helpers private in `src/`; shader preamble from C++ constants; `json_fields` + located errors; one JSON per table with parse/read split; names tables only for parsing.

## Priority

1. Medium: narrow `terrain_appearance.hpp:9` world.hpp include (trivial); decide owner of stone-dig ground logic.
2. Medium: shared `orderById/checkUnique` and `readFromFile` in data.
3. Medium: shared GL helpers and one shader location in render.
4. Medium: split `HousePanel` by page when next page is added.
5. Low: layout/ids to data, file folders, widgets.cpp split.

No high-severity issue found in this slice. Overall these modules are better shaped than the owner's suspicion suggests; the strain is page-type growth in `HousePanel` and copy-paste of small helpers, not hidden dependencies.
