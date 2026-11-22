# 2026-11-15: session 101, economy G4 implementation 10

## Scope

The site timber-first rule (owner report from session 100) and the last G4 slices 29 and 30 of the roadmap queue
([ADR-0020](../../../decisions/0020-economy-g4.md); rows I8, C4 and §9 of [economy-g4-people.md](../../../design/economy-g4-people.md)).
The owner ended the session after slice 30.

## Done

- **Site wares follow Remake** (`114b2f1`). Research in Remake's `KM_HandLogistics.pas` (around lines 1550–1585) showed
  three differences for bids to an unfinished house. Remake adds no `Rnd(10)` noise, because that noise sits only in the
  branch for finished houses. It adds no +20 per piece already in, because that term reads finished-house inputs. It
  adds +0.1 tile to stone and subtracts 4 × the delivered share of the build wares, where the delivered share counts
  pieces lying on the site and pieces already built in. Shared helpers `siteExtra` and `noiseOrSiteExtra` live in
  `logistics_cost.hpp` and are used at all four bid sites. Scenario `serf_site_timber_first.json`: all timber leaves the
  store before the first stone. The scenario terrain check now exempts a builder that digs on its locked footprint.
- **Slice 29** (`def9996`). `HungryWalkTask` (phases Stay1, Out, Stand, In, Stay2; `RngDomain::HungryWalk`) applies to
  a hungry citizen or recruit inside its home when no inn is reachable. It starts from the `updateEat` NoTask branch and
  from the worker Rest check. A starving unit inside a house steps out and is killed on the first tick it stands outside.
  Its inn slot and task are released at the door, and `kill` does the rest. Save version 58. Scenarios
  `hungry_walk_no_inn.json` and `starvation_dies_outside.json`, and save test `tests/game/hungry_walk_save_test.cpp`.
- **Slice 30a** (`0586711`): measured school and barracks scenarios (`school_graduate`, `school_queue_gold_wait`,
  `school_cancel_slot0`, `school_queue_full`, `barracks_equip_all_types`, `barracks_equip_stops_at_failure`,
  `barracks_group_join`, `barracks_group_far`). The graduate reaches the door at S + 165, as S6 says.
- **Slice 30b** (`61adc18`): measured hunger, inn and feed scenarios. Five existing scenarios were tightened. New
  scenarios are `inn_wine_fish_restore`, `inn_full_seventh_eater`, `feed_members_below_threshold` and
  `feed_starving_warrior_reoffers`. The 232-tick meal, the 2460 restore and death at tick 50 hold.

## Known and unverified

- Slice 29 still kills a unit that reaches condition 0 while stepping into a house (including the In phase) in the
  doorway. A unit with an abandoned walk step now finishes the step before it dies.
- There is no `startEat` pre-check for "any own inn", because the sim has no per-hand inn index. The walk-out loop
  already removes the per-tick rescan for in-home citizens and recruits.
- Scenario gaps: there is no vocabulary to read a unit's thought, or the condition of a unit without an `id`. So the
  Eat and Death thought thresholds and the 1620 condition after equip are not pinned. The "≥ 2430 eats nothing" rule
  has no scenario, because no unit goes to the inn at that condition. Radius 5 versus 6 for joining a group is not
  pinned at its boundary.
- Remake's ware-distribution noise for workshop timber sites is left for G5 distribution.

## Next steps

1. A small vocabulary slice (`game`): thought reads, and condition on typed `units`/`groups` subjects. Then the missing
   scenarios listed above.
2. The owner closes G4 after the in-game check (roadmap list).
3. A review session for `c45fb84..main` (about 23k added lines in `src`), when the owner chooses.

## State

- Branch `main` at the session-end commit, pushed. Build clean, quick suite green (1043 tests).
- The old agent worktrees in `.claude/worktrees` are still there.
