# Own map format and terrain layers

Design note, 2026-12-22. Reviewed; decided in [ADR-0055](../decisions/0055-own-map-format.md). Sources: [format research](../recon/editor-recon/map-format.md),
[brush research](../recon/editor-recon/brushes-undo.md), [editor-generator.md](editor-generator.md),
[saves.md](../architecture/saves.md). The editor document, brushes, undo and UI are in [editor.md](editor.md).
Signatures marked "new" are proposals; everything cited as existing was read in the code unless marked unverified.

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
             "blockColors": false, "blockFullMapPreview": false, "fight": false },
  "locations": [ { "human": true, "classicAi": false, "advancedAi": true, "color": "#d02020",
                   "camera": [10, 12] } ],
  "defaultHuman": 0,
  "alliances": [],
  "houses": [ { "type": "storehouse", "owner": 0, "tile": [10, 12], "stock": { "trunk": 50 } } ],
  "units": [ { "type": "serf", "owner": 0, "tile": [11, 14], "dir": "S" },
             { "group": "militia", "owner": 0, "dir": "S", "perRow": 3, "members": [[14, 14], [15, 14]],
               "walkTo": [20, 20] } ],
  "fields": [ { "tile": [8, 9], "kind": "corn", "stage": 0 } ]
}
```

The keys above are illustrative: the exact string keys are those of `houses.json`, `units.json` and `wares.json`.
`JsonWriter` pretty-prints for small settings files, so F2 adds a compact option that keeps an array and its members on
one line; without it 2000 fields take about 20 000 lines. Rejected: fields as strings per row (a second encoding).

| JSON section | Fills | Notes |
|---|---|---|
| `texts`, `flags` | `MapTextInfo`, `DefaultGoals` inputs | replaces `.txt`/`.libx` |
| `locations`, `defaultHuman`, location `camera` | `MapLocations`, `playerColors`, `centerScreens` | array index = location |
| `houses` | `houses` | array order is placement order; stock, input, output, recruits, repair |
| `units` | `units`, `groups`, `groupOrders` | one ordered array; the index is `command`, so creation order survives; `walkTo` is the march order |
| `alliances`, `houseLocks`, `unlockRules`, `goals`, `clearUps` | same names in `OriginalMap` | later entries win where the struct says so |
| `fields` | `fields` | |
| `ai` | `aiSetups` | per location, the classic AI settings |

Events are not in version 1: campaign maps stay Remake maps with their `events` files, and saving a copy of a map that
has events warns that they are not carried. Unlock-file rules are carried in `unlockRules`.

**Disabled locations.** In a lobby start the loader drops the houses, units, groups, alliances and goals of a disabled
location, as `MissionTerrainRules::enabledHands` does for scripts. Roads and fields are not owned in the stored data, so
they stay. March orders of dropped groups go and the rest are renumbered; AI settings of the location go too. This
differs from a Remake script only for a saved copy of a Remake map (rejected: an owner layer).

## Layer file

All integers little-endian (`BinaryWriter`): `header(magic "KRML", formatVersion)`, `u32 width`, `u32 height` (tiles),
`u16 layerCount`, then per layer: `string name`, `u32 rawSize`, `bytes` (length-prefixed zlib stream). Layers are written in the table's order. A 64x64 map stores `height` as `rawSize` 4225.

| Layer | Grid, bytes per cell | Content | Required |
|---|---|---|---|
| `height`, `kind` | vertex, 1 | as in `Terrain` | yes |
| `ground` | vertex, 1 | ground kind under a mountain or deposit | added by F5 |
| `target` | vertex, 1 | ground height under a mountain | added by F5 |
| `object`, `overlay`, `deposit`, `tileBase`, `mineSite` | tile, 1 | as in `Terrain` | yes |
| `look` | tile, 16 | `TileLook`: `u16` base, rotation, blending, 3 x (kind, mask, rotation, corners) | no |
| `lookKinds` | vertex, 1 | `SavedTerrainLook::kindSnapshot` | with `look` |

`lookKinds` keeps the snapshot the look was made for, so a tile whose corners were repainted draws from its kinds
instead of its stale saved tile. Painted maps omit both layers. A `look` entry with base `data::kNoSavedLook` (0xFFFF)
is legal and means "no saved look" ([editor.md](editor.md)). Locks are not stored: a map starts with none. A version 1
file without `ground` and `target` (saved before F5) gets the import derivation of [Sim layers](#sim-layers).

**Unknown content** is an error in both files: an unknown layer, top-level section or key, so a typo in a hand edit is
reported. Keeping unknown optional parts waits for the generator, the first thing that would write any
([editor-generator.md](editor-generator.md)). The stored playable layers are always baked; the game never runs a
generator.

**Size.** The format accepts 1..1024 tiles a side (`Terrain::kMaxEdge`). The editor offers up to 256 until larger maps
are measured (passability relabel 24 ms at 1024, [terrain-state.md](terrain-state.md)). Raw layers at 256x256 are about
0.6 MB without the look and 1.6 MB with it; compressed size and load time are unmeasured.

**Untrusted input.** Maps come from other people.

- Files: JSON at most 16 MB, layer file at most 64 MB, checked before reading; at most 64 layers. A duplicate layer
  name, a duplicate JSON key and bytes after the last layer are errors.
- Layers: each inflates with `maxOutput` equal to its size from the dimensions and must give exactly that size; every
  byte is validated as `Terrain::visitFields` does. The terrain is allocated only after size and layer lengths agree.
- Counts: at most 27 locations, 10 000 houses, 50 000 units with group members, one field per tile.
- Values: houses, units and wares are named by string key; `owner` is below the location count, or nature for animals
  only; every tile, camera and `walkTo` is on the map; `perRow` is 1 to the member count; stock 0 to 65 535; stage,
  condition and fish count within the ranges of the import; title at most 200 and description at most 4000 bytes,
  UTF-8, without control characters other than line breaks.
- Look: rotation below 4, layer kind valid, tile and mask numbers inside the tables. Kind `Custom` is legal only on a
  map with `look`, because nothing else can draw it.
- The map list reads only the JSON, never the layers.

**Writing.** Fixed key and layer order, LF. Both files go through temporary files and renames, layers first;
`layersHash` (FNV-1a 64 of the layer file, `core::StateHasher`) exposes a mismatched pair after a crash.
`.gitattributes` already forces LF; add `*.krlayers binary`.

## API (new, module `content`)

```cpp
namespace kr::content {

