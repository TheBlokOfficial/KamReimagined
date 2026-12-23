# Own map format and terrain layers

Design note, 2026-12-22. Reviewed; decided in [ADR-0055](../decisions/0055-own-map-format.md). Sources: format research
(`docs/recon/editor-recon/map-format.md`) and brush research (`docs/recon/editor-recon/brushes-undo.md`), both in git at
`2672b98a`, [editor-generator.md](editor-generator.md),
[saves.md](../architecture/saves.md). The editor document, brushes, undo and UI are in [editor.md](editor.md).
The two files, their reader, writer and checks and the mine-site function are built in `content`; the sim layers and the
game's use of the format are built too.

## Goals

One game path for Remake maps and our own; a format the editor can write, review in git and extend; terrain data that
lets mining reveal an authored shape; mine placement on painted and generated mountains. No writer for Remake's
`.map`/`.dat`.

## Container

**A folder per map with a JSON file and one binary layer file.** `<name>/<name>.krmap` (JSON: metadata, rules,
entities) and `<name>/<name>.krlayers`. It reuses `parseJson`, `JsonWriter`, `deflate`, `inflate`, `BinaryWriter` and
the folder-per-map catalogue, and keeps entities and texts diffable. The JSON is not named `.krmap.json` because the
code takes the map name from `mapPath.stem()` (`match_assembly.cpp:252`, unlock and events lookup,
`editor_screen.cpp:29`).

Rejected: one chunked binary (no diff; `PackWriter`'s version is for rebuilt, never migrated packs); ZIP (our zlib has
no ZIP reader, a library is a new dependency); extending `.map`/`.dat` (two writers, 256 vertices, integer-only
script).

```
Maps/Twin Lakes/
  Twin Lakes.krmap
  Twin Lakes.krlayers
```

```json
{
  "formatVersion": 1,
  "size": [64, 64],
  "layersHash": "9c41d0b7a2f3e815",
  "texts": { "title": "Twin Lakes", "description": "Two players, one ford.", "author": "" },
  "flags": { "playableAsSp": true, "special": false, "coop": false, "blockTeams": false,
             "blockColors": false, "blockFullMapPreview": false, "fight": false,
             "dynamicFog": true, "lockFog": false },
  "locations": [ { "human": true, "classicAi": false, "advancedAi": true, "color": "#d02020",
                   "camera": [10, 12] } ],
  "defaultHuman": 0,
  "houses": [ { "type": "store", "owner": 0, "tile": [10, 12], "stock": { "trunk": 50 } } ],
  "units": [ { "type": "serf", "owner": 0, "tile": [11, 14], "dir": "S", "condition": 2700 },
             { "group": "militia", "owner": 0, "dir": "S", "perRow": 2, "condition": 2700,
               "members": [[14, 14], [15, 14]], "walkTo": [20, 20] } ],
  "fields": [ { "tile": [8, 9], "kind": "corn", "stage": 0 } ],
  "alliances": [],
  "houseLocks": [],
  "unitLocks": [ { "player": 0, "type": "militia", "townHall": true } ],
  "tradeLocks": [ { "player": 0, "ware": "trunk" } ],
  "unlockRules": [],
  "goals": [],
  "clearUps": [],
  "ai": []
}
```

The string keys of houses, units and wares are those of `houses.json`, `units.json` and `wares.json`. Every section,
text and flag is required, except `unitLocks` and `tradeLocks`: the writer always writes them, and a file without one
has no such locks. Optional in an entry: a location's `color` and `camera`; a house's `stock`, `input`,
`output`, `recruits`, `repair`, `damage`, `delivery`, `closed` and `flag`; a shoal's `fish`; a group's `walkTo` and `walkDir`. A unit lock forbids training and
equipping the unit; with `townHall` (`true` or left out, militia only) it forbids the town hall's hire instead. A house
lock is either `releaseAll` or `type` with `mode`; a clear-up is either `all` or `at` with `radius`. An animal's `owner` is
`"nature"`. Entries stay on one line (`JsonLayout::Compact`); pretty-printed, 2000 fields take about 20 000 lines.
Rejected: fields as strings per row (a second encoding).

