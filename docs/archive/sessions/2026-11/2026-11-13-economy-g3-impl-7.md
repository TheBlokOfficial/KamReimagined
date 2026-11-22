# 2026-11-13: session 89, G3 implementation 7 (#10 vintner, #11 fisherman, #12 started)

## Done

- **#10 vintner** (`feat/sim-vintner`, merge `65fd21c`): `planWineWork` shares the farm's near/far draw (`drawField`),
  W8 gate as the quarry, face north, F4 reset to age 1. Scenarios (`540d307`) `vineyard_harvest` (effect 179, wine in
  the output 542) and `vineyard_full_output`.
- **#11a work phases** (`feat/data-work-phases`, `5d16a0a`): `workPhases` in `work_plans.json`, each phase fixed
  `ticks` or `cycles` × frames; `data::FieldWork::phases` is never empty (a plain entry normalises to one phase).
  Fisherman entry (range 14; Work1 13 ticks, Work2 10 cycles, Work 15 ticks). The plain walk is `walk_arm`.
- **#11c scenario vocabulary** (`feat/scenario-fish-count`, `ff6f399`): `units[].fishCount` and the unit condition
  `fishCount`.
- **#11b/d fisherman** (`feat/sim-fisherman`, merge `767d28c`): (stand, direction) candidates, the direction encoded as
  `target = stand + d`, so no `WorkTask` or save change. Catch from the highest shoal in the Fish body, an emptied
  shoal goes the nature `kill` path (no corpse, gone in tick E), dying shoals ignored. All field work now runs on
  `phases`, each phase restarting its animation at frame 0 (backlog item closed). The fisher skips our Check step, so
  Work1 starts at A+1 as Remake. Measured in `fisher_catch`: A=100, n=30, E=429 (fish in hands and count drop at E),
  walk back E+1, hidden C=498, fish in the output 499, out again 549. Also `fisher_largest_shoal`,
  `fisher_full_output`.
- **#12 mapping** of beasts (spec §9, FH §2, edit points) and two branches, pushed but **not merged**:
  `feat/data-beast-houses` (`95950ae`: swine farm and stables plans with `"beasts": true`, real-data cycle check 254
  and 142) and `feat/scenario-beast-ages` (`7445ba8`: parser for `houses[].beastAges` and the house condition
  `beastAges`, five ages 0..3). Held back because without the beast logic both houses would produce every cycle, and
  the `beastAges` condition is not yet evaluated in `src/game` (it would pass silently).

## Next

1. **#12b beast sim** on a branch that merges both #12 branches first. `House::beastAge` (`std::array<u8,5>`, after
   `orderCompletedShown` in `house.hpp`, `visit` with `ar.check(age <= 3)`, covers save and hash), save version 48,
   `WorkSalt::Beast = 9` (subject house slot, nonce tick). In `house_work.cpp` at the end of the in-house cycle
   (`recipes.empty()` branch, same tick as the product): when `economy.beasts`, one draw `below(5)` adds 1 age, the
   highest slot with age > 3 is released and reset, and only then the `produces` loop runs. An interrupted cycle never
   reaches that code, so it skips feeding by itself. Mission ages are 0 (assumed, nothing in research). Wire
   `beastAges` into `src/game/src/scenario.cpp:336` (`addHouseWares`, reject on other houses) and
   `scenario_expect.cpp:287` (`checkHouse`).
2. **#12 scenarios**: ages [3,3,3,3,3] release on the next cycle; corn used per cycle; no product before age 4; a
   full skin stack blocks the swine farm with corn waiting; 4 pigs and 4 skins still work.
3. #13 beast render, #14 exhaustion.

## Open

- Owner checks in game: vintner, fisherman, plus the list from session 88.
- The other kinds start work at A+2 against the fisher's A+1; their effect ticks were matched to Remake earlier, so
  this is not known to be wrong, but nobody compared the arrival offset for stone, corn and wine.
- Many `.claude/worktrees/agent-*` checkouts remain.

## State

`main` pushed at the end-of-session docs commit. Quick suite green on every merged branch (1014 after the
fisherman). Not reviewed: `c45fb84..main`, about 20,000 added lines in `src`.
