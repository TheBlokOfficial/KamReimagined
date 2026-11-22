# Combat revert map: B4-B10, B15 (pinned to 659e935)

Scope: current places on main for reverting the army differences of `sim-differences.md` to Remake r16397. Facts are read from the code at 659e935; Remake behaviour comes from the existing research notes (`docs/research/kam-remake/*`), Remake source not re-read. Not verifiable here: the rogue `Count(Work)` (binary `unit.dat`).

## Findings that change the plan

- **B9 is not "return false".** Remake (`combat-projectiles.md:160-180`, step 4a/4b): the nearest unit is picked whatever it is (animal, corpse), passes the proximity roll (step 2), and only then is judged: not dead/dying, `Visible`, not an animal, in range. A failed 4a falls to the house hit (4b). Ours skips such units in the pick (`projectile.cpp:324`), so the shot flies past them. Returning false from `projectileHitTestSkips` alone would let `friendlyFire: true` (`combat.json:26`) damage animals via `hit()` (`projectile.cpp:346, 365`). The predicate must move to the validity test at `projectile.cpp:344`.
- **B6 has no sound hook.** `RangedAttackNoRoute` is used only in `world_event.hpp`, `world.hpp` (comments), `group_order.cpp:261` and `tests/sim/group_order_test.cpp:1106`. Grep over `src` and `tests` finds no `game`/`ui`/`audio` consumer, so there is no refusal sound to remove: revert = delete the event.
- **B4 leaves `walkUnitToHouseBand` unused** in production (only `tests/sim/pathfinder_test.cpp:416-437` call it); `RouteGoal` min-distance support may be removed or kept, implementer's choice.
- **B5 keeps its policy switch.** `houseAttackRetry` is the only caller-facing switch (`group_order.cpp:417`); returning false disables the loop. The loop stays as dead code unless removed in `group_order.cpp`.
- **B10 is a no-op if the rogue Work loop has >= 15 steps** (then cycle - 15 never goes negative). Unverified: `combat.md:556` K10 and `deviations.md:298` both say the data was never checked. The byte wrap only appears below 15 steps. A `[kam]` test printing `workCount` for rogue (pattern: `tests/data/work_plans_kam_remake_test.cpp:143`) settles it; reverting to the byte is cheap either way and is the Remake behaviour.
- **`combat_policy.cpp` is a policy layer** of Remake-vs-ours switches: `combat_policy.hpp:19` "The soft combat rules (ADR-0011 pkt 16): one function per rule"; #23 `projectileHitTestSkips`, #18 `houseAttackRetry`, #24 `rangedHouseCycle`, plus `isEnemy`, `mayAutoEngage`, `repeatAfterMemberDied`, `passingByRange100`. #19 (`house_attack.cpp`), #17 (`group_order.cpp`), #21 (`combat.json`), #22 (`group_combat.cpp`) are not in it.

## B4 (#19): archers too close to the house

`src/sim/src/house_attack.cpp:153-165` (phase 0 of `updateRangedHouseAttack`):

```cpp
        switch (order.houseAttackPhase) {
        case 0:
            if (closer(distance2, band.minRange100)) {
                // #19: away to the band; without a route KaM Remake's stay, which ends the attack.
                if (due && walkUnitToHouseBand(id, order.targetHouse, band.minRange100, band.maxRange100)) {
                    order.houseAttackTick = m_tick;
                    return;
                }
                unit.action = attackStay(m_unitDefinitions.combat.houseAttack.rangedTooCloseStay);
                unit.animStep = 0;
                order.endHouseAttack();
                return;
            }
```

Revert: delete lines 156-160 (comment, the `if` and its body) and keep lines 161-164; `due` stays in use at line 167. `rangedTooCloseStay` is 20 (`combat.json:52`). Header comment at 138-139 needs no change. Declaration `world.hpp:439`, definition `unit_walk.cpp:79`, comment `pathfinder.hpp:50` become orphans.

