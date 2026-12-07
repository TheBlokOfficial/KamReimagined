# AU fix slice S3a (save path): handover

Branch `fix/content-au-save`. Stopped at the context budget; state below is committed on the branch.

## Done

- `save_file.cpp` decodeControllers: a repeated controller hand fails the read (`Corrupt`); 3-parsers Part 1 finding 3.
- `save_file.cpp` loadSave: a command log whose last entry tick is >= the loaded world's tickCount is `Corrupt`
  (1b Remainder minor "history"). The optional snapshot loadWorld check was not added (costs a second world load).
- `controller_set` restoreControllers now returns `std::optional` and takes the world: empty on a part the factory
  cannot build, a repeated hand, or a hand whose `World::handController` is not `Ai`. `Shell::loadMatch` calls it
  after loadSave and fails the load ("cannot load") on empty, then passes the built vector to enterMatch;
  `RestoredStart::controllers` removed. Callers updated: controller_save_test (hand 0 set to Ai in both runs),
  scenario_files_test, mission_determinism_test.
- New test case "Controllers that do not restore who plays fail the restore" (controller_save_test.cpp) = 1b
  missing test 2.
- 1b Findings #3 (AI reading UnitAttacked across a save): verified by code, no loss. The controllers run inside
  `runCommandTick` right after `World::tick()` (command_loop.hpp `controllers` step), a save happens only between
  calls, and `World::tick()` clears `m_events` first (world.cpp:969); a loaded match does not rerun the start pass.
  So no save point lies between a tick's events and the AI's read. No code change; a long-run test with a save on a
  UnitAttacked tick would pin it (not written).

No byte layout change: `kSaveContainerVersion` stays 6 (only stricter reads).

## Not done (start from the branch tip)

1. 1b Remainder minor: overlapping mission houses. In `original_map.cpp` populateWorld before `insertBuiltHouse`,
   skip a house whose type is out of range, or a plan tile (non-None) is off the map (`terrain().containsTile`) or
   already locked (`terrain().lockAt != None`); count it in `failures.houses` (the stderr warning is the note).
   Remake: `KM_Terrain.pas:4810` CanPlaceHouseFromScript (also requires a 1-tile inset and a free ring; not adopted
   by the finding). Then 1b missing test 3 in tests/content (two overlapping SET_HOUSE, second skipped). Check the
   mission_determinism tests still pass (a shipped mission with overlap would change).
2. 1b Findings minor 2 (hungerTimer range check) is in `src/sim/src/world_save.cpp`; the brief scoped "Remainder"
   only, so it was not touched; 1b missing tests 3/4 of "Findings" belong with it.
3. 1b Remainder missing test 4: Dying house with a stray House lock on one plan tile is rejected by loadWorld; the
   B-026 case for a Fenced and a Wood site. New test cases in tests/sim/world_save_test.cpp (see the B-026 case at
   :501 and the site lambda at :1003).
4. 1b Remainder missing test 5: save_file_test, a command log entry at the saved tick -> `loadSave` Corrupt.
5. 3-parsers missing tests 1-3: patch `deletedCount`/`noticeCount`/controller `count` past the bytes left ->
   Corrupt; truncation at each block boundary -> Corrupt; duplicate controller hand -> Corrupt.
6. B-061: a container layout test. Proposal: write a fixed `SaveFile` (every vector one entry, opaque world and
   snapshot bytes, header worldVersion fixed) with `writeSave`, hash the bytes with the 4 container-version bytes
   (offset 4..7) masked, and keep a table of `{version, fingerprint}` rows from 6 on in save_file_test; newest row must
   equal the current hash and `kSaveContainerVersion`. Update `docs/architecture/saves.md:52-57` and delete B-061
   from `docs/backlog.md`.
