# 2026-11-07: session 68, G2 implementation 3 (G2-4, G2-5, G2-6)

## Scope

- In scope: roadmap slices G2-4 (plans), G2-5 (house locks), G2-6 (builder assignment), and the mapping for G2-7.
- Out of scope: G2-7 onwards; the session stopped at the main-context notice point after the G2-7 mapping.

## Done

- **G2-4** (`1711a99`): `HousePlan`/`FieldPlan` pools with a sorted per-tile index (`plan.hpp`, `plan.cpp`, rebuilt on
  load with one sort), `PlanKind` in its own header, commands `PlaceHousePlan`, `RemoveHousePlan`, `AddFieldPlan`,
  `RemoveFieldPlan` with codec and owner check, events `PlanPlaced`/`PlanRejected`/`PlanRemoved`, save version 35.
- **G2-5** (`3ef56b2`, `8b11e49`): per-hand lock mode (`HouseLock` Default/Blocked/Granted, 32 slots) and unlocked set,
  unlock by `releasedBy` in `insertBuiltHouse` for the owner, `checkHousePlan` reads `World::houseUnlocked` (the
  virtual seam is gone), save version 36; mission commands `BLOCK_HOUSE`, `RELEASE_HOUSE`, `RELEASE_ALL_HOUSES`
  (script ids, current player required) applied in `populateWorld` after alliances.
- **G2-6** (`99ceacd`, `e0e6fc1`): `BuildTask` as the last `UnitTask` alternative, `assignBuilder`/`isFreeBuilder`,
  `build_task.cpp` (walk to the plan's own entrance tile or field tile, release on plan removal and on death through
  `kill`), load check of the builder link both ways, save version 37; `build_assign.cpp` runs every tick for every hand
  before logistics: house plans, then road, corn, wine; repair and site tiers are reserved empty steps.
- The all-campaigns `[slow]` test now also checks ore bytes and parsed lock commands (closes the session 67 open item).
- Code maps: `docs/archive/recon/economy-recon/g2-5-locks-map.md`, `g2-6-builders-map.md`, `g2-7-dig-map.md` (with the
  decisions and the three-part split in its §7).
- Quick suite 903/903 after the last merge.

## Decisions

- A command from `kNoHand` or a hand ≥ `kMaxPlayers` is dropped with no event; a failed placement gets `PlanRejected`;
  a remove with nothing to remove emits nothing; only the issuing hand's plans are removed.
- Lock modes use 32 fixed slots per hand so the save layout does not depend on data; types ≥ 32 can never be built.
- The slow-test lock check applies only the parsed locks, not the whole `populateWorld` (70 s against 5.7 s).
- `assignBuilder` takes a typed plan id per pool and validates like `assignWorker` (returns false).
- `isIdle` stays file-local (a fifth copy in `build_task.cpp`): group_order's copy differs; the three identical ones
  could still be shared in a review session.
- The assignment pass returns at once when both plan pools are empty; sites and repairs (G2-9, G2-10) must widen that
  check (comment in `build_assign.cpp`).
- G2-7 gaps are settled in the map's §7 (route predicate, flatten in Remake units, no site event, `m_fields` erase).

## Open

- A builder whose walk fails drops the job and the plan stays Open; the pass may pick the same unreachable plan again
  each tick when the WalkConnect area matches but the route fails. Watch it in G2-7.
- Per-id `canBeRemoved`/`allBlocked`, `maxBuilders`, X7, S13 unverified as before.
- Scenario vocabulary still cannot express plans, locks or builders (G2-14); all tests of this session are C++ tests.

## Next sessions

1. **G2-7a, G2-7b, G2-7c** from `docs/archive/recon/economy-recon/g2-7-dig-map.md` (pinned `e0e6fc1`, decisions and split in
   §7). G2-7a takes save version 38. Check the map against `main` first; nothing in sim changed since.
2. Then G2-8 (construction logistics) with its own mapping slice.
3. **Owner check of G1 in game** and the review session `c45fb84..main`, when the owner picks them.

## State

- Branch: `main`, pushed.
- Tests: quick suite 903/903.
- Not reviewed: `c45fb84..main`, grown by this session's ~1,480 added lines in 31 files (`src`, `tests`).