Scenarios: `archers_house_close.json` (description and expect lines 3, 39-41 pin the walk to the 4..10.99 band; must flip to "stay under 4, house undamaged", like `archers_house_blocked`); `archers_house_crowd.json` (expect 40-41 band and damage; its `knownBug` line 37 about the leader at distance 3 becomes the Remake behaviour for all members, so flip and drop the `knownBug`); `archers_house_blocked.json` already pins the Remake outcome (stand, no shot, expect 35-37) and stays valid. C++ test: `tests/sim/house_attack_ranged_test.cpp:231-253` (C65 "walks out into its band") must flip; `pathfinder_test.cpp:416-437` only if `walkUnitToHouseBand` is removed. Docs: `deviations.md` #19.

## B5 (#18): task renewal

`src/sim/src/combat_policy.cpp:42-44`:

```cpp
    bool houseAttackRetry(const World& world, const Unit& unit) noexcept {
        return !memberInFight(world, unit);
    }
```

Only caller, `src/sim/src/group_order.cpp:407-423` (`checkHouseAttack`, the loop at 411-421):

```cpp
            // A member whose attack has ended (out of reach, a warrior met) takes it again (#18). A pending
            // order is left to be taken first.
            for (const EntityId<Unit> member : group.members) {
                ...
                if (order != nullptr && order->current != MemberOrder::AttackHouse &&
                    order->pending == PendingOrder::None && houseAttackRetry(*this, *unit)) {
                    order->pending = PendingOrder::AttackHouse;
                    order->targetHouse = group.targetHouse;
```

Revert: `return false;` in the policy (comment in `combat_policy.hpp:47-50` is already worded for the Remake case). Optional cleanup: delete the loop and the function. The destroyed/neutral-house branch at 424-430 stays (group order ends). B4 and B5 interact: archers ended by the B4 stay would be re-taken by the retry (`sim-differences.md:38`), so revert both together. Scenarios: same three archers_house_* ones (they run for 300-600 ticks, so the retry shows); `house_attack_ranged_test.cpp` C65/C67 (254-). Save: none (no field).

## B6 (#17): no route for ranged attack

`src/sim/src/group_order.cpp:253-263` (inside `issueGroupAttack`):

```cpp
        if (ranged) {
            const std::optional<TilePos> station = rangedAttackStation(group, *victim);
            if (!station) {
                // Deviation #17: the order ends as in KaM Remake, but with an event the player can be told
                // by.
                group.order = GroupOrder::None;
                group.targetUnit = {};
                group.targetGroup = {};
                m_events.emplace_back(RangedAttackNoRoute{.group = leader->group, .owner = group.owner});
                return false;
            }
```

Revert: delete the comment (256-257) and the `m_events.emplace_back` line 261. Then delete `struct RangedAttackNoRoute` (`world_event.hpp:61-67`, with its comment) and its entry in the variant (`world_event.hpp:176`), and update the comments `world.hpp:513-514` and `world.hpp:942`. If `leader` is then unused elsewhere in the function check (it is used at line 251). Test: `tests/sim/group_order_test.cpp:1106-1122` ("ends the order with RangedAttackNoRoute") must change to check only the ended order and `false` return. No event consumer elsewhere. Save: none (events are not saved; the variant index moves, nothing found that stores it, not verified for a replay/log format).

## B7 (#22): offender prune grace

`src/sim/src/group_combat.cpp:73-79` (end of `pruneOffenders`, comment at 33-36 too):

```cpp
            if (forgetMinors && keptGroups.empty() && !group.offenders.empty()) {
                // #22: the first check without a fighting member keeps the minors; the second forgets them.
                group.pruneGrace = !group.pruneGrace;
                forgetMinors = !group.pruneGrace;
            } else {
                group.pruneGrace = false;
            }
```

Revert: delete the whole block (the following `if (forgetMinors)` erases at once; with no member fighting `keptRanged`/`keptGroups` are empty, so every minor goes, as Remake). Update the comment at 33-36 ("With no member in a fight that last rule waits..." sentence).

