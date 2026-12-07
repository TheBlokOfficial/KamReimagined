# AU risk 3: data parsers and formats since 627dc3c

Status: done (Part 1 and Part 2). Part 1 covered (priority set): `src/content/src/save_file.cpp` (read side, plus the
consumers of the new fields in `src/game/src/shell.cpp`, `src/content/src/controller_set.cpp`),
`src/data/src/campaign_progress.cpp`, `src/data/src/mission_events.cpp` (+hpp), `src/content/src/original_map.cpp`
(events file and the conversion to sim). Part 2 (below) covers `ai_setup.cpp`, `ai_tactics.cpp`,
`minimap_settings.cpp`, `campaign_info.cpp`, `mission_ai.cpp`, `mission_terrain.cpp`, `campaign_catalog.cpp`,
`scenario_parse_world.cpp`, `scenario_expect_table.cpp`.

Verdict for the covered part: approve with fixes. 0 blocker, 0 major, 4 minor (one marked uncertain).

## What holds (checked, no finding)

- save_file: every new count read from the file is bounded by the bytes left before `resize`
  (`deletedCount` save_file.cpp:197, `noticeCount` :208, controller `count` :272), so a huge count cannot
  allocate past the file size. Each block ends with `reader.ok() && remaining() == 0`. `localHand` and controller
  `hand` are bounded to `kMaxPlayers - 1`; camera floats must be finite; mode is range-checked. The header read
  is capped at 64 KiB and checks `gcount`. Explicit little-endian `BinaryReader`, no struct casts, so no endianness
  or alignment assumption. Any container version other than 6 is `Incompatible` (no partial read of old layouts).
- Notice tiles and group ids from a save are not range-checked, but the only consumer
  (`match_screen.cpp:210-223`) resolves the group through the generational pool and only centres the camera on
  the tile; no indexing.
- Controller `hand` reaches `sim::PlayerView`; all fog and per-hand tables are `std::array<..., kMaxPlayers>` and
  the bound holds.
- `campaignId` from a save never reaches a file path directly: `Menu::recordCampaignWin` (menu.cpp:52-55) looks it
  up in the catalog first, so no path traversal via `campaignProgressPath`.
- mission_events: strict keys, exactly one kind per node/action, hands 0..15 and then re-validated by sim
  (`isValidEvent`, event_state.cpp:109-122: hands `< kMaxPlayers`), node cap 255 checked before every push, which
  also bounds the recursion of `readNode`; `size` fits `uint16_t` because the cap is 255. Tiles are `uint16_t`;
  out-of-map tiles are rejected at fire time (`canGroupWalkTo` and `houseAt` both check `containsTile`). Writer and
  reader are symmetric.
- campaign_progress: `unlocked` range-checked `[0, 64)`, read failure gives the default. No
  `std::locale::global` call exists in `src/`, so the stream reader and writer use the classic locale today.

## Findings

[minor] src/data/src/campaign_progress.cpp:20-28 — `recordMissionWin` caps `unlocked` by `missionCount` only when
`mission + 1 < missionCount`; for `mission >= missionCount` it sets `unlocked = mission`. The mission index comes
unchecked from a save (`save_file.cpp:205` reads any u8, `shell.cpp:741` passes it on) — failure scenario: a save
made in a campaign that later lost missions (re-import), or an edited save with `campaignMission = 40` for a
10-mission campaign, is won; `unlocked` becomes 40, every mission of the campaign shows unlocked and the file keeps
it. — Fix: in `recordMissionWin` replace the guard at :21 with
`if (mission < 0 || mission >= kMaxCampaignMissions || mission >= missionCount) return;`; update the header comment at
`src/data/include/kr/data/campaign_progress.hpp:22-24`; add a CHECK in `tests/data/campaign_test.cpp:57-73` that a win
of mission 12 with `missionCount = 10` changes nothing.

