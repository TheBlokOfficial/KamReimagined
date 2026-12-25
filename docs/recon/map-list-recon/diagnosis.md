# Diagnosis of B-139, B-124, B-125 (main at 45a5f80d, 2026-12-24)

Read from code and the installation's file lists; nothing was built or run. "Install" is
`D:\Gry\KaM Remake Beta r16397`, "ref" is `D:\Projekty\kam_remake_ref\src`.

## B-139: only a few maps listed

**Cause (confirmed): they are not imported.** The build copies only the names in `assets_src/maps.json:2-13` (10) and
`assets_src/maps_mp.json:2-9` (6), through `cmake/KrMaps.cmake:25-50`. The lists drop none of them by mistake.

| Stage | `Maps/` | `MapsMP/` |
|---|---|---|
| Install, folders with `.map` | 48 | 216 |
| of which with a `.script` | 43 | 159 (`docs/design/multiplayer.md:51-52`) |
| Listed for import | 10 | 6 |
| In `build/debug/src/app/` | 10 | 6 |
| Editor list (SP / MP radio; DL empty) | 10 | 6 |
| Single-player page | 10: Scenario + Fight 8, Special 2, Building 0 | none |
| Lobby | none | 6, split over Building / Fighting |

- Scan (`src/content/src/map_catalog.cpp:185-209`) skips only a folder without `<name>.map` + `.dat` or one whose
  mission or size cannot be read. Runtime success of all 16 is inferred, not run.
- Lists: SP `src/menu/src/single_map_page.cpp:65-79,170`; lobby `src/menu/src/lobby_setup.cpp:27-43`; editor
  `src/menu/src/map_editor_list.cpp:17-31`, fed by `src/game/src/shell.cpp:1349-1352`.
- Remake's editor splits by folder kind, then by mode, tag, players and size (ref
  `gui/pages_menu/KM_GUIMenuMapEditor.pas:737-756`), so its SP list shows 48 here and its MP list 216.
- A second, smaller gap: Remake's single-player page also lists MP maps flagged `PlayableAsSP` (ref
  `gui/pages_menu/KM_GUIMenuSingleMap.pas:358-368`, `mission/KM_Maps.pas:862-865`). 13 installed MP maps carry the flag
  (3 imported: Across the Desert, Border Rivers, Mountainous Region). Ours scans only `Maps/` for that page and returns
  false for the Building filter.
- Scripts: no code under `src/` runs a mission `.script`. The 5 script-free SP maps are all imported already; 5 of the
  10 imported SP maps have a script that is silently ignored.
- Some folders in the install's `Maps/` look like the owner's own tries (`Nowa Misja`, `Nowa Misjaa`, `TSK20`); they
  have scripts and are not imported either.

**Smallest fix.** Import every `MapsMP/` folder that has no `*.script` (about 57 maps), instead of the name list.
This follows `docs/decisions/0041-match-loop-and-multiplayer.md:37-39` (no `.script`, no coop or AI-only locations,
licence files checked). None of the 16 `*.license.txt` maps I matched against the script list is script-free.
- `cmake/KrMaps.cmake` (read 80 / write 20): a "script-free folders" mode for `MapsMP`; drop `assets_src/maps_mp.json`
  or keep it unused. `file(COPY)` never deletes, so stale folders stay. `cmake/KrPackage.cmake:10,16` already ships the
  whole folder; `src/app/CMakeLists.txt:123-124` is the only caller.
- Coop and AI-only-location maps: ADR-0041 excludes them; at least `A Clash of Kings` is script-free and flagged
  coop or special. Filtering those in CMake needs reading the `.txt` (+10 lines), or let the lobby's Coop tab hold them.
- SP page (optional): pass `mpMaps` to `SingleMapPage`, add entries with `texts.playableAsSp` and apply Remake's radio
  rules: `single_map_page.{hpp,cpp}`, `menu.cpp` (read 250 / write 40). Saved selection is by name
  (`single_map_page.cpp:185-190`), and `Invasion` exists in both folders.
- Test: none new. Check: run `tools/all_maps.ps1` once (it walks `Campaigns`, `Maps`, `MapsMP`,
  `tests/mapdoc/mapdoc_support.hpp:58-68`), and open the lobby list.

**Owner questions.**
1. Import all script-free MP maps? Recommendation: yes. They are community maps and would ship in the package.
2. Import scripted maps too? Recommendation: no; without their script, goals and events would be wrong. The owner's
   "dozens" in Remake's SP list therefore stay at 10 until scripts are supported.
3. Show playable-as-SP MP maps on the single-player page as Remake does? Recommendation: yes, as a follow-up.

## B-124: teams, colours and places reach the lobby only after a rescan