Field `src/sim/include/kr/sim/group.hpp:71-72` (`bool pruneGrace = false;`) and save line `group.hpp:147` (`ar.value(self.pruneGrace);`). Other writers: `group_order.cpp:238, 314, 367, 505`, `barracks.cpp:154`, `world.cpp:273`. Tests: `tests/sim/combat_fight_test.cpp:323-338` ("Group offenders and pruneGrace survive a save", sets `saved.pruneGrace = true`), `tests/sim/world_save_test.cpp:253` (version row 8 comment, historical, do not edit). Scenarios: no scenario names it; melee help paths are exercised by `melee_9v9_sword_axe.json` and `melee_9v9_pike_scout.json` (could shift, outcomes use `aliveMin`/`alive 0` bounds).

Save impact: removing the field changes the schema: bump `kWorldSaveVersion` (now 72, `src/sim/include/kr/sim/world_save.hpp:20`) to 73 and append a row to `kSaveVersions` in `tests/sim/world_save_test.cpp:244-332` (last row 72 at line 332; "append-only, never edited"; the fingerprint comes from `worldSchemaFingerprint(schemaWorld())`, which the test prints on mismatch at 1174-1180). Fixtures in `tests/` that hold saved world bytes were not searched for.

## B8 (#21): prediction diagonal

`assets_src/units/combat.json:25-29`:

```json
  "projectiles": {
    "friendlyFire": true,
    "predictDiagonal100": 100,
```

Revert: 100 -> 70 (validated range 1..200, `src/data/src/combat_rules.cpp:309`). Use: `projectile.cpp:75-84, 191`. Tests: `tests/data/combat_rules_test.cpp:63-64` asserts 100 (with a comment already saying r16397 has 70) and must become 70; `combat_fight_test.cpp:111`, `house_attack_ranged_test.cpp:106`, `projectile_test.cpp:57` set 100 by hand in their fixtures and need no change. Scenarios that shoot at moving targets may shift: `archer_retreat.json` (diagonal retreat, expects `aliveMin 4/3/2` around ticks 70-230), `archer_range_edge.json`, `archers_stationary_target.json` (standing target: unaffected). Save: none.

## B9 (#23): landing shot hit-test

`src/sim/src/combat_policy.cpp:30-32`:

```cpp
    bool projectileHitTestSkips(const Unit& unit) noexcept {
        return unit.owner == kNatureOwner || isDeadOrDying(unit);
    }
```

`src/sim/src/projectile.cpp:320-345` (pick and validity):

```cpp
                const EntityId<Unit> candidate = unitAt({x, y});
                const Unit* unit = m_units.get(candidate);
                if (unit == nullptr || !m_units.isAlive(candidate) || projectileHitTestSkips(*unit)) {
                    continue;
                }
...
            if (isVisible(*unit) &&
                distanceSquared(projectile.from, at) <= std::int64_t{maxRange.raw()} * maxRange.raw()) {
                if (rules.friendlyFire || isEnemy(*this, projectile.shooterHand, unit->owner)) {
```

Revert (Remake PR:304-313): line 324 stops calling the predicate (keep only `unit == nullptr || !isAlive`); line 344 condition gains `&& !projectileHitTestSkips(*unit)` (rename to e.g. `projectileCannotHit`, update the comment `combat_policy.hpp:34-36`). The roll at 340-342 then applies to the animal/corpse, and a passed roll falls to the house at 372-378 as in Remake. Check that `unitAt` returns corpses in the pool (not verified; line 324 `isDeadOrDying` skip suggests yes). Tests: none name it (`projectile_test.cpp` has no animal/corpse case); a new unit test or scenario is needed. Scenarios: none pin it. Save: none.

## B10 (#24): slinger reload at house

`src/sim/src/combat_policy.cpp:59-71`:

```cpp
    std::uint32_t fightCycle(...) noexcept {
        ...
        return std::max(workCount, 1U);
    }

    std::uint32_t rangedHouseCycle(const World& world, const Unit& unit,
                                   const data::RangedUnitRules& rules) noexcept {
        const std::uint32_t cycle = fightCycle(world, unit);
        return cycle > rules.firingStep ? cycle - rules.firingStep : 0U;
    }
```

