# Movement revert map: B1 and dormant mode

Pinned to 659e935 (main). Read-only mapping; nothing was built or run. Line numbers are of this commit.

## 1. B1 revert: slot trade (#28)

Goal: a member reaching a slot held by a standing mate pushes it like any other unit (Remake). Removes
`tradeTargetsWithStanding` and the saved `MemberOrderTask::traded`.

**Call site** `src/sim/src/unit_interaction.cpp:413-416` (inside `World::tryPush`, after `enemyBlocksPush`, before the
`shieldLeader` branch): delete the whole `if`.

```cpp
        if (tradeTargetsWithStanding(m_groups, context.id, context.unit, context.walk, context.opponentId,
                                     opponent)) {
            return InteractionResult::Wait;
        }
```

**Function** `unit_interaction.cpp:176-215` (comment 176-182, body 183-215), anonymous namespace: delete. It is the
only user of `assignmentCost` in this file (check the include of `kr/sim/formation_assignment.hpp` stays needed
elsewhere; `assignGroupSlots` uses `assignMembersToSlots` in group_order.cpp). Key lines inside it:

```cpp
        190:  if (walk.status == InteractionStatus::Pushed || walkerOrder == nullptr || walkerOrder->traded ||
        191:      walker.group != standing.group || groupOnSlot(groups, standing) == nullptr ||
        203:  std::iter_swap(walkerAt, standingAt);   // swaps group.members entries
        209:  walkerOrder->traded = true;  210: standingOrder.traded = true;
```

**Field** `src/sim/include/kr/sim/unit.hpp:350-353` (decl + comment) and `unit.hpp:390` (`ar.value(self.traded);` in
`MemberOrderTask::visit`). It is the last field of the visit: removing it changes the layout, so a save-version bump
(section 5).

**Writers of `traded`** (all designated initializers, delete the `.traded = ...` line and the comma before it):
- `src/sim/src/group_order.cpp:357` (`orderGroupAttackHouse`), `:402` (`orderGroupStorm`), `:611` (`orderMember`),
  `:915` (group attack-unit member order, ~896-915).
- `group_order.cpp:590-591` in `orderMember`, delete these two lines:

```cpp
        // A correction resends the same slot, so the member that traded on the way still trades no more.
        const bool traded = correction && previous != nullptr && previous->traded;
```

- `group_order.cpp:619-629` `takeMemberOrder`, delete the reset block 621-626 (comment + `if` that sets
  `order->traded = false`). Line 627 then reads `order == nullptr || order->pending == PendingOrder::None || ...`.
- The `correction` parameter of `orderMember` (world.hpp:969) carries only `departTick` and `traded`; after both are
  gone `correction` and `previous` are unused. Callers pass it: grep `orderMember(` (not read in this map, since
  group_order.cpp:548 passes `false`; the correction caller is the pushback path in `updateGroups`, unverified).

**Test** `tests/sim/slot_trade_test.cpp` (whole file, 3 cases at lines 165, 192, 197): delete; remove
`sim/slot_trade_test.cpp` from `tests/CMakeLists.txt:101`. Its helper checks only the trade, nothing else lives there.

**Docs** (Polish): `docs/design/deviations.md:42` (table row 28) and `:301` section `#28 Zamiana slotow w oddziale`
-> mark withdrawn/reverted; `docs/decisions/README.md:15` mentions `standard2 (#28)`.

## 2. Dormant alternative mode

Flags (all false): `assets_src/units/movement.json:24-30`. Numbers used only by them: `laneOffPenalty`, `laneWidth`,
`leaderSwapAfter`, `rowDepartGap`. `orderDoneEvery` is live (group_order.cpp:718), keep.

**Data**
- `assets_src/units/movement.json:24-30`: remove the 7 keys (`lanes` ... `rowDepartGap`); the `"greedySwapPasses": 4,`
  line keeps no trailing comma.
- `src/data/include/kr/data/movement_rules.hpp:85-96`: remove the 7 `GroupRules` members and comments.
- `src/data/src/movement_rules.cpp:120-121` (key list: drop `"lanes" ... "rowDepartGap"`) and `:135-143` (the 7 reads;
  `greedySwapPasses` read becomes the last `&&` term and ends with `;`). Sections are strict (missing/unknown key is an
  error), so JSON and parser change together.
