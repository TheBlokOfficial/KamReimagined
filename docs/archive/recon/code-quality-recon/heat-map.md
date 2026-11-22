# Code heat map: order of the refactor cuts (commit 773e081)

Source: `build/heat-map/` (lizard, regex state-access scan, git history of `src/`, 535 commits). Matrix numbers are
heuristic (regex, no type resolution; a member name can match an unrelated local struct). Function and git numbers are
exact. The README the brief names is absent from `docs/archive/recon/code-quality-recon/`; the notes there were used directly.

**Hottest places.** Hotspot score is commits times total CCN. `world.cpp` scores 133824 (136 commits, CCN 984, 2220
NLOC, 118 functions), seven times the runner-up. Then `scenario_file.cpp` 18720, `application.cpp` 16146,
`game_input.cpp` 13156, `group_order.cpp` 12095, `unit.hpp` 11172, `house_work.cpp` 10710, `unit_walk.cpp` 9504.
`world.hpp` (166 commits) and `world_save.hpp` (74) are the most-changed files overall. The 119 functions with CCN > 15
are dominated by parsers and switch-like dispatchers, not by simulation logic.

**Largest functions.** Two parsers in `data` (`readExpect` 494 NLOC, `readOrder` 429, CCN 172 each) lead. In `sim`:
`updateLogistics` 325, `updateDeliver` 291 (CCN 131), `World::visitFields` 234 (the save/load visitor, in
`world.cpp:2326`), `updateFieldWork` 167, `updateBuilderAssignment` 154, `destroyHouse` 138. In `game`/`ui`:
`HousePanel::apply` 313 (CCN 100), `housePanelModel` 263, `GameInput::updateUi` 254, `checkHouse` 201.
Inside `world.cpp` the weight sits in four blocks: invariant checks (`housesMatchTerrain`, `unitsMatchGroups`,
`handStatsHold`, `deliveriesMatchHouses`, about 330 NLOC), the save visitor (`visitFields`+`visit`, about 255), the
delivery ladders (`openDelivery`..`openBuilderDelivery`, 1024-1135) and enter/leave/evict/destroy (1633-2086).
`application.cpp` is hot from churn (78 commits), not from complexity (CCN 207): its mass is `parseCommandLine` (128
NLOC), `runApplication` (79), `loadStartupAssets` (57), `resolveMapPath` (48).

**Duplicates.** Total rate is only 1.68% (62 blocks), so lizard shows little; it misses the copies the recon names
because they are short or differently spelled (`isIdle` x5, ~22 inline door formulas, the enter-house handshake, the
three ladders). Blocks that matter:

| block | lines x copies | status |
|---|---|---|
| `game_input.cpp` 327-345 / 345-362 (Store vs Barracks arms) | 19 x2 | named in game-shell.md |
| `game_input.cpp` 422-435 / 455-468 (school vs barracks chooser) | 14 x2 | named in game-shell.md |
| `scenario_file.cpp` 703-810 (per-keyword parse boilerplate) | 4-5 x 8-9 | matches scenarios-and-missions.md ("6-7 edit places per keyword") |
| `scenario.cpp` 903-998 (`handCommandFor` arms) | 3-6 x 9-14 | new |
| `application.cpp` 819-862 (option arms in `parseCommandLine`) | 7 x4 | new |
| `barracks.cpp` 145-159 / `world.cpp` 731-745 | 15 x2 | new, a copy between `sim` files; check first |
| `world.cpp` 867-873 / 886-892 (`addInputWares`/`addOutputWares`), `apply` overloads 1293-1385 | 3-7 x2-6 | new, minor |
| `data/*.cpp` readers (house_types, ware_types, map_object_rules...) 10-23 lines x2-5 | | partly the `orderById`/`checkUnique` copy in ui-render-data.md |

**State access (heuristic).** `World` 56 members, 31 written outside the class; `House` 45 members, 38 written; `Unit`
26, all written.

- Written from many files: `House::x/y` 19 files (74 sites; probably inflated by same-named locals), `Unit::action` 18
  (67 sites), `Unit::tile` 15, `Unit::task` 14, `Unit::direction` 13, `World::m_logisticsDirty` 12 files / 35 sites but read
  in 1 (pure write-only flag: the cleanest single-point cut), `Unit::type` 11, `Unit::animStep` 10, `Unit::thought`
  9 files / 34 sites, `House::type` 10, `House::owner` and `Unit::owner` 9, `World::m_units` 7, `m_handStats` 5 writers
  (a stats sink), `m_houses` 5.
- Files touching many members: `world.cpp` 115 (all 48 World members it can see), `house_work.cpp` 44, `deliver.cpp`
  40, `scenario_expect.cpp` 36 (read-only), `unit_walk.cpp` 33, `barracks.cpp` 32, `inn.cpp` 32, `plan.cpp` 29. Readers
  `house_panel.cpp` (game) and `scenario_expect.cpp` each read 24 `House` members: `WorldView` needs per-role read
  views, not one flat struct.
- Natural clusters (members with 1-2 writer files, many readers): market (`marketFrom/To/Amount/Out/OutReserved/
  InFlight`, read by panel, deliver, delivery_target, scenario code); school (`schoolQueue`, `trainingStart`,
  `recruits`, `notAcceptRecruit`); barracks (`rallyPoint`, equip/`order`); inn (`eaters`); farm (`beastAge`,
  `woodcutterMode`); delivery policy (`deliveryMode`, `pendingMode`, `modeAt`, `notAccept`, `notTakeOut`). Writers are
  the role's own file plus `world.cpp` and the panel command path, which supports house-role state outside `House`
  (step 6) and shows `world.cpp` is the writer to remove first (writer identity inferred from the matrix, not verified
  cell by cell).
