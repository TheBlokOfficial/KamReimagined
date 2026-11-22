# 2026-11-15: session 100, economy G4 implementation 9

## Scope

G4 slices 24–28 of the roadmap queue (warrior feeding and condition, [ADR-0020](../../../decisions/0020-economy-g4.md) §8,
§10; rows F1–F7 and C1–C6 of [economy-g4-people.md](../../../design/economy-g4-people.md)), plus one owner report: serfs
brought stone to a house site before timber. Slices 27 and 28 were each split in two after their mapping slices. The
session stopped at the 150k context notice, before slice 29.

## Done

- **Slice 24** (`c79b6a8`): `OrderGroupFeed` with codec and gate (`mayOrderGroup`), offenders cleared, per-warrior
  `foodRequested` and a world food-demand list `m_foodDemands` (open demands only, unit id order; a booked warrior
  leaves the list and keeps the flag). One pair per offer and warrior on the builder `targetUnit` path. Death releases
  bookings. Save version 56.
- **Slice 25** (`aa03775`): the Feed button is enabled under `acceptsOrders` and issues `OrderGroupFeed`.
- **Slice 26** (`747f1e5`): scenario order `feed`, group key `foodRequested`, unit key `carrying`; scenarios
  `feed_hungry_warrior.json` (hand-over around ticks 120–140) and `feed_fed_warrior.json`.
- **Slice 27a** (`a02a4b2`): `DemandImportance::High2` above builders (Remake diHigh2), `RngDomain::FoodPreference`
  cost `below(5 + 100 / count)` per offer, ware and warrior. Refill at tick T when the serf arrives within 1.5, keyed on
  a food ware to a warrior; then `Unit::deliveryHold` 5 ticks, then `sendToEat` if hungry. Save version 57. Save/load
  test in the hold: `tests/game/feed_hold_save_test.cpp` (`82448c9`).
- **Slice 27b** (`0ae977b`): a carrying serf whose warrior target is gone picks an open warrior food demand before
  houses and stores (`findNewTarget`, research `economy-g4-warrior-food.md:57`). Scenario
  `feed_retarget_dead_warrior.json`. Mid-trip retarget away from a unit target is not done, matching Remake.
- **Slice 28a** (`5004c03`): `World::starve` in `unit_walk.cpp`: −1 per `decayPeriod` at `conditionPhase`, paused
  while eating, animals skipped, death at condition ≤ 0 on any update (Remake's rule, not only on the last decrement).
  26 sim test files moved to `tests/support/unit_condition.hpp` (`kFedCondition`) and `decayPeriod = 10`. Scenarios
  `starvation_serf_dies.json`, `starvation_group_decays.json`, `inn_eating_holds_condition.json` (`09324b2`).
- **Slice 28b** (`e302201`): public `sim::startCondition(seed, subject, nonce, rules)`; the school keeps its results and
  the mission importer draws from `StartCondition` with the command number as subject, one draw per SET_GROUP warrior
  group (Remake), citizens per member.
- **Timber before stone** (`c1814fe`): a site's bids rank wood before stone on a full tie (`siteSlot` as `key2` in
  `logistics.cpp`). This restores Remake's order, so it is not a deviation.

## Known and unverified

- Site wares: after the first plank, the +20 per piece already at the site makes stone win the next tie, so deliveries
  roughly alternate. Whether Remake brings all timber first is the owner's question (roadmap).
- A unit dying of hunger inside a house disappears (C4 wants it to walk out first): moved to slice 29.
- Remake's switch of a house-bound food delivery to a warrior demand at pickup: in the backlog.
- Food salt `slot*28+ware` is cut to 16 bits; only randomness weakens past ~2340 slots, not determinism.

## Next steps

1. Site timber first, as Remake: the owner confirmed that in Remake an empty site with several serfs gets all timber
   first. A cheap Remake research slice pins the rule (also with a plank already on site), then a small logistics fix.
2. Slice 29: mapping slice (hungry walk-out loop `HungryWalkTask`, `RngDomain::HungryWalk`, the no-inn rescan every
   tick from session 99, dying unit walks out of a house before `kill`), then one opus implementer.
3. Slice 30: measured scenario ticks.
4. Owner's in-game check (roadmap list).

The short-return rule proposed below was accepted and added to the contract's Workflow (`**Returns.**`).

## Subagent returns: how much the orchestrator needs

The owner asked how much of what subagents return is used in later slices of the same session. Per kind of return:

- **Implementation, all to plan.** Used: the branch or commit to merge, the check result (build, quick-suite count),
  and anything that departs from the brief. Not used: per-file line lists (the merge prints its own stat), the story of
  a first failing test run, and explanations of a tick sequence or salt that only restate the brief. A plain
  "Status: done" is too little, because merging needs the branch and the commit and judging needs the check outcome.
  Three lines are enough: status, branch and commit, checks. Briefs in the second half of the session asked for that,
  and returns shrank from ~25 to ~6–12 lines.
- **Implementation with a problem.** Used in full: slice 28a's "blocked, 128 tests fail, here is why" and slice 24's
  note that the design kept the flag and the list together changed the next brief. The "Attention" part is the only
  part of a return that carries value beyond the three lines.
- **Mapping slices.** Their summaries were the most useful returns: the priority contradiction (High4 vs Remake's
  High2), the 27a/27b and 28a/28b splits, the importer finding and the animal TODO answer all became decisions. The
  excerpts themselves went to a scratch file and never entered the main context, and that should stay so.
- **Diagnosis.** The site-order return was used whole because the owner asked for it.

Estimate: returns were roughly 20–25k of this session's ~150k. About two thirds of that was not needed later, so the
three-line form for clean returns would save ~10–15k per session. That helps but is not drastic: the larger fixed
costs are the rules and contract loaded at start, the roadmap read, background-task notifications that repeat each
return, and merge output. Cheap further gains: `git merge --quiet` (or `--no-stat`) for merges, and a standing rule in
the contract's Workflow that a clean return is three lines and only problems get "Attention".

## State

- Branch `main` at the session-end commit, pushed; quick suite green after every merge (1042 tests).
- Not reviewed: `c45fb84..main`, about 25k added lines in `src`.