[minor] src/data/src/campaign_progress.cpp:36-47 — the reader accepts any `unlocked` below 64 regardless of the
campaign, and a malformed file silently reads as the initial progress; `recordWin` (campaign_map_page.cpp:174-179)
then writes initial-plus-one-win over it, so one corrupted byte loses the player's whole campaign progress without a
message. — Failure scenario: a truncated write by another tool or a hand edit leaves `unlocked 7\ncompleted x`; the
next win rewrites the file as `unlocked 1`. — Fix: make `readCampaignProgress` return `std::optional<CampaignProgress>`
(nullopt only for a present but malformed file, default for a missing one); in `CampaignMapPage::recordWin` skip the
write (and log) on nullopt; or minimally, before writing, rename a malformed file to `.bad` as `settings` does
(`tests/data/settings_test.cpp:97` covers that pattern). Call sites: campaign_map_page.cpp:56, :176,
campaigns_page.cpp:72.

[minor] src/content/src/save_file.cpp:268-288 — `decodeControllers` accepts two entries for the same `hand`;
`restoreControllers` (controller_set.cpp:57-69) then makes two controllers for one hand and both issue commands
every tick. — Failure scenario: a corrupted or edited save; the AI hand acts twice per tick and the replay of the
command log (which records the doubled commands) diverges from the original match's behaviour. — Fix: in
`decodeControllers` keep a `std::uint32_t seen` bitmask and `reader.fail(core::ReadError::InvalidValue)` when
`(seen >> hand) & 1`; add a case to `tests/content/save_file_test.cpp:194-223` that writes two controllers with
`hand = 1` and expects `SaveStatus::Corrupt`.

[minor, uncertain] src/content/src/original_map.cpp:105-111 — when `rules.units == nullptr` the event condition keys
(houses as well as units) are not checked at load; `toSimEvents` (:460) ignores the `convertCondition` error and
appends a truncated pre-order tree, `World::setMissionEvents` rejects the whole list, and `world_assembly.cpp:492-495`
drops every mission event with only a stderr warning. — Failure scenario: an events file with a misspelt house key,
loaded through a path where unit definitions are absent, plays with no events at all instead of failing the load.
Whether any production path has `eventsDir` set and `units` null was not confirmed. — Fix: at :108-111 always run
the check, passing an empty `UnitTypeTable` when `rules.units` is null, so an unknown house key fails the load and
a unit key fails with a clear reason; optionally make `toSimEvents` skip (not truncate) an event whose conversion
fails.

## Tests: malformed input and round-trip

| Parser | Round-trip | Malformed input |
| --- | --- | --- |
| save_file | yes: header/session/log/world (save_file_test.cpp:68), controllers (:194), campaign (:225), notices (:246) | partial: preamble truncation and missing last byte (:168), localHand out of range (:279), controller hand out of range (:208) |
| campaign_progress | yes (campaign_test.cpp:75) | none |
| mission_events | yes (mission_events_test.cpp:10, :85) | yes: unknown version/keys (:59), malformed attacked (:33), malformed tree (:85) |
| original_map events | n/a | group tile without a group (match_assembly_test.cpp:262) |

Missing critical tests:

1. `tests/content/save_file_test.cpp`: a session block whose `deletedCount` or `noticeCount` exceeds the bytes left
   (patch the u32 in an otherwise valid file) gives `Corrupt`, not an allocation or crash (save_file.cpp:197, :208);
   same for the controller `count` (:272). Today only the tail byte and the preamble are truncated, so the guards
   inside the session and controller blocks are untested.
2. `tests/content/save_file_test.cpp`: truncation at every block boundary (cut inside session, snapshot, log,
   world, controllers), e.g. a loop over a handful of lengths through the whole file, each `Corrupt`.
3. `tests/content/save_file_test.cpp`: duplicate controller hand is `Corrupt` (after finding 3 is fixed).
4. `tests/data/campaign_test.cpp`: malformed progress files read as defaults: empty file, `unlocked -1`,
   `unlocked 64`, `unlocked 99999999999999999999`, keys swapped, missing `completed` line, non-numeric mask.
5. `tests/data/campaign_test.cpp`: `recordMissionWin` with `mission >= missionCount` (finding 1).
6. `tests/data/mission_events_test.cpp`: limits — 256 condition nodes (and a deeply nested `all` chain) refused,
   256 events refused, 17 actions refused, a hand of 16 refused, a tile coordinate of -1 or 65536 refused.

