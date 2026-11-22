# ADR-0023: House roles: delivery kind and role structs

- **Status:** Accepted
- **Date:** 2026-11-21
- **Decided by:** orchestrator (see [contract](../../.claude/heliotrop/contract.md), section User decisions)

## Context
`House` has about 45 fields. About 22 of them belong to one role (store, barracks, market, school, inn) but sit on
every house: roughly 430 of about 550 bytes (estimate from field types). The delivery target ladder (stock target,
then market, then slots) is restated at about ten sites in logistics, delivery and load checks. Each panel mechanic
is a trio of page, builder branch and click branch, and the ware cells and choosers are copy-pasted.

The [design note](../design/house-roles.md) proposed a derived delivery kind, side tables keyed by house slot
(`RoleTable<S>`, save version 73) and a panel descriptor. The [review](../archive/reviews/house-roles-review.md) found:

- The ladder order differs between sites, so a derived kind gives the same results only if a type cannot set both
  `market` and `accepts` (F1).
- The load check that restates the pair rule ignores delivery mode and keep-in on purpose (F2).
- Side tables cost a net of about +100 lines, a new attach and release lifecycle and a save bump, to save under
  0.5 MB on maps with hundreds of houses. This step must make the code smaller.
- The panel is a phased chain, not a flat list (F6).

## Decision
- **Delivery kind is derived.** `deliveryKind(types, house)` in `ware_slot.hpp` returns `Slots`, `Store`, `Barracks`
  or `Market` from `market`, `accepts` and `buildState`. Each ladder (demand, offer, booking, pickup, hand-over, walk
  gates, pair and load checks) becomes one `switch` on it. Store is tested before barracks, as today.
- **Market and accepts never coexist.** The houses.json loader (`data/src/house_types.cpp`, next to `readMarket`)
  rejects a type that sets `market` together with `accepts` other than `none`. A parser test covers the rejection.
  With that, the position of market in the ladder cannot change a result.
- **Load check.** Load validation uses a new mode-free `pairPossible(sourceKind, targetKind)`, which ignores delivery
  mode and keep-in. An evacuation record stays valid until its serf sees the source leave TakeOut, so the check must
  not read either. `stockPairAllowed` remains the rule for walking and pairing. One save/load test loads a barracks
  evacuation record whose source has gone back to Delivery.
- **Pair extra.** In the `pairExtra` switch, `Market` takes the slot branch, which is today's result for a market
  target. It does not fall to 0.
- **Role state as structs in `House`.** Plain members, not side tables: `StockPool` (stock, reserved, `keepIn` mask,
  was `notTakeOut`), `MarketTrade`, `RecruitHost` (`refuseRecruits`, was `notAcceptRecruit`), `SchoolQueue` and
  `InnSeats`, with the fields listed in the design note. Call sites read them directly, for example
  `house.stockPool.stock[w]`. There is no accessor layer and no lifecycle. `visit` writes the fields in today's order,
  so the saved bytes and the hash stay the same.
- **Refusal and work parameters.** `notAccept[28]` becomes a `refused` u32 mask in `House`. `visit` still writes the
  28 per-ware flags, so the saved bytes stay the same. Work parameters (orders, last order produced, order completed
  flag, beast age, woodcutter mode) stay in `House`.
- **Names.** `World::isBarracks` becomes `hostsRecruits(type)` (`!equips.empty()`, any build state). The arms stock
  target, `sim::isBarracks`, becomes `DeliveryKind::Barracks`. The call sites are listed in review F4. Commands, the
  codec and the scenario vocabulary do not change.
- **Panel.** Shared `ui::WareCell` (store and barracks cells) and `ui::UnitChooser` (school and barracks). In `game`,
  one descriptor per role page in `house_role_ui.cpp` carries `shows`, `fill`, `click` and its phase in the builder
  chain: woodcutter before the worker row, market and store skip the worker row, barracks keeps it (review F6). A flat
  list with one `exclusive` flag cannot express that, so it is rejected. The optimistic chooser choice stays in `game`
  (`GameInput`) and reaches the descriptors through `PanelContext`. Slice 9's mapping fixes the exact phase values and
  the binding a click reads.
- **Slices.** Slices 1a to 7 are checked by a hash dump, byte-identical to their base
  (`tests/content/state_hash_dump_test.cpp`), with the quick suite green. Slices 8 to 10 are checked by the quick suite
  and by the owner's in-game check of the panels, and of the clicks for slice 10.

