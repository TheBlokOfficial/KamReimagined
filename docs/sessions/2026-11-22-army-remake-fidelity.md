# 2026-11-22: session 123, army 1:1 with Remake r16397

## Done

- **Reverts to Remake r16397.** B4/B5 (#19, #18: archers too close to a house Stay(20) and end the task, no renewal),
  B8 (#21, prediction diagonal 70), B9 (#23: an animal or corpse is picked, fails validity, the shot hits the house,
  `projectileCannotHit`), B10 (#24, byte wrap), B6 (#17, `RangedAttackNoRoute` removed), B7 (#22, `pruneGrace`
  removed), B15 (a pushed member is re-sent by the order check), B1 (#28, a member pushes a standing mate;
  `tradeTargetsWithStanding`, `traded`, `slot_trade_test.cpp` removed). `archers_house_crowd` lost its knownBug.
  `march_column_pass` and `march_mountain_detour` still fail, so B1 was not their cause (column pass now stalls at
  tick 102, its knownBug text says 122).
- **Dormant movement modes removed** (lanes, shieldLeader, rowDepart, departTick, `walkUnitToHouseBand`,
  `RouteGoal::minDistance100`); hash dump identical. Jam resolution has no group logic; the pathfinder's
  `unitPenalty` still reads a member's pending order, as Remake's `fNextOrder <> woNone` does.
- **Unit kind helpers** `isAnimal` (unit.hpp, owner == nature), `isWarrior`/`isCitizen` (unit_kind.hpp); hash dump
  identical. `group.empty()` as a civilian test is not a bug: every such site has a type test, and the barracks exit
  in `unit_walk.cpp` deliberately catches the group-less warrior with `joinsGroupOnExit`
  (scenario `barracks_lone_warrior_exit`).
- **Camera jump** on the unit picture (army and unit panel).
- **Split and link** sim commands (`group_split.cpp` with the shared helpers, `group_link.cpp`, scenario orders
  `split`, `link`, event `GroupSplit`); **Split button** live (Ctrl = single, selection follows a single split).
- Save version 75. Docs: deviations.md (eight entries withdrawn), ADR-0011 pkt 16 note, ADR-0012 status. Code maps
  in `docs/archive/recon/army-fidelity-recon/*-map.md` (pinned).

## Decisions (orchestrator)

- B2 (storm button lockout, #27) kept: the roadmap item did not list it.
- Mixed-type split: the new leader is the last member of the differing type (checked in Remake
  `KM_UnitGroup.pas:1660-1662`; ui-gaps.md says "first", which is wrong).
- Peacetime gate and hunger reminder dropped from split (no such state in `sim`).
- Link refuses a result above `Group::kMaxMembers`.

## Next

1. **Join mode UI** (ui-gaps.md section 1 "Join flow" and slice 4, ~300 lines, may split in two): join page
   "Select|group" with Cancel, mode flag in `GameInput`, left click on an own warrior of another group with the same
   GroupType sends `OrderGroupLink`, Shift keeps the mode, Esc/RMB/Cancel/fight exit, army keys and march orders
   blocked in the mode, JoinYes/No cursors; selection moves to the target (call `select(target)` before
   `validateSelection` clears the removed source). Enable the Join button (`armyButtonEnabled`).
2. In the same slice: add `single` to the `GroupSplit` event and drop `GameInput::m_singleSplitPending` (a rejected
   split leaves it stale).
3. ADR-0010 still lists join mode and split as deferred: update after the join slice.
4. Leftovers, small: the `assignGroupSlots` return value is unused; `link` names its target as an object while
   `attackUnit` uses a bare string.