# Part 2: AI setup, campaign info/catalog, minimap, mission AI and terrain, scenario parsers

Scope: `git diff 627dc3c main` of `src/data/src/ai_setup.cpp`, `ai_tactics.cpp`, `minimap_settings.cpp`,
`campaign_info.cpp`, `src/content/src/mission_ai.cpp`, `mission_terrain.cpp`, `campaign_catalog.cpp`,
`scenario_parse_world.cpp`, `scenario_expect_table.cpp`, plus the consumers needed to judge them
(`src/ai/src/classic_controller.cpp`, `src/sim/src/fog.cpp`, `scenario_build.cpp`, `campaign_progress.cpp`,
`src/game/src/minimap.cpp`). Line numbers are those of `main`.

Verdict: approve with fixes. 0 blocker, 1 major, 3 minor (one uncertain).

## Part 2: what holds (checked, no finding)

- ai_setup (`loadAiSetup`, save bytes of the AI controller): the defence count is checked against
  `remaining() / 9` and the attack count against `remaining() / 21` before `resize` (9 and 21 match the written
  record sizes, 21 = 13 + 2 * `kUnitGroupTypeCount` 4), so a patched u32 count cannot over-allocate. Direction
  `< 8`, group type, attack type, target and army type are range-checked before the enum casts are used; versions
  outside 1..3 are refused; the read ends with `ok() && remaining() == 0`. Writer and reader are symmetric
  (round-trip test ai_setup_test.cpp:69). Positions from the bytes are not map-checked, but the classic AI only
  computes distances with them and issues orders the sim re-validates (`canGroupWalkTo`, `canOrderWalk` use
  `containsTile`), so nothing indexes with them; `(radius + leashBeyondRadius) * 100` fits `int32`
  (65535 + 255 < 2^31 / 100).
- mission_ai (`readAiSetups`): hands bounded to `kMaxPlayers`, every value goes through `toU16` / range checks
  before a cast, group types index `troops` / `groupAmounts` only after `isGroupType`, `COUNTER` is non-negative
  before the `uint32` cast. Commands before `SET_CURR_PLAYER` are dropped. `TROUP_PARAM` accepts `groupSize` 0 and
  `unitsPerRow` 0 or > 255 (as Remake), and the consumer is safe with them: `raiseFormation`
  (classic_controller.cpp:61) clamps by `min(unitsPerRow, members, 255)` and sends nothing for 0.
- mission_terrain: `ADD_WARE_TO_LAST` / `ADD_WEAPON` bound the ware to `kWareCount` before indexing `stock`; the
  wares table lookup in `isArmsWare` is size-checked; stock saturates at 0xFFFF in `int32`. `CLEAR_UP` runs after the
  `m_hand` guard (mission_terrain.cpp:183), the radius is any `int32` but `FogState::explore` (fog.cpp:238-266)
  refuses a negative one and clips the box in `int64` before looping, so a huge radius is cheap and safe.
- ai_tactics, minimap_settings: strict keys (`checkKeys`), integers through `readIntegerMember` with explicit
  ranges (`leashBeyondRadius` is `uint8`, margin 0..64, minimumSize 1..1024), colour parsed by hand with exact
  length and hex digits (no `strtol`, no locale).
- campaign_info: id length bounded by the bytes left; mission count capped at 64 (= the 64-bit `completedMask`);
  node count is a u8 read under `reader.ok()`; corner range-checked; trailing bytes refused.
- scenario_parse_world `"ai"`: strict keys at every level, names resolved through fixed tables, every integer with
  a range (`unitsPerRow` 1..255, `groupSize` >= 1, `maxSoldiers` >= -1), and `scenario_build.cpp:356-391` rejects
  start, defence and attack positions outside the map (`x < width`) before `map.aiSetups[player.hand]`, whose hand
  was already bounded in `buildScript` (scenario_build.cpp:138) that runs first.
