# Phase 10 risk audit, part 2b: Remake map parsers, preview, catalog, packaging

Read-only review of `main` (2672b98a). Nothing was built or run; every finding comes from reading the code.

## Verdict

Approve with fixes: 0 blocker, 1 major, 1 minor, 6 nit. `.map` parsing (`src/data/src/map_file.cpp`) and the
index, coordinate and count checks of the `.dat` import that were followed are sound.

## Major

1. `src/content/src/map_catalog.cpp:214-222` with `src/content/src/map_locations.cpp:32-35`: the catalog passes
   `SET_MAX_PLAYER` unclamped to `readMapLocations`, which allocates `locCount` locations and a
   `locCount x locCount` table. Trigger: a downloaded `Maps/x/x.dat` with `!SET_MAX_PLAYER 2000000000` (100000 already
   asks for over 1 GB) beside a `.map` whose header reads. Effect: `bad_alloc` or memory exhaustion during the scan;
   no handler around it was found (`src/game/src/shell.cpp:1340`, `src/server/src/lobby_server.cpp:447`), so one file
   stops the game and the dedicated server from starting. Fix: clamp `entry.locCount` to `0..kMaxPlayers` at
   `map_catalog.cpp:216`, as `match_assembly.cpp:80` and `mapdoc/src/map_file.cpp:66` already do (better: clamp inside
   `readMapLocations`, or share one "declared player count" function), with a test of a huge value.

## Minor

2. An imported Remake map can hold values that `writeKrMap` refuses, so it opens and plays but cannot be saved:
   - two `SEND_GROUP` after one `SET_GROUP`: `src/content/src/mission_units.cpp:401-404` appends both, the checker
     wants one order per group (`src/content/src/kr_map_json.cpp:1302-1303`);
   - `CLEAR_UP` with a negative radius or one over 2048: kept as is (`mission_terrain.cpp:753`), refused at
     `kr_map_json.cpp:1402`;
   - `SET_STOCK` on another house or with its plan over the edge: placed without checks
     (`mission_terrain.cpp:597-600`), refused at `kr_map_json.cpp:1207-1211`.

   Effect: every save of that map fails with a checker message. The installed maps do not appear to hit this (there is
   an all-maps round-trip test, `tests/content/kr_map_test.cpp:899`; not run here); user maps may. Fix: normalise at
   import (a later `SEND_GROUP` replaces the group's order; clamp the radius to `0..2 * kMaxEdge`, after deciding what a
   negative one means; drop a `SET_STOCK` house `populateWorld` would reject, or do so in `completeRemakeMap`).

## Nit

- `src/content/src/map_preview.cpp:321-329`: `SET_GROUP` reveals a disc once per member, up to 65535 times per command;
  a crafted `.dat` freezes the preview. Fix: reveal once when any member fits.
- `src/content/src/map_preview.cpp:513-518`: the preview's `readKrMap` rules lack `houseMaxHealth`, so a hand-edited
  map with too much house damage previews but the match and editor refuse it. Fix: carry it in `MapPreviewRules`.
- `src/content/src/map_files.cpp:115`: the degree-sign test compares single bytes with `0xB0`, a continuation byte of
  many UTF-8 letters (Cyrillic `а` is `D0 B0`), so such a name (for example preset from an imported map's file name) is
  refused. The text box types ASCII only (`platform/src/input.cpp:91`). Fix: look for the pair `C2 B0`.
- `src/app/src/main.cpp:35-43`: `argv` is in the ANSI code page, while this libstdc++ reads narrow path strings as
  UTF-8, so `--map` with a non-ASCII name is not converted (throws `filesystem_error`; where it is caught was not
  followed for every option). Fix: take the arguments from `GetCommandLineW`, as `server/src/main.cpp:43` appears to.
- `src/content/src/map_catalog.cpp:188`: `filename().string()` throws on a folder name with an unpaired UTF-16
  surrogate and nothing catches it. Fix: skip such an entry.
- Duplicated rules: `SET_MAX_PLAYER` is read in three places with different clamping (finding 1), `SET_TACTIC` in three
  (`map_catalog.cpp:218`, `match_assembly.cpp:313`, `mapdoc/src/map_file.cpp:63`), the storehouse script id 11 in
  `mission_terrain.cpp:52` and `map_preview.cpp:22`.

## The file-name suspicion of part 2: refuted for ordinary names

The toolchain is GCC 16.2; its `bits/fs_path.h` converts `path::string()` from UTF-16 to UTF-8 (lines 1126-1138) and
reads narrow strings back as UTF-8 (lines 919-926). The ANSI code page is not involved, so names outside it list and
open, and `stem().string()` in `original_map.cpp` and `match_assembly.cpp` round-trips. Only unpaired surrogates throw
(nit above). The comment near `kr_map.cpp:523` describes a narrower case than "outside the code page".

## Packaging: nothing missing

Every `dataDir` file the game loads is in the copy list of `src/app/CMakeLists.txt:14-19` (`object_groups.json`
included). The server component takes all `.json` of its directories except `voices.json` and `overlays.json`, plus
`defines.krpk` (`cmake/KrPackage.cmake:13-23`), which covers the loaders of `world_assembly.cpp`. `KrMaps.cmake:46-47`
globs `.krmap` and `.krlayers`, so complete own maps reach `MapsMP` in both zips. Not checked by running a package.

## Checked and found sound

`.map`: file size, map size 1..256, layer count and corner owners, revision string, footer count, ADDN length, unknown
kinds. `.dat`: player, unit, house, ware and goal ids, coordinates, group counts and rows, stock saturation. The
preview and the match pick the own or Remake format by the same `isKrMapPath`.

## Unconfirmed

- A negative `CLEAR_UP` radius is a huge disc in the preview (`map_preview.cpp:223`) but reaches the match's fog raw
  (`world_assembly.cpp:547`); `FogState::explore` was not read.
- Saving drops mission events (`mapdoc/src/map_file.cpp:32`); whether the editor can open a mission that has them was
  not checked.
- `audio/src/audio.cpp:203` and nearby use `file.string()` (UTF-8); if it reaches a narrow `fopen`, sound fails when the
  install folder has non-ASCII characters.
- The catalog lists an own map from its summary only, so one with bad content is listed and fails at start.
- Mission warnings and `.txt` reads are unbounded, so a crafted 16 MB `.dat` or a huge `.txt` can use much memory.

## Not covered

`mine_sites` users outside the import, `saved_terrain_look` beyond its header, `tile_look_conversion`, `.libx` text
reading, `scenario` and `campaign` loaders, unlock and events readers, `mission_ai` ranges against the sim, the server's
map transfer, UI use of a catalog location count, `tools/package.ps1` behaviour at run time, and anything needing a run.