- `tests/data/movement_rules_test.cpp:90-96`: four `errorOf` checks use these keys (`rowDepart` missing, `lanes` not
  bool, `rowDepartGap` range, `leaderSwapAfter` range 94-95, `shieldLeader` extra key at 96). Retarget the
  missing-key, wrong-type, range and extra-key checks to a live key (e.g. `turnStay`, `exactAssignmentMax`); do not
  just delete them (they are the only coverage of those parser paths for this section). Check line 70-96 context while
  editing.

**Sim, whole file** `src/sim/src/group_lanes.cpp` (154 lines): `World::planGroupLanes` (68) and
`World::laneMaskFor` (94-151). Delete; remove `src/group_lanes.cpp` from `src/sim/CMakeLists.txt:23`.

**Sim, pathfinder**
- `src/sim/include/kr/sim/pathfinder.hpp:92-105` `struct LaneMask` and `:114-116` `RouteQuery::lane`, `offLane`
  (`TileMask` above stays: `extraWalk` uses it).
- `src/sim/src/pathfinder.cpp:233`: remove the term `(query.lane != nullptr && !query.lane->isFree(next) ? query.offLane : 0) +`.
- `src/sim/src/unit_walk.cpp:142-143` in `World::planRoute`: remove the two designated initializers
  (`.lane = laneMaskFor(unit),` `.offLane = ...laneOffPenalty`).

**Sim, world.hpp**: `:964-975` (`groupMembersChanged` comment says "Clears the lanes"; see below), `planGroupLanes` and
`laneMaskFor` declarations; `:967-969` comment of `orderMember` about `rowDepart`; `:1169` comment mentioning lanes;
members `m_laneMask` (1359) and `struct LaneCache` + `m_laneCache` (1362-1378).

**Sim, group_order.cpp** (`src/sim/src/group_order.cpp`):
- `planRowDeparture` 93-123 (anonymous namespace): delete.
- `orderGroupFormation` 221-225: delete the `rules.rowDepart` block and the then-unused `before`, `standing`, `steps`
  locals if nothing else reads them (`steps`/`before` still compute `turned`; `standing` only feeds rowDepart).
- `issueGroupWalk` 528-530 (lane clears), 542-546 (`rules.lanes` / `planGroupLanes`; `slots` then unused except the
  call: `assignGroupSlots` return value may be dropped or kept).
- Lane clears also at `:327-331` (`orderGroupAttackHouse`: comment "Lanes and targets belong to one order" + 3 lines),
  `:377-379` (`orderGroupStorm`), `:524-530`, and the whole body of `World::groupMembersChanged` 575-579. After the
  lane fields go, `groupMembersChanged` is empty: remove it and its callers `src/sim/src/barracks.cpp:229`,
  `src/sim/src/unit_death.cpp:191`, declaration `world.hpp:964-966`. Verify nothing else is meant to be added there.
- `departTick`: `group_order.cpp:119` (inside planRowDeparture), `:348`, `:393`, `:602`, `:906` (initializers),
  `:589` (`const std::uint32_t departTick = correction && ...`), `:627` (`|| order->departTick > m_tick`, drop the
  clause), comment 615-617 ("A member whose row departs later ... waits for its tick too" -> drop sentence).
- `src/sim/src/group_combat.cpp:175`: `order.departTick = 0;` delete.
- `unit.hpp:329-330` (field + comment) and `:374` (`ar.value(self.departTick);`).
- `src/sim/src/pathfinder.cpp:53-57` comment and `:68-72`: `departTick <= view.tick` drops; see section 4 (`view.tick`
  may then be unused in `PathView`; check `pathfinder.hpp` `PathView::tick`).