**Cause (confirmed).** The room asks for the map at each SetMap and Start (`src/host/include/kr/host/lobby_room.hpp:33-35`),
but both lookups take only the hash from disk and the rules from the `MapEntry` cached at the last scan:
`src/game/src/lobby_session.cpp:263-269` and `src/server/src/lobby_server.cpp:169-179`; `host::lobbyMap`
(`src/host/src/lobby_maps.cpp:45-54`) derives places, team and colour blocks, fog and taken colours from the entry.
So after a file changes, the room sees a new hash (`lobby_room.cpp:600-608`) and adopts the old rules under it.
The game scans at `shell.cpp:1349-1352`; the server once (`lobby_server.cpp:446-447`).

**Scope.** A save in our own editor already rescans (`src/game/src/screen_flow.cpp:70-74`). Only a change from outside
is affected: a second game instance, a copied or hand-edited file, or a running dedicated server.

**Smallest fix.**
- `map_catalog.{hpp,cpp}` (read 230 / write 30): turn the body of the scan loop (`map_catalog.cpp:184-225`) into
  `std::optional<MapEntry> readMapEntry(folder, name, languageChain, ownMapColors)`; `scan` calls it.
- Both lookups build `lobbyMap` from a fresh `readMapEntry(map->mapPath.parent_path(), map->name, {}, colors)`
  (read 60 / write 12). An empty language chain is enough: the room uses no texts. `LobbySession::m_importData` may be
  null in tests; then keep the cached entry.
- The screen still draws from cached entries (`lobby_session.cpp:178-179,319`; the panel's copy,
  `src/menu/src/lobby_setup_panel.cpp:79,241`). To refresh it: `MapCatalog::reload(name)` replacing the element in
  place, called by the shell before forwarding a SetMap (`shell.cpp:620`), and `LobbySetupPanel::m_maps` as a span
  instead of a copy (mind that `openMenu` reassigns `m_mpMaps` before the old menu is destroyed). Read 150 / write 30.

**Test** (`tests/host` or `tests/game`, one case): choose a map through `LobbySession`, rewrite its `.txt` with a team
block (or its `.dat` with one place fewer), select it again or Start, and expect the new rule in the room state.

**Owner question.** Worth the screen refresh, given only outside edits are affected? Recommendation: do the room rules
(first two bullets), skip the screen refresh unless the owner edits maps beside a running game.

## B-125

### `--map` with a non-ASCII name
**Cause (inferred, high confidence).** `src/app/src/main.cpp:35,43` takes the narrow `argv`, which Windows gives in
the ANSI code page; `src/game/src/command_line.cpp:454,473` builds `std::filesystem::path` from it, and libstdc++ reads
narrow paths as UTF-8 (the assumption of `map_catalog.cpp:190-192`). No UTF-8 manifest is set (`app.rc` only).
**Fix.** A helper in `platform` returning the arguments as UTF-8 (`GetCommandLineW` + `CommandLineToArgvW` +
`WideCharToMultiByte`; `argv` elsewhere), used by `main.cpp`. Read 80 / write 35. Preferred over an `activeCodePage`
manifest, which can collide with the toolchain's default manifest (not checked). `--screenshot` and `--editor` benefit
too. No test (OS boundary); check by hand with `--map` on a folder named with Polish letters.

### Map file not flushed before its rename
**Cause (confirmed).** `data::writeTextFileAtomic` (`src/data/src/json.cpp:400-418`) only calls `ofstream::flush`
before `rename`, which leaves the data in the OS cache; a power cut can leave an empty file under the final name. Used
for maps (`src/content/src/kr_map.cpp:686-689`, `map_files.cpp:194`), saves (`save_file.cpp:527`), settings and
campaign progress.
**Fix.** In that one function write through a C `FILE*` (`_wfopen` on Windows), then `fflush` + `_commit(_fileno(f))`
(`fsync` elsewhere) before closing; fail if any step fails. Read 40 / write 30. No new test; existing save and map
tests cover the round trip. An autosave gains one disk flush; its cost was not measured.

### `defaultHuman` naming a place no person can take
**Cause (confirmed).** `readMapLocations` leaves `defaultHuman` at 0 when a `.dat` has no `SET_HUMAN_PLAYER`
(`src/content/src/map_locations.cpp:93-99`; `map_locations.hpp:39`), even if place 0 is not human. The importer copies
it (`src/mapdoc/src/map_file.cpp:95-96`), and `match_assembly.cpp:286-348` can seat the person there. The `.krmap`
checks test only the range (`src/content/src/kr_map_json.cpp:1104,1484`). Editor edits already move it to a human place
(`src/mapdoc/src/players.cpp:181-182,277,315,381`).
**Fix.** After the command loop in `readMapLocations`: if the named place is not `canBeHuman`, take the first that is
(covers importer, SP page and match start). For `.krmap` already on disk, do the same where the reader reads it
(`kr_map_json.cpp:631`) rather than rejecting: a rejection would stop such a map opening. Read 60 / write 15.
**Test** (`tests/content`, parser): a mission with `SET_USER_PLAYER` only on place 1 gives `defaultHuman == 1`.

### Skipped
The limit above 256 a side, as asked.

## Suggested grouping
1. B-139 import (CMake only). 2. B-124 room rules + `defaultHuman` (content, host, server). 3. `--map` + flush
(app, platform, data).
