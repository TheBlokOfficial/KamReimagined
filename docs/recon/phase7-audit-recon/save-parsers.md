# Risk audit 3 of 3: save/load and data parsers (marker 35e12fc3 .. main)

Scope read: `src/content/src/save_file.cpp` (+ header), `src/game/src/shell.cpp` (save, load, path prefixes),
`src/game/src/notice_log.*`, `match_screen.cpp` notice use, `src/net/src/message.cpp`, `src/host/*`,
`src/game/src/lobby_session.cpp`, `src/data/src/settings.cpp`, `command_line.cpp`, `map_info_file.cpp`,
`map_catalog.cpp` (mapContentHash), `map_preview.cpp`. Sim world save (`world_save.cpp`) has no change in the range
(not audited here, risk 1). Unaudited: `ai` controller state decoding (`restoreController`, unchanged since marker),
`scenario_parse_*` and `original_map.cpp` mission-command parsing (only skimmed via diff), `data` JSON loaders.

Result: 0 blocker, 0 major, 5 minor, 3 test gaps. No crash or out-of-range read found in any parser in scope.

## What holds (evidence)

- Container version 6 -> 7 is bumped and old files are rejected, not migrated, deliberately:
  `save_file.cpp:326-328` (`Incompatible`), `save_file.hpp:24`; tested at `tests/content/save_file_test.cpp:381-390`.
- Every count is bounded by the bytes left before `resize`: looks `save_file.cpp:187`, deleted `:215`, notices
  `:225` (`kSavedNoticeBytes` = 29 matches the 8+8+4+4+4+1 written at `:167-176`), log `:260`, controllers `:295`.
  Header length capped at 64 KiB `:403`. Trailing bytes rejected `:243,:274,:316,:432`. Tests:
  `tests/content/save_file_bounds_test.cpp:112,155`.
- Notice row with both group and house set is Corrupt (`save_file.cpp:238`), tested (`save_file_test.cpp:392-399`).
- Round trip of header, session, log, world, controllers, notices (group, house, and an all-empty row) is tested
  (`save_file_test.cpp:162,289,320,342`).
- Net wire: every lobby count/enum/string bound is checked (`message.cpp:57-91,188,215`), ack count equals command
  count (`:50`), prefix/trailing/over-bound cases are tested (`tests/net/message_test.cpp:90-146,281-342`).
- Peer-sent `mapKey` is only a catalog lookup (`lobby_session.cpp:260`, `lobby_room.cpp:271`), never joined to a
  path. Peer-sent `hand`/`location` of `MatchStart` are range-checked at assembly (`match_assembly.cpp:47-63`;
  `request.hand` only used when it equals a valid human location, `:63,:70`). `Host::receive` binds the hand to the
  peer's registered hand and drops terrain edits (`host.cpp:53-59`).

## NoticeLog outcome row loaded from a save: safe

An outcome row is `group` and `house` both empty with the hand in `tile.x` (`notice_log.cpp:16-18`). Load path
`shell.cpp:866-874` copies rows verbatim; `NoticeLog::restore` trims to `kCapacity` (`notice_log.cpp:29-31`).
Uses: `match_screen.cpp:278` returns before touching `tile`; `:419-423` passes `static_cast<uint8_t>(tile.x)` to
`handOwnerName` (`hand_name.cpp:5-14`), which only formats `hand + 1` into a string. A forged `tile.x` (e.g. 300 or
-1) yields a wrong name, no indexing, no crash. An unknown `text` id gives the "~~~String N out of range!~~~"
placeholder (`localized_texts.cpp:62`), no crash. Group/house rows with a stale or random id go through
`Pool::get`/`findSlot` (null for a stale id) and `centreCamera` clamps (`game_input.cpp:317-322`). No finding;
only the gap in T1.

## Findings

