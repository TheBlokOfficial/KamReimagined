# AU risk 1a: fog of war and PlayerView state, saved and hashed

Scope: `git diff 627dc3c main` of `src/sim/src/fog.cpp`, `src/sim/include/kr/sim/fog.hpp`,
`src/sim/src/player_view.cpp`, `src/sim/include/kr/sim/player_view.hpp`, and their save and hash paths
(`src/sim/src/world_save.cpp`, `World::hashState`, `src/content/src/save_file.cpp`). Design: ADR-0029.

Verdict: **approve with fixes**: 0 blocker, 0 major, 3 minor. The missing critical tests are listed below.

## Summary of the state map

Save, load and hash share one description. `World::hashState` (world_save.cpp:554-557) runs `World::visit` with a
`HashArchive`, the same `visitFields` that save and load use, and the fog goes through `FogState::visit`
(world_save.cpp:455-459). So a field that is saved is always hashed too. The question is only whether a field is
visited at all.

| FogState member | Kind | Saved / loaded / hashed | Note |
|---|---|---|---|
| `m_width`, `m_height` | map size | not visited; rebuilt from the loaded terrain (world_save.cpp:456) | terrain is saved |
| `m_mode` | state | yes (fog.cpp:813-814) | |
| `m_knowsAll` | state | yes (fog.cpp:815-816) | test at world_save_test.cpp:387 |
| `m_explored[hand]` | state | yes, raw bytes with size (fog.cpp:825-828) | only in-map bits are ever set (fog.cpp:264, 279-283, 320-325) |
| `m_unitSources`, `m_houseSources` | state | yes (fog.cpp:829-830, 571-597) | sorted by slot, checked |
| `m_seenHouses[hand]` | state | yes (fog.cpp:831-833, 599-631) | type bound: world_save.cpp:459 |
| `m_seenTiles[hand]` | state | yes (fog.cpp:834-837, 634-669) | |
| `m_seenVertices[hand]` | state | yes (fog.cpp:838-841, 673-709) | |
| `m_viewers[hand]`, `m_viewerHands` | derived | cleared on load (fog.cpp:817-822), rebuilt by `rebuildViewers` (world.cpp:170, from `rebuildCaches` at world_save.cpp:534) | proof below |
| `m_receivers`, `m_feeders` | derived | rebuilt from `m_enemies` (saved, world_save.cpp:167-172) by `setReceivers` in `rebuildViewers` | minor 1 |
| `m_viewChanged[hand]` | per-tick scratch | not saved; a fresh `FogState` on load (world_save.cpp:456) | written and read in step 10a of one tick only (world.cpp:993-994, plan.cpp:243) |
| `m_scratch`, `m_unitStamps`, `m_houseStamps` | caches | not saved | pure functions of radius and house plan (fog.cpp:191-219) |

`PlayerView` (player_view.hpp:93-94) holds only a non-owning `const World*` and the hand. It has no state of its own.
- Its one read of unsaved data is `World::lastEvents()` (`m_events`, world.hpp:1530, "never saved or hashed"), in
  `forEachAttackOnOwn` (player_view.cpp:114-126). This is safe. Controllers run inside `runCommandTick` right after
  `World::tick()` (command_loop.cpp:19-25), before any point where a save can happen. Whatever they queue sits in
  the saved pending queue (world_save.cpp:509-523). `startCommandLoop` is not run again after a load
  (command_loop.hpp:34-35). So no controller ever reads the events of a tick that ran before a load.
- `aiRandom` is keyed by the saved seed and tick (player_view.cpp:153-159).
- Every iteration goes in pool slot order.

### Why the rebuilt viewers equal the live ones

1. Live invariant: every `update` subtracts the stamp of each old row and adds the stamp of each new row
   (fog.cpp:333-359). Between updates, `m_viewers[h][t]` is therefore the number of rows in
   `m_unitSources ∪ m_houseSources` with hand `h` whose stamp covers `t`.
2. `rebuildViewers` (fog.cpp:519-535) adds the stamp of every saved row once, without reveal. The stamps are pure
   functions: `unitStamp(radius)` and `houseStamp(type, radius)`, from the immutable house-type table. So it gets
   the same counts. Addition commutes, so the order of the rows does not matter.