- scenario_expect_table: tile subjects are checked with `containsTile` (scenario_expect.cpp:158) before
  `tileIndex` / `seenVertex`; hand subjects are bounded at scenario_expect.cpp:168; `canOrderWalk` with any u16 tile
  is safe (`World::canOrderWalk` checks `containsTile`, group_order.cpp:206); `seenHouse` guards `r.type` against the
  type table.
- Locale: none of the Part 2 parsers uses streams, `strtol`/`atof` or `std::locale`; JSON integers go through the
  project's JSON reader, mission parameters through the mission script parser (not changed here), `snprintf("%02d")`
  is locale-independent for integers.

## Part 2: findings

[major] src/data/src/campaign_info.cpp:22-27 (used at src/content/src/campaign_catalog.cpp:40, :48 and
src/data/src/campaign_progress.cpp:31-34, :50-56) — the campaign id from `info.cmp` is any byte string and becomes
a path component unchecked: `missionStem` makes `folder / (id + "01")` and `campaignProgressPath` makes
`savesDir / "Campaigns" / (id + ".txt")`; `writeCampaignProgress` then runs `create_directories(parent)` and an
atomic write. — Failure scenario: a downloaded custom campaign dropped into `<install>/Campaigns` (main.cpp:60) has
the id `..\..\..\Users\x\Documents\notes` (or an absolute `C:\...`, which replaces the whole left side of `/`) plus
matching mission folders; the first won mission makes the game create directories and overwrite
`notes.txt` anywhere the user can write with `unlocked N\ncompleted M`. The same id also reads `.dat`, libx and mp3
files outside the campaign folder. — Fix: in `parseCampaignInfo` after reading the id (campaign_info.cpp:26-28),
return `std::nullopt` unless every char is ASCII `A-Z`, `a-z`, `0-9`, `_` or `-` and the length is 1..32 (update the
header comment at `src/data/include/kr/data/campaign_info.hpp` that lists the nullopt causes); add CHECK_FALSE cases
in `tests/data/campaign_test.cpp:45-55` for ids `../x`, `a/b`, `a\b`, `C:x`, and one with a NUL byte. Defence in
depth (optional): `campaignProgressPath` could assert `path(id).filename() == id`.

[minor] src/content/src/campaign_catalog.cpp:87-111 — two campaign folders whose `info.cmp` share an id are both
listed. — Failure scenario: a custom campaign reusing `TSK` shares `Saves/Campaigns/TSK.txt` with the original, so
winning its mission 5 unlocks mission 6 of the original; `Menu::recordCampaignWin` (menu.cpp:52-55) resolves a
save's id to whichever folder sorts first. — Fix: in `CampaignCatalog::scan`, after the sort, drop (and log) an
entry whose id equals an earlier one's, keeping the first by folder name; add a temp-dir test to
`tests/content/` (see missing test 5).

[minor] src/content/src/scenario_parse_expect.cpp:282-283 — `forHand` accepts 0..255 and is never bounded to
`kMaxPlayers`; the fog accessors treat a hand >= 16 as "no fog" (`seenHouses`/`exploredBits` empty,
`seenTileAt` null, `seenVertex` live; fog.hpp:153-176, world.hpp:284-287). — Failure scenario: a scenario author
writes `"forHand": 16` meaning the 17th hand or a typo of 1/6; `explored: true` / `visible: true` (assuming
`isExplored`/`isVisible` follow `exploredBits`) or `seenHeight` live pass for the wrong reason, so the test checks
nothing. The test harness only, no shipped path. — Fix: change the upper bound at :282-283 from
`std::uint8_t{255}` to `static_cast<std::uint8_t>(sim::kMaxPlayers - 1)` (or check in scenario_expect.cpp next to
the hand check at :168); add an error case to the scenario expectation parse tests.