### [minor] F1 `src/game/src/shell.cpp:82-91` — `resolveRoots` does not confine the stored map path to its root
Stored `maps:../../x` or `maps:C:/x` (an absolute `generic_string` after the prefix makes `root / abs` replace the
root) resolves outside the maps folder; with no prefix the stored string is used verbatim (`:90`). The result goes to
`loadMatch` -> `enterMatch` as `missionPath` (`shell.cpp:884,893`) and to mission-text loading (`:904-905`), so a
hand-edited or downloaded save can make the game read a map/text file from any path. Saves are local files today and
the map is parsed by hardened-looking parsers, so impact is low; it matters if saves are ever shared or sent in
phase 8. Failure: save with `mapPath` = `maps:../../Other/x.map` loads that file. Fix: in `resolveRoots`, after
building the path, `lexically_normal()` it and require `lexically_relative(root)` not to start with `..` and the
stored remainder not to be absolute (`path(rest).is_absolute() || has_root_name()`); on violation return an empty
string and make `loadMatch` (`shell.cpp:884`) fail with `pageText` like the other load errors (`:860`). Pair with T2.

### [minor] F2 `src/game/src/shell.cpp:57-79` — path-prefix logic is Windows-case sensitive and cwd dependent
`lexically_relative` compares case-sensitively; on Windows `D:\Games\maps\a.map` vs root `D:\Games\Maps` gives
`../maps/a.map` (rejected at `:74`) so the path is stored absolute and the "save survives the game folder moving"
promise (`:54-56`) silently fails. Also `mapsDir`, `mapsMpDir`, `campaignsDir` default to relative names
(`application.hpp:87,90`), so `absolute()` depends on the working directory at save and at load. Failure: game moved
or started from another cwd, old save cannot find its map. Fix: compare through `std::filesystem::equivalent` per
leading component, or lower-case both normalised strings on `_WIN32` before `lexically_relative`; resolve the
three roots once at startup (in `Shell`'s ctor, shell.cpp:178 area) and use those everywhere. Covered by T2.

### [minor] F3 `src/data/src/settings.cpp:113-124,168-176` — `lastPassword` (and server/find fields) stored in plain text
`menu.lastPassword` is written to settings.json in clear (`settings.cpp:175` region, read `:121-124`). It is a room
password, the "remember" feature of the original, but CLAUDE.md lists secrets as a no-commit item and the file is
user-readable and can end up in bug reports. Failure: a user posts settings.json with their room password. Fix:
either leave and document in `docs/design/deviations.md`/status as accepted, or do not persist it (drop the field
and the `lastPassword` memory in `menu.cpp:67`); owner decision, one small change in `settings.cpp`,
`menu/include/kr/menu/menu.hpp:67`, `lobby_page.cpp:66`.

### [minor] F4 `src/host/src/lobby_room.cpp:293-306` — wire `speedStep` is not range-bounded in the room
`SetOptions` accepts any `speed` 0..255 from the owner request and stores it in `LobbyState.speedStep`, then
broadcasts it; the only clamp is on the receiving client's display (`lobby_session.cpp:164`). Today the owner is the
local player (loopback), so no exposure; in phase 8 a hostile owner can feed arbitrary values to clients, and
nothing else bounds it before it reaches the match speed. Fix: in `applyOwnerOnly` reject `speed >` the lobby maximum
(`menu::kLobbySpeedSteps`, or add `net::kMaxLobbySpeedStep` next to `kMaxLobbyTeam` in `message.hpp` and also check it
in `readSlot`/`decodeLobbyState` `message.cpp:185` via `reader.fail`). Add one case to `message_test.cpp:317` and
`lobby_room_test.cpp`.

### [minor] F5 `src/net/src/message.cpp:112-117,138,200,168,156` — unchecked semantic bytes in wire messages
`LobbySlotState.location`, `MatchStartSlot.location`/`hand`, `senderRow`, `LobbyRequest.row`, `target` are decoded
without range checks; they are validated by consumers today (rows against `slots.size()` at `lobby_room.cpp:155,174,
256,467`; location/hand at `match_assembly.cpp:47`; `senderRow` is only forwarded at `lobby_session.cpp:352` and the
UI must index chat names with it). `menuLocation(wire.location)` (`lobby_session.cpp:184`) takes any byte. Not a bug
now; a client-side consumer indexing by `senderRow`/`hand` without a check would read out of range once a remote
host sends the message. Fix: in `decodeMatchStart` fail the reader for `hand >= sim::kMaxPlayers` (message.cpp
`readMatchSlot`, `:138`; `net` may need `kMaxLobbySlots` as the limit instead to avoid a `sim` dependency) and in
`decodeChatLine` for `senderRow >= kMaxLobbySlots` (`:200`); add the cases to `message_test.cpp:317`.

## Missing tests (CLAUDE.md critical test categories)

### T1 NoticeLog outcome row through the shell load path
`NoticeLog` has no test file (grep of `tests/` for `NoticeLog|addOutcome|isOutcome`: none). The container round trip
of an all-empty row exists (`save_file_test.cpp:362`) but not `NoticeLog::addOutcome` -> `currentSave` -> save ->
`loadMatch` mapping (`shell.cpp:692-698`, `:866-874`), nor `restore()` trimming to `kCapacity`
(`notice_log.cpp:29-31`). Add `tests/game/notice_log_test.cpp` (register in `tests/CMakeLists.txt`): `addOutcome(3,
text)` keeps `isOutcome()` and `tile.x == 3`; 70 `add`s then `restore` keep the newest `kCapacity`; `restore`
with a forged row (`tile.x = 300`) is stored without throwing. One test-writer, small.

### T2 Map path prefixes (known audit item)
`relativeToRoots`/`resolveRoots` (`shell.cpp:57-91`) live in an anonymous namespace and are untested; the only
`mapPath` tests in `tests/game` are command line/lobby/transition. Fix size: extract both into a small header
`src/game/src/map_path.hpp/.cpp` (or `kr::game` function pair taking the three roots) so a test can call them, then
add `tests/game/map_path_test.cpp`: round trip for `maps:`, `mapsmp:`, `campaigns:` and an outside path; a root
that is a prefix of another (`Maps` vs `MapsMP`); the F1 traversal and absolute-after-prefix cases; case-differing
root on Windows (F2). One implementer (extract, ~40 lines) then the test-writer.

### T3 Parser/hash gaps
- `content::mapContentHash` (`map_catalog.cpp:93-109`) has no test: grep `tests/` for `mapContentHash` finds none
  (map_catalog_test.cpp lists cases for catalog only). It decides lobby map equality across peers (`lobby_room.cpp:272`).
  Test: same bytes same hash, a byte moved between `.map` and `.dat` changes it (the size prefix), missing optional
  `.txt` is fine, missing `.map` gives `nullopt`. Note the 32-bit XOR fold is a mismatch detector, not an integrity
  guard; keep it that way in docs.
- `rulesFingerprint` pack entries: covered (`save_file_test.cpp:537,582`).
- `map_preview` has render tests only (`map_preview_test.cpp:56-145`) and none for a malformed `.dat` (out-of-range
  script ids, positions outside the map); the code bounds-checks them (`map_preview.cpp:62,140,161,188`), so a
  single test with such commands would pin that cheaply.
- `command_line_test.cpp` should keep a case for the new `--dev`/`--player` flags (`command_line.cpp:201-204`);
  not verified whether one was added.

## Other notes (no action needed, recorded)

- `shell.cpp:850` loads with `m_rulesFingerprint.value_or(0)`; saves are only written with a real fingerprint
  (`:784`), so a failed fingerprint makes every load `Incompatible`, which is the safe direction.
- Saves are not migrated: any bump of `kSaveContainerVersion` or `kWorldSaveVersion` invalidates all player saves.
  Deliberate and tested; ensure phase 8 does not add a hidden state outside the container (net session state such as
  host speed and pause is not saved, so a loaded match restarts at the host default; acceptable for solo).
- `GameSession::sealForSave` (`game_session.cpp` `deliverTurns(true)`) is the new save-time dependency on the
  loopback host: in-flight intents are sealed into the world queue before `saveWorld`. A remote peer's intents in
  phase 8 cannot be sealed this way without a round trip; plan for it before multiplayer saves.