| JSON section | Fills | Notes |
|---|---|---|
| `texts`, `flags` | `MapMeta`; `fight` fills `OriginalMap::fightMode` | replaces `.txt`/`.libx`; `dynamicFog` and `lockFog` (`MapMeta::fog`) are optional and written together or not at all |
| `locations`, `defaultHuman`, location `camera` | `MapMeta::locations`, `MapMeta::defaultHuman`, `playerColors`, `centerScreens` | array index = location |
| `houses` | `houses` | array order is placement order |
| `units` | `units`, `groups`, `groupOrders` | one ordered array; the index is `command`, so creation order survives; `walkTo` is the march order, one per group |
| `alliances`, `houseLocks`, `unitLocks`, `tradeLocks`, `unlockRules`, `goals`, `clearUps` | same names in `OriginalMap` | later entries win where the struct says so |
| `fields` | `fields` | held row by row |
| `ai` | `aiSetups` | per location, the classic AI settings |

Events are not in version 1: campaign maps stay Remake maps with their `events` files, and saving a copy of a map that
has events warns that they are not carried. Unlock-file rules are carried in `unlockRules`. The writer refuses a
document with events, default goals or tile locks, so whoever saves a copy drops them first.

**A house's start values.** All are optional; without them a house starts whole, taking deliveries, open and without a
flag point.

| Key | Values | Allowed on |
|---|---|---|
| `damage` | hit points lost, 0 to the type's maximum health - 1 | every house |
| `delivery` | `"delivery"`, `"closed"`, `"takeOut"` | a house that accepts wares |
| `closed` | `true`: closed to its worker | a house with a worker's post |
| `flag` | `[x, y]`, a tile of the map; the tile below the entrance means no flag point | a barracks |

A town hall's gold needs no key: `input` holds up to 65535. A town hall and a woodcutter have no flag point in the
simulation, so none is stored.

**Disabled locations.** A lobby start drops the houses, units, groups, alliances and goals of a disabled
location, as `MissionTerrainRules::enabledHands` does for scripts. Its roads stay without an owner; fields are stored
without one and stay. March orders of dropped groups go and the rest are renumbered; AI settings of the location go too.
This differs from a Remake script, which lays no road of a disabled location.

## Layer file

All integers little-endian (`BinaryWriter`): `header(magic "KRML", formatVersion)`, `u32 width`, `u32 height` (tiles),
`u16 layerCount`, then per layer: `string name`, `u32 rawSize`, `bytes` (length-prefixed zlib stream). Layers are
written in the table's order. A 64x64 map stores `height` as `rawSize` 4225.

| Layer | Grid, bytes per cell | Content | Required |
|---|---|---|---|
| `height`, `kind` | vertex, 1 | as in `Terrain` | yes |
| `ground` | vertex, 1 | ground kind under a mountain or deposit | yes |
| `target` | vertex, 1 | ground height under a mountain | yes |
| `object`, `overlay`, `deposit`, `tileBase`, `mineSite` | tile, 1 | as in `Terrain` | yes |
| `look` | tile, 16 | `TileLook`: `u16` base, rotation, blending, 3 x (kind, mask, rotation, corners) | no, only with `lookKinds` |
| `lookKinds` | vertex, 1 | `SavedTerrainLook::kindSnapshot` | with `look` |
| `roadOwner` | tile, 1 | player who owns the tile's road, 255 for none; only the colour depends on it | no: absent, every road is neutral |
| `tileStyle` | tile, 1 | the author's choice for the picture: bits 0-2 rotation (0 by place, 1..4 quarter turns 0..3), bit 3 the kind's base picture instead of a variant; only drawing reads it | no: absent or 0, no choice |

A save carries the tile styles with the look in its session (save container version 11); they are not world state.

