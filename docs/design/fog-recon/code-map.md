# Fog of war: code map (phase 5 recon)

Pinned to branch `main`, HEAD `cdca7e0` (short hash from the session's git status; the tools could not run git). Our code only; Remake not read.

## 1. What exists

**Verified: no visibility state anywhere.** No fog/explored/reveal storage in `src/sim`, `src/render`, `src/game`. Only stubs and plug points:

- `sim::fullyRevealed(world, hand, tile)` returns true always: `src/sim/src/combat_policy.cpp:21`, declared `src/sim/include/kr/sim/combat_policy.hpp:26-28` ("until the fog ADR (Q8)"). Callers: `src/sim/src/combat_detect.cpp:123`, `src/sim/src/combat_fight.cpp:187`, `src/game/src/group_attack.cpp:10` (attack order refused on a non-revealed tile), `src/game/src/sound_director.cpp:406-500`.
- `WorldDrawFilter::visibleTiles` (per tile, `TerrainView::tileIndex`, empty = all visible, "fog plugs in here"): `src/game/include/kr/game/unit_sprites.hpp:27-36`. Applied to units, flags and houses at `src/game/src/unit_sprites.cpp:100-109` (helper), uses at :213, :407, :450, :464, :474 (house by `{house.x, house.y}`). Fed empty in `src/game/src/game_session.cpp:174-175`; comment at :167.
- Tick slot reserved: phase 10a "Visibility (future)" `docs/architecture/sim.md:25`, notes :54, :84 (cannot be rebuilt on load, so saved and hashed). Design sketch `docs/architecture/game-map.md:26-37` (sim `Visibility`, `isVisible`, `isExplored`; per-hand reveal counters), :112, :121-125, :139.
- `docs/research/kam-remake/plan-markup-geometry.md:54-56` (section 4): Remake's pass order; fog drawn last (`RenderFOW`) as a multiply over the finished frame, so fences and plans are darkened by it. Remake-specific; our design is #12.
- #64 sounds: `src/game/src/sound_director.cpp:406-408` (stateless roll then `fullyRevealed(world, localHand, tile)`), battle events :447-470, economy :477-490, market :494-500 (already fog-gated, deviation #64 is the gating of market trade). Header notes `sound_director.hpp:51, :114`. So "visible tile" = the single call `sim::fullyRevealed` on the event tile; becoming real fog needs no change in `game`.

**Sight data (exists, unused by sim).**
- Units: `data::UnitStats::sight` int16 `src/data/include/kr/data/unit_dat.hpp:68`, read `src/data/src/unit_dat.cpp:25` from `unit.dat` (runtime, ADR-0003 pt 7). `UnitStatField::Sight` and patches in `units.json`: `src/data/include/kr/data/unit_types.hpp:62`, `src/data/src/unit_types.cpp:24,401`; only patch in assets: scout 9 to 13 `assets_src/units/units.json:24`.
- Houses: `data::HouseRecord::sight` int16 `src/data/include/kr/data/house_dat.hpp:101`, read `src/data/src/house_dat.cpp:69` from `houses.dat`. No sight field in `assets_src` house JSON (grep: only units.json matches).
- `src/sim` never reads `sight` (grep); `sim::UnitDefinitions` / `HouseTypeTable` would have to carry it (not checked which struct is the right home).
- Tests touching sight: `tests/data/unit_types_test.cpp`, `unit_dat_test.cpp`, `house_dat_test.cpp`.

**Minimap: does not exist** in code (no hits for minimap in `src` except a comment, `src/game/src/match_screen.cpp:345`, and `src/menu/src/single_map_page.cpp:110`, a layout note). Design only: `game-map.md:26-30` (pixel model in `game`, texture drawn by `render`, consumes fog).

## 2. Plug-in points

**Sim state and tick.** Per-hand arrays live in `World` as `std::array<..., kMaxPlayers>` (`src/sim/include/kr/sim/world.hpp:1403-1432`, e.g. `m_handStats` :1424, `m_outcomes` :1432); all saved and hashed through `World::visit`/`hashState` (`world.hpp:676-679`, `src/sim/src/world_save.cpp:27,44`). A per-tile, per-hand visibility plane follows `JamMeter` (`world.hpp:1433`, `src/sim/include/kr/sim/jam_meter.hpp:17-35`, own `visit`). Tick table `docs/architecture/sim.md:15-34`; 10a runs after projectiles, before commands (11), dead units still in slots until 12 (skip them). Read API to replace the stub: `fullyRevealed` plus new explored/visible reads; sim `Terrain` already has `TerrainView` spans (`src/sim/include/kr/sim/terrain.hpp:123-150`) for the view style.

**Terrain render.** `render::TerrainRenderer` (`src/render/include/kr/render/terrain_renderer.hpp:76-141`): shaders embedded in `src/render/src/terrain_shaders.hpp`; vertex stage pulls `uHeights` (binding 0), `uAppearance` RGBA16UI per tile (:38), `uOverlays` R16UI (:39), `uTileInfo` (binding 3); `texelFetch(uAppearance, tile)` at :94; fragment composes base, layers, light with `uTick` (:103-108). A new per-tile R8UI data texture (visible/explored, one binding) fits next to the overlays one; uploads run through `setTerrain` / `update(view, dirty)` (:97, :110), but fog changes per tick and is not terrain, so it needs its own upload method and a `draw` argument. Frame order in `GameSession::draw`: terrain :120, decals :122, sprites :124, cursor outlines :132 (`src/game/src/game_session.cpp`). A grey tint of explored-not-visible tiles belongs in the terrain fragment shader; black for unexplored likewise; sprite pass needs the same texture or CPU filtering.

**Sprites (objects/houses/units).** Units, flags, houses: already filterable via `WorldDrawFilter::visibleTiles` (above). Map objects (trees etc.) and the "last seen state" of enemy houses are not covered: map objects drawn in `src/render/src/map_object_layer.cpp` (via `m_sprites->beginFrame(terrain, ...)`, `game_session.cpp:186`), house list built in `unit_sprites.cpp:429-497` and `render/world_sprite_layer.hpp:27` comment ("filters it by fog"). A remembered house state needs per-hand memory (type, build progress, damage) in sim or game; #12 says no flag in entities. Ground decals/plans: `appendGroundDecals` `game_session.cpp:145`.

**Sound.** Already routed through `sim::fullyRevealed` (see section 1); nothing else to wire. Orders sound `onOrders` `match_screen.cpp:342`.

**Command validation (game layer, before enqueue).** The game layer asks sim rules, then `session.enqueue(hand, cmd)` (`src/game/src/game_session.hpp:69` -> `World::enqueue(hand, command)` `world.hpp:123`). Placement: `placeHouseCommand` (`src/game/src/build_cursor.hpp:47`, call `game_input.cpp:833`), fields `sim::canPlanField` (`src/sim/include/kr/sim/build_query.hpp:81`, call `game_input.cpp:780`), erase `eraseDragCommand`; house/panel commands `game_input.cpp:337-552`; march `m_march.update` -> enqueue `game_input.cpp:1014-1016` (`src/game/src/group_march.cpp`); attack `attackTargetAt` (`group_attack.cpp:6-21`, already fog-gated). The sim re-checks on apply: `enqueue(hand, ...)` doc `world.hpp:119-122`, `apply(hand, ...)` overloads :693-748, `acceptsGroupOrder` `src/sim/include/kr/sim/group_order_gate.hpp:28`. Fog rules for placement/march (e.g. refuse build on unexplored tiles) belong in the sim query so UI and apply stay consistent (inference).

**AI.** Not built; sim.md:46 says AI reads the view between ticks and enqueues for its hand; fog for AI (#12) would be a read of the same per-hand plane.

## 3. Size facts

- Map edge up to 1024 (`Terrain::kMaxEdge`, `terrain.hpp:164`; ADR-0004 pt 12, `docs/decisions/0004-terrain.md:28`: ~22 MB terrain at 1024 squared). Runtime sized, row-major `std::vector<std::uint8_t>` SoA, tile index `y * width + x` (`terrain.hpp:145-149, 270-277`). Original campaign maps are smaller (typical Remake maps up to 256; not verified in our code).
- Players: `sim::kMaxPlayers = 27` (`src/sim/include/kr/sim/house.hpp:18`); `kNatureOwner` is the animals' owner outside that range. One byte plane per hand at 1024 squared = 1 MB, x27 = 27 MB worst case; at 256 squared 65 KB per hand (inference). Real maps have at most about 8 hands.
- Tick: fixed 10 Hz (`src/game/include/kr/game/fixed_step_loop.hpp:23`, 100 ms; `overview.md:64`). Game speed multiples in `game_speed.hpp`.
- Hash cost: `HashArchive` FNV-1a byte by byte; open question Q-H4 at 1024 squared (`docs/decisions/0002-simulation-core.md:176`). A saved and hashed visibility plane adds directly to it (visibility "cannot be rebuilt on load", sim.md:84, so it must be saved).
- Update cost driver: units (sight radius from unit.dat, e.g. scout 13) times disc area per tick per hand; incremental reveal counters as in game-map.md:33, or recompute on movement only (design choice, not decided here).

## Attention

- `Terrain::view()` and `TerrainDirty` are the only per-tile upload channels today; fog needs a separate one (game-map.md:121 mentions a narrow read view).
- Sight data for houses is only in the `.dat` record, not in `assets_src` JSON; whether #12 uses it is for the design.
- Not verified: where sim would receive unit/house sight (no sim struct carries it today).
