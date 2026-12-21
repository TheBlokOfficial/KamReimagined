# Terrain in our code, and phase 8 closure

Pinned to `324396c4` (HEAD of `main`; read from `.git/refs/heads/main`, no shell was available, so `git log`/`git show`
were replaced by reading `.git/logs/refs/heads/main`, `.git/packed-refs` and the files). Read-only research.

## A1. How the simulation represents terrain

**Storage** (`src/sim/include/kr/sim/terrain.hpp:155-306`). `sim::Terrain` is a structure of arrays, W x H tiles and
(W+1) x (H+1) vertices, max edge 1024 (`:164`). All `std::uint8_t`.

| Array | Per | Meaning | Source line |
|---|---|---|---|
| `m_heights` | vertex | 0..255; height H lifts a vertex H*3/170 tiles; Remake 0..150 scaled by 17/10 | `terrain.hpp:163`, `:296` |
| `m_kinds` | vertex | `TerrainKind` (30 values) | `terrain.hpp:297` |
| `m_objects` | tile | Remake map-object id or 255 = none (trees, stones decor, etc.) | `terrain.hpp:157-159`, `:298` |
| `m_overlays` | tile | `TileOverlay`: None, Dig1-4, Road, WineSoil | `terrain.hpp:23-31` |
| `m_locks` | tile | `TileLock`: None, House, Fenced, Digged, RoadWork, FieldWork | `terrain.hpp:40-47` |
| `m_tileBases` | tile | per-tile override of the "base tile" for passability: Set bit, Layered bit, 5 KindFlags bits | `terrain.hpp:51-62` |
| `m_mineSites` | tile | bit 0 iron-mine site, bit 1 gold-mine site (from the original tile, import-computed) | `terrain.hpp:64-70` |
| `m_deposits` | tile | resource deposit byte: stage (bits 0-2) , resource (bits 3-4: stone/coal/iron/gold), exhausted bit 5 | `terrain.hpp:72-118` |

Fog write journals (`tileWrites`, `vertexWrites`) are neither saved nor hashed (`terrain.hpp:264-278`).
Lighting is derived by render, never stored (`terrain.hpp:152-154`).

**Terrain kind exists and is separate from the texture index.** `sim::TerrainKind` (`src/sim/include/kr/sim/terrain_kind.hpp:10-41`)
has 30 values numbered as Remake's `TKMTerrainKind`: Custom, Grass, Moss, PaleGrass, CoastSand, GrassSand1-3, Sand,
GrassDirt, Dirt, CobbleStone, GrassyWater, Swamp, Ice, SnowOnGrass, SnowOnDirt, Snow, DeepSnow, Stone, GoldMount,
IronMount, Abyss, Gravel, Coal, Gold, Iron, Water, FastWater, Lava. The kind lives on vertices only (ADR-0004 point 2,
`docs/decisions/0004-terrain.md:18`); the tile id is "not simulation state", except the `tileBase` override. The sim never
stores a texture index. Consequence for the owner's question: "grass with pebbles" and "grass with flowers" are the same
kind (Grass) and differ only in the look; that look is a presentation record, not sim state.

**Look (texture identity) is in `data`/`render`, not `sim`.**
- `data::TileLook` (`src/data/include/kr/data/tile_look.hpp:29-37`): base tile id (Tileset.rxx sprite index - 1),
  rotation, blendingLvl, up to 3 transition layers (kind, mask image, rotation, corner bits).
- `data::SavedTerrainLook` (`src/data/include/kr/data/saved_terrain_look.hpp:12-17`): `looks` per tile plus a
  `kindSnapshot` of vertex kinds at load. A saved look is valid while the 4 corners equal the snapshot (ADR-0006 point 2,
  `docs/decisions/0006-terrain-appearance.md:21`); otherwise the look is computed from the 4 corner kinds (point 3, `:22`)
  with variant by hash of (x, y, mapSeed) (ADR-0004 point 8, `0004-terrain.md:24`).
- Our own variant tables: `assets_src/terrain/terrain_transitions.json` (masks, combos, random tiling).

