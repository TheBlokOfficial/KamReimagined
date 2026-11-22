# 2026-11-14: session 96, economy G4 implementation 5

## Scope

G4 slices 11 to 16 of the roadmap queue ([ADR-0020](../../../decisions/0020-economy-g4.md)): recruits and wares in the
barracks, equip in the sim, the barracks page, the barracks scenario vocabulary and group linking.

## Done

- **Slice 11** (`ca25b18`): recruits with no free watch tower walk to their hand's complete barracks and go in. The
  barracks' squared distance counts ×1000, so a free tower wins. `House::recruits` is a FIFO of the recruits inside;
  a recruit joins it in `finishEntry` and leaves it on stepping out, death or destruction. A barracks recruit has
  `home` set but is not the house's `worker` (`HouseEconomy::resident` from data). Scenario `recruits_barracks.json`.
- **Slice 12** (`bb6c8eb`): a complete barracks has an uncapped demand for every arms ware and keeps them in `stock`.
  While a hand has one, its arms wares never go to a store. Pair costs are one helper, `detail::pairExtra`: no store
  extra and no ware-in extra toward a barracks, +10000 tiles from a store while the barracks holds over 50 of the ware.
  Scenario `serf_arms_to_barracks.json`.
- **Slice 13** (`031d83f`): command `EquipWarriors` (variant index 21) in `barracks.cpp`. Per unit, wares −1, the first
  recruit removed without an event, a warrior spawned inside at `trainedCondition` (1620), `UnitTrained`. The saved
  flag `Unit::joinsGroupOnExit` gives him a group when his exit step ends. Save version 53.
- **Slice 14** (`bd93ac0`): the barracks page with the 11-ware grid (arms wares in id order, cost wares pressed),
  recruit button, chooser, and equip button (LMB 1, RMB or Alt 10, Shift 100, capped 100).
- **Slice 15** (`e9967f5`): scenario vocabulary `houses[].recruits`, order `equip`, house expectation `recruits`;
  `World::placeRecruit`. Setup `wares` now fills a barracks' stock. Scenario `barracks_equip_vocabulary.json`.
- **Slice 16** (`09edd2e`): a warrior leaving the barracks joins the nearest group of the same group type within
  radius 5 (tie: distance², then group id), re-squares it unless the player set the formation, and repeats its last
  order; otherwise he forms a 1-man group.

## Decisions

- Orchestrator: same group kind means exact `groupType` equality, four values (melee, anti-horse, ranged, mounted) as
  Remake's group types; the design note's "melee, ranged, mounted" is shorthand.
- Orchestrator: the store-to-barracks +10000 applies in both bid phases here (Remake: the fast phase only). Internal.
- Orchestrator: a joiner left without a task after the repeated order (target gone, storm) walks to his slot.
- Orchestrator: the barracks ware counter reuses the store's `k` rule (`storeCounter`); the counter label sits at y 24
  in the cell, as in the store.

## Next steps

1. Owner's in-game check: recruits walk into the barracks, weapons go there, the barracks page, equip and the new
   warrior joining a nearby group. Plus the open checks in the roadmap.
2. Slice 17 (rally point sim), then 18 and 19. Run a mapping slice first, per the contract.
3. Small open items: a store-bound arms delivery opened before a barracks was finished still ends in the store; the
   `recruits` house expectation is not rejected on a non-barracks; group linking has no scenario yet (a scenario with
   two equips near each other fits slice 19 or 30).

## State

- Branch `main` at `d283094`, pushed; build without warnings, quick suite 1034/1034 on the merged `main`.
- Not reviewed: `c45fb84..main`, about 22k added lines in `src`.