[minor, uncertain] src/content/src/mission_ai.cpp:57, :114 — AI positions (`SET_AI_START_POSITION`,
`SET_AI_DEFENSE`, `SET_AI_ATTACK POSITION`) are accepted with `containsVertex` (`x <= width`), while they are tile
coordinates (`positionTile`, classic_controller.cpp:44) and the scenario path rejects `x >= width`
(scenario_build.cpp:358-360). — Failure scenario: a mission with `!SET_AI_DEFENSE <width> 10 ...` keeps a defence
position no group can reach; `canGroupWalkTo` refuses the walk (classic_controller.cpp:403), so the position is
never filled and the AI keeps its slot. No crash: nothing indexes with the tile. Uncertain because Remake's
acceptance rule (`TileInMapCoords` of the 1-based point) was not re-read for this audit; if it also admits the edge,
this is faithful. — Fix (if Remake rejects the edge): replace `containsVertex` with `containsTile` at :57 and :114
and add an edge case (`x == width` ignored) to `tests/content/mission_ai_test.cpp:25`.

Not a finding, noted: an `animalColors` key that names no unit type (minimap_settings.cpp:51) is accepted and
silently never drawn (minimap.cpp:421-426); a key check against the unit table at load would catch a typo in the
shipped data file.

## Part 2: tests, malformed input and round-trip

| Parser | Round-trip | Malformed input |
| --- | --- | --- |
| ai_setup (save bytes) | yes (ai_setup_test.cpp:69), old versions 1 and 2 (:113, :126) | partial (:83): unknown version, cut by one byte, trailing byte, army type 4, attack target 4, group type 4 |
| ai_tactics | n/a | yes (ai_tactics_test.cpp:15): missing, mistyped, unknown key |
| minimap_settings | n/a | yes (tests/game/minimap_test.cpp:278): missing keys, out of range, unknown key, bad colour |
| campaign_info | n/a (no writer) | yes (campaign_test.cpp:45): cut, padded, 65 missions, bad corner, empty |
| campaign_catalog | n/a | none (only the real install, campaign_kam_remake_test.cpp:27) |
| mission_ai | n/a | partial (mission_ai_test.cpp): off-map defence/start (:32, :35), out-of-range equip rates (:63), attack TYPE 7 (:119), hand out of range (:140) |
| mission_terrain CLEAR_UP / ADD_WEAPON | n/a | partial: ADD_WEAPON bad wares and amounts (mission_houses_test.cpp:386); CLEAR_UP only valid input (original_map_test.cpp:492) |
| scenario `"ai"` block | n/a | none found |
| scenario expectations (new rows) | n/a | not checked beyond existing scenario files |

Missing critical tests:

1. `tests/data/ai_setup_test.cpp` (case at :83): patch the defence count u32 (bytes 20..23 after start 4 + troops
   16) to `0xFFFFFFFF` and expect nullopt; same for the attack count; a direction byte of 8 and an attack type byte
   of 2 refused (both checks at ai_setup.cpp:79, :102 are untested).
2. `tests/data/campaign_test.cpp:45`: id validation after the major fix (`../x`, `a/b`, `a\b`, `C:x`, NUL); a node
   count larger than the bytes left; exactly 64 missions accepted.
3. `tests/content/mission_ai_test.cpp`: `SET_AI_DEFENSE` with direction 8, group 4, line 2, radius -1 each ignored;
   `SET_AI_ATTACK POSITION` off the map keeps the previous position; `TROUP_PARAM 4 ...` ignored; AI commands before
   any `SET_CURR_PLAYER` ignored.
4. Scenario load tests (`tests/content/scenario_load_test.cpp`): an `"ai"` block with an unknown key, an unknown
   troups group, `unitsPerRow` 0 and 256, a defence `at` outside the map, an attack with `position` but target
   `unit` (and the reverse), each an error with its path; one valid block reaching `map.aiSetups[hand]`.
5. `tests/content/campaign_catalog_test.cpp` (new, temp dir): a folder with a malformed `info.cmp` or a missing
   mission `.dat` is skipped; two folders with one id give one entry (after the minor fix).
6. `tests/content/original_map_test.cpp:492`: `CLEAR_UP` with a centre off the map and with a negative radius
   explores nothing.
7. Scenario expectation parse: `forHand` 16 is an error (after the fix).

## Handover

Nothing left of risk 3 in the listed scope. Not covered by either part (outside the brief): the mission script
tokenizer and `MissionCommand::param` integer parsing (unchanged since 627dc3c), and `scenario_parse_expect.cpp` /
`scenario_resolve.cpp` beyond the `forHand` and tile-bound checks cited above.
