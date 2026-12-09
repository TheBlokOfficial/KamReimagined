# F1 handover (fog order refusal), branch `feat/sim-fog-order-refusal`

## Done (WIP commit on the branch; builds warning-free in `build/fog`)

- sim: `World::canOrderWalk` false on a tile the owner has not explored (`FogState::isExplored`, the same test as
  `WorldBuildInputs::revealed` for plans: a tile is explored once any corner is revealed). `apply(OrderGroupWalk)` drops
  a Player-source walk onto such a tile (Ai via controller and Mission via events/missions call `orderGroupWalk`
  directly, exempt). `canSetRallyPoint` false on unexplored tiles (source-independent; the AI never sets one).
  Comments in `world.hpp` updated.
- game: `GroupMarch::refusesWalk` (new, `group_march.hpp`) + `GameInput::updateMarch` plays `kSoundCantPlace` on a
  refused right press (black fog, or a tile without house/other-hand unit that `canOrderWalk` refuses: mountain, water).
  `walkOrder` now treats a Fenced/Digged lock (enemy site) like a House lock, so a press on a site attacks it on
  release instead of starting a walk. `attackTargetAt` returns nothing on an unexplored tile.
- Classic fog: tiles are black until a source reveals them, so the rule is NOT a no-op there.
- Tests added and passing: `fog_dynamic_unexplored_walk.json` (rewritten: walk/rally refused, group never moves),
  `fog_dynamic_partly_explored_walk.json` (vertex rule, (16,4) accepted, (17,4) refused),
  `fog_mission_walk_unexplored.json` (classic; event walk applied, player walk dropped); game tests in
  `tests/game/group_march_spec_test.cpp` (Scene world now `withMapExplored`; new refusal case) and
  `tests/game/group_attack_test.cpp` (black-fog click gives nothing; grey house via record gives
  OrderGroupAttackHouse). The grey-house attack is UI logic, so it is a game unit test, not a scenario.
  README canOrderWalk row updated.

## Not done: scenarios broken by the rule (player walks into the black)

Filter run `-Filter "fog|GroupMarch|attackTargetAt|[Ss]cenario|walk|rally"`: failing scenario files (besides the
known bugs march_mountain_detour, march_column_pass):

1. Not about fog, add `"explored": "all"` (README line 81 endorses it): `archer_retreat.json`, `march_obstacle.json`.
2. Fog memory scenarios whose first walk goes into the black: replace that player walk order with a timed mission
   walk event (Mission source, exempt), group named by its start tile, e.g.
   `"events": [ { "when": { "time": { "op": ">=", "ticks": 5 } }, "do": [ { "walk": { "group": [29, 4], "to": [4, 4], "facing": "W" } } ] } ]`
   and remove the order. Later walks back onto explored ground stay player orders.
   - tick 5, start (29,4) -> [4,4] W: `fog_dynamic_seen_field`, `fog_dynamic_seen_height`, `fog_dynamic_seen_tile`
   - tick 5, start (30,7) -> [4,4] W: `fog_dynamic_plan_recheck`
   - tick 5, start (31,5) -> [8,3] W: `fog_dynamic_plan_view`, `fog_dynamic_grey_walk_blocked_live`
   - tick 5, start (5,5) -> [34,5] E: `fog_dynamic_grey_walk_remembered`, `fog_dynamic_seen_house`,
     `fog_dynamic_unit_leaves`, `fog_dynamic_ghost_attack_walks`
   - tick 200, start (4,5) -> [24,5] E: `fog_attack_needs_known_house` (the group is at its start tile then)
   - tick 5, start (2,5) -> [16,5] E: `fog_unreachable_walk_lake` (description: the replacement holds for every
     source; now shown with a mission walk, since a player may not order into the black)
   Update each description sentence that says the player walks there. Check the event fires before the old tick+1
   timing matters (event at slot 15b of tick N, walk from N+1, same as a player command at tick N).
3. Then run the full quick suite (`tools/check.ps1 -BuildDir build/fog`): C++ tests that apply `OrderGroupWalk` or
   `SetRallyPoint` on hand-built worlds without fog (`pending_view_test.cpp:123`, `world_save_test`,
   `mission_determinism_test`, `state_hash_dump_test`, `scenario_run_test`) may fail; fix with `withMapExplored`
   (tests/support/fog_setup.hpp) where the test is not about fog.
4. Commit as `feat(sim): ...` and `feat(game): ...` (or amend the split), formatted (clang-format).
