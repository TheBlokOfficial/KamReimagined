# Data files

Part of the [content architecture](README.md). Files of `assets_src/` that feed maps, terrain, mission rules and the
menus, and what reads each. Numbers live in the files; the economy files (`houses.json`, `wares.json`, work plans,
build menu and the like) are in [economy/data-files.md](../economy/data-files.md). Binary data built from the Remake
install is in [packs.md](packs.md).

## Shipping

`src/app/CMakeLists.txt` lists every data file explicitly and copies it with `copy_if_different` to `data/<same path>`
next to the executable; the game reads `ApplicationOptions::dataDir`, never `assets_src`. Tests read `assets_src`
directly (`KR_ASSETS_DIR`). Three kinds of data do not come from this copy:

- `maps.json` and `campaigns.json`, read by CMake only (below);
- `data/unlocks/` and `data/events/`, generated at build time by `asset_import` from the Remake mission scripts when
  `KR_KAM_REMAKE_DIR` is set (house locks and mission events; `unlocksDir` and `eventsDir` of `ImportData`, both
  optional: a mission with no file has none);
- `data/packs/` ([packs.md](packs.md)).

## Files

"Hashed" means the file is an input of the rules fingerprint ([save-file.md](save-file.md)).

| File | Reader | Used by | Hashed |
|---|---|---|---|
| `maps.json`, `campaigns.json` | `cmake/KrMaps.cmake` at configure time | folder names copied from the install | no |
| `terrain/terrain_kinds.json` | `readTerrainKinds` | `loadSimData`; the importer resolves tile corners against it | yes |
| `terrain/deposits.json` | `readDeposits` | `loadSimData` | yes |
| `terrain/terrain_transitions.json` | `readTerrainTransitions` | `loadImportData` (look of tile edges) | no |
| `terrain/overlays.json` | `readTileOverlayRules` | `startup_assets.cpp` (dig and road drawing) | no |
| `objects/map_objects.json` | `readMapObjectRules` | `loadSimData` and `loadImportData` (map import rules) | yes |
| `missions/goal_sets.json` | `readGoalSets` | `loadSimData` (mission goal conditions 3, 4, 6, 7, 8) | yes |
| `ai/tactics.json` | `readAiTactics` | `loadSimData` (`SimData::aiTactics`) | yes |
| `players/player_colors.json`, `players/mp_player_colors.json` | `readPlayerColors` | `loadImportData` (default flag colours) | no |
| `scenarios/palette.json` | `readScenarioPalette` | the `--scenario` run in `shell.cpp`, scenario tests | no |
| `ui/minimap.json`, `ui/maturity.json` | `readMinimapSettings`, `readMaturity` | `startup_assets.cpp` | no |
| `texts/ui_texts.json` | `readOwnTexts` | `game_ui.cpp`, behind the Remake texts | no |
| `sound/voices.json` | `readUnitVoices` | `shell.cpp` | no |
| `import/provenance.json`, `import/input_files.json` | `asset_import` | the importer only; not shipped | no |

`units/movement.json`, `units/combat.json`, `sound/house_work.json` and `sound/worker_steps.json` are read by
`loadSimData` and hashed; their keys belong to the movement, combat and sound documents.

**Maps and campaigns.** `kr_copy_maps` copies each map listed in `maps.json` from the install's `Maps/<name>/` into
`Maps/<name>/` next to the executable, only `*.dat`, `*.map`, `*.txt` and `*.libx`. `kr_copy_campaigns` copies each
folder of `campaigns.json` whole. Both run at configure time, add the list to `CMAKE_CONFIGURE_DEPENDS` (a change
reconfigures), and warn and skip when the install or a listed folder is missing. The game does not read the lists:
`MapCatalog::scan` walks the `Maps` directory and the campaign catalogue walks `Campaigns`, so adding a map is one line
in `maps.json` plus a reconfigure.

## Loading and errors

Every reader has a `parse*` function on text and a `read*` wrapper that sets the error's `file`; an error carries file,
line and column. The parsers are strict (an unknown key is an error in goal sets, the palette and locales, for example) and name the offending key. `loadSimData` and
`loadImportData` return the first error as a string naming the file and stop; `startup_assets.cpp` treats the optional
UI files (overlays, minimap, maturity) as degradable and reports what is then not drawn. Cross-file checks happen at
load: deposits and transitions resolve `ground` and kind names against `terrain_kinds.json`; `goal_sets.json` resolves
house and unit keys against the loaded tables; `map_objects.json` takes the kind count to bound its terrain rules.

## Invariants

- A terrain kind number is in `terrain_kinds.json` exactly once, from 0 to the largest, so the table indexes by kind.
- A file that changes a loaded world's rules is hashed; a drawing-only file is not (see save-file.md).
- `maps.json` and `campaigns.json` hold folder names of the install, nothing else.

## Deviations from Remake

The terrain-kind, deposit, object-rule, overlay and goal-set tables are our own JSON files, not Remake's code tables
(kind names are kept as `tkGrass`, so the data reads like the reference). None numbered in
[deviations.md](../../design/deviations.md).

## Gaps

- A new data file must be added in three places by hand: the copy list in `src/app/CMakeLists.txt`, the reader, and
  (when it feeds the rules) `rulesInputs`. Nothing checks that a file in `assets_src` is shipped or read.
- Maps and campaigns still come from the Remake install at build time, so a build without `KR_KAM_REMAKE_DIR` has none.
  An own map format and files in `assets_src`: proposed, not built.
- Several tuning values still sit in code rather than in data (see economy/data-files.md Gaps).

## Tests

`tests/data`: `terrain_kinds`, `terrain_transitions`, `deposit_table`, `tile_overlays`, `goal_sets`, `ai_tactics`,
`scenario_palette`, `own_texts` and `unit_voices` (`*_test.cpp`).
The object rules reader is exercised by the mission import tests (`tests/content`), not by a test of its own. `tests/content/world_assembly_test.cpp`:
the load errors name `terrain_kinds.json` and `terrain_transitions.json`. `tests/game/maturity_test.cpp`,
`tests/game/minimap_test.cpp`: the shipped maturity and minimap files parse. `tests/asset_import/input_files_test.cpp`:
the input record.
No dedicated test for `maps.json`, `campaigns.json` or the CMake copy rules.