- `World` members with 0 writers (about 14: `m_houseTypes`, `m_unitDefinitions`, `m_passabilityRules`, `m_treeRules`,
  `m_houseEconomy`, `m_fieldStages`, `m_wares`, `m_marketRatios`, `m_wareDistribution` and similar) form a const
  rules bundle for `WorldBuilder`. About 15 members have one touching file (`m_enemies`, `m_houseUnlocked`,
  `m_houseLocks`, `m_unitChoices`, `m_distribution`, `m_pending`, growth wheels, pathfinder, lane members): move first,
  no coupling.

**Co-change (hidden coupling).** `world.hpp`+`world.cpp` 105 commits, `world.hpp`+`world_save.hpp` 62,
`world_save.hpp`+`world.cpp` 56, `unit.hpp`+`world.hpp` 56, `world.hpp`+`unit_walk.cpp` 49, `unit.hpp`+`world.cpp` 39.
Every new state field touches header, implementation and save layout together; `world_save.hpp` also co-changes with
`command.hpp`/`command_codec.cpp` (18) and `rng_domain.hpp` (12). `application.cpp` pairs with `game_input.hpp/.cpp`
(18/17) and `game_session` (11): the shell and input glue change as one. `house.hpp` pairs with `command.hpp` (12) and
`command_codec.cpp` (11): the panel-command path is a hidden coupling of House fields.

## Recommended order

**Step 4 (cuts and helpers, no format change)**

1. `markLogisticsDirty()` in one place (12 files, 35 sites, 1 reader): tiny, lowest risk, removes the stale-flag bug
   class; do first and make a hash-equality test the safety net for all later cuts.
2. `doorOf(House)` and `isIdle` into one header (about 22 and 5 copies): small, mechanical.
3. `world.cpp` cut A: move the save visitor (`visitFields`, `visit`, about 255 NLOC) and the four invariant checks
   (about 330 NLOC) to `world_save.cpp` and `world_check.cpp`. Biggest NLOC and complexity drop for lowest semantic
   risk (no logic change), and it removes `world_save` from the world.cpp co-change loop.
4. Shared "go inside a house" sequence (walk to door, enter, step out, wait idle) from the variants in `deliver.cpp`,
   `inn.cpp`, `school.cpp`, `house_work.cpp`, `build_task.cpp`, `citizen_home.cpp`; about 150 lines removed. Medium
   risk (timing), so after cut A so tests localise failures.
5. `world.cpp` cut B: house lifecycle (`enterHouse`..`destroyHouse`, 1633-2086, about 450 NLOC) to `house_life.cpp`,
   fields (1510-1599) to `field_ops.cpp`, command `apply` overloads (1303-1421) to `world_commands.cpp`.
6. `application.cpp`: `parseCommandLine`+`resolveMapPath`+option arms (about 200 lines, with the new 4-copy block) to
   `command_line.cpp`; `loadStartupAssets` and loaders to `startup_assets.cpp`. Low risk, independent of `sim`; can run
   in parallel with 3-5.
7. Small copy fixes: `barracks.cpp`/`world.cpp` 15-line copy, `game_input.cpp` Store/Barracks and chooser arms.

**Step 5 (system-owned state)**

8. Const rules bundle plus `WorldBuilder` (the 14 members with no writers, `World::World` 64 NLOC,
   `rebuildCaches`): lowest risk of step 5, and it fixes the load path that caused past save bugs.
9. Single-owner members (about 15) into their system structs (growth, lanes, enemies, unlocks, distribution).
10. `m_deliveries`/`m_foodDemands` (3-4 writers) into a logistics struct; `m_handStats` into a stats sink with an
    append-only interface (5 writers).
11. `WorldView`: first for `house_panel`, `scenario_expect`, `unit_sprites`, `game_input` (the read-only heavy
    consumers), then narrow `Unit` writes (`thought`, `animStep`, `action`) behind helpers. `House::x/y` and
    `Unit::tile/action/task` last (18 writers; value is small, churn large).

**Step 6 (typed targets, roles, scenarios)**

12. Typed delivery target replacing the ladders in `world.cpp:1024-1135`, `deliver.cpp:103-339` (97 predicate uses in
    10 files). Unlock value is high but `updateDeliver` is CCN 131, so only after steps 3 and 4.
13. House-role state out of `House` (market, school, barracks, inn, farm clusters above): changes save format, so last
    among sim cuts, with an ADR.
14. Scenarios as a library with a vocabulary table: `readOrder`/`readExpect` (923 NLOC, CCN 172 each),
    `scenario_expect.cpp`, `scenario.cpp`. Does not touch the hash.

**Where the data refines the roadmap.**

- Step 4's `world.cpp` item is really two cuts, and the save visitor plus checks should go first; `application.cpp` is
  low-complexity and cheap, so it should not delay `world.cpp`.
- Step 6's scenario library is the #2 hotspot (`scenario_file.cpp`) and independent of `sim` state, so it can run in
  parallel with steps 4-5 instead of last; this is an open decision for the owner (ordering only, not behaviour).
- Roadmap treats the dirty flag as a helper; the data supports it as the very first cut (write-only, 12 files).
- Step 5 pays most where `World` rules and single-owner members move, not in the high-writer `Unit` fields; do not
  aim to remove `Unit::action` writers wholesale.
- `game_input.cpp` (#4 hotspot, 254-NLOC `updateUi`) and `house_panel` (`ui` 313 NLOC, `game` 263) have no roadmap
  step; both come back with step 6's role interface (`panel(model)`) and should be listed there.