`lookKinds` keeps the snapshot the look was made for, so a tile whose corners were repainted draws from its kinds
instead of its stale saved tile. Painted maps omit both layers. A `look` entry with base 0xFFFF is legal and means "no
saved look" ([editor.md](editor.md)). Locks are not stored: a map starts with none.

**Unknown content** is an error in both files: an unknown layer, top-level section or key, so a typo in a hand edit is
reported. Keeping unknown optional parts waits for the generator, the first thing that would write any
([editor-generator.md](editor-generator.md)). The stored playable layers are always baked; the game never runs a
generator.

**Size.** The format accepts 1..1024 tiles a side (`Terrain::kMaxEdge`). The editor offers up to 256 until larger maps
are measured (passability relabel 24 ms at 1024, [terrain-state.md](terrain-state.md)). Raw layers at 256x256 are about
0.6 MB without the look and 1.6 MB with it; compressed size and load time are unmeasured.

**Untrusted input.** Maps come from other people.

- Files: JSON at most 16 MB, layer file at most 64 MB, checked before reading; at most 64 layers. A duplicate layer
  name, a duplicate JSON key, JSON nested deeper than 16 and bytes after the last layer or after a layer's zlib stream
  are errors.
- Layers: each inflates with `maxOutput` equal to its size from the dimensions and must give exactly that size; every
  byte is validated as `Terrain::visitFields` does. The terrain is allocated only after size and layer lengths agree.
- Counts: at most 27 locations, 10 000 houses, 50 000 units with group members, one field per tile, 10 000 entries in
  each rule list, 1000 defence positions and 1000 attacks of a computer player.
- Values: houses, units and wares are named by string key. The owner of a house, unit or group is below the location
  count (nature for animals only), as are camera tiles and computer player settings; the players of alliances, locks,
  goals and clear-ups are only below 27. Everything is on the map; house plans overlap neither each other nor fields;
  one unit per tile. `perRow` is 1 to the member count; stock 0 to 65 535; stage, condition and fish count within the
  ranges of the import. Title and author are at most 200 and description at most 4000 bytes, UTF-8, without control
  characters other than line breaks.
- Tile style: rotation field at most 4, no bit above 3.
- Look: rotation below 4, layer kind valid, tile and mask numbers inside the tables. Kind `Custom` is legal only on a
  map with `look`, because nothing else can draw it.
- The map list reads only the JSON, never the layers.

**Writing.** Fixed key and layer order, LF. Both files go through temporary files and renames, in this order: the new
layers as `<name>.krlayers.new`, the `.krmap`, then the layers under their final name. `layersHash` (FNV-1a 64 of the
layer file, `core::StateHasher`) tells which layer file belongs to the `.krmap`: every reader asks `krMapLayerPath`, which
returns the `.new` file when the hash matches it and not the main one. So a save interrupted at any point leaves the
whole old or the whole new map, and the next save removes the leftover.
`.gitattributes` forces LF and marks `*.krlayers` binary.

## API

In module `content`: `readKrMap`, `validateMap`, `writeKrMap` and `KrMapRules` in
[kr_map.hpp](../../src/content/include/kr/content/kr_map.hpp), `MapDocument` and `MapMeta` in
[map_document.hpp](../../src/content/include/kr/content/map_document.hpp).

- `MapDocument` wraps `OriginalMap`, so `buildWorld` takes a map of ours unchanged.
- `MapMeta` holds only who may take a location (`MapLocationSetup`), not the menu's `MapLocations`: colours and
  alliances are already in `OriginalMap`.
- `KrMapReadResult` is named so to avoid `data::MapReadResult`.

## One path in the game

`loadMapFile` (`original_map.hpp:342`) dispatches on the extension and returns `OriginalMapResult` for both formats;
`populateWorld` and `buildWorld` do not change. Code that today reads `.dat`, `.txt` or the `.map` header needs a
format-neutral **map summary** (size, locations, fight mode, texts) that both formats fill: `MapCatalog::scan`,
`readLobbyHands` and `assembleMatch` (`match_assembly.cpp`), the preview (`renderMapPreview` takes `MapFile` and
commands, so it needs an input built from a `MapDocument`), and the pages `single_map_page.cpp`,
`lobby_setup_panel.cpp`, `map_editor_page.cpp`. `cmake/KrMaps.cmake` copies only `.dat .map .txt .libx`.

