# Own map format with terrain layers (queue item 17)

Recon for the editor design note, 2026-12-22, pinned to commit `d03b9000`. Binding input:
[editor-generator.md](../../design/editor-generator.md) "Layered terrain and the map format". Paths are repo-relative.
"Inference" marks what was reasoned, not read or measured.

## 1. What a playable skirmish map holds today

A map is a folder `<name>/` with `<name>.map` and `<name>.dat` (both required to be listed,
`src/content/src/map_catalog.cpp:128-133`), optional `.txt` and `.libx`. Maps are copied from the Remake install; only
those four extensions (`cmake/KrMaps.cmake:46`). The `.dat` is a list of commands, numbers only
(`src/data/include/kr/data/mission_script.hpp:14-31`). The loaded result is `content::OriginalMap`
(`src/content/include/kr/content/original_map.hpp:169-198`), which `buildWorld` turns into a `sim::World`
(`src/content/src/world_assembly.cpp:502-550`).

| Content | Source today | Consumer |
|---|---|---|
| Size | `.map` header, up to 256 vertices a side (`map_file.hpp:36`); sim allows 1024 tiles (`terrain.hpp:164`) | `original_map.cpp:145-169`; list `map_catalog.cpp:135-143` |
| Vertex heights | `.map` record, scaled 17/10 (`passability.hpp:52-57`), then flattened by mission houses and roads | `original_map.cpp:199,282-317` |
| Vertex kinds | `.map` ADDN chunk, mandatory (`original_map.cpp:161`) | `original_map.cpp:202-205` |
| Objects, trees | `.map` per tile (`original_map.cpp:174-189`); the mission removes some | sim terrain |
| Roads, dig stages | `.map` overlay byte, `SET_STREET` (`original_map.hpp:281-286`) | sim terrain |
| Look (base tile, rotation, layers) | `.map` records (`map_file.hpp:66-77`) | render only (`saved_terrain_look.hpp:10-17`) |
| Passability override per tile | derived from the look's base tile (`original_map.cpp:217-227`) | sim `tileBases` |
| Mine-site bits | derived from tile ids and corner kinds (`mission_terrain.cpp:890-912`) | sim mine placement |
| Deposits | derived from unlayered base tile via `deposits.json` (`original_map.cpp:232-252`) | sim |
| Location count, fight flag | `SET_MAX_PLAYER`, `SET_TACTIC` | `map_catalog.cpp:146-153`, `match_assembly.cpp:35-40,207-210` |
| Human/AI-capable, default human, alliances shown, flag colour | `SET_HUMAN_PLAYER`, `SET_USER_PLAYER`, `SET_AI_PLAYER`, `SET_ADVANCED_AI_PLAYER`, `SET_ALLIANCE`, `SET_MAP_COLOR`, `SET_RGB_COLOR` (`map_locations.cpp:50-80`) | lobby (`lobby_maps.cpp:19-35`), list, preview |
| Camera start | `CENTER_SCREEN` (`original_map.hpp:185-188`) | `match_assembly.cpp:249-251`, preview |
| Houses (incl. start storehouse `SET_STOCK`), stock, input/output, recruits, repair | `SET_HOUSE`, `SET_STOCK`, `ADD_WARE*`, `ADD_UNIT_TO_LAST`, `ADD_WEAPON`, `SET_HOUSE_REPAIR_MODE` (`mission_terrain.cpp:196-261`) | `populateWorld` (`original_map.cpp:530-562`) |
| Fields, vineyards with stage | `SET_FIELD*`, `SET_WINEFIELD*` (`mission_terrain.cpp:263-269`) | `original_map.cpp:563-567` |
| Citizens, animals (fish shoals with count), warrior groups, march orders | `SET_UNIT`, `SET_UNIT_BY_STOCK`, `SET_GROUP`, `SEND_GROUP`, `SET_*_FOOD` (`mission_terrain.cpp:186-291`); creation order is file order (`original_map.cpp:571-601`) | `insertUnit`, `insertGroup` |
| Alliances | `SET_ALLIANCE`; lobby teams overwrite them (`match_assembly.cpp:91-106`) | `original_map.cpp:516-518` |
| Goals | `ADD_GOAL`, `ADD_LOST_GOAL`; defaults depend on `.txt` flags (`match_assembly.cpp:107-111,213-216`) | `world_assembly.cpp:53-122,516-518` |
| Blocked/released houses | `BLOCK_HOUSE`, `RELEASE_HOUSE`, `RELEASE_ALL_HOUSES` | `original_map.cpp:519-525` |
| Explored areas | `CLEAR_UP` | `world_assembly.cpp:535-541` |
| Classic AI settings (defence, attacks, start position...) | `SET_AI_*` (`mission_ai.cpp:120-175`) | `OriginalMap::aiSetups`, AI hands |
| Events, unlock rules (campaign) | `<dataDir>/events`, `<dataDir>/unlocks` JSON (`original_map.cpp:58-138`) | `world_assembly.cpp:520`, `original_map.cpp:527-529` |
| Descriptions, author, version, SP/special/coop, block teams/colours/preview | `.txt` + `.libx` (`map_info_file.hpp:10-30`, `map_catalog.cpp:59-85`) | list, lobby, assembly |
| Name | folder name (`map_catalog.cpp:127`); also the lobby key (`lobby_maps.cpp:15`) | list, lobby, saves |
| Readme PDF | `<name>*.pdf` beside the map (`map_editor_page.cpp:49-61`) | map editor page |

