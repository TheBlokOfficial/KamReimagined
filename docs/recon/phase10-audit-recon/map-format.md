# Phase 10 risk audit, part 2: own map format and map document

Read-only review of `main` (2672b98a). Nothing was built or run; every finding comes from reading the code.

## Verdict

Approve with fixes. No blocker or major finding: the reader bounds sizes before allocating, checks every layer byte and
list, the save keeps a whole old or new map after an interruption, every field of the document that I compared is both
written and read, and strokes restore the first state of each tile and vertex they record. Findings: 0 blocker,
0 major, 4 minor, 5 nit.

## Minor

1. `src/mapdoc/src/resize.cpp:30-33` (used at 159, 278, 283): a resize drops things on the last vertex column or row.
   Camera starts, march targets and reveal centres may lie at `x == width` or `y == height` (`onVertex`,
   `src/content/src/kr_map_json.cpp:1074`), but `Bounds::holds` requires `< width`. Trigger: an imported map with a
   `walkTo`, camera or reveal on the right edge, then add rows at the top only. Effect: that order, camera or reveal is
   silently gone from the saved map (undo restores it). AI start and attack positions there are also pulled in by one
   (`onto`, 34-37, 177, 185). Fix: for these vertex-valued positions accept and clamp to `0..width` / `0..height`
   instead of `0..width-1`, and add a case to `tests/mapdoc/resize_test.cpp`.
2. `src/mapdoc/src/resize.cpp:222-243`, `src/game/src/editor/resize_view.cpp:141-149`: the "what the cut removes" list
   names only houses, units and starts. Shrinking a map also silently removes fields, reveals, march orders, computer
   defence positions and barracks flags, and moves computer start and attack positions onto the edge. Trigger: shrink a
   side that holds only reveals or AI defence positions; no warning is shown. Fix: count these in `ResizeLoss` and show
   them (the texts need the owner's approval), or state that the list is partial by decision.
3. `src/content/src/kr_map_json.cpp:1169-1183`: `validateMap` accepts house contents the match drops. `recruits` on a
   house that is not a barracks passes the reader and the writer; `World::placeRecruit` refuses it
   (`src/sim/src/barracks.cpp:127-131`) and the match only counts a failure
   (`src/content/src/original_map.cpp:796-800`). `stock`, `input` and `output` a type cannot hold are dropped too
   (`src/mapdoc/src/display_world.cpp:51`). Trigger: a generator or hand edit puts recruits in a storehouse; the map is
   "good", saves, and plays without them. Fix: in `checkStart` refuse `recruits != 0` unless the type is the barracks,
   and ware entries the type has no slot for (first confirm imported maps carry none, with the all-maps copy test).
4. `src/content/src/kr_map_json.cpp:1215-1224`: a unit standing inside a house plan is not an error. `unitTile` checks
   units only against each other; `m_houseTiles` is used only for fields. Trigger: a generated or hand-edited map with
   a serf on a storehouse tile; `writeKrMap` and `readKrMap` accept it. The editor shows it only as a `checkMap`
   warning (`src/mapdoc/src/validate.cpp:291-316`), which a generator need not call. What a match does with such a unit
   was not followed. Fix: report `Overlap` in `unitTile` when `m_houseTiles` marks the tile (run houses first, as now),
   after checking with the all-maps test that no installed map has one.

## Nit

- `src/content/src/kr_map.cpp:662` with `kr_map_json.cpp:748`: the reader and checker allow one field per tile up to
  1024x1024, but about a million field entries exceed the 16 MB JSON limit, so such a document cannot be saved
  ("file too large"; nothing is lost on disk). Fix: lower the field limit or raise the JSON limit before the generator
  makes maps above 256.
- `src/data/src/json.cpp:400-418`: `writeTextFileAtomic` does not flush to the device before the rename, so a power
  loss right after a save can leave an empty file. Fix: `FlushFileBuffers` through the platform layer, if wanted.
- `src/content/src/kr_map_json.cpp:1103`: `defaultHuman` may name a location no person may take. `checkMap` does not
  report it either (`validate.cpp:104-108`); only the editor's own player edits keep it right. Fix: require
  `human` for the default when any location has it.
- `src/content/src/kr_map_json.cpp:888-889`: computer `troops` accept `groupSize` and `unitsPerRow` 0, which the
  scenario parser refuses (minimum 1, `scenario_parse_world.cpp:195-196`). No crash path seen (the group command clamps
  rows to 1). Fix: read with minimum 1 if imports never give 0.
- `src/mapdoc/src/history.cpp:14-36`: the history byte count leaves out group members, AI lists and a `before` snapshot
  taken fresh after a resize, so the 256 MB limit is approximate. No fix needed at today's sizes.

## Missing critical tests (silent bugs could live there)

- Migration: no `.krmap` / `.krlayers` fixture exists under `tests/`, so a later change of meaning or layout would not
  be caught. The design lists it under "Tests to write"; the editor now writes maps, so it is due.
- Resize with a camera, march target and reveal on the last vertex column or row (finding 1).
- `cancelStroke` after an entity or player edit (road owners, march orders): I found only the object-brush cancel case
  by name in `brush_test.cpp:188` and the preview case in `kind_brush_test.cpp:415`; test bodies were not read, so it
  may be covered.

## Suspicions, not confirmed

- `map_catalog.cpp:188` uses `filename().string()` while `kr_map.cpp:523` says a narrow copy of a name outside the code
  page throws; a user-made folder with such a name may break the map list (`match_assembly.cpp:373`,
  `original_map.cpp:94,140` use `stem().string()` too).
- A hand-edited house with its door row below the map passes the footprint check; how the sim treats that door was not
  followed.
- `cmake/KrMaps.cmake` and other copying of maps may not take a `.krlayers.new` left by an interrupted save.

## Checked and found sound

Container (no ZIP: two files, size-bounded before reading, per-layer inflate capped at the exact size, repeated or
unknown layers and trailing bytes refused); JSON depth, duplicate keys, list limits and number ranges; index and enum
ranges of every layer; save order with the side layer file and `layersHash`; new-map failure path (removes only a
folder that did not exist; the UI name check refuses `..` and separators); undo of kind strokes including mine sites
and tile base; brush, scatter, vein and new-map randomness is seeded and integer.

## Not covered

`original_map.cpp` import and `mission_terrain.cpp` (the Remake parsers), `map_preview.cpp` parsing,
`map_locations.cpp`, the `data` changes `object_groups` and `saved_terrain_look`, `brush.hpp` and the other `mapdoc`
public headers beyond the stroke and document ones, the bodies of the tests, and anything that needs a run.