    struct KrMapRules {
        const data::HouseTypeTable& houses;
        const data::UnitTypeTable& units;
        const data::WareTable& wares;
    };

    struct MapDocument {                    // declared in its own header, map_document.hpp
        OriginalMap map;                    // the struct buildWorld already takes
        MapMeta meta;                       // texts, flags, MapLocations
    };

    enum class MapError : std::uint8_t {
        Unreadable, BadJson, BadMagic, UnsupportedVersion, UnknownLayer, BadSize, MissingLayer,
        LayerCorrupt, LayerMismatch, BadValue, UnknownKey, OutOfMap, Overlap,
    };
    struct MapIssue { MapError error; std::string where; std::string message; };

    struct KrMapReadResult {
        std::optional<MapDocument> document;
        std::vector<MapIssue> issues;       // non-empty exactly when document is empty
        [[nodiscard]] bool ok() const noexcept { return document.has_value(); }
    };

    [[nodiscard]] KrMapReadResult readKrMap(const std::filesystem::path& krmapPath, const KrMapRules& rules);
    // Empty when the document can be written and loaded: sizes, values, keys, footprints on the map and
    // not overlapping, group orders naming a group.
    [[nodiscard]] std::vector<MapIssue> validateMap(const MapDocument& document, const KrMapRules& rules);
    // Validates first and writes nothing when that fails.
    [[nodiscard]] std::vector<MapIssue> writeKrMap(const std::filesystem::path& folder, std::string_view name,
                                                   const MapDocument& document, const KrMapRules& rules);
}
```

`MapMeta` is new. The struct name `KrMapReadResult` avoids `data::MapReadResult`.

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
raise it. `ground` and `target` are the exception: F5 adds them to version 1 and derives them where absent. Until the editor can write maps for players, version 1 may change without migration. Unlike saves, maps are
authored content, so migration starts from the first released version.

## Map hash and network check

`mapContentHash` hashes, for our format, `<name>.krmap` then `<name>.krlayers`, each as byte count and bytes, both
required; the Remake scheme is unchanged. The lobby key stays the folder name and `StartSnapshot::mapHash` needs no
change: a guest with other content gets `MapMismatch`. The guest reads the look from its own copy, so the look is in
the hashed file. Editing a text changes the hash, as a `.txt` edit does today. `LobbySession::cachedMapHash` caches by
name and must be dropped on a catalogue rescan. Maps are still copied between machines by hand (deviation #87).

## Sim layers

**Stored per vertex:** `ground` and `target` in `Terrain`, added to `visitFields` (so save, load, hash and schema), with
`TerrainState` setters. F6 also adds `ground` to `TerrainView`, together with its reader: the renderer guesses it for
the last stone piece (`terrain_appearance.cpp:482-487`). Rejected: per tile (kinds are per vertex); a sparse list (saves
little, more code).

**What they mean in a map** ([ADR-0058](../decisions/0058-ground-under-every-mountain.md)). `height` and `kind` are the visible surface. `ground` and `target` are the ground
under it at every mountain, whether stone, coal, iron, gold or barren rock, so the height of the mountain itself is
`height - target`. Where there is no mountain, `ground = kind` and `target = height`, so that equal maps give equal
files. The generator makes the ground and the mountain apart and writes their sum as `height`.

**What reads them in a match.** Only mining, at vertices that touch a stone or coal tile. No other write maintains
them, so F5 changes nothing in `setHeight`, `setKind`, roads or houses.

**Import of Remake maps (once, in `loadOriginalMap`).** One scratch run gives both arrays: mine all stone of a scratch
`TerrainState` with today's `digStone`, rows from south to north, columns from west to east, each tile until spent.
Then every vertex that touched a stone tile gets `ground` = scratch kind and `target` = scratch height; a vertex that
touched coal and no stone gets `ground` = `Dirt`; elsewhere `ground = kind` and `target = height`. Iron and gold never
change heights, and a Remake map does not say what lies under them or under barren rock. The order matters, because up to four stone tiles share a vertex and the last one mined decides. F6
keeps this rule for the derivation when it changes mining. Every load of a Remake map pays for the run, so F5 measures
the load time on the installed map with the most stone.

**Mining shape (proposed, waits for the owner).** Each stone hit moves the four corners of the dug tile by
`h += round((target - h) / R)`, `R` being the stone units left on the up to four tiles around that vertex before the
hit (integers, half away from zero). It ends exactly on the target in any order and replaces the flatten and its spread
to neighbouring tiles. **The player sees** a mountain sink with a somewhat different intermediate and final shape than
in Remake, also on Remake maps; it needs an entry in [deviations.md](deviations.md). An intermediate step may break the
walk limit on the mason's tile; measure on the installed maps and, if it does, hold back a move that would make a
walkable tile unwalkable (never at `R = 1`). Rejected: keeping today's flatten (its end shape depends on hit order and
cannot be stored); setting the target only at the last unit (a full cliff that drops at once); flatten then snap (two
rules and a jump).

**Ground under mined coal (proposed, waits for the owner).** Removing coal writes `ground[v]` instead of always `Dirt`;
a corner still shared by stone stays `Stone`. Imported maps store `Dirt`, so they look as before; the editor stores the
kind the player painted over.

**Removing stone.** A corner stays `Stone` while another stone tile shares it, else becomes `ground[v]`, replacing the
guess from the stand tile (`stone_dig.cpp:57-88`).

If the owner keeps today's flattening for good, `target` stays unread and a later save version removes it.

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
`mission_terrain.cpp:890-912`: ore on both top corners, roadable kinds on both bottom ones). It is the only corner
rule: the importer uses it for its corner half, and the editor's `Stroke` and the generator call it after every kind
write, for the four tiles around the vertex. The result is stored in `mineSite`; `sim` reads that byte and derives
nothing.

```cpp
// kr::content, new. Corners in the order top left, top right, then the two bottom ones; returns kMineSite* bits.
[[nodiscard]] std::uint8_t mineSiteFromCorners(std::array<sim::TerrainKind, 4> corners,
                                               const data::TerrainKindTable& kinds,
                                               std::span<const data::TileDefinition> tiles);
