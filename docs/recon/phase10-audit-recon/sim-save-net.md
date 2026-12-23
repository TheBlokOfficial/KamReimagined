# Phase 10 risk audit, part 1: simulation state, saves, determinism, network

Diff `35831e00..main`. Read only; nothing was built or run.

## Verdict

No blocker and no major finding. Two minor, four nits.

## Checked and found sound

- **New state is complete.** Terrain `ground`, `target`, `roadOwners` (`src/sim/src/terrain.cpp:159-190`) and the unit,
  town hall militia and trade locks (`src/sim/src/world_save.cpp:196-203`) go through the one `visit` that serves save,
  load and hash, with load checks for every value that could index or be an invalid enum. The start snapshot carries
  `saveWorld` bytes, so it includes them. `ground` and `target` are not derived after load; they are stored.
- **Versions.** World save 94 to 98 (one row per change in `world_save_test.cpp`), protocol 19 to 20 (command indices
  moved), save container 9 to 11 (tile styles, size-bounded reader, each byte validated; the renderer ignores a style
  list of the wrong size).
- **Determinism.** No new float in state, no hashed-container iteration, no clock. `digStone` and `deriveGround` are
  integer only, with a fixed tile order. `standArea` reads the passability cache with a fixed direction order.
- **Mining.** The new terrain writes go through `TerrainState`, so passability is marked; mine-site bits are restored;
  a unit left on a tile that stopped being walkable gets an area through `standArea` in the callers that changed.
- **Imported maps.** `deriveGround` runs after the mission's flattening and height scaling
  (`src/content/src/original_map.cpp:517-523`).
- **Own maps in the lobby.** The hash covers `.krmap` and the layer file that `readKrMap` actually reads, the side
  name included. A guest without the map or with a changed one fails with `MapHash` (`src/game/src/guest_start.cpp:50-75`,
  `src/host/src/lobby_maps.cpp:41-48`).
- **Disabled hands** of an own map are stripped consistently, group order indices remapped.

## Findings

### Minor

1. `docs/architecture/saves.md:16` says the container version is "currently 9"; it is 11
   (`src/content/include/kr/content/save_file.hpp`). Effect: the document misleads the next layout change.
   Fix: write 11, or drop the number and point at the constant.
2. `docs/architecture/overview.md:53` (row `host`) says the host "odrzuca edycje terenu". Terrain-edit commands no longer
   exist; `isHostOnly` (`src/host/src/host.cpp:13-16`) drops `HandLeft` and `HandAbsent`. Fix: say that instead.

### Nit

3. `src/sim/src/terrain_generator.cpp:229-230` calls `resetGround()`. Correct today, because the generator places no
   deposits. Once it does (the planned generator), a spent stone tile would keep `Stone` under it (ground equals the
   surface, `src/sim/src/dig_ground.cpp:47-49`) and its height would not sink (target equals height); spent coal would
   uncover the surface kind, not `Dirt`. Fix for the generator work: place deposits, then call `deriveGround`, with a
   test that mines a generated stone tile out.
4. `World::setTownHallMilitiaLock` is set, saved and hashed, but nothing in `sim` reads `townHallMilitiaLocked`.
   No effect while there is no town hall hire. Fix: whoever adds the hire must check it.
5. `src/server/src/lobby_server.cpp:182-188` caches each map's content hash for the server's lifetime (not new in this
   diff, but own maps are now edited in place). Trigger: a `.krmap` in the server's `MapsMP` is changed while it runs.
   The room keeps advertising the old hash and locations, players with the old copy pass the check, and the match is
   built from the new files: the world comes from the server, the terrain look from each player's old copy.
   Fix: recompute the hash at Start and abort when it differs.
6. A spent stone or coal tile next to a house moves shared corners towards `target`, undoing that part of the house
   site's flattening (`src/sim/src/stone_dig.cpp:111-121`). This is documented as intended ("Locks do not hold a corner
   back") and walkability is protected for corners that still have stone; listed only so the owner knows the look.

## Missing critical tests

- Resume of a network save with a `HandLeft` in the **world's pending queue**: `dropPendingDepartures` and the
  re-serialised world and state hash (`src/host/src/start_snapshot_wire.cpp:208-221`) have no test.
  `tests/game/match_pacer_test.cpp:1292` covers only the sealed and waiting turns. A regression there shows only on a
  resumed network match.

No other gap found where a silent bug could live: ground, target, road owner and lock save/hash, the codec, container
styles, own-map hashing, conversion equivalence and disabled hands have tests.

## Unverified

- Whether `data/objects/object_groups.json`, now required by `world_assembly` (server included), is in the release
  package: `tools/package.ps1` was not read.

## Not covered

- `kr_map.cpp` / `kr_map_json.cpp` as hostile-input readers (bounds, integer overflow, value validation): only the parts
  touching the hash, terrain decoding and rule checks were read. `original_map.cpp`, `map_preview.cpp`, `map_files.cpp`.
- `src/data` JSON writer and `object_groups` beyond a skim; `mine_sites`; `settings`; `deflate`.
- `mapdoc`, `game`, `render` (except where a sim or save value is consumed), `tools`.
- The editor-only erase functions of `World` (`eraseHouse`, `eraseUnit`, `eraseGroup`, `eraseField`) were read once,
  not traced against every index.
- `overview.md` dependency table against the CMake `DEPS` lists was not compared.
- Test files other than those named above were not reviewed for weakened checks.