| # | Goal | Files | Lines (+/−) | Check |
|---|---|---|---|---|
| 1a | `scarceOffer` flag replaces the `ironSmithyType` scan; loader rejects `market` with `accepts` | data `house_types.hpp/.cpp`, `houses.json`; sim `logistics_cost.hpp` | +20/−25 | hash dump; parser test |
| 1b | `beastAnimSet` flag replaces the beast-house key strings | data `house_types.hpp/.cpp`, `houses.json`; render `world_sprite_layer.cpp` | +10/−10 | hash dump |
| 2 | `statsGroup` on house and unit types replaces `kStatsPlan` | data `house_types.hpp/.cpp`, `unit_types.hpp/.cpp`; game `game_input.cpp` | +35/−30 | hash dump; one data test that the rows equal today's 13 |
| 3 | `DeliveryKind`; demand, offer, booking, pair rule, reservation counter and `pairExtra` as switches | sim `ware_slot.hpp`, `world.cpp`, `market.cpp`, `logistics_cost.hpp` | +60/−90 | hash dump |
| 4 | Pickup, hand-over and walk gates on the kind | sim `deliver.cpp`, `world.cpp` | +50/−70 | hash dump |
| 5 | Bidding: kinds instead of `storeSource`; one `barred` helper | sim `logistics.cpp`, `delivery_target.cpp`, `logistics_cost.hpp` | +30/−55 | hash dump |
| 6 | Load recount and rights through the runtime functions and `refusableWares`; `pairPossible` for the load pair check | sim `ware_slot.hpp`, `world_check.cpp`, `world_commands.cpp` | +60/−130 | hash dump; save/load tests (F2 case) |
| 7 | Role structs as members of `House`; `hostsRecruits` rename; `sim.md` ownership row | sim new `house_roles.hpp`, `house.hpp`, and the call sites of moved fields | +80/−40 | hash dump |
| 8 | ui shared `WareCell` and `UnitChooser`; collapsed actions | ui `house_panel.hpp/.cpp` | +130/−230 | quick suite; owner checks panels |
| 9 | game descriptors with phase, replacing the builder's if-chain | game new `house_role_ui.cpp`, `house_panel.hpp/.cpp` | +170/−200 | quick suite; owner checks panels |
| 10 | Click dispatch through descriptors; shared click helpers | game `game_input.cpp`, `house_role_ui.cpp` | +110/−210 | quick suite; owner checks clicks |

Lines are production lines. The estimates of the design note are kept for the unchanged slices. Slice 1 is split from
the note's +30/−35 and slice 6 adds `pairPossible` to the note's +50/−130. In total about +755/−1090, a net of about
−335 lines. Order: data flags (1a, 1b, 2) first; the ladders (3 to 6) before 7, because they gather most stock and
market reads into a few functions, so slice 7 touches fewer sites; panels (8 to 10) last, reading the role structs.

**Amendment, 2026-11-21 (session 121).** Measured slices did not shrink the code as estimated: a ladder site is
2–4 lines, so testing the kind instead of a predicate is line for line. Slices 1a, 1b, 2 and 3 landed at −3, +19,
+33 and 0 lines. Changed scope:
- The kind tests that name more than one kind are `switch`es over all four enumerators with no `default`, so
  `-Wswitch` lists every site when a kind is added. The single-kind predicates (`isStore` and the others) stay as
  one-line wrappers. Two private `World` helpers, `bookTarget` and `releaseTarget`, replace the copied booking and
  release in `openDelivery`, `closeDelivery` and `retargetDelivery`.
- Slices 4 and 5 are dropped: about 0 lines each, and slice 4's reordering of `abandonWalk` and `abandon` is not
  visible in the hash dump.
- Slice 7 is dropped: it adds lines and only groups fields. Role structs come when work on a role needs them.
- Slices 8 to 10 shrink to shared `ui::WareCell` and `ui::UnitChooser`, one click branch for store and barracks
  cells, `chooserOf` in the builder and a `stepChoice` click helper. The descriptor table, `PanelContext` and the
  phase values are dropped: measured at +55 and +25 lines, against −85 for the shared widgets.
- Slice 6 stays as decided.

## Alternatives considered
- **Side tables `RoleTable<S>` keyed by house slot** (first design) → net about +100 lines, a lifecycle (attach in
  `completeSite` and `insertBuiltHouse`, release at sweep), a save bump and a new class of slot-keyed bugs, for under
  0.5 MB on large maps. Revisit only if a profile shows that `House` size matters.
- **`std::variant` of role state in `House`** → roles compose: a market is a stock pool plus a trade, a barracks a
  stock pool plus recruits, so one alternative cannot hold them.
- **Delivery kind stored as a field in houses.json** → a data-format change with no code gain now.
- **Per-type table of derived kinds** → one more table to keep in sync, for a test that is already O(1).
- **Virtual role objects** → dynamic dispatch in the logistics hot path.
- **Accessor layer over the role structs** → more lines and no gain over direct member access.
- **Allow `market` with `accepts` and rely on the ladder order** → different booking and hand-over for such data
  (review F1).
- **Flat panel list with an `exclusive` flag** → cannot express the phase chain (review F6).

## Consequences
- **Gained:** one function decides the delivery target; the restated ladders go; role state is grouped by role without
  a save or lifecycle change; about −335 production lines (estimate above).
- **Lost, accepted:** `House` stays large. Role state sits on every house, about 430 of about 550 bytes (estimate).
  Revisit only if a profile shows that it matters.
- **Save format:** no version bump, so saves stay valid. No `[.house-dump]` test is added; the hash dump covers the
  slices. Load validation is not visible in the hash, so slice 6 is checked by its save/load test.
- **Docs:** [sim.md](../architecture/sim.md) gets the new ownership row for per-role house state in slice 7.
  [house-roles.md](../design/house-roles.md) follows this ADR.
- **Not decided here:** a later single save version bump that gives each role struct its own visit and validation
  block. It is not part of this ADR.
