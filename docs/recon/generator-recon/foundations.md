# Map generator: foundations

Recon for the design note of the first generator. Code and documents as of `bcb962f2`. Direction:
[editor-generator.md, "Generator"](../../design/editor-generator.md#generator). Marks: facts carry a source; **I** is an
inference; **R** is a recommendation of this note; **U** was not verified. Nothing was built or run.

## 0. Surprises and open conflicts

1. **A map with no houses or units is not playable**, yet the direction says "the generator does not touch buildings; it
   only knows where the players start" (`editor-generator.md:63-64`). `checkMap` reports `NothingOwned`
   (`src/mapdoc/src/validate.cpp:119-121`) and default goals are laid only for hands that have houses or units
   (`src/content/src/world_assembly.cpp:45-47,55-66`). No code adds a start kit (grep, `src/`). **R** the generator
   places the standard start (storehouse with wares, serfs, builders). The owner's sentence reads as "no built towns"
   (same paragraph); ask.
2. **A one-vertex-wide diagonal barrier leaks** (**I**, pin with a test). Diagonal steps are refused only by the object
   on the shared corner, never by blocked neighbours (`src/sim/include/kr/sim/walk_connect.hpp:21-31`). Barriers must
   be at least 2 vertices thick, and connectivity decides, not the mask.
3. **No river or ridge width is measured** anywhere in the two statistics notes.
4. `mapdoc::Stroke` already maintains ground, target and mine sites (section 1), which avoids the three traps of the
   raw `sim::Terrain` setters that the design note lists.
5. Multiplayer limits: 12 lobby slots (`src/net/include/kr/net/message.hpp:40`); editor 24 players
   (`src/mapdoc/include/kr/mapdoc/stroke.hpp:98`); simulation 27 (`src/sim/include/kr/sim/house.hpp:18`).

## 1. Building blocks

### Creating the document

| What | Signature | Source |
|---|---|---|
| New map | `EditorDocument newMap(const NewMap& spec, const EditRules& rules)`; `NewMap{width, height, seed}` | `src/mapdoc/include/kr/mapdoc/new_map.hpp:10-19` |
| Flat document | `static EditorDocument EditorDocument::flat(int32 w, int32 h, const EditRules&)`; also `EditorDocument(content::MapDocument, const EditRules&)` | `editor_document.hpp:25-29` |
| Rules | `struct EditRules{const content::SimData& sim; const content::ImportData& import;}` | `mapdoc/edit_rules.hpp:8-11` |
| Stroke | `Stroke& beginStroke(); void endStroke(); Change cancelStroke()` | `editor_document.hpp:37-46` |
| Terrain writes | `setHeight(x,y,u8)`, `setKind(x,y,TerrainKind)`, `setTile(x,y,const TileState&)` (object, overlay, mineSite, deposit, look) | `stroke.hpp:21-34, 205-223` |
| Entities | `add(Entity)` (house, unit, group, field; no placement rules), `takeChange()` | `stroke.hpp:224-228, 278` |
| Players | `std::optional<u8> addPlayer()`; `bool setPlayer(u8, const PlayerSettings&)`; `setDefaultHuman(u8)` | `stroke.hpp:235-254` |
| Player data | `PlayerSettings{bool human, ai; Rgb8 color; u8 team; optional<TilePos> start}` | `stroke.hpp:110-118` |
| Document | `MapDocument{OriginalMap map; MapMeta meta}`; no locks, events, defaultGoals | `content/map_document.hpp:9-18` |
| Map parts | `terrain, look, houses, playerColors, units, groups, alliances, fields, goals, centerScreens, aiSetups, ...` | `content/original_map.hpp:196-227` |
| Start stock | `MissionHouse{type, owner, x, y, stock[ware], ...}` (storehouse wares are `stock`) | `original_map.hpp:45-69` |
| Units, fish | `MissionUnit{command, type, owner, tile, direction, condition, fishCount}`; animals owned by `sim::kNatureOwner` | `original_map.hpp:72-83` |
| Meta | `MapMeta{title, description, author, playableAsSp, special, coop, blockTeams, ..., locations, defaultHuman, fog}` | `content/map_meta.hpp:40-55` |

Required: one `MapLocationSetup` per player (`EditorDocument` adds one if none), a start tile per human, at least one
human location (the only `checkMap` **error**, `mapdoc/validate.hpp:12-28`). `newMap` shows the pattern: flat document,
stroke, `takeChange()`, then a fresh `EditorDocument` so generation is not an undo step (`mapdoc/src/new_map.cpp:18-33`).
Teams are stored only as alliances (`stroke.hpp:114-116`).

**R** write through `Stroke`. Order per vertex: plain kind and base height first, then the mountain kind (ground keeps
the plain kind, target keeps the base height), then the mountain height (`stroke.hpp:208-222`). `setKind` clears tile
base and recomputes mine sites (`mapdoc/src/document.cpp:164-167`). It records history (hash map per vertex); cost at
256x256 is **U**.

### Terrain, noise, RNG

- `sim::Terrain generateTerrain(const TerrainGenParams&)`, `{width, height, seed}`
  (`sim/terrain_generator.hpp:9-20`): grass and barren stone, no deposits. Its only game use is a match without a map
  (`content/src/match_assembly.cpp:225-236`).
- Value noise is **private**: `ValueNoise` and `FractalNoise` in an anonymous namespace
  (`sim/src/terrain_generator.cpp:79-158`), `Fixed` arithmetic. Reuse means moving it out.
- RNG: `core::RandomStream(const RngKey{seed, domain, salt, subject, nonce})`, `below(max)`
  (`core/random.hpp:57-72`); `sim::RngDomain::MapGen = 1` (`sim/rng_domain.hpp:12`). Keyed, so independent of draw
  order. `std::uniform_*_distribution` is forbidden (`random.hpp:60`).

### Measuring and checking

| Function | Gives / lacks | Source |
|---|---|---|
| `MapStats map_stats::measureMap(const MapInput{terrain, rules, kinds, trees, starts})` | walkable, buildable, water, tree counts, slopes, adjacency, patches; per start buildable within 20/40/60, distance to each deposit, water, other starts. No ore per player, no mine sites | `tools/map_stats/include/kr/map_stats/measure.hpp:52-96` |
| `walkDistances(const PassabilityCache&, TilePos)` | tenths of a tile (10/14), 8-way | `measure.hpp:42`, `src/measure.cpp:112-152` |
| `patchSizes(w, h, mask, reach)`, `kindAdjacency(terrain)` | components; adjacency table | `measure.hpp:37,48` |
| `vector<DepositVein> mapdoc::depositVeins(const sim::World&)` | resource, amount, centre; drops 1-tile veins; no distance | `mapdoc/deposit_veins.hpp:12-26` |
| `bool mapdoc::canPlaceHouse(document, display, player, type, entrance)`; `placeHouse(stroke, display, ...)` | match rules; placing flattens and lays the entrance road; re-mirror the display before the next house | `mapdoc/place.hpp:11-26` |
| `HousePlanCheck sim::checkHousePlan(world, inputs, hand, type, x, y)` | `valid` plus per-tile marks | `sim/build_query.hpp:96-98` |
| `vector<Problem> mapdoc::checkMap(document, display)` | lenient; see section 2 | `mapdoc/validate.hpp:43` |
| `vector<MapIssue> content::validateMap(document, KrMapRules)` | format, ranges, overlaps only | `content/kr_map.hpp:103-111` |
| `DisplayWorld(document, sim, log)`, `mirror`, `settle`, `world()` | a `World` to query the document | `mapdoc/display_world.hpp:16-31` |
| `PassabilityCache::rebuild(terrain, rules)`, `walkConnectAt(x,y,p)`, `areaCount(p)` | connected components, the cheapest reachability test | `sim/walk_connect.hpp:53-97` |
| `walkAreaWithin(cache, start, maxCost)` | bounded walk (5/7), a worker's reach | `sim/walk_area.hpp:19` |
| `const ComboTransition* TerrainTransitions::findCombo(u8 kindA, u8 kindB)` | ready edge tiles of a pair; looks only | `data/terrain_transitions.hpp:113` |
| `u8 content::mineSiteOfTile(terrain, x, y, kinds, tiles)` | iron/gold bits from corners | `content/mine_sites.hpp` |

### Tree brush

`TreeBrush{densityPercent, seed, stage, replace}`: walkable soil, nothing on the tile, no house or road on it or W, N,
NW, no tree or stump next to it (`mapdoc/brush.hpp:97-108`). Species follows corner kinds (`sim::TreeRules::treeTypeOf`,
`pickSapling`, `sim/tree_growth.hpp:77-82`). Applied through `paint(stroke, display, Brush, BrushArea, centre, ms,
erase)` (`brush.hpp:218`). The woodcutter is stricter: not in column or row 0, and not where only the NW-SE diagonal is
walkable (`sim/src/tree_growth.cpp:81-110`).

## 2. Acceptance and playability

- **Size:** 1..1024 tiles per side (`sim/terrain.hpp:175-181`); the game's generated-world flags use 32..1024
  (`game/application.hpp:27-28`).
- **Slopes** (Remake height units; Terrain = x 17/10, `sim/passability.hpp:45-57`): limit L on top, bottom, left
  sides and one diagonal, 2L on the right side and the other; walk 25, house 18, mine 25
  (`sim/src/passability.cpp:154-164`; `docs/research/kam-remake/terrain-tiles.md:37-38`). Not mirror-symmetric.
- **Walk:** corner kinds; a transition tile needs 3 walkable corners (2 if its lowest-order kind is walkable); any
  lava or abyss corner blocks it (`sim/src/passability.cpp:47-64`). Not walkable: water kinds, Swamp, Stone, IronMount,
  GoldMount, Gold, Iron, Abyss, Lava. Not roadable also: Ice, Sand. Soil (fields): grasses, dirt, gravel, SnowOnGrass,
  SnowOnDirt; not CoastSand, Sand, Snow (`assets_src/terrain/terrain_kinds.json`).
- **Houses:** every footprint tile inside a 1-tile edge margin, no field, no lock around, object absent or removable,
  slope 18, roadable (`sim/src/build_query.cpp:83-89,140-147,189-197`); own or allied plans keep a 1-tile gap
  (`:216-239`).
- **Mines:** footprint tiles need the iron or gold bit, object removable, slope 25 (`build_query.cpp:91-101`). A site is
  a **south-facing foot**: both top corners ore of that metal (plain or mountain kind), both bottom corners roadable
  kinds (`content/mine_sites.hpp`). Imported pictures may add sites; generated tiles have none (**I**).
- **Ore area** from the miner's tile (`assets_src/houses/work_plans.json:70-76`):

| | left | up | right | down |
|---|---|---|---|---|
| coal | 4 | 5 | 5 | 2 |
| iron | 7 | 11 | 5 | 2 |
| gold | 7 | 11 | 6 | 2 |

  Stage 1 ore counts only 2 tiles inside that rectangle, stage 2 only 1 (`sim/src/ore_dig.cpp:38-40`). So put rich ore
  in the middle of the area and do not count edge stage-1 ore.
- **Trees:** block diagonal steps past them, not the tile (`walk_connect.hpp:21-31`). Planted forests can close
  8-way paths through such diagonals, so check connectivity after the forest stage.
- **`checkMap` passes** cut-off teams: `CutOff` only when a player reaches nobody
  (`mapdoc/src/validate.cpp:176-191`). It skips reach entirely with fewer than 2 placed players.

**R acceptance of the generator** (on a settled `DisplayWorld`): all starts and every allied pair in one Walk area; per
player a storehouse, school and inn placed with `canPlaceHouse`; per player stone, coal and at least N legal sites per
metal, ore counted only inside a legal site's area; fields: reachable soil; buildable area floor; removing the planned
crossings separates enemies (the barrier does not leak); then `validateMap`, then `checkMap` with no problem at all.

## 3. Representing deposits, mountains, water, shores

- **Per vertex:** `kind`, `height`, plus `ground` and `target` (below a mountain or deposit), saved and hashed
  (`sim/terrain.hpp:158-165`). **Per tile:** `object`, `deposit`, `mineSite`, `tileBase`, `overlay`, saved look
  (`stroke.hpp:21-34`).
- **Deposit byte:** stage 1..5, resource, exhausted flag (iron and gold only) (`terrain.hpp:76-104`); encode with
  `sim::encodeDeposit`. Passability comes from the deposit, not the corners: stone, iron, gold block walking and
  building; coal is walkable and roadable (`assets_src/terrain/deposits.json`).
- **Kinds that carry a deposit:** Stone, Coal, Iron or IronMount, Gold or GoldMount; a vertex kind that is not the
  deposit's own removes it when painted. A deposit lies on a tile whose 4 corners are that kind
  (`mapdoc/brush.hpp:62-79`). Iron and Gold are the ore-bearing kinds; IronMount and GoldMount are barren mountain
  (only exhausted deposits).
- **Mountain:** `isMountainKind` = Stone, Iron, Gold, IronMount, GoldMount (`stroke.hpp:55-65`); has its own height
  over `ground`, which must be a plain kind (`plainGround`, `:74-80`). Coal is flat and keeps `ground` only. Do not
  call `sim::deriveGround` (`sim/ground_derive.hpp:8-17`): it is the importer's guess.
- **Water:** vertex kind Water or FastWater; no sea level, water lies at any height (median 18, p90 40 in Remake units),
  shores step about 5 (`docs/research/tech-stack/map-statistics.md:35-38,101-102`). A water line 1 vertex wide
  blocks a 2-tile-wide straight strip but leaks diagonally (section 0).
- **Fish:** nature-owned fish units with `fishCount` (`original_map.hpp:79-80`).
- **Intermediates:** legality never needs them (masks draw any 4 kinds; `editor-generator.md:238-240`). For looks
  (mp_build neighbours, `map-statistics.md:46-62`): Sand through GrassSand3 or CoastSand; Snow through SnowOnDirt then
  SnowOnGrass or Dirt; DeepSnow inside Snow; Swamp inside Grass; water against grass or dirt, optionally a CoastSand
  beach; Coal on Dirt; Stone on grass or dirt; ore mountains on grass or dirt, mixed with their ore kind.
  `findCombo` answers which pairs have ready tiles.
- **Edges:** mines fit only south-facing feet, so each metal mountain needs a horizontal foot inside the ore area's
  reach (**I**).

## 4. Sizes and distances

**Measured** on hand-made `mp_build` maps (142), `map-statistics.md`:

| Quantity | Value | Line |
|---|---|---|
| Map edge, median, 8 players | 191 tiles | 29-30, 94-95 |
| Walkable / buildable / water / trees | 76.5 / 65.8 / 7.0 / 1.4 % | 31-34 |
| Height step median / p90 / p99 | 4 / 14 / 42; mountain kinds p90 37-38 | 35, 43-44 |
| Walk from start: stone, coal, iron, gold | 9, 13, 20, 16 (p90 99, 38, 50, 48) | 77 |
| Tiles per player: stone, coal, iron, gold | 86, 327, 77, 82 | 76 |
| Deposit patch median: stone, coal, iron, gold | 39, 170, 43, 40 tiles | 74 |
| Buildable within 20 / 40 / 60 | 873 / 2485 / 4328 tiles | 83-85 |
| Walk to water; to nearest other start | 25; 57 (p10-p90 22-98) | 86-87 |
| Forest patch | median 1-2 trees; 10 % have 7+; 35 % of trees in patches of 10+ | 66-68 |

Composition (18 maps, seen not measured, `map-composition.md`): every start has its own stone, coal, iron, gold (18/18);
starts on the outer ring (16); a middle with its own character (16). It states that walk distances and choke widths
were not measured (`:11`).

**Proposed, not measured:**

| Quantity | Value | Source |
|---|---|---|
| Stone, coal/gold, iron distance | about 10, 15, 20 | owner, `editor-generator.md:68-70` |
| Buildable-area spread within 40 | under 20-30 % | `map-statistics.md:99-100` |
| Crossings | 3-4 for 2v2; proposed 3-4 ways for 4v4, 2 for 1v1 | `editor-generator.md:75-79` |
| Flat start core radius; farm area | 8; 500-800 tiles | `map-generation.md:83` |
| Barrier band; pass width | 4-10; 4-12 (approach width 4-14) | `map-generation.md:82,121` |
| Sizes by players | 128-256 for 2-8 | `map-generation.md:179` |

**R** starting values: edge by players about `190 * sqrt(n / 8)`, clamped to 128..256 (2: 128, 4: 135, 6: 165, 8: 190,
12: 232); river 3-6 vertices, never under 2; ridge 6+ tiles so it can carry ore; crossing width 4-8. These are design
guesses to judge by eye, with no measurement behind the widths. The area formula is **I** (only the 8-player median is
measured).

## 5. Methods (recommendations)

The direction rules out map templates (`editor-generator.md:56-60`), so the plan-template layer of
`map-plan-and-layers.md:54` is not used; its typed plan (places, links, barriers) is. Exact symmetry does not survive
slopes and mines (`map-generation.md:17-18`).

| Stage | Candidate | Fit | Risk |
|---|---|---|---|
| Layout | **L1 constructive player graph**: starts on an inset outline with jitter, team order and roles, K candidates scored (`map-generation.md:49,79`) | simple, deterministic, testable | ring plus spokes looks alike every time (`map-plan-and-layers.md:162-163`); vary topology and which links are barriers |
| | L2 force-directed or annealed zone graph (VCMI, `map-generation.md:36`) | uneven, organic layouts | tuning, harder to predict |
| | L3 search over a layout genome (`map-generation.md:50`) | scores the play rules directly | cost; only as good as the score |
| Movement space | **M1 stamp the plan**: corridors and clearings as variable-width shapes along links, edges bent by noise; the rest is barrier | matches "movement space first, terrain fills the rest"; widths are explicit (narrow near homes) | unplanned merges leave shortcuts; needs a minimum separation and a check |
| | M2 multi-source Dijkstra zone growth, borders become bands, passes carved (`map-generation.md:80-81`) | equal areas, natural borders | border-shaped barriers, little control of corridor shape |
| | M3 noisy Voronoi cells with roles (`map-generation.md:40`, `map-plan-and-layers.md:45`) | cheap | cell-shaped, poor long rivers |
| Barriers | **B1 type each barrier region; rivers as polylines routed through already chosen crossings**, ridges along the rest (`map-plan-and-layers.md:81-87`) | crossings are exactly counted; "rivers with gaps" is natural | river must read as a river: needs source and sink; diagonal leaks |
| | B2 fill the complement by a noise field: low to water, high to mountain | very varied | rivers do not come from anywhere; "noise only shapes edges" broken |
| | B3 grow lakes and ridges as blobs from seeds in barrier regions (`map-generation.md:85`) | good for lakes, ponds, ornament | gaps between blobs leak |

**R** L1 (with L3's scoring over K about 8) + M1 + B1, B3 for lakes. Runner-up: L1 + M2 + B1. Deciding reason: only M1
takes movement space as the input, which is the direction's order and lets each corridor's width follow its distance from
a home. Then: homes (flat core, deposits with south-facing feet), ground, groves, check; on failure reroll that stage a
bounded number of times. Ridges should follow the top-left to bottom-right grain (`editor-generator.md:103-104`).
Metrics for crossings: walk areas after closing the planned crossings; min-cut later (`map-generation.md:120`).

## 6. Module, dependencies, headless runs

- Modules and allowed edges: `docs/architecture/overview.md:42-61`; an edge outside the table needs an ADR (`:63`).
  `mapdoc` may use core, data, sim, content (`:55`); `content` core, data, sim; `server` does not use `mapdoc` (`:40`).
- **R** new `src/mapgen`: DEPS `core data sim content mapdoc`; used by `game` (editor button) and a tool. No GL, UI or
  `game`. Keep the plan and passes free of `mapdoc` types so a later lobby or server use only moves the final writing.
- The editor still needs a `replaceMap` undo step; only `resize` swaps the whole map today
  (`editor-generator.md:217-219`, `editor_document.hpp:47-50`).
- **Move:** `tools/map_stats/{include/kr/map_stats/measure.hpp, src/measure.cpp}` into `src/` (into `mapgen`, or a
  module of its own). The library already depends on data and sim only (`tools/map_stats/CMakeLists.txt:1-3`); the
  executable and `tests/map_stats/` (`tests/CMakeLists.txt:256-258`) then link the new target. Its main lists only
  `.map` files (`tools/map_stats/src/main.cpp:536-541`); add `.krmap` through `loadMapFile`.
- **Headless:** possible. Nothing in the needed modules uses GL; `map_stats` already loads `SimData` and `ImportData`
  from the built game's data and a KaM installation (`main.cpp:496-567`, `CMakeLists.txt:8-10`). **R** a tool
  `tools/mapgen` (`--seed a..b --players n --out dir`) writing `.krmap` (`writeKrMap`, `kr_map.hpp:118`), a report and a
  PNG; a test runs a few seeds, many seeds under `[slow]`.
- **Picture:** `renderMapPreview(source, rules, nullopt, colors, wholeMap=true)` exists
  (`content/map_preview.hpp:146-150`), but its tile colours come from the game's startup
  (`game/src/startup_assets.cpp:180`) and it does not mark deposits or heights for judging a plan (**I**). **R** an own
  image with one colour per kind and deposit plus height shading, written with `thirdparty::stb_image_write`, already a
  dependency (`cmake/Dependencies.cmake:115-130`).

## 7. Determinism and float

- **Nothing runs a generator on several machines.** The only call is the match without a map
  (`match_assembly.cpp:225-227`); a lobby start requires a map (`:222-224`). The host sends guests the built world as a
  snapshot (`net/message.hpp:242-262`), and a peer whose map of that key hashes differently refuses the start
  (`:195-197`), so guests need the same map file. How a guest gets a freshly generated file is **U** (no transfer was
  looked for beyond the message types).
- The float ban covers simulation state (CLAUDE.md, "Simulation"); the generator's output is integer bytes stored in
  the map. So float is **allowed by the letter** if `mapgen` stays outside `sim`.
- **R** still integers and `core::Fixed` with `RngDomain::MapGen`, `salt` = pass, `subject` = plan element: "same seed,
  same map" then holds across builds and optimisation flags, tests can pin a hash, and changing one pass leaves the
  others' draws alone (`editor-generator.md:181-184`). Float only for pictures and reports. No result may depend on
  hashed-container order (`Stroke` holds unordered maps but keeps writes in order, `stroke.hpp:315-317`). If a lobby
  ever generates, the host sends the finished map (`map-generation.md:98-99`).
