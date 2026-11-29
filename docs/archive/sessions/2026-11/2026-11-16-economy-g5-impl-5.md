# 2026-11-16: session 108, economy G5 implementation 5

## Scope

Fifth G5 implementation session ([ADR-0021](../decisions/0021-economy-g5.md),
[design note](../design/economy-g5-market-panel.md) §8): the ratios page, TakeOut and the distribution bid noise. The
owner stopped the session after the running slices returned; three branches are pushed but not merged.

## Done

- **Slice 11b, merged**: ratios page (second tab, four ware tabs, house icon and track bar per row, issues
  `SetWareDistribution`). Guessed layout values in `ratios_panel.hpp`: header icon (0, 72) 32 × 18, title (36, 72); sprite
  132 size and wheel sign come unchecked from the 11a widget. The ware tab survives closing the page.
- **Maps**: `slice8b-map.md` (TakeOut and the no-take-out flag) and `slice12-map.md` (bid noise, case A, distribution
  vocabulary), both on `main`. 8b is split into 8b-1 (sim, ordinary houses, market, school), 8b-2 (store and barracks
  evacuation, `SetHouseTakeOut` flag, inheritance), 8b-3 (UI: third button state, RMB reverse, orange triangle sprite 676,
  hint 1260). Slice 12 is split into 12a (pass) and 12b (`delivery_target.cpp` callers).
- **Finding**: Remake's `NotAllowTakeOutFlag` does not block ordinary supply from a store; it is read only in store and
  barracks evacuation while the source is in TakeOut.

## Unmerged branches (pushed)

| Branch | Commit | Slice | State |
|---|---|---|---|
| `feat/sim-takeout` | 30028fd | 8b-1 | partial: build and quick suite green; no TakeOut scenario; README row at `tests/data/scenarios/README.md:195` still says the world rejects takeOut |
| `feat/test-distribution-vocab` | 0fd5ccb | 13a | done: order `setWareDistribution {ware, house, value}`, scenario `distribution_set_value.json` (tick 2500 is a settle point, not measured) |
| `feat/sim-distribution-noise` | 7472f36 | 12a | done: noise `Rnd(16-3*distr)`, case A, `Pair::noDistance`, salt `Distribution = 6`; no scenario moved |

**8b-1 notes.** `House::reservedIn` per input slot, save version 67. Reserved pieces stay in `wareIn` until pickup;
production, the inn and the school skip reserved pieces. Market Out and In of one ware are interchangeable for
reservation. A serf whose source leaves TakeOut turns back also at the source door. A store or barracks in TakeOut takes
no deliveries until 8b-2.

**12a notes.** The `delivery_target.cpp` callers use a default `distr = 5` until 12b, so `takeOrderFrom` does not match
the pass exactly. The iron smithy is found by key per `updateLogistics`. Helpers are in a private header, so the noise
range has no unit test; the 13b scenarios cover it.

## Open for the owner

- **Reserved pieces and production (8b-1).** Remake lets production use a piece offered in TakeOut, and the serf then
  gives up the pickup; our branch reserves the piece so production cannot use it. Either follow Remake (recommended) or
  log a deviation.

## Next steps

1. Owner decides the reservation question, then merge the three branches (8b-1 first; 12a and 13a are independent;
   rerun the quick suite after each merge).
2. 8b-1 leftovers: a TakeOut scenario with measured ticks and the README row.
3. 8b-2, 8b-3, then 12b (after 8b-2, shares `delivery_target.cpp`), then 13b scenarios (default caps, raise and lower,
   R4 closing in flight, case A with a pinned seed).
4. Check the slow suite on `main`: in the 12a worktree three campaign mission tests failed in `populateWorld` (AED01),
   before any logistics runs; not checked whether `main` fails the same way.
5. Older open items from session 107 stay: accept-flag hints 1259, 1261, 1602; stale agent worktrees.