Revert: `return static_cast<std::uint8_t>(cycle - rules.firingStep);` (byte wrap; Remake `Cycle = max(AnimLen,1) - FiringDelay` as Byte, `combat-house-attack.md:80, 108`). Callers: `house_attack.cpp:186-189` (aim delay += cycle - sinceShot when `sinceShot < cycle`) and `house_attack.cpp:223` (Stay length, clamped to uint16). Data: only the rogue has `firingStep` != 0 (`combat.json:20-22`, rogue 15); `fightCycle` reads `Count(Work)` from `unit.dat` (`src/data/src/unit_types.cpp:546`), a binary I cannot read, so whether the wrap occurs is open. Tests: `house_attack_ranged_test.cpp:205-225` uses a hand-built rogue; no test of the floor. Save: none.

## B15: pushed member in the order check

`src/sim/src/group_order.cpp:934-958` (`checkOrderDone`, the correction branch at 950-958):

```cpp
            const bool limitReached = group.pushbackCount > limit;
            const bool idle = isIdleMember(*unit);
            const bool done = isOrderDone(*unit);
            executed = executed && idle && (done || limitReached);
            ...
            } else if (!limitReached && idle) {
                orderMember(group, i, true);
                if (group.pushbackCount < std::numeric_limits<std::uint16_t>::max()) {
                    ++group.pushbackCount;
                }
            }
```

`isIdleMember` (`group_order.cpp:64-70`) needs a Stay action, so a member in a Pushed walk is neither idle nor corrected. Revert: compute `const auto* walk = std::get_if<WalkAction>(&unit->action); const bool pushed = walk != nullptr && walk->status == InteractionStatus::Pushed;` and change 950 to `else if (!limitReached && (idle || pushed))`; leave `executed` as is (Remake's `WasPushed` branch is in the correction, not in the done test, per `sim-differences.md:27`, Remake line `KM_UnitGroup.pas:1026-1028` not re-read). `orderMember` already handles a Pushed walk: `group_order.cpp:678-714` (`onNode` excludes Pushed; a Pushed walk is set to None and takes `newTarget`). Enum `InteractionStatus::Pushed` is `unit.hpp:113`. Scenarios affected (group walks with crowding): `march_column_pass.json`, `march_mountain_detour.json` (both `knownBug`), `march_obstacle.json`, `archer_retreat.json`, `melee_9v9_*.json` (orders end with `orderDone`); `tests/game/group_march_test.cpp`, `group_march_spec_test.cpp` (listed in `tests/CMakeLists.txt:206-207`) not read. Save: none.

## Save impact summary

Only B7 changes the saved layout (remove `pruneGrace`): bump `kWorldSaveVersion` 72 -> 73 (`world_save.hpp:20`), append `SaveVersion{73, <new fingerprint>}` in `tests/sim/world_save_test.cpp` after line 332. B6 drops an event (not saved). B8 is data, not saved.

## Proposed split (2 slices, in order)

**Slice 1: house attack and shots (B4, B5, B8, B9, B10).** Production: `src/sim/src/house_attack.cpp` (B4), `src/sim/src/combat_policy.cpp` (+ comments in `combat_policy.hpp`: B5 `return false`, B10 byte), `src/sim/src/projectile.cpp` (B9), `assets_src/units/combat.json` (B8: 70). Tests: flip `archers_house_close.json`, `archers_house_crowd.json`, `house_attack_ranged_test.cpp` C65, `combat_rules_test.cpp:64`; add a B9 case and a `[kam]` rogue `workCount` print. Revert B4 and B5 together. No save change.

**Slice 2: group state (B6, B7, B15).** Production: `src/sim/src/group_order.cpp` (B6 event line, B15 branch, B7 four `pruneGrace = false` lines), `src/sim/src/group_combat.cpp` (B7), `src/sim/include/kr/sim/group.hpp` (B7 field and save), `src/sim/include/kr/sim/world_event.hpp` (B6). Mechanical edits outside the 4 files: `world.cpp:273`, `barracks.cpp:154`, `world.hpp:513-514, 942` (comments), `world_save.hpp:20`; tests `group_order_test.cpp:1106`, `combat_fight_test.cpp:323`, `world_save_test.cpp` row 73. Disjoint from slice 1; the note must be updated in `deviations.md` (#17, #18, #19, #21, #22, #23, #24 become "reverted"), in Polish, by the orchestrator. If the 4-file limit must hold, split B7 (the version bump) into its own slice.
