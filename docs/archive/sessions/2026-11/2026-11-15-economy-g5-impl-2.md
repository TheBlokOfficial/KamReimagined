# 2026-11-15: session 105, economy G5 implementation 2

## Scope

Second G5 implementation session ([ADR-0021](../../../decisions/0021-economy-g5.md),
[design note](../../../design/economy-g5-market-panel.md) §8): the statistics page, unit counters and the market scenario
vocabulary. Stopped by the owner before the market scenarios.

## Done

- **Slice 15**, statistics page: third side-panel tab (`kStatsTab`, `statsTabClicked`), new `ui/stats_panel` fed a
  model filled in `game_input.cpp` from `World::handStats`. Packing follows the research rule literally; with real
  widths 13 blocks come out as lines of 3, 2, 2 and then one per line (nine lines). The page closes on another tab, the
  build page or a map selection; Esc and right click do not close it (not specified).
- **Slice 5a**, market scenario vocabulary: placement `market` and `marketIn` / `marketOut`, orders `setMarketWares`
  and `setMarketAmount`, house reads. New setup calls `World::setMarketTrade` and `World::addMarketWares` run no
  exchange. Not supported: unsetting a side back to none. About 360 lines, over the planned 100.
- **Slice 14b**, unit counters: increment in `createUnit` (all owned types, warriors included), decrement in `kill` at
  the death tick and in `vanish` only for a unit not dead or dying (eviction, silent recruit removal); school
  `training` via `countTraining`, also on school destruction. Recount test covers units.
- Merged `main` builds clean; quick suite 1052/1052 green; pushed.

## Open defect

**Market save/load is not deterministic.** Slice 5b's drafts failed the scenario runner's shared save/load check, so
no market scenario was committed. Repro A: marketplace at [10,10] (road y=11), market {from stone, to timber,
amount 1}, marketIn stone 12, order at tick 5 `setMarketAmount` +1; expects at ticks 5 and 6 pass, but saved at tick 2
the hash at tick 106 differs from the continuous run. Fails also without marketIn; does not fail with amount 1 and no
order, or a plain marketplace. Repro B: store [4,10] with 20 stone, a serf, market stone→timber amount 1, no orders;
saved at 350, hashes differ at 700. Suspects: market fields or derived demand/offer state not saved, hashed or rebuilt
the same after a load (`market.cpp`, `house.hpp` market fields). A fix slice was stopped by the owner before
returning. It found one cause: `loadWorld` constructs the loaded world without `world.marketRatios()`, so the market
is dead after a load (a one-line fix, uncommitted in worktree `agent-a111b47f9fca50e20`, with the two drafts copied
into its `tests/data/scenarios/`). That fix alone did not change the diverging hash, so a second cause remains; the
slice was about to find the first diverging tick with a temporary debug test.

## Decisions

- Orchestrator: warriors counted in `HandStats::units` (no citizen test; the page ignores them). Save version kept at
  61: version-61 saves made before 14b hold zero unit counters and a later unit loss wraps the u16 counter; bump it
  if such saves matter.

## Next steps

1. Fix the market save/load defect: pass the ratios in `loadWorld`, then find the second cause from the first
   diverging tick; commit Repro A and B as scenarios that pin it.
2. Slice 5b, market scenarios (ratios file is `ratios[from][to] = [ratioFrom, ratioTo]`; the scenario test runs the
   whole directory: `kr_game_tests.exe "every scenario file meets its expect entries and the shared checks"`).
3. Owner checks the market and the statistics page in game.
4. Then slice 16 (stats click) and the delivery-mode block.
