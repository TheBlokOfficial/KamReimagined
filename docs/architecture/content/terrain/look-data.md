# Terrain look data

Part of the [content architecture](../README.md). Code: `src/data/` `terrain_kinds`, `terrain_transitions`, `tile_look`,
`tile_look_conversion`, `kam_tiles`, `tile_overlays`, `saved_terrain_look`; consumer `src/render/src/terrain_appearance.cpp`.
Decided by [ADR-0006](../../../decisions/0006-terrain-appearance.md) and [ADR-0004](../../../decisions/0004-terrain.md)
(Polish). Data files: `assets_src/terrain/terrain_kinds.json`, `terrain_transitions.json`, `overlays.json`; tile
definitions from the packs. Numbers stay in those files.

The look of a tile is presentation: `sim` never reads it. It is in this tree because the map import produces it and a
generator or editor will need the same tables.

## Data files and readers

| Data | Reader | Read by | Holds |
|---|---|---|---|
| `terrain_kinds.json` | `readTerrainKinds` -> `TerrainKindTable` | `world_assembly` (`SimData::terrainKinds`), render | per kind: Remake name, base tile id, layer `order`, flags `factorable`, `walkable`, `water`, `sand`, `soil`, `impassableCorner`, `roadable`, `noRoadCorner` |
| `terrain_transitions.json` | `readTerrainTransitions` -> `TerrainTransitions` | `world_assembly` (`ImportData`), render | `combo` tiles per kind pair, `randomTiling`, `specialTiles`, mask kinds and types, `masks` image ids, `computedLayers` |
| tile definitions | `parseKamTiles` -> `TileDefinition` | `world_assembly`, `original_map` | Remake's `tiles.json`: per tile walkable, roadable, deposits, water, corner kinds, animation layers |
| `overlays.json` | `readTileOverlayRules` -> `TileOverlayRules` | `game` start-up, render | tile and rotation of the four dig stages and of the 16 road neighbour masks |

Rules shared by the readers: kinds are referred to by Remake's name (`tkGrass`) and resolved through the kind table, an
unknown name is an error; tile ids are 0-based (`Tileset.rxx` sprite index - 1); every table must be complete (kind numbers
0..N without gaps, road masks 0..15 in order, mask kinds and types each number once); an error carries file, line and
column. `terrain_transitions.json` rejects unknown keys; the tile definitions ignore keys they do not know, because the file
belongs to Remake. The tile definitions are not an `assets_src` file: `asset_import` packs Remake's
`data/defines/tiles.json`, and `world_assembly` reads the `tiles` entry of the `defines` pack and rejects a tile that names
a kind past `terrain_kinds.json`.

## From a `.map` to `TileLook`

`TileLook` (`tile_look.hpp`) is the neutral type: a base tile id, rotation, `blendingLvl` (0..15, 0 = corner alpha off) and
up to three layers. A layer is a kind, one of 20 mask images (5 mask kinds x 4 images, in mask-kind order, each kind's
images by ascending tile id), a rotation and a 4-bit corner set (NW, NE, SE, SW); kind 0 (Custom) means no layer.

`tileLooksFromMap` (`tile_look_conversion.cpp`) turns each tile record of a parsed map into a `TileLook`: genInfo
(`terKind << 10 | subType << 8 | maskKind << 4 | maskType`) selects a `masks` entry, the sub type (Main or Extra) one of its
two tile ids, and the id its image number.

- Tile (x, y) comes from vertex record (x, y); the last vertex row and column have no tile.
- Layers keep file order up to the first Custom one (Remake stops drawing there), but every layer is still checked, so a
  broken file is not half accepted.
- Errors (`TileLookError`): invalid mask table, invalid map size, unknown terrain kind, no mask kind, unknown mask, invalid
  sub type, no extra mask. The message names the tile and layer.

`loadOriginalMap` ([../import/map-file.md](../import/map-file.md)) calls it, stores the result with a snapshot of the
vertex kinds in `SavedTerrainLook` (`looks` W x H, `kindSnapshot` (W+1) x (H+1)) and passes both on: `OriginalMap::look` ->
`MatchSetup::look` -> `game` -> `render`. The saved look is also written into save files
([../save-file.md](../save-file.md)).

## Which look is drawn

`render::tileLook` picks, per tile, in order:

1. A tile with a deposit takes its look from the deposit (the saved one while it shows the same deposit state, else a
   variant picked by a hash of position, map seed and deposit). A field's ground (`FieldGround`) replaces the tile's look,
   and road and dig overlays are drawn over the tile; both are render inputs outside the three steps below.
2. The **saved look**, while the tile's four corner kinds still equal `kindSnapshot`. The comparison replaces an
   invalidation event, so a later change to a corner is never missed. A height change does not touch the look.
3. A **computed look** from the four corner kinds (`TerrainStyle::lookFromCorners`): a `combo` tile for one corner, half or
   three corners; a solid tile with a `randomTiling` variant for one kind, the variant and rotation picked by
   `tileVariantHash(x, y, mapSeed)`; otherwise the lowest-order kind's base tile plus a mask layer per other kind laid out
   like Remake's `GetMaskType`, with the mask kind and `blendingLvl` of `computedLayers` (these are brush settings in
   Remake's editor; the file fixes them for generated and edited terrain).
4. A tile with a Custom corner (waterfalls, bridges) is never computed: it keeps its saved look, and has tile 0 without one.

A saved look whose arrays do not match the terrain size counts as none (`terrainLookFits`). Generated terrain has no saved
look, so every tile is computed.

## Deviations from Remake

- #1: no pre-generated transition sprites; base tile and mask are composed in the shader (same pixels).
- #5: diagonal corner layouts are drawn with a mask, not flattened to "three corners".
- #8: light and corner alpha are quantised per tile texel, independent of zoom.
- Computed tiles take the variant from a fixed hash of (x, y, map seed), not from Remake's editor random.
- The mask kind and blending of computed looks (default Soft2, 8) await the owner's visual review (ADR-0006, Open).

## Gaps

- `tileLooksFromMap` reads the genInfo layers only; the `ADDN` chunk's kinds are the import's concern
  ([map-file.md](../import/map-file.md)).
- Animated tiles and water light are render matters, described in ADR-0006 points 7 and 8, not by a document in this tree.
- The "transition graph" (a soft generator preference between kinds, ADR-0004 Consequences) is open: a separate decision.

## Tests

`tests/data/terrain_kinds_test.cpp` (parse, errors with position, passability flags pinned and compared with Remake's
`tiles.json`), `terrain_transitions_test.cpp` (sections, `computedLayers`, rejection of inconsistent data, equality with
Remake's tables), `kam_tiles_test.cpp`, `tile_overlays_test.cpp` (data; shipped table equals Remake's
`RoadsConnectivity`), `tile_look_conversion_test.cpp` (mask numbering, genInfo, Custom layer, errors naming tile and layer),
`tile_look_kam_remake_test.cpp` (every campaign map converts; skipped unless `KR_KAM_REMAKE_DIR` is set). Render side:
`tests/render/terrain_appearance_test.cpp` (the packed texel layout, computed looks) and `tests/render/tile_overlays_test.cpp`.
`SavedTerrainLook` itself, a plain struct, has no test.