How the game reaches it today:

- **List:** `MapCatalog::scan` parses the whole `.dat` and only the `.map` header (`map_catalog.cpp:134-154`).
- **Preview:** `renderMapPreview(MapFile, commands, ...)` (`map_preview.hpp:98`); used by lobby, single map and editor pages.
- **Hash:** `mapContentHash` = FNV-1a over size + bytes of `.map`, `.dat`, `.txt` (`map_catalog.cpp:93-109`); not the name,
  `.libx` or PDF. Cached per map name (`lobby_session.cpp:269-276`).
- **Network:** the host sends a tick-0 world plus the map key and hash (`start_snapshot.hpp:29-39`); the guest refuses
  another hash, loads the world, and still runs `assembleMatch` on its own file for the terrain look
  (`guest_start.cpp:50-97`). No map download yet (deviation #87, `docs/design/deviations.md:46`).
- **Saves** carry the look and the world, not the map layers (`docs/architecture/saves.md:21-29`).

## 2. The two new sim layers

### 2.1 Can targets derived once reproduce today's stone flattening? No

Every stone hit, not only the last, runs `flattenTile(..., ignoreElevate=true)` (`stone_dig.cpp:73-90`). One flatten:

- averages the **current** heights of the 4 corners and of the factorable outer vertices, then moves each corner
  **halfway** to it, rounding half to even twice (`terrain_flatten.cpp:75-98`);
- recurses (depth 32) into neighbour tiles that stopped being walkable (`terrain_flatten.cpp:100-113`), moving vertices
  that belong to no stone tile.

So the heights after mining depend on the order of hits and on every earlier height change nearby (house and road
flattening, `build_dig.cpp:77-84`). The order is gameplay: the stonemason draws a point at random
(`docs/research/kam-remake/economy-g3-deposits.md:21`, Remake; our picker not read). Partial mining gives further
shapes, and a corner can also rise. No single per-vertex number computed at import encodes that. Exact reproduction
means keeping today's flatten, in which case the target layer does nothing.

### 2.2 Replacement rules

| Rule per stone hit, corners of the dug tile | End shape | Visible difference from today |
|---|---|---|
| **T1 (recommended):** `h += round((target - h) / R)`, `R` = stone units left on the up to 4 tiles around the vertex, counted before the hit | exactly the target, whatever the order | lowers step by step as today; intermediate shape and final shape differ somewhat; no spreading to tiles outside the stone |
| T2: set the target only when the last stone around the vertex goes | exactly the target | the cliff keeps full height through the whole mining, then drops at once |
| T3: today's flatten per hit, then target at the last one | exactly the target | closest during mining, with a possible jump at the end; two rules in the sim |

- T1 risk (inference): neighbouring vertices progress at different rates, so an intermediate tile, including the
  miner's stand tile, may exceed the walk step of 25 Remake units (`passability.cpp:15,150-170`) although start and end
  do not. Needs a measurement over the installed maps and probably a guard (clamp the move so a walkable tile stays
  walkable).
- Import derivation: run today's flatten over a scratch terrain, mining all stone **south row first** (stand tile is
  below the stone, so the ground propagates up a column), and record targets only for corners of stone tiles.
- Open for the design: a reveal may tilt vertices shared with a later-built house. Today's stone flatten also ignores
  the House rule (`terrain_flatten.hpp:13-14`), so doing the same is consistent.

### 2.3 Ground kind under a deposit

Make it a **per-vertex** layer (kinds are per vertex), not per tile. Rule: a corner of a removed deposit stays `Stone`
while another stone tile shares it, else takes `ground[v]`. This replaces the guess from the stand tile
(`stone_dig.cpp:39-65`), which `stone_dig.hpp:27` already marks as for maps without stored ground.