A folder is listed once; if it holds `<name>.krmap`, that wins. Remake maps play as they are. The editor opens them and
**saves a copy** in our format under a new folder name, never into the Remake map's folder. Copies of Remake maps are
game files and are never committed.

## Versioning and migration

One `formatVersion` for the pair, equal in the JSON and the layer header. Readers accept every version from 1 to the
current one and upgrade in memory; writers write the current one; a newer version is `UnsupportedVersion`. The version
rises when a known section or layer changes meaning or layout, or a required one is added; a new optional one does not
raise it. `ground` and `target` are required layers of version 1: the game has not saved a map for a player yet, so no
file without them exists. Until the editor can write maps for players, version 1 may change without migration. Unlike
saves, maps are authored content, so migration starts from the first released version.

## Map hash and network check

`mapContentHash` hashes, for our format, `<name>.krmap` then its layer file (`krMapLayerPath`), each as byte count and
bytes, both required; the Remake scheme is unchanged. The lobby key stays the folder name and `StartSnapshot::mapHash` needs no
change: a guest with other content gets `MapMismatch`. The guest reads the look from its own copy, so the look is in
the hashed file. Editing a text changes the hash, as a `.txt` edit does today. `LobbySession::cachedMapHash` caches by
name and must be dropped on a catalogue rescan. Maps are still copied between machines by hand (deviation #87).

## Sim layers

**Stored per vertex:** `ground` and `target` in `Terrain`, added to `visitFields` (so save, load, hash and schema), with
`TerrainState` setters. `ground` is also in `TerrainView`, for the renderer's look of the last stone piece. Rejected: per tile (kinds are per vertex); a sparse list (saves
little, more code).

**What they mean in a map** ([ADR-0058](../decisions/0058-ground-under-every-mountain.md)). `height` and `kind` are the visible surface. `ground` and `target` are the ground
under it at every mountain, whether stone, coal, iron, gold or barren rock, so the height of the mountain itself is
`height - target`. Where there is no mountain, `ground = kind` and `target = height`, so that equal maps give equal
files. The generator makes the ground and the mountain apart and writes their sum as `height`.

**What reads them in a match.** Mining, at vertices that touch a stone or coal tile, and the renderer, which reads
`ground` under the last stone piece. No other write maintains them, so F5 changes nothing in `setHeight`, `setKind`, roads or houses.

**Vertex kinds of Remake maps.** About half of the installed Remake-format maps store kinds in an older numbering
without `SnowOnGrass`, so every kind from it on is one too low (an iron mountain reads as `GoldMount`), and resaved maps
mix both. With `tiles.json` at hand `loadOriginalMap` repairs this per vertex: a kind from `SnowOnGrass` on is raised by
one when a tile picture around the vertex (base or layer corner) shows the next kind and none shows the stored one. A
vertex no picture speaks for follows the majority of its decided neighbours of the same stored kind, ring by ring; a tie
or no such neighbour keeps the stored kind. `Custom` and KaM-format files are left as read. Copies saved as `.krmap`
before the repair keep their kinds.

**Import of Remake maps (once, in `loadOriginalMap`).** One scratch run gives both arrays: mine all stone of a scratch
`TerrainState` by the quarrying rule of the original (flatten after every unit, ground from the tile south), rows from south to north, columns from west to east, each tile until spent.
Then every vertex that touched a stone tile gets `ground` = scratch kind and `target` = scratch height; a vertex that
touched coal and no stone gets `ground` = `Dirt`; elsewhere `ground = kind` and `target = height`. Iron and gold never
change heights, and a Remake map does not say what lies under them or under barren rock. The order matters, because up to four stone tiles share a vertex and the last one mined decides. The rule
belongs to the derivation (`ground_derive.cpp`); mining in a match follows "Mining shape". Every load of a Remake map pays for the run: about 5 ms on the installed map with
the most stone (release build).