3. `m_viewerHands[t]` bit `h` is `viewers > 0` after the last write of `t`, in both paths. A plane that was never
   allocated stays empty after the load, where the live one may be all zeros. Every reader treats the two the
   same (`isVisible` fog.cpp:150, `viewSeers` fog.cpp:454).
4. The receivers are `fogReceivers()` (world.cpp:860-866), a function of the saved `m_enemies`. Today alliances
   change only during mission assembly, before `startFog` (original_map.cpp:499 inside `populateWorld`,
   world_assembly.cpp:486 before :497). So the receivers of the last step 10a equal those rebuilt at load.
5. Checked: a debug assert at world.cpp:1049 and the tests fog_test.cpp:157 and :173.

Caveat: `viewers` is a `uint16` counter. Past 65535 overlapping sources of one hand on one tile it wraps, and step
3 could then differ by order. This cannot happen with real unit caps, so it is not listed as a finding.

### Item 2 (determinism hazards)

None found in fog.cpp, fog.hpp, player_view.*:
- no `float` or `double`;
- every member has a default initialiser (fog.hpp:42-102, 271-292);
- no hashed containers;
- every walk is in slot, tile, vertex or hand-bit order;
- no address-dependent order. `seenHouseAt` returns the first record in (slot, generation) order.

### Item 3 (save-format versions)

- `kWorldSaveVersion` went from 80 to 91 in the range. Every fog layout change has its own version and fingerprint
  in the history at tests/sim/world_save_test.cpp:372-381 (81 S1, 82 per hand, 83 seenHouses, 84 seenTiles,
  85 seenVertices, 89 knowsAll).
- An old save is rejected as `Incompatible` (save_file.cpp:297-306). This is the ADR-0024 policy: no migration.
  It is safe because nothing is half-read.
- The empty-table layout is fingerprinted by the sample rows under `SchemaArchive` (fog.cpp:586-590, 619-622,
  653-656, 690-693).
- The container version went from 1 to 6 for AI controllers and session fields. These are not fog, and they are
  not audited here.

## Findings

[minor] src/sim/src/world.cpp:831-841: `World::setAlliance` changes `m_enemies` but leaves the fog's derived
`m_receivers` and `m_feeders` alone. Those refresh only at the next step 10a (fog.cpp:364) or at a load
(world.cpp:170).
- Failure scenario: something calls `setAlliance` after `startFog`, for example a future mid-match alliance (see
  the comment at fog.hpp:148-149), an editor, or a test, and the game is saved before the next tick. The live
  world still answers `isVisible` and `knowsHouse` with the old receivers during steps 1-9 of the next tick
  (combat_detect.cpp:124, combat_fight.cpp:187, group_order.cpp:212/259/348). The loaded world uses the new ones.
  The state hash matches at the save, because the receivers are not hashed, and then diverges.
- Latent today: the only caller is original_map.cpp:499, before `startFog`.
- Fix: at the end of `World::setAlliance` (world.cpp:840), add
  `m_fog.rebuildViewers(m_houseTypes, fogReceivers());`. It rebuilds the receivers exactly as a load does, and the
  viewers do not depend on the receivers. Or add a public `FogState::setReceivers` and call that, which is
  cheaper. Pin it in tests/sim/fog_test.cpp: set an alliance after `startFog`, then save and load, then tick both
  worlds once with an attack-unit order from the newly allied hand, and expect equal hashes.

[minor] src/sim/src/world_save.cpp:533-535: a load never checks the source table against the explored planes.
`viewersMatchSources` (fog.cpp:537-558) runs only as a debug assert every `kOccupancyCheckInterval` ticks
(world.cpp:1049).
- Failure scenario: a corrupt or crafted save has a source row whose stamp covers tiles that its hand has not
  explored. After the load, `isVisible` is true where `isExplored` is false. The order gates that test
  `isExplored` and then `isVisible` (group_order.cpp:209-212, barracks.cpp:89-93) take paths that a real game
  never reaches, and a debug build asserts on the next check tick.