**Where tile/kind properties come from: data files, not code tables.** Files in `assets_src/terrain/`:
`terrain_kinds.json`, `deposits.json`, `overlays.json`, `terrain_transitions.json`. Remake's `tiles.json` is read at
import time (`tools/asset_import/src/input_files.cpp:23`, `pack_import.cpp:293-316`) and shipped in the `defines.krpk`
pack; the runtime never reads tiles.json.
- Per kind (`src/data/include/kr/data/terrain_kinds.hpp:29-49`): `name` (Remake's `tkGrass`), `baseTile`, layer `order`,
  `factorable`, `walkable`, `water`, `sand`, `soil`, `impassableCorner`, `roadable`, `noRoadCorner`.
- Per original tile (`src/data/include/kr/data/kam_tiles.hpp:27-53`): `walkable`, `roadable`, `stone/coal/iron/gold`
  amounts, `ironMinable`, `goldMinable`, `water`, `hasWater`, `ice`, `snow`, `sand`, `soil`, `corn`, `wine`,
  `cornerKinds[4]`, `animLayers`.
- Per deposit (`src/data/include/kr/data/deposit_table.hpp:32-58`): resource x stage 1..5 (or exhausted for iron/gold),
  optional `ground` kind (look chosen by the ground under it), interchangeable `tiles` variants, and passability `flags`
  (`walkable`, `water`, `sand`, `soil`, `roadable`).
- sim's consumer: `PassabilityRules` (`src/sim/include/kr/sim/passability.hpp:59-109`): `KindFlags` bits Walkable, Water,
  Sand, Soil, Roadable (`:61-66`); plus `impassableCorner`, `noRoadCorner`, `kindOrder`, `factorable`, and object flags
  `allBlocked`, `diagonalBlocked`, `canBeRemoved`. Tile flags are the pure function of 4 corner kinds, heights, override,
  overlay, object, lock (ADR-0004 point 3, `0004-terrain.md:19`).

**Property summary (verified in the files above).**

| Property | Where it lives |
|---|---|
| walkable / water / sand / soil(field) / roadable(buildable) | per kind flags (`terrain_kinds.json`); per deposit flags (`deposits.json`); per tile base override byte (`tileBases`) |
| mine placement (iron/gold) | `mineSites` bits (import from original tile), not from deposit (`terrain.hpp:64-67`) |
| minable stone/coal/iron/gold | `deposits` byte; amounts/stages from `deposits.json` |
| field-capable | `soil` flag; corn/wine tile ids (`kam_tiles.hpp:44-45`) |
| steepness limits | heights, thresholds 25/18/25 Remake units (ADR-0004 point 3, 10) |

**There is no semantic "tile function" class beyond these flags.** No biome, no "can host an iron mine" role flag for AI
use, no variant-group id in `sim`. Flags are derived per call from kinds/deposits/override; the cached per-tile
passability is not saved.

**A generator already exists in `sim`.** `sim::generateTerrain` (`src/sim/include/kr/sim/terrain_generator.hpp:9-20`):
value-noise valleys, hills, ridges; mostly Grass with Stone high; deterministic (RngDomain::MapGen); used when a match
has no map path (`src/content/src/match_assembly.cpp:154-166`). It sets kinds and heights only (no deposits listed in the
header).

**In-game terrain editor already exists** (inside `game`, not its own module): `src/game/include/kr/game/terrain_editor.hpp`,
`src/game/src/terrain_editor.cpp`, only with `--terrain-editor` (`docs/design/ui.md:176`); it emits commands
`SetVertexHeight`, `AdjustVertexHeight`, `SetVertexKind` with `kNoHand` (`docs/recon/enemy-ai-recon/commands-map.md:26`);
the AI command sink refuses them (`src/ai/src/command_sink.cpp:7-15`).

## A2. How a map is loaded today, and how saves store terrain

**Parsing (module `data`).** `data::parseMap`/`readMap` (`src/data/include/kr/data/map_file.hpp:132-135`) read Remake and
original KaM `.map` into a neutral `MapFile` (vertices X x Y; per record height, base tile id, rotation, object,
overlay, blending, up to 3 layers with `genInfo`; optional `ADDN/TILE` vertex-kind chunk; max 256 vertices per side
`:36`). Mission `.dat` is parsed by `data::readMission`/mission script (`match_assembly.cpp:169`).
`map_info_file.hpp` and `minimap_settings.hpp` also live in `data`.

**Conversion (module `content`).** `content::loadOriginalMap`/`loadMapFile`
(`src/content/include/kr/content/original_map.hpp:250-344`) turn it into `OriginalMap`: `sim::Terrain terrain`,
`data::SavedTerrainLook look`, plus houses, units, groups, alliances, goals, events, AI setups, player colours,
CENTER_SCREEN per hand (`:169-198`). Heights scale `round(h*17/10)` (`:243`). File grid X x Y vertices becomes
(X-1) x (Y-1) tiles (`:245`). A map without `ADDN` is an error "until the tile -> kind generation exists" (`:245-247`);
note ADR-0006 point 9 says `GenerateAddnData` is a pure function in `data` - the header comment says it is not yet used
here (unverified which holds in the .cpp). The mission pass lays fields, roads, houses, deposits and tile-base overrides
on terrain (`:253-306`). `populateWorld` inserts the entities (`:336`). `assembleMatch`
(`src/content/src/match_assembly.cpp:145`) decides between a map file and `generateTerrain`.

**Runtime packaging.** `.map` and `.dat` are copied at CMake configure time into the game's `Maps/` and `Campaigns/`;
the intended future is own versioned map + mission format using the same serialization as saves, `.map`+`.dat` becoming
importer input (`docs/architecture/overview.md:89-95`; `docs/decisions/0035-runtime-packs-and-provenance-manifest.md:33`).

**Saves** (`docs/architecture/saves.md`). Terrain is saved inside the world blob via `Terrain::visitFields`
(`src/sim/src/terrain.cpp:118-` : marker "terrain", width, height, then byte arrays heights, kinds, objects, overlays,
locks...; the rest of the arrays follow in the same function, lines beyond 134 not read by me but `visit` is documented
as writing every array and a load validates every kind/overlay/lock/base/mine-site/deposit byte, `terrain.hpp:280-283`).
The saved terrain look and kind snapshot go in the container's Session block, not in the world blob
(`saves.md:21`; `src/content/include/kr/content/save_file.hpp:90`). Versions: `kWorldSaveVersion` (world.visit layout),
`kSaveContainerVersion` currently 9 (`saves.md:15-17`); layout fingerprint tests force a bump when layout changes
(`saves.md:68-79`). No migration before 1.0.

## A3. How mining stone changes tiles and heights today

`sim::digStone` (`src/sim/src/stone_dig.cpp:66-94`), called from `house_work.cpp:438`:
1. Reads the tile's deposit byte; only a non-exhausted stone deposit is dug (`:67-70`).
2. Stage > 1: the stage drops by 1; that is the whole change (`:71-75`). The look follows the stage through
   `deposits.json` (stage -> variant tiles).
3. Stage 1 (last piece): the deposit is cleared; the ground kind is chosen from the tile below the stone
   (`stoneGroundKind`, `:56-64`; `stoneGroundOfCorners` `:38-54`): if the 4 corners of the tile below are one plain
   ground (Grass, CoastSand, Dirt, Snow, SnowOnDirt) or Stone, that ground; any mix gives Grass. Then each of the tile's 4
   vertices is set to Stone if any of the up to 4 tiles around it still holds a stone deposit, else the ground kind
   (`:76-88`, `vertexUnderStone` `:31-34`).
4. Marks the dirty rect, then `flattenTile(..., ignoreElevate = true)` (`:90-92`): the tile's corners move halfway to the
   average of themselves and factorable outer neighbours; a walkable tile in the 3x3 that becomes too steep is flattened
   in turn (`src/sim/include/kr/sim/terrain_flatten.hpp:10-17`; Remake's "level the ground after each stone").

So today: no layer stack and no per-vertex "target height". Under the stone there is no stored ground; the ground is
re-derived from neighbours at the moment of exhaustion and falls back to Grass on mixed edges. Deviation #78 states this is
a stopgap for Remake maps and that own maps get multilayer terrain (#42): base layer (e.g. grass) under a top layer (e.g.
stone) that shrinks on mining, waiting for own map format and editor (`docs/design/deviations.md:183`, `:200`).
Iron/gold end as an "exhausted mountain" deposit state; coal and stone leave plain ground (`deposit_table.hpp:15-18`).

## A4. Everything written about own map format, editor, generator, terrain kinds, PlayerView

Map format / editor / generator / roadmap
- `docs/decisions/0034-roadmap-to-1-0.md:12,24,26,37-39,47,57`: own map format shared between editor and generator and
  built once; phase 9 editor v1 (terrain and deposit painting, objects, houses, units, players, teams, save/load, start
  match from editor; "the AI's playground"); phase 11 generator v1 ("graph of regions and relations with layers; seed plus
  parameters reproduce the map; output opens in the editor"); generator on the existing tileset first (recommendation, open).
- `docs/status.md:19-21`: phase 9 = World split first (after phase 8 audit), then own map format, editor v1; phase 10
  autonomous AI via `PlayerView`; phase 11 generator v1.
- `docs/architecture/overview.md:87-95`: no `editor` module (editor is in `game`; extracting it needs an ADR); target own
  versioned map+mission format with save serialization; "ADR of the map format arises together with the entities in
  `sim`".
- `docs/design/deviations.md:198` (#11) editor = non-destructive stack of generators with manual finishing, own map format;
  `:200` (#42) multilayer terrain; `:183` (#78) stone ground stopgap; `:208` (#49) play on procedural maps, TSK/TPR stay
  faithful; `:212` (#6) mask-edge noise deferred to the editor; `:214` (#77) map carries a fixed-size thumbnail, auto-generated
  or author-replaced; `:91` (#94) no Remake RMG panel, own generator (phase 11) gets its own interface; `:225-229` (#90)
  barrier instead of peacetime, needs map zones (generator, editor) and lists generator rules (crossings not equal to player
  count, branching road nets, irregular placement, fog hides occupancy).
- `docs/backlog.md:29` (B-088): peacetime barrier from map metadata after own format and editor.
- `docs/decisions/0035-runtime-packs-and-provenance-manifest.md:33`: maps and campaigns stay outside runtime packs; move to
  own format with the editor (phase 9). `docs/design/runtime-packs.md:11`: same.
- `docs/decisions/0024-main-menu.md:50`: files in `Maps/` are the `.map`/`.dat` until the own map-format ADR exists;
  `docs/design/main-menu.md:19-20,116`: Map Editor button shown disabled, own map format ADR later.
- `docs/decisions/0010-in-game-ui.md:60`, `docs/design/ui.md:176,195`: `TerrainEditor` only with `--terrain-editor`.
- `docs/design/multiplayer.md:165`: terrain editor stays a local tool outside matches; host drops terrain-edit intents.
- `docs/design/mission-events.md:315`: revisit with the map editor.
- `docs/recon/world-split-recon/assessment.md` (referenced from `status.md:19`): the World split before the editor.

Terrain kinds / appearance
- `docs/decisions/0004-terrain.md` (kinds on vertices, flags from `terrain_kinds.json`; transition graph for the generator
  as a soft preference is a TODO "separate decision" `:57`, also `docs/design/terrain.md:44`).
- `docs/decisions/0006-terrain-appearance.md:41`: for diagonals and missing pairs the generator and editor draw masks.
- `docs/design/terrain.md:9`: each tile shows 4 kinds in its corners; `:14` editor terrain brush; `:24` 27 colour slots.
- `docs/design/minimap.md:35`: vertex colour = main colour of its kind's base tile.
- Research: `docs/research/kam-remake/terrain.md`, `terrain-resources.md`, `terrain-addn-conversion.md`,
  `terrain-mask-selection.md`, `terrain-mask-sprites.md`, `terrain-render-layers.md`, `terrain-pace.md`.
- `docs/decisions/0022-content-module.md:18`: `content` produces a plain record of tile looks and kinds for the renderer.

PlayerView / AI
- `docs/decisions/0030-enemy-ai.md:37-59,86,129,147`: AI reads only a const `PlayerView` of its hand; placement query
  for house plans added later (`:42`); fog parity via `knowsHouse`/`knowsUnit`.
- `src/sim/include/kr/sim/player_view.hpp` (exists, 21-96 per recon): own groups/units/houses, fog and alliance reads,
  `aiRandom`. `docs/architecture/overview.md:47,54`: `ai` includes only `player_view.hpp`, boundary test
  `ai.boundary.no_world_include`.
- `docs/decisions/0041-match-loop-and-multiplayer.md:47`, `docs/design/multiplayer.md:41,89`: phase-10 AI plans from what
  it observes in `PlayerView`, not from what it sent.
- `docs/decisions/0034-roadmap-to-1-0.md:25` phase 10 AI "works through `PlayerView`".
- Not found: any doc stating that `PlayerView` exposes terrain function flags (buildable spots, mine sites) rather than
  kinds; no doc separating "function flags" from "look" for the AI/generator beyond ADR-0004's kind-vs-tile split.
  Unverified: whether `player_view.hpp` has any terrain read (not opened).

## B. Phase 8 closure

**What closing a phase requires.** ADR-0036 (`docs/decisions/0036-version-numbering-to-1-0.md:15-34`): each closed phase
from 6 bumps the minor version; phase 8 closes into 0.4 (`:22`); the version is changed in the top-level `CMakeLists.txt`
(`:34`) and release notes go to `CHANGELOG.md`. Current version line: `CMakeLists.txt:15` `VERSION 0.3.0`; it feeds
`CPACK_PACKAGE_FILE_NAME` (`CMakeLists.txt:63`). `docs/documents.md:47`: the changelog section "gets its version and date
when the tag is made". `docs/documents.md:58-59`: "when a phase closes, its stages table goes" from `status.md`;
`:14` session end updates status rows and audit marker. `.claude/heliotrop/contract.md:67-72`: risk audit at the end of
each phase from the `## Audyt` marker to `main`; one reviewer per risk, test-writer, implementers per area, full check,
then the marker moves; every end report states the unaudited scope.

**Precedent (phase 7 -> 0.3.0).** One commit "chore: close phase 7, version 0.3.0" (reflog line 935 of
`.git/logs/refs/heads/main`, commit `d0de2d47`), tagged annotated `v0.3.0` (`.git/packed-refs:194-195`, peeled to `d0de2d47`).
Its content I could not read; inferred from the artefacts now in place: CMake version bump, changelog `[0.3.0] - 2026-12-14`
section, status.md row version, status stage table removed.

**Tags.** `v0.1.0` (`51b09849`), `v0.2.0` (`3ceafae8`), `v0.2.1` (`1d94909a`), `v0.3.0` (`d0de2d47`)
(`.git/packed-refs:188-195`). Local `refs/tags` is empty (all packed). No `v0.4.0`.

**Closure checklist (derived).**
1. Risk audit of the unaudited scope (below), marker moved from `8c044cfc`.
2. Fix audit findings; full check (`tools/check.ps1`).
3. `CHANGELOG.md`: fill gaps, rename `[Unreleased]` to `[0.4.0] - <date>` and add an empty `[Unreleased]`.
4. `CMakeLists.txt:15` `VERSION 0.3.0` -> `0.4.0`.
5. `docs/status.md`: row 8 status `✓`, version 0.4 column (`:18`), line 9 "obecna 0.3.0" -> 0.4.0, drop `## Faza 8: etapy`
   (`:43-58`), refresh `## Audyt` marker and scope (`:71-75`).
6. Annotated tag `v0.4.0` on main; push (contract allows commits/pushes/tags without asking, `contract.md:95`).
7. Delete `docs/recon/phase8-recon/` if the topic is closed (`documents.md:43`), repointing live links (status.md:45
   links `recon/phase8-recon/readiness.md`); `docs/handoff.md` if present.
Note: the owner had said the phase 9 starts with the World split "after the phase 8 audit" (`status.md:19`).

**Audit state.** Marker `8c044cfc` (16.12; reports in `docs/recon/phase8-audit-recon/`: `sim-determinism.md`,
`protocol-snapshot.md`, `turn-gate.md`, `ext-tool-review.md`, `ext-tool-review-8.8-8.9a.md`). `status.md:73-75` lists the
unaudited scope: disconnects and reconnect, desync detection, adaptive D, pause and speed, dedicated server, LAN, MP saves
and return to lobby, chat, lobby UI, text fields. Commits show an ext-tool review of 8.8 and 8.9a was done after the
marker ("docs(recon): review 8.8 and 8.9a changes", reflog 1162, merge `fix/review-8.8-8.9a` 1165), so that part is
partly reviewed. Not yet reviewed by name: 8.9b-j (host saves, return vote, guest saves, absent saved hands), 8.10 chat,
8.5-8.6 server/LAN code, `kSaveContainerVersion` 9 / world-save version for every new sim field (contract checklist:
every `sim` state field saved and hashed; determinism hazards; parsers; a long determinism run with mid-game save and load;
open review fixes).

**`[Unreleased]` vs merged work since `v0.3.0`.** Evidence is merge/commit subjects in the main reflog (lines 936-1185), not
diffs, so "gap" means "no matching changelog line found", to be confirmed by the owner.

Present in `[Unreleased]` (CHANGELOG.md:8-45): map preview fix (`:8`), chat layering and lobby audio (`:9-10`), chat
notices (`:11`), chat resize/copy (`:12`), chat sounds and taskbar flash (`:13`), MP saved lobby and resume (`:14`),
host MP saves (`:15`), save v9 (`:16`), connection notices (`:17`), reconnect (`:18-19`), LAN list and announce (`:20-22`),
server zip (`:23`), server match (`:24`), server drop/host (`:25-26`), server config (`:27`), camera clamp (`:28`), adaptive
D (`:29`), speed F5-F8 (`:31`, `:35`), pause (`:33`), disconnect semantics and surrender (`:36-37`), IP join (`:38`),
result window dim (`:39`), defeated cannot order (`:40`), waiting overlay and drop (`:41-43`), desync (`:44-45`).

Gaps (merged, player-visible by subject, no line found):
- Join over ENet and lockstep itself, stage 8.1: `feat/net-enet-transport`, `feat/host-join-check`, `feat/host-match-starter`,
  `feat/game-host-listen`, `feat/game-join-flow`, `feat/game-net-start-host/guest`, `feat/game-net-match`. Only the IPv4 fix
  (`:38`) and the server ZIP (`:23`) refer to joining; a line that two PCs can play one match by IP (lobby, start from the
  host's snapshot) is missing.
- `feat/app-icon`, `chore/app-icon-v2`, `chore/app-icon-v3`: application icon, no line.
- `fix/ui-campaign-list-memo`: campaign list memo fix, no line.
- `fix/game-save-notices-dup`: duplicated save notices, no line.
- `fix/game-remake-speeds`: game speeds changed to Remake's, no line.
- `fix/menu-unknown-lan-ping`: unknown LAN ping display, no line.
- `fix/net-peer-timeout`: 30 s peer timeout (deviation #98), no line.
- Return-to-lobby vote: `feat/host-return-vote`, `feat/game-vote-ui`, `feat/host-keep-peers-return`, `feat/game-vote-return`
  (stage 8.9); only the notice about votes (`:11`) and server save on vote (saves.md) exist, no line for the vote itself or
  for the lobby surviving it.
- Guest saves: `feat/game-guest-saves`; `:14-15` mention host saves only.
- Lobby markers and fixes: `feat/menu-lobby-markers`, `fix/menu-lobby-markers-and-ip-panel`, `fix/lobby-random-colour-marker`.
- Text field selection: `feat/ui-edit-selection`, no line.
- `feat/sim-lost-hand-refuse`, `feat/ui-halt-overlay`: covered indirectly by `:36`, `:40-41`; likely fine.
- `feat/server-vote-paused`, `feat/match-chat-delivery`, `feat/shell-chat-log`: covered by `:11-13` at coarse level.
- Phase 7/8 items already in `[0.3.0]` (`:49-70`) are not gaps.

Docs-only and `chore(agents)` commits are not player-visible.

## Not verified

- No `git log`/`git show`/`git tag` were run (no shell); tag list and history are from `.git/packed-refs` and the reflog,
  which only records local operations on `main`.
- Contents of `d0de2d47` (the 0.3.0 closing commit) not read.
- `src/sim/src/terrain.cpp` lines 134-157 (rest of the saved arrays) and `player_view.hpp` not opened.
- Which changelog gaps are real needs a diff of each merge; subjects only were compared.