- Coal today always leaves `Dirt` on all 4 corners (`ore_dig.cpp:72-77`): the importer stores `Dirt` as ground under
  coal (for a vertex that also touches stone the stone derivation wins; proposal). Coal removal overwrites a corner
  even when a neighbouring tile still holds a deposit; whether to blend there instead is a design choice.
- Iron and gold are never removed and never change heights (`ore_dig.cpp:68-71`): their target = current.
- Render reads the same guess for the last stone piece (`terrain_appearance.cpp:482-487`); it must read the layer.

### 2.4 Effect on save, hash, memory

- Two arrays in `Terrain`, `(W+1)*(H+1)` bytes each, beside `heights`/`kinds`; added to `Terrain::visitFields`
  (`terrain.cpp:118-154`), which serves save, load, hash and schema (`saves.md:8-13`).
- `kWorldSaveVersion` 94 -> 95 (`world_save.hpp:20`) plus a `kSaveVersions` row (`saves.md:68-72`). Container version
  (9, `save_file.hpp:26`) unchanged. The rules fingerprint includes the world version, so older saves and snapshots
  become incompatible (`saves.md:63-66`). State hash values change for every match.
- Memory and world blob: 256x256 adds 132,098 B (today 525,314 B of terrain arrays, so +25%); 1024x1024 adds 2.1 MB.
  A 256x256 world is about 1 MB (`start_snapshot.hpp:21`). Hashing cost grows with the bytes (unmeasured).
- Alternative if size matters: a sparse sorted list `{vertex, ground, target}` for deposit corners only. Smaller, but
  more code and validation; not worth it at these sizes.
- `TerrainView` needs a ground span (render); mutators in `TerrainState` for editor writes (`terrain_state.hpp:36-54`),
  ground marking `Kind`, target marking nothing.
- Invariants for the editor, generator and `generateTerrain`: where no stone/coal touches a vertex, `ground = kind`
  and `target = height`; every height or kind edit keeps that.

## 3. What belongs to whom

| Group | Content |
|---|---|
| Sim state (saved, hashed) | heights, kinds, objects, overlays, tile bases, mine sites, deposits, **ground, target**; houses with wares, fields, units, groups, orders; alliances, house locks, unlock rules, goals, events, explored areas; which hands are AI |
| Match setup / lobby / UI, in the file, not sim state | location list (human/AI, default human), colours, camera starts, texts, flags (SP, special, coop, blocks), fight flag (becomes chart period and goal kind) |
| Presentation, in the file | tile look layers (optional: an empty look means render derives everything from kinds) |
| AI, outside the world hash | classic AI settings per hand (`saves.md:34-36`) |
| Editor and generator only, file optional, game ignores | generator parameters and seed, layer stack with locks and manual-edit masks, biome/temperature/moisture fields, region graph, brush settings |

Traps the editor must cover, because today they come from original tile ids:

- **Mine sites.** Without them no iron or gold mine can be placed. The second branch of `isGoodForMine` works from
  corner kinds (`mission_terrain.cpp:900-911`): extract it so the editor derives the bits. `setVertexKind` clears the
  bits and the tile base of the 4 touched tiles (`terrain.cpp:49-57`).
- **Tile base.** Painted tiles have none (passability derived from corners). Converted Remake maps must store it, or
  passability changes.
- **Flattening.** `populateWorld` does not flatten; the mission import does (`mission_terrain.cpp:528-558`). The own
  format stores finished heights and road overlays, and the editor flattens when it places a house.

## 4. Format variants

Common to all: the loader produces `OriginalMap` directly, so `populateWorld`/`buildWorld` stay; Remake `.map`/`.dat`
stays for shipped maps and campaigns (dispatch on extension in `loadMapFile`). `MapCatalog::scan`, `mapContentHash`,
`readLobbyHands` (`match_assembly.cpp:31-78`), the enabled-hands filter and the preview read `.dat` commands today and
need a neutral "map summary" struct that both formats fill.

**V1. Folder: JSON + one layered binary (recommended).** `<name>/<name>.krmap.json` (format version, size, texts,
locations, rules, entities as ordered arrays, goals, AI) and `<name>/<name>.krlayers` (magic, version, size, then a
table of named layers, each zlib-compressed: `height`, `kind`, `ground`, `target`, `object`, `overlay`, `deposit`,
`tileBase`, `mineSite`, optional `look`).

**V2. One chunked binary `<name>.krmap`** in the KRPK layout (`pack_file.hpp:28-32`): an entry per layer and a metadata
entry (JSON bytes or `SaveArchive` stream).

