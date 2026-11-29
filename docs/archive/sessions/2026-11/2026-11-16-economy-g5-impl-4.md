# 2026-11-16: session 107, economy G5 implementation 4

## Scope

Fourth G5 implementation session ([ADR-0021](../decisions/0021-economy-g5.md),
[design note](../design/economy-g5-market-panel.md) §8): delivery-mode scenarios, store and barracks accept flags with
their scenarios, the distribution sim and the track bar widget. Ended at the context notice point.

## Done

- **Slice 9a**: scenario order `setDeliveryMode` (`delivery`, `closed`, `takeOut`) and house conditions `deliveryMode`,
  `pendingMode`. Convention: an order at tick c shows at `at c+1`, the real mode flips at `at c+11`.
- **Slice 9b**: scenarios `delivery_mode_flip_timer`, `_closed_stops_pairing`, `_delivery_in_window`,
  `_closed_redirect`, `delivery_town_hall_gold_cap`. The redirect setup shows no `?` thought, so none is pinned.
- **Slice 23**: `SetStoreAccept` (later renamed), `House::notAccept[28]`, read in `openDemand`, `findNewTarget` rounds 1
  and 2 (the any-store fallback skips refusing stores), `findBetterTarget`, `takeOrderFrom` and the `deliver.cpp` walk
  check; at the door tile the serf delivers, as for a Closed store. Store page triangle sprite 49; Shift + left sets all.
- **Slice 24**: `SetHouseAccept{house, ware, accept, all}` for store and barracks (arms wares only),
  `SetBarracksRecruitAccept`, `House::notAcceptRecruit`; `seekHome` skips a refusing barracks; a recruit walking to one
  turns back (Walk phase only). New stores and barracks inherit the flags of the first complete one (slot order, Remake
  uses creation order). Barracks page triangles and recruit cell toggle.
- **Accept vocabulary and scenarios**: orders `setHouseAccept`, `setRecruitAccept`; placement fields `deliveryMode`,
  `refuse`, `refuseRecruits` (via `World::setHouseTerms`); six scenarios (`store_refuse_*`, `barracks_refuse_*`,
  `delivery_mode_closed_barracks_recruit`).
- **Slice 10**: data file `assets_src/houses/ware_distribution.json` and loader, per-hand 4 × 4 table, command
  `SetWareDistribution{row, slot, value}`, demand cap `distr` in `updateInputDemand`, R4 lowering with a per-delivery
  `closing` flag (marked on every negative change except the town hall). Save version 66.
- **Slice 11a**: `ControlKind::TrackBar` (`tree.addTrackBar`, `UiUpdate::changes`), Remake mapping, press, drag and wheel.
- Code maps for slices 9, 10, 11, 23, 24 in `docs/archive/recon/economy-g5-recon/`. R1's ware corrected to iron bars. Merged
  `main` builds clean; quick suite 1060/1060; all pushed.

## Decisions

- Accept commands carry absolute state, not toggles; effect is immediate and sets the logistics dirty flag.
- Remake behaviour adopted: flag inheritance, recruit turn-back, fallback skipping refusing stores.
- R4 is built faithfully (marked deliveries excluded from the count), not as a deviation.

## Next steps

1. Slice 8b, accepted by the owner at the end of this session: TakeOut (D5, third state of the delivery button) with the
   store's right-click "no take-out" flag (yellow triangle, Remake `NotAllowTakeOutFlag`, hint 1260); needs a mapping
   slice first, and a check whether the flag also blocks normal supply outside TakeOut.
2. Slice 11b: the ratios page on the track bar (map `slice11-map.md`: tab index 1, `ratiosTabClicked`, model with row and
   slot indices). Unverified there: header y, sprite 132 size, wheel sign.
3. Slices 12, 13a, 13b: bid noise, distribution vocabulary and scenarios; R3 and R4 have no test yet.
4. Accept-flag hints 1259, 1261, 1602 are not checked in `LocalizedTexts`; the cells keep their old hints.
5. Owner checks in game: market, stats, delivery button, accept flags.
6. Many stale agent worktrees under `.claude/worktrees/`; removing them is the owner's call.