```

The tile half of the rule (a minable unrotated base tile) needs the look and stays in the importer, so stored bits of
imported maps are kept until a corner is repainted. Rejected: deriving at load (loses the tile half); deriving in `sim`
on every kind change (`sim` keeps no tile id, so it cannot reproduce the tile half, and every match with stone or coal
mining would get another state hash and other mine places, which the editor does not need). A site alone gives no ore:
the editor also places the deposit. Whether painted mountain edges give enough placeable sites is unmeasured.

**Mining coal beside a mountain foot** removes a mine place there today: a spent coal tile writes `Dirt` to its corners,
and each write clears the mine sites and tile bases around the vertex. The original keeps the place. Recommended to the
owner: fix it together with F6.

## Map texts

One plain text per field: `title`, `description`, `author`. English and Polish variants are an idea for later; `texts`
is an object, so they can be added. Rejected: a text per every game language (an author will not fill it).

## Tests to write

- Round trip: write a document with every section and layer, read it, compare all of `OriginalMap`; writing it again
  gives the same bytes.
- Malformed input: table-driven, one broken file per rule of "Untrusted input", and a valid file cut at every 64th byte;
  an error each time, no crash.
- Migration: a checked-in version 1 map loads in every later version, one without `ground` and `target` included.
- Conversion (critical): a Remake map saved as a copy and loaded gives the same world state hash as loading it directly,
  with all locations enabled.
- Disabled locations: two locations disabled, march orders of the remaining groups still name their group.
- Import derivation: `ground` and `target` equal what full mining in today's order leaves, on a fixture where two stone
  tiles with different ground below share a vertex.
- Save version 95: the old golden hashes hold with the new arrays left out; save and load in the middle of mining.
- Mining scenario (F6): any hit order ends on `target` and `ground`; same seed, same hash.
- Mine sites: the shared function against the corner rule for all kinds, and against the importer's bits on installed
  maps for tiles without a minable picture.
- Map hash: a changed byte in either file changes it.

## Slices

Sizes are estimates, in lines (read/write); the order among all editor slices is in [editor.md](editor.md#slices).
Until F4 a map in our format shows no preview picture in the menu, because the pages read `.map` and `.dat` themselves.

| # | Slice and goal | Module | Files | R/W | Depends |
|---|---|---|---|---|---|
| F1 | Round-trip a terrain-only map: size, `height kind object overlay deposit tileBase mineSite look lookKinds`, errors; `MapDocument` in its own header | content | new `map_document.hpp`, `kr_map.hpp`, `kr_map.cpp`, `tests/content/kr_map_test.cpp`, `.gitattributes` | 500/600 | ADR-0055 |
| F2 | Entities, rules, locations and texts in JSON; `validateMap`; compact arrays in `JsonWriter` | content, data | `kr_map*`, `json.*`, the test | 500/600 | F1 |
| F3a | Load ours, single player only: `loadMapFile` dispatch, the `.dat` and `.txt` reads of `assembleMatch`, `MapCatalog::scan` listing our maps with size, locations and texts; an empty preview in the menu pages, not an error | content, menu | `original_map.cpp`, `map_catalog.*`, `match_assembly.cpp`, the three pages | 700/300 | F2 |
| F3b | Play ours in a lobby: `mapContentHash`, lobby hands, disabled locations, the lobby's hash cache; check with the dedicated server, which scans and hashes the same catalogue | content, game, server | `match_assembly.cpp`, `lobby_session.cpp`, tests | 500/200 | F3a |
| F4 | Preview and menu pages for both formats; copy rule | content, menu | `map_preview.*`, the three pages, `cmake/KrMaps.cmake` | 900/350 | F3a |
| F5 | `ground` and `target` in sim, import derivation, layers, save version 95, golden hashes | sim, content | `terrain.*`, `terrain_state.*`, `original_map.cpp`, `kr_map.cpp`, `world_save.hpp`, the three golden hash files | 700/400 | F1, F3a |
| F6 | Mining rule, coal ground, render reads `ground` (after the owner decides) | sim, render | `stone_dig.*`, `ore_dig.cpp`, `terrain_appearance.cpp`, scenarios, `deviations.md` | 500/250 | F5 |
| F7 | Shared mine-site function; no new `.cpp` | content | `mission_terrain.cpp`, new header, `tests/content/mission_houses_test.cpp` | 250/100 | none |
| F8 | Save a Remake map as a copy, with the conversion test | content | `kr_map*`, test | 300/200 | F2, F5 |