- Fix: in `World::visit`, after `loaded.rebuildCaches();` (world_save.cpp:534), add
  `ar.check(loaded.m_fog.viewersMatchSources(loaded.m_houseTypes));` so the load fails as corrupt. Its "every
  viewed tile is explored" half is the useful part. Optionally check that each unit row's hand equals its unit's
  owner while the pools are loaded.

[minor] src/sim/src/world_save.cpp:454: the comment says "viewers are rebuilt by visit()". `FogState::visit` only
clears them (fog.cpp:817-822). The rebuild happens in `World::rebuildCaches` (world.cpp:170), called at
world_save.cpp:534. A reader could think `visit` alone gives a usable `FogState`, for example in a tool that loads
only the fog.
- Fix: change the comment to "viewers are cleared by visit() and rebuilt by rebuildCaches()".

## Weak existing tests

tests/sim/fog_test.cpp:150-184 compares `hashOfState(loaded) == hashOfState(world)` straight after the load. Save
and hash share one `visit`, so this equality holds by construction. The useful assertions there are
`viewersMatchSources` and the per-tile `isVisible` and `isExplored` comparison. No test resumes ticking after a
load with dynamic fog. Also, `walkedWorld` and `chainWorld` probably hold no `seenHouses`, `seenTiles` or
`seenVertices`. Not verified, but no save test in tests/sim reads those memories (the only hits are the version
comments). The not-weakened-to-pass rule is not violated.

## Missing critical tests

1. **Dynamic-fog mission continuation** (tests/content/mission_determinism_test.cpp). `loadMission()` (line 69)
   calls `buildWorld` with the default `FogMode::Classic` (world_assembly.hpp:113). So the only long run with a
   save in the middle never exercises dynamic viewers, memories or `viewChanged`.
   - Add a `[slow]` case, or a parameter on the existing one, that builds with `sim::FogMode::Dynamic`.
   - Assert that runs A, B and the resumed run have equal hashes at every `kHashEvery`.
   - Assert at the save tick that some hand has non-empty `fog().seenHouses`, `seenTiles` and `seenVertices`, so
     the memory paths are live.
2. **Fog memories survive save and load and keep evolving alike.** Two parts:
   - Following ADR-0017, add a scenario save-and-reload step first ("missing scenario vocabulary is added
     first"). No scenario has one today; grep finds no `reload` in tests/data/scenarios or src/content/src.
   - Then put a reload in the middle of fog_dynamic_seen_house.json, fog_dynamic_seen_tile.json,
     fog_dynamic_seen_height.json and fog_dynamic_plan_recheck.json. Their existing expectations after the
     reload must still pass, and the runner should compare the state hash with an unreloaded run at the end.
   - Until that vocabulary exists, a fallback in tests/sim/fog_test.cpp: build a dynamic world with one entry of
     each memory kind, save and load, tick the original and the loaded world N ticks with the same commands, and
     `CHECK` equal `hashOfState` every tick plus `viewersMatchSources` on the loaded one.
3. **A dynamic save taken mid-match with a house source.** Load it and tick both worlds across a tick where a
   seen enemy house dies or a worker leaves its house. This covers the `-old +new` rows of `diff` against the
   rebuilt counts, and `updateSeenHouses` erasing a record (fog.cpp:511-516) after the load.
4. **Fog load parser rejects bad tables** (tests/sim/world_save_test.cpp): saves and formats are critical
   per CLAUDE.md. A patched save must give a load error for each of:
   - a seen-tile row on an unexplored tile;
   - unsorted or duplicate source rows;
   - seen-house rows in Classic mode;
   - an explored plane of the wrong size;
   - `knowsAll` bits past `kMaxPlayers`.

   No such cases exist today. The parser checks are at fog.cpp:594-595, 626-629, 665-667, 706-707, 814-816 and
   827.
5. If the finding 1 fix lands: a save and load after a post-start `setAlliance`, then one tick, gives equal
   hashes (see finding 1).

## Not audited here

- AI controller state (`saveState` / `restoreController` in the `ai` module).
- The non-fog session and container fields of save_file.cpp.
- The other `sim` state fields.
