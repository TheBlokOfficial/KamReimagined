# Map file import

Part of the content architecture ([README](../README.md)). Code: `src/data/` `map_file.hpp/.cpp` (the `.map` reader),
`map_info_file.hpp/.cpp` (the `<name>.txt`), and in `kr::content` `original_map.cpp` (`loadMapFile`, `loadOriginalMap`,
`checkSize`, `buildTerrain`, `copyObjects`). Byte layout and Remake line references: [map-file research](../../../research/kam-remake/map-file.md).
There is no map format of our own: a map is the Remake's `.map` plus its sibling `.dat`, read at runtime from the game
installation. Mission commands are in [mission-script.md](mission-script.md), what the loader makes of them in
[mission-terrain.md](mission-terrain.md).

## What is read

| File | Reader | Holds |
|---|---|---|
| `<name>.map` | `readMap`, `parseMap` | per-vertex height, base tile, object, overlay, transition layers, vertex kinds |
| `<name>.dat` | `readMission` | the mission script, see mission-script.md |
| `<name>.txt` | `readMapInfo` | descriptions, author, flags; used by the map catalogue, not by the world |

`readMapSize` reads only the first 512 bytes and returns the vertex counts, format and revision with `tiles` empty. The
catalogue uses it to list maps without decoding them.

## Format rules

- One record per vertex, row by row, x fastest. Record (x, y) carries the height of vertex (x, y) and the tile whose
  top-left corner it is, so X x Y vertices give (X - 1) x (Y - 1) tiles; the last column and row hold a record with no
  tile. The sides are 1..`kMapMaxSize` (256) vertices.
- Two layouts. KaM (original game): first `i32` is X (non-zero), 23-byte records, a resource footer that is skipped.
  Remake: first `i32` is 0, then the revision as a UTF-16 string `r<number>`, `u32 mapDataSize`, X, Y, variable-length
  records, no footer. Revision 0 is the reader's marker for KaM, so a Remake file cannot claim it.
- Remake record fields depend on the revision: no overlay byte up to `kMapRevisionNoOverlay` (10968), no blending byte
  and legacy layer ids up to `kMapRevisionLegacyLayers` (10745). A legacy layer id (4998..5445) becomes the canonical
  `genInfo` (`legacyLayerIdToGenInfo`); the reader therefore returns one layer representation for every revision.
- Layer corners: two bits per corner in the file, 0 is the base tile, k is layer k - 1. `MapLayer::corners` gets bit c
  for each corner c (0 NW, 1 NE, 2 SE, 3 SW) the layer owns.
- Optional trailing `ADDN` `TILE` chunk: one signed byte per vertex, the vertex terrain kind (numbering of
  `sim::TerrainKind`). KaM files use the pre-r9371 numbering, translated by a table; a value outside the known range,
  including negative ones, is `Custom`. Bytes after the chunk, or after the tiles when there is none, are ignored.
- The result is a neutral copy: no tile-to-kind generation, no tree ages, no look lookup. Heights stay in Remake units
  (editor range 0..150, byte unbounded).

## Errors

No exceptions for format errors. `MapReadResult` holds the first error (`MapError`) with a message naming the record
(`record N (x, y)`), and `file` is cleared on failure. Errors: unreadable or over 64 MiB, truncated data (header, record,
footer, chunk), bad revision string, side outside 1..256, more than 3 layers, overlay above 5, a corner owned by a
missing layer, a legacy layer id out of range, a negative footer count, and `mapDataSize` different from the bytes the
records take (Remake format). Allocation failure still throws.

## What the loader makes of it

`loadOriginalMap(MapFile, transitions)` turns the file into a `sim::Terrain` plus the saved look:

- `checkSize` refuses maps with no tiles, more than `Terrain::kMaxEdge` tiles per side, a wrong record count, and a map
  without an `ADDN` chunk (error text "generating them is not implemented yet").
- Heights go through `scaleMapHeight` (`round(h * 17 / 10)`, clamped to 255), vertex kinds are copied (an invalid kind
  becomes `Custom`), tile (x, y) gets object and overlay of record (x, y). An object id above 255 has no definition and
  becomes "no object". Terrain model: [terrain/model.md](../terrain/model.md); looks from layers:
  [terrain/look-data.md](../terrain/look-data.md).
- `loadMapFile(path, transitions, rules, note)` reads the `.map`, then the sibling `.dat`. No `.dat`, missing mission
  rules, or an unreadable script is not an error: the plain terrain loads and `note` says why the mission was skipped.
  With a script it runs `applyMissionTerrain` (after the file's own heights are kept in Remake units for flattening),
  then the optional unlock and events files, see mission-script.md.

## `<name>.txt`

`parseMapInfo` reads a keyword line, then for most keywords one value line. Keywords are case-insensitive, unknown ones
are skipped, a UTF-8 BOM is dropped. Value keywords: `SmallDesc`, `BigDesc`, `SmallDescLIBX`, `BigDescLIBX`, `Author`,
`Version`; the value is the very next line, however empty. Flags: `PlayableAsSP`, `SetSpecial`, `SetCoop`,
`BlockColorSelection`. A description is a literal or a LIBX id and setting one clears the other, as in Remake. A missing
file gives `nullopt`. Use: [catalog/map-catalog.md](../catalog/map-catalog.md).

## Invariants

- A successful read consumed every tile record: Remake files exactly `mapDataSize` bytes, KaM files the footer after them.
- `tiles.size() == verticesX * verticesY`; `vertexKinds` is empty or the same length.
- Reading is a pure function of the bytes; same file, same `MapFile`.

## Deviations from Remake

- The revision accepts only decimal digits after the first character (Remake: `TryStrToInt`); the first character is
  skipped unchecked, as there.
- Stricter than Remake, which does not validate these: `mapDataSize` must match, overlay at most 5, at most 3 layers, corner
  owners must exist.
- A map without `ADDN` is refused; Remake derives vertex kinds from tiles (`GenerateAddnData`).
- Objects above 255 become none; heights are rescaled by 17/10 at load (ADR-0004).

## Gaps

- No own map format. A generated or edited map has nowhere to be stored except a Remake `.map` with an `ADDN` chunk;
  an own format (proposed, not built) is a separate decision.
- Tile-to-kind generation for maps without `ADDN` is not implemented.
- `MapTile::isCustom` is read and used nowhere.

## Tests

`tests/data/map_reader_test.cpp`: KaM format, no-ADDN trailing bytes, Remake revisions and thresholds, legacy layer ids,
truncation, invalid values, missing file. `tests/data/map_kam_remake_test.cpp`: every installed campaign map parses
(skipped without `KR_KAM_REMAKE_DIR`). `tests/content/original_map_test.cpp`: object copy, refusal without `ADDN` and of
oversized maps, `scaleMapHeight`, every campaign map converts or lacks `ADDN`. `tests/data/map_info_file_test.cpp`:
descriptions, LIBX, flags, empty file. `readMapSize` has no dedicated test.