**V3. ZIP** with `map.json` and layer files.

| Criterion | V1 folder | V2 one binary | V3 ZIP |
|---|---|---|---|
| Simplicity | JSON + small layer table | smallest file handling | needs a ZIP reader/writer; our zlib target has none (`Dependencies.cmake:24-35`), a library needs the owner's consent |
| Diff and hand edit | metadata, entities, texts diff in git; layers do not | none without a tool | none in git; unpack by hand |
| Migration | JSON keys with defaults; layer table by name | same if entries are named | same |
| Size | same compression | same | same |
| Load and list | list parses JSON only | list inflates the metadata entry | central directory, then metadata |
| Reuse | `parseJson`, `JsonWriter` (`json.hpp:143,154`), `deflate` (`deflate.hpp:26`), `BinaryWriter`, folder-per-map catalogue | `PackWriter` (`pack_file.hpp:113-129`), but `kPackFormatVersion` is for rebuilt, never migrated packs (`pack_file.hpp:34-36`), so it needs its own magic and version | `deflate` only |
| Sharing a map | copy a folder, as today | copy one file | copy one file |
| Hash | two files, same length-prefixed scheme | one file | one file |

Rejected: extending Remake `.map`/`.dat` (extra chunk after `ADDN`, which readers ignore, `map_file.hpp:130-131`): needs
writers for both, stops at 256 vertices, and the script has at most 6 integer parameters and no texts
(`mission_script.hpp:24-37`).

**Recommendation: V1. Runner-up: V2** (take it if a single shareable file matters more than diffs). Deciding reason: it
reuses the most existing code with no new container or dependency, and keeps the part people review (entities, goals,
texts) readable.

Versioning and encoding for V1:

- One integer `formatVersion` for the pair. Readers accept every version up to the current one and upgrade in code;
  writers write the current one. Unlike saves (`saves.md:50`), maps are authored content and need this from the first
  version that players can write.
- Each layer and top-level JSON section is **required** or **optional**: an unknown required one rejects the map, an
  unknown optional one is skipped and preserved on re-save by the editor.
- Untrusted input: size caps, `inflate` with `maxOutput` (`deflate.hpp:28-32`), validate every byte as
  `Terrain::visitFields` does; refer to houses and units by string key, not numeric id.
- Deterministic writer (fixed order, LF). Mark the JSON `eol=lf` in git, or checkout conversion changes the content hash.
- Size at 256x256 (computed, raw): about 0.6 MB without the look, about 1.6 MB with it (16 B per tile); compressed size
  and load time unmeasured, expected well below the current `.map` (~1.5 MB, `map_catalog.hpp:51`).

## 5. Extension points for peacetime barriers (B-088) and the generator

Reserve, do not implement:

- **Barrier** (`docs/backlog.md:29`: from map metadata, no unit crosses until peacetime ends, free movement
  otherwise): a per-tile layer `barrier` (zone id, 0 = none) and a JSON section `peacetime` (default length, zones), both absent
  on maps without a barrier and marked **required** where present: an older build must refuse such a map, not play it
  without the barrier.
  Later it is sim state and passability (another save version).
- **Generator:** an optional JSON section `generator {generatorVersion, seed, parameters}` kept as written.
- **Editor layer stack** and masks: optional layers with an `editor.` name prefix. The playable layers are always
  stored baked, so the game never runs the generator.

## Questions for the owner

1. **Stone mining shape.** With stored targets the exact Remake per-hit flattening cannot be kept, also on Remake maps.
   Recommend T1 (gradual lowering to the authored shape) and a line in `deviations.md`.
2. **Remake maps.** Play them directly as now, or convert them all to the own format? Recommend directly; the editor
   opens them and saves a copy in the own format. One sim path either way.
3. **How a map is shared:** folder (V1) or single file (V2)? Recommend folder, as map folders are today.
4. **Mined coal.** Today it always leaves dirt. In the editor, show the authored ground under coal? Recommend yes;
   imported maps keep dirt.
5. **Map texts in the editor:** one title and description, or per language? Recommend one plain text with optional
   `en`/`pl` overrides.
6. **Largest editor map:** 256 (today's file limit) or up to 1024? Recommend the format allows 1024 and the editor
   offers up to 256 until larger maps are measured (passability relabel is 24 ms at 1024,
   `docs/design/terrain-state.md:180-189`).

Not verified: our stonemason's target picker; `rulesInputs` coverage of events/unlock files; compressed sizes and load
times; how many installed maps would hit the T1 walkability case.