**Mining shape** ([ADR-0059](../decisions/0059-mining-reveals-the-ground.md)). Each stone hit moves the four corners of the dug tile by
`h += round((target - h) / R)`, `R` being the stone units left on the up to four tiles around that vertex before the
hit (integers, half away from zero). It ends exactly on the target in any order and replaces the flatten and its spread
to neighbouring tiles. **The player sees** a mountain sink with a somewhat different intermediate and final shape than
in Remake, also on Remake maps ([deviation #114](deviations.md#d114)). A move that would leave a walkable tile
around the dug one too steep to walk is not made, except at `R = 1`, where the corner goes to its target. Rejected: keeping today's flatten (its end shape depends on hit order and
cannot be stored); setting the target only at the last unit (a full cliff that drops at once); flatten then snap (two
rules and a jump).

**Ground under mined coal** ([deviation #115](deviations.md#d115)). Removing coal writes `ground[v]`; a corner still
shared by stone stays `Stone`. Imported maps store `Dirt`, so they look as before, except where coal touches stone:
there the corner has the stone's ground, or shows `Stone` while stone remains. The editor stores the kind the player
painted over.

**Removing stone.** A corner stays `Stone` while another stone tile shares it, else becomes `ground[v]`.

**Save, hash, memory.** `kWorldSaveVersion` 94 -> 95 with a `kSaveVersions` row; `kSaveContainerVersion` stays.
Older saves and snapshots become incompatible and state hashes change for every match; network compatibility needs
nothing more, because the rules fingerprint includes the version. The golden hashes in
`tests/content/{mission,terrain_edit,terrain_work}_golden_hashes.hpp` are recorded again, and only after the golden
tests give the old values with the two arrays left out of the hash (a local, uncommitted change), so that no other
change hides in the new values. Terrain arrays at 256x256 grow by
132,098 B (525,314 B today, +25%), at 1024x1024 by 2,101,250 B; hashing cost is unmeasured.

## Mine sites

Painting a kind clears the mine-site bits (`Terrain::setVertexKind`) and only the importer computes them.
**Chosen: one shared function for the corner half of the importer's rule** (`isGoodForMine`,
ore on both top corners, roadable kinds on both bottom ones), `mineSiteFromCorners` in
[mine_sites.hpp](../../src/content/include/kr/content/mine_sites.hpp). It is the only corner rule: the importer uses it
for its corner half, and the editor's `Stroke` and the generator call it after every kind write, for the four tiles
around the vertex. The result is stored in `mineSite`; `sim` reads that byte and derives nothing.

The tile half of the rule (a minable unrotated base tile) needs the look and stays in the importer, so stored bits of
imported maps are kept until a corner is repainted. Rejected: deriving at load (loses the tile half); deriving in `sim`
on every kind change (`sim` keeps no tile id, so it cannot reproduce the tile half, and every match with stone or coal
mining would get another state hash and other mine places, which the editor does not need). A site alone gives no ore:
the editor also places the deposit. Whether painted mountain edges give enough placeable sites is unmeasured.

**Mining beside a mountain foot keeps the mine places there,** as in the original
([ADR-0059](../decisions/0059-mining-reveals-the-ground.md)). A change of a corner kind clears the mine sites around
the vertex, so a spent coal or stone tile puts back those of the 8 tiles around it.

## Map texts

One plain text per field: `title`, `description`, `author`. English and Polish variants are an idea for later; `texts`
is an object, so they can be added. Rejected: a text per every game language (an author will not fill it).

## Tests to write

Round trip, malformed input, refused documents and the installed maps are covered by
`tests/content/kr_map_test.cpp`, mine sites by `tests/content/mission_houses_test.cpp`, the conversion of every
installed Remake map (same state hash as the map loaded directly without its scripted events) by
`tests/mapdoc/remake_copy_test.cpp`. Still to write:

- Migration: a checked-in version 1 map loads in every later version.
- Disabled locations: two locations disabled, march orders of the remaining groups still name their group.
- Import derivation: `ground` and `target` equal what full mining in today's order leaves, on a fixture where two stone
  tiles with different ground below share a vertex.
- Save version 95: the old golden hashes hold with the new arrays left out; save and load in the middle of mining.
- Mining scenario (F6): any hit order ends on `target` and `ground`; same seed, same hash; a mine place beside mined
  coal stays.
- Map hash: a changed byte in either file changes it.

## Slices

Sizes are estimates, in lines (read/write); the order among all editor slices is in [editor.md](editor.md#slices).

| # | Slice and goal | Module | Files | R/W | Depends |
|---|---|---|---|---|---|
| F3a | Load ours, single player only: `loadMapFile` dispatch, the `.dat` and `.txt` reads of `assembleMatch`, `MapCatalog::scan` listing our maps with size, locations and texts; an empty preview in the menu pages, not an error | content, menu | `original_map.cpp`, `kr_map*`, `map_catalog.*`, `match_assembly.cpp`, the three pages | 700/300 | none |
| F3b | Play ours in a lobby: `mapContentHash`, lobby hands, disabled locations, the lobby's hash cache; check with the dedicated server, which scans and hashes the same catalogue | content, game, server | `match_assembly.cpp`, `lobby_session.cpp`, tests | 500/200 | F3a |
| F4 | Preview and menu pages for both formats; copy rule | content, menu | `map_preview.*`, the three pages, `cmake/KrMaps.cmake` | 900/350 | F3a |
| F5 | `ground` and `target` in sim, import derivation, layers, save version 95, golden hashes | sim, content | `terrain.*`, `terrain_state.*`, `original_map.cpp`, `kr_map.cpp`, `world_save.hpp`, the three golden hash files | 700/400 | F3a |
| F6 | Mining rule, coal ground, mine places kept beside mined coal, render reads `ground` | sim, render | `stone_dig.*`, `ore_dig.cpp`, `terrain_appearance.cpp`, scenarios, `deviations.md` | 500/250 | F5 |
| F8 | Save a Remake map as a copy, with the conversion test | content, mapdoc | `kr_map*`, `map_file.cpp`, test | 300/200 | F5 |

### Notes for F3a

- **Listing.** There is no summary reader: `readKrMap` reads both files, and the list must read only the JSON.
  `MapCatalog::scan` also takes no game data today, while `KrMapRules` needs it.
- **`MapEntry` from our map.** `sizeX` and `sizeY` are vertices, one more than `size`. `locations` is built from
  `MapMeta::locations`, `defaultHuman`, the location colours (kind `Rgb`) and `alliances`. There is no version text.
- **One description, two menu texts.** `description` is `bigDesc`. `smallDesc`, the grey line under the title, is its
  first line: `mapSubText` cuts only at `|`, and our texts break lines with `\n`.
- **Loaded document.** `defaultGoals` is `None`: `assembleMatch` sets it from `meta` by the rules it applies to the
  `.txt`. `fightMode` holds the stored flag, which the `SET_TACTIC` test of `assembleMatch` must not overwrite.
  `events` is empty, `playerColors` is complete and `alliances` holds only the listed pairs.
- **`KrMapRules`** needs the full ware table (`sim::kWareCount` entries) and `ImportData::tileDefinitions`; the
  installed-maps case in `tests/content/kr_map_test.cpp` shows how to fill it from loaded game data.

### Menu preview

- Fields and roads without an owner of a map of ours appear as plain terrain; otherwise the preview equals that of the
  same map in the Remake format.
- The list shows the folder name; `meta.title` is shown nowhere.

### Notes for F6

- `sim::deriveGround` (`src/sim/src/ground_derive.cpp`) has its own dig and flatten, apart from the match's
  `digStone`: a change to it changes every imported map's `target`.
- C++ tests that build a terrain by hand keep flat Grass ground until they call `resetGround()`.