**Sim, group.hpp** (`src/sim/include/kr/sim/group.hpp`): consts `kMaxLaneRoute`, `kMaxLaneOffset` (40-42), fields
`laneStart`, `laneRoute`, `laneOffsets` with comment (60-67), visit lines 112-131 (everything from `// World checks that
the route stays on the map.` to the `ar.check(self.laneRoute.empty() ? ...)`). Initializers: `src/sim/src/world.cpp:269-271`,
`src/sim/src/barracks.cpp:150-152`. `src/sim/src/world_check.cpp:34-46` `laneOnMap` and its use at `:165`.
(`world.cpp` has no other lane code; the brief's "lane masks in world.cpp" is only the `insertGroup` initializer.)

**Sim, unit_interaction.cpp**
- `groupOnSlot` 128-138, `shieldedLeader` 140-147, `swapWithLeader` 149-174: delete (`groupOnSlot` is used only by
  these two and by the trade).
- `tryPush` 417-436: delete the `rules` local and the whole `if (rules.shieldLeader && shieldedLeader(...)) {...}`
  block (`kDoExchange` swap, inexact-order stop). Excerpt of the head:

```cpp
        const data::GroupRules& rules = m_unitDefinitions.group;
        if (rules.shieldLeader && shieldedLeader(m_groups, m_units, opponent, context.unit)) {
```

- `getOutOfTheWay` 817 (`const bool shield = ...shieldLeader;`) and 832-833: the `pushable` expression becomes
  `isPusher ? !pusherWasPushed : occupant != nullptr && occupant->tile == tile && isPushable(*occupant)` (as at the
  sibling use `unit_interaction.cpp:869`).

## 3. Tests and scenarios affected

- `tests/sim/slot_trade_test.cpp` (delete, B1); `tests/CMakeLists.txt:101`.
- `tests/data/movement_rules_test.cpp:90-96` (retarget).
- `tests/sim/world_save_test.cpp`: `kSaveVersions` table (244-333) is append-only; add `SaveVersion{73, <fingerprint>}`
  after row 72 (line 332). Fingerprint value: run the test once, it reports the new `worldSchemaFingerprint`. Rows 3
  and 18 mention lanes/traded only in comments; leave them. Also check the test file for any group/lane field in
  hand-built `Group{...}` initializers (grep for `laneStart` in tests found none).
- `tests/sim/group_order_test.cpp:61`, `tests/sim/combat_hp_test.cpp:65`, `tests/sim/interaction_test.cpp:85`,
  `tests/sim/world_save_test.cpp:73` build `GroupRules` by designated initializer; grep shows they name none of the 7
  keys, so they compile unchanged (not opened).
- Scenarios (`tests/data/scenarios/`): `march_column_pass.json:33` and `march_mountain_detour.json:38` carry `knownBug`;
  both are about members waiting behind mates / rows departing one after another. `tests/content/scenario_files_test.cpp:168-172`
  fails with "passes now: remove knownBug" if either starts to pass after B1, and only warns while it still fails.
  Neither scenario can be predicted from the code; the B1 slice must run the scenario test and then either keep or
  remove `knownBug`. Other group scenarios (`archers_house_crowd`, march and group files; list not enumerated here)
  may shift timing with B1 since pushes replace trades; the scenario `expect` entries are the check. The
  `tests/game/group_march_test.cpp` and `group_march_spec_test.cpp` (registered `tests/CMakeLists.txt:206-207`) were
  not opened; they are the likely other place where trade timing is pinned.

## 4. Group-aware spots left after both removals

In `unit_interaction.cpp` and `pathfinder` the only one is:

`src/sim/src/pathfinder.cpp:53-73` (`unitPenalty`): a group member with a pending order counts as moving, so a route
does not avoid it. This reads `MemberOrderTask` (group member state), not the group id.

```cpp
            const auto* order = std::get_if<MemberOrderTask>(&unit->task);
            const bool moving =
                std::holds_alternative<WalkAction>(unit->action) ||
                (order != nullptr && order->pending != PendingOrder::None && order->departTick <= view.tick);
```

Its comment cites Remake's warrior override (`fNextOrder <> woNone`), so it is a faithful rule, not a mode. If the
goal "pathfinding knows nothing about groups" is strict, this is the one remaining place; it needs a decision
(keep as Remake-faithful, or move to a generic "unit has a pending task" predicate). After the removal the line is
`order != nullptr && order->pending != PendingOrder::None` and `PathView::tick` may become unused.

Not group-aware after removal: `isPushable` (`unit_interaction.cpp:79-82`, stay/locked/stepping/nature only),
`getOutOfTheWay`, `tryExchange`, `checkPushing`. `unit_walk.cpp:32` (`canBeInterrupted` reads `order->forced`) is
walk interruption, not path or jam; `unit_walk.cpp:347, 426` read `unit.group.empty()` for idle/joining logic. After
removal `unit_interaction.cpp` has no `Group`, `m_groups` or `MemberOrderTask` reference left (drop the `Group` include
if present). `rg` over `unit_interaction|unit_walk|pathfinder` for `Group|MemberOrder|\.group` confirms exactly the
lines listed in sections 1-2 plus those three.

## 5. Save version and hash dump

- Save version: `src/sim/include/kr/sim/world_save.hpp:20` `inline constexpr std::uint32_t kWorldSaveVersion = 72;`
  Bumped when `worldSchemaFingerprint()` differs; test table `tests/sim/world_save_test.cpp:244-333`.
  Both removals change `visit` (`traded`, `departTick`, three lane fields), so one bump to 73 covers a slice, or one
  bump per slice if the two slices land separately (both slices change the layout).
- Hash dump: hidden Catch2 case `[.hash-dump]` in `tests/content/state_hash_dump_test.cpp:163`, run as
  `$env:KR_HASH_DUMP="<out>"; build\debug\tests\kr_content_tests.exe "[.hash-dump]"` (needs `KR_KAM_REMAKE_DIR`),
  per `docs/sessions/2026-11-20-code-quality-4.md:17-18`. It writes `<name> <hex state hash>` per scenario run;
  bases were stored as `build/hash/base-<hash>.txt`.

## 6. Finding that shapes the plan

`World::hashState` hashes through `visit` (docs/archive/reviews/house-roles-review.md:80). Removing a saved field
(`departTick`, `traded`, lane fields) therefore changes every state hash, so "dump identical to base" cannot be the
check for a slice that also edits `visit`. Order inside the dead-code slice: first remove the behaviour and leave the
fields (dump must stay byte-identical to base, since all flags are false), then remove the fields and bump the
version in a last commit (hashes change; verified by round-trip/save tests and scenario expectations).
`departTick` is always 0 and the lane fields always empty with the shipped data, so the first step is a pure no-op.
B1 changes behaviour on purpose; its check is the scenarios and `group_march*` tests, not the dump.

## 7. Proposed split (2 slices)

**Slice A: dead-code removal first** (so B1 diff is small and the dump check works). Two commits (behaviour, then
fields+bump).
- data: `assets_src/units/movement.json`, `src/data/include/kr/data/movement_rules.hpp`,
  `src/data/src/movement_rules.cpp`, `tests/data/movement_rules_test.cpp`
- sim: `src/sim/CMakeLists.txt`, delete `src/sim/src/group_lanes.cpp`, `src/sim/include/kr/sim/pathfinder.hpp`,
  `src/sim/src/pathfinder.cpp`, `src/sim/src/unit_walk.cpp`, `src/sim/src/unit_interaction.cpp` (groupOnSlot,
  shieldedLeader, swapWithLeader, shield branch, getOutOfTheWay), `src/sim/src/group_order.cpp`,
  `src/sim/src/group_combat.cpp`, `src/sim/src/barracks.cpp`, `src/sim/src/unit_death.cpp`, `src/sim/src/world.cpp`,
  `src/sim/src/world_check.cpp`, `src/sim/include/kr/sim/world.hpp`, `src/sim/include/kr/sim/group.hpp`,
  `src/sim/include/kr/sim/unit.hpp` (`departTick`), `src/sim/include/kr/sim/world_save.hpp` (73),
  `tests/sim/world_save_test.cpp` (row 73)
- docs: `docs/decisions/0012-alternative-movement-mode.md` status line, `docs/decisions/README.md:15`.

**Slice B: B1 revert** (behaviour change, after A).
- sim: `src/sim/src/unit_interaction.cpp` (call site 413-416, function 176-215, `groupOnSlot` if A left it),
  `src/sim/src/group_order.cpp` (`traded` at 357, 402, 590-591, 611, 621-626, 915; `correction` parameter),
  `src/sim/include/kr/sim/unit.hpp` (`traded`, visit 390), `src/sim/include/kr/sim/world.hpp` (`orderMember`
  `correction` if dropped), `src/sim/include/kr/sim/world_save.hpp` (74), `tests/sim/world_save_test.cpp` (row 74)
- tests: delete `tests/sim/slot_trade_test.cpp`, `tests/CMakeLists.txt`; scenarios `march_column_pass.json`,
  `march_mountain_detour.json` (keep or drop `knownBug` per result), `tests/game/group_march*_test.cpp` if they pin
  trade timing
- docs: `docs/design/deviations.md` (#28, Polish), `docs/archive/recon/army-fidelity-recon/sim-differences.md` B1 row.
