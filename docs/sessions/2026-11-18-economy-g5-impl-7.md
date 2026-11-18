# 2026-11-18: session 110, economy G5 implementation 7

## Scope

Seventh G5 implementation session ([ADR-0021](../decisions/0021-economy-g5.md),
[design note](../design/economy-g5-market-panel.md) §8). Research of the open barracks rules, the armor workshop toggle
and the panel states; four slices and a test fix merged to `main` (a5081de) with a green quick suite (1063) and a
green full check before the fix except the three campaign tests, which the fix turned green in its worktree. The owner
accepted the woodcutter modes as in Remake.

## Done

- **Research** in [g5-barracks-armor-panel.md](../research/kam-remake/g5-barracks-armor-panel.md): warfare into a store,
  barracks as source, bid extras by house type, barracks no-take-out UI, armor workshop toggle, worker button states,
  demolish and construction pages. Our `pairExtra` already matches Remake (store demand +1000 once, barracks source no
  extra); no change.
- **8b-4a.** Scenario order `setHouseTakeOut` (house, ware, allow, all) and house read `noTakeOut` (exact set of
  flagged wares, empty = none). No read of accept flags exists.
- **8b-5a.** `World::storeBarred`: a store refuses an arms ware only while the owner has a complete barracks in real
  Delivery mode that accepts the ware; used at all five former sites; `ownsBarracks` removed. A barracks site no longer
  blocks stores (Remake counts completed houses only). Map `slice8b5-map.md`.
- **8b-5b.** Barracks page: orange triangle 676 at the cell's top-left, RMB toggles `SetHouseTakeOut`, Shift+RMB all;
  recruit cell excluded. No hint (text 1260 missing).
- **21a.** `SetWoodcutterMode{house, mode}` (PlantAndFell, FellOnly, PlantOnly), save v70. A real change to FellOnly or
  PlantOnly clears the exhaustion; PlantOnly with no spot sets `NoTrees`; FellOnly with a full trunk output gets no plan
  (Remake does not overfill the output). Map `slice21-map.md`.
- **Campaign tests.** The three slow campaign tests built the World without the field-stage table, so every mission
  field was refused since 227165c (2026-11-11). Tests fixed; `PopulateFailures` now prints its counts
  (`tests/game/populate_failures_string.hpp`). The game was not affected.
- **Side session** [Builder bubbles and vineyard tile revert](#local_b936df75-6196-4874-893f-503327a8d582): missing
  stone and hammer bubbles of builders, a vineyard tile reverting to grass while waiting for timber. Still running at the
  end of this note; its result lands on `main` on its own.

## Open

- **Not pinned by scenarios:** store and barracks evacuation, the new `storeBarred` rule, the woodcutter modes.
- **Woodcutter page (21b)** not built: P10 in the design note; no radio precedent in our UI (market and barracks use
  buttons with frames).
- The non-slow `populate()` helper in `mission_units_test.cpp` still builds a World without field stages.
- The animals test warns that 1148 of 1256 OER07 animals live after 400 ticks; whether animals should die there is not
  checked.
- Hint 1260 missing for both triangles; RNG correlation of `distributionNoise` (session 109) unchanged.

## Next steps

1. 8b-4b: scenarios for store and barracks evacuation, the no-take-out flag and `storeBarred` (mapping first).
2. 21b: woodcutter page; then scenario vocabulary `setWoodcutterMode` and scenarios (Fell only never plants, Plant only
   never cuts).
3. Slice 25 (armor workshop toggle) and slice 20 (panel checks); both have their Remake facts in the research note.
