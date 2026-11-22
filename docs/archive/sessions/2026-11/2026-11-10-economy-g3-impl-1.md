# 2026-11-10: session 83, G3 implementation 1 (slices #1 to #3a)

## Scope

- In scope: G3 slices #1, #2 and #3 of the roadmap queue.
- Out of scope: the Costs block of #3 (#3b). The session stopped at the main-context notice point.

## Done

- **#1** (`14fe6ac`, merged `1df41f8`): the C2 step timing rule in `house_work.cpp` (`stepWait`: `T−1` for step 0
  and for `k + 10 ≤ N`, else `T−2`; `stepTicks` rounds `frames × num / den` half to even in integers).
  `WorkHouseStep.repeat` is a reduced `StepRepeat{numerator, denominator}` parsed from the number text (≤ 3 fraction
  digits, > 0, ≤ 255). `houseSteps` groups `{"group": [...], "times": n}` unroll in the loader, at most
  `kMaxHouseSteps = 24`. Plans for mill, bakery, butchers, tannery, iron smithy and metallurgist. Real-data totals
  match FH §1: mill 376, bakery 356, butchers 348, tannery 375. Iron smithy 260 and metallurgist 361 have no research
  total. The sawmill keeps 306.
- **#2a** (`cc4a377`, merged `db0377f`): `houses.json` flag `orders`; `House::order[4]`, `lastOrderProduced`,
  `orderCompletedShown` with load checks (order only on an order type's output slots); save version 44.
  `SetWareOrder{house, slot, delta}` (variant index 15) clamps to 0..999 and is dropped for a foreign hand, a type
  without orders or a slot past the outputs.
- **#2b** (`81cccec`, merged `5ad02a2`): order rows in the house panel of a complete order house of the local hand.
  Minus, order number and plus sit left of the ware row, in the Remake layout. `actionOf` returns
  `HousePanelAction{action, slot}`; `game` computes the O8 delta (left 1, right or Alt 10, Shift ×100).
- **#3a** (`1140a98`, merged `7b688e2`): `recipes` per output in `work_plans.json` (one per output slot; loader
  checks recipe and flat wares against the house's inputs and outputs). `canMake` is the one input/output test;
  `pickOrder` scans from slot `lastOrderProduced % 4`, where `lastOrderProduced` is the last picked slot + 1. The order
  is spent at cycle start, the product goes to that slot, `outputSumLimit` (flag on the four order houses) idles a
  house while its outputs sum to ≥ 5, and `WareOrderCompleted{house, type, owner}` fires once. Plans for the weapon
  and armor workshops and smithies; totals 297, 311, 347, 398 ticks (no research totals).
- ADR-0019 Open 3 resolved: the output order of all four order houses matches Remake r16397.
- Quick suite: 982/982 on the last slice branch.

## Decisions

- Slice #2 was split into sim (#2a) and UI (#2b), and #3 into sim (#3a) and the Costs block (#3b), to keep each under
  the file and line limits.
- The scenario vocabulary for orders is left to the review session, with the other G3 scenario pins (note §11).
- PickOrder rotation and the completed event have no C++ test; they are scenario pins 2 and 4 of note §11.
- The product slot of an order house is derived from `lastOrderProduced`, so `WorkTask` and the save format did not
  change in #3a.

## Next sessions

1. **#3b, the Costs block**: below the order rows, a "Costs" caption and one row per output with its one or two
   ingredient icons (Remake `KM_GUIGameHouse.pas:829-870`, behaviour reference only). The text id of "Costs" still
   needs a lookup. Two layout problems: the weapon smithy needs 11 lines against `kHouseLineSlots = 10`
   (`ui/house_panel.hpp:38`), and lines pushed into `model.lines` after the order rows would collide with them, since
   the rows sit at `orderLine + shown`. Build the costs from `HouseEconomy::recipes` in `game/src/house_panel.cpp`.
   A fresh mapping comes first.
2. Then #4 (deposit byte), with its mapping slice.

## State

- Branch `main` pushed; the session branches are merged and pushed.
- Not reviewed: `c45fb84..main`, grown by about 600 added lines in `src`.
- Owner checks in game: the six processing houses and the four order houses with a worker placed by the mission and
  wares from the store, and the order buttons.
