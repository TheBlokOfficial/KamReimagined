# House roles as a shared mechanism (code-quality step 6)

Decided in [ADR-0023](../decisions/0023-house-roles.md) after the [review](../archive/reviews/house-roles-review.md); where this note and the ADR differ, the ADR wins. Internal change only: no player-visible difference. Sources:
[house-roles-sim.md](../archive/recon/code-quality-recon/house-roles-sim.md) and [house-roles-ui.md](../archive/recon/code-quality-recon/house-roles-ui.md)
(both pinned e6ca736), [houses-special-cases.md](../archive/recon/code-quality-recon/houses-special-cases.md) §4,
[sim.md](../architecture/sim.md).

## Problem

**One fat struct.** `House` has about 45 fields; about 22 of them belong to one role (store, barracks, market, school,
inn) but sit on every house, roughly 430 of about 550 bytes (estimate from field types, padding not measured). Role
state is interleaved with generic state in `House::visit`, so every mechanic edits the shared save order, `operator==`
and `housesMatchTerrain`.

**Ladders.** The delivery-target decision (stock target, then market, then slots) is restated at about ten sites:
`openDemand`, `offeredWares`, `sourceReservation`, open/close/retarget booking, pickup, hand-over, walk gates, the pair
rule twice and the load recount. Role predicates are called about 110 times in 16 sim files; role fields are hit about
150 times in 22 files. `World::isBarracks` (recruit host) and `sim::isBarracks` (arms stock target) share a name.

**Strings and panel.** Three string keys remain (`"iron_smithy"`, beast house keys, `kStatsPlan`). Each panel
mechanic is a trio (page optional, builder if-chain branch, `HouseAction` click branch) tied only by naming; store and
barracks ware cells, school and barracks choosers and the two mode cycles are copy-paste. One enum setting (woodcutter
mode) touched 14 files in 5 modules.

## Decisions

**Delivery kind is derived, not stored.** `deliveryKind(types, house) -> DeliveryKind {Slots, Store, Barracks,
Market}` is an inline function of `accepts`, `market` and `buildState`, and every ladder becomes one `switch` on it.
The ladder order (store, barracks, then market) lives only in this function, and the houses.json loader rejects a type
that sets both `accepts` and `market` (review F1), so the market position cannot change a result. Rejected: a `"delivery"` field in houses.json (cleaner, but a data-format change
with no code gain now); a per-type derived table built with the rules (one more table to keep in sync for an O(1)
test that is already O(1)); virtual role objects (forbidden in the hot path).

**Role state as structs in `House`.** Plain members `StockPool`, `MarketTrade`, `RecruitHost`, `SchoolQueue` and
`InnSeats`, read directly (`house.stockPool.stock[w]`). No side tables, no lifecycle, no accessors: a struct is always
there and zero without its role, and `visit` keeps today's field order, so the bytes and the hash do not change.
Rejected in [ADR-0023](../decisions/0023-house-roles.md): side tables keyed by house slot (net growth of code, a
lifecycle and a save bump for under 0.5 MB).

**Names.** `World::isBarracks` becomes `hostsRecruits(type)` (`!equips.empty()`); the arms stock target is
`DeliveryKind::Barracks`. Commands, the codec and scenario vocabulary do not change; per-role scenario registration
is out of scope.

## Role interface

Static dispatch: each decision is one function with a `switch (deliveryKind(...))`; functions keep their current home
(World members in `world.cpp`, `market.cpp`, `deliver.cpp`) unless noted. No new RNG draws, same call sites in the same
loops.

| Decision | Function | Replaces |
|---|---|---|
| Target kind | `deliveryKind` (ware_slot.hpp) | `isStore`, `isBarracks`, `isStockTarget`, `isMarket`, `usesDemandSlot` (ware_slot.hpp:49-81) |
| Demand | `openDemand` (switch) | world.cpp:442-462; unlimited test in logistics.cpp:162-173 and delivery_target.cpp:152 via `kUnlimitedDemand` |
| Store barred | `barred(kind, barredMask, ware)` | logistics.cpp:149, delivery_target.cpp:72,151,251, world.cpp:473 |
| Offer | `offeredWares` (switch) | world.cpp:407-434 |
| Pair rule | `stockPairAllowed(sourceKind, mode, keepIn, targetKind)` | world.cpp:770-777; load check `pairPossible(sourceKind, targetKind)`, mode-free, replaces world_check.cpp:304-308 |
| Bid extra | `pairExtra(sourceKind, targetKind, ...)` | logistics_cost.hpp:49-65 and the `storeSource` bool in 3 callers |
| Scarce offer | `type.orders \|\| type.scarceOffer` | `ironSmithyType` scan (logistics_cost.hpp:125-153, 4 callers) |
| Reservation counter | `sourceReservation(ref, ware, Take/Release)` | world.cpp:97-102, market.cpp:102 |
| Pickup | `takeFromSource` | deliver.cpp:122-142 |
| Hand-over | `giveToTarget -> Arrival {None, Trade, StartTraining}` | deliver.cpp:330-350 (trade at :360 and inn seat at :363-372 stay after it) |
| Demand booking | `bookDemand(ref, ware, delta)` | world.cpp:481-483, 500-514, 531-553 |
| Walk gates | `walkGate -> {Go, Refused, Withdrawn, OverMax, Abandon}` | deliver.cpp:196-266, `consumed` :106-109, `takeOutSlot` :97-102 |
| Load recount | same `sourceReservation` and `bookDemand` on zeroed counters | world_check.cpp:~280-379, :336 |
| Accept/take-out rights | `refusableWares(type) -> WareMask` | world_commands.cpp:40-88, world_check.cpp:97-113 |

## State layout

| Group | Fields | Holder | Owner | Present for |
|---|---|---|---|---|
| Generic | type, owner, x, y, damage; slot economy (wareIn, wareOut, reservedOut, reservedIn, openDemand, inTransitDemand); worker and work state; buildState, progress, entranceHadRoad, repair, closedForWorker; deliveryMode, pendingMode, modeAt | `House` | as today | every house |
| Refusal | `notAccept[28]` becomes `refused` (u32 mask) | `House` | logistics | rights from `refusableWares` |
| Work parameters | order[4], lastOrderProduced, orderCompletedShown; beastAge[5]; woodcutterMode | `House` | work | flag-gated |
| `StockPool` | stock[28], reserved[28], `keepIn` mask (was `notTakeOut`) | struct in `House` | logistics | `accepts != None \|\| market` |
| `MarketTrade` | from, to, amount, inFlight, out[28], outReserved[28] | struct in `House` | market | `market` |
| `RecruitHost` | recruits, rallyPoint, refuseRecruits (was `notAcceptRecruit`) | struct in `House` | barracks | `!equips.empty()` |
| `SchoolQueue` | queue[6], trainingStart | struct in `House` | school | `!trains.empty()` |
| `InnSeats` | eaters[6] | struct in `House` | inn | `inn` |

**Why the generic rows stay.** Delivery mode and the slot economy serve every house with wares. Refusal is read by
the generic walk gate (deliver.cpp:202) and the slot path, and serves store, barracks and the armor workshop; one mask
whose allowed bits come from type data replaces three special cases. Work parameters are 16 bytes, owned by work and
read in its per-house tick; they stay in `House`. The school's gold stays in `wareIn[0]` (slot economy); the lock
reads `SchoolQueue`. The role structs keep `House` at its current size (about 550 bytes, estimate): the cost is
accepted, and it is revisited only if a profile shows that the size matters.

**Not in this design.** No `RoleTable<S>`, no public role views, no `forEachRoleTable`. A new role is a struct
member of `House` plus its lines in `visit` and validation. sim.md's ownership row "per-role house state" is updated
in slice 7 ([ADR-0023](../decisions/0023-house-roles.md)).

## Save and verification

**No save change.** The save version stays 72 and `visit` writes the same fields in the same order, so saves and
the hash are unchanged. Version-72 saves keep loading.

**Checks.** Slices 1a to 7 are checked by the hash dump (tests/content/state_hash_dump_test.cpp), byte-identical to
their base, with the quick suite green. The dump cannot see load validation, so slice 6 also gets the save/load tests
named in the ADR. Slices 8 to 10 are checked by the quick suite and the owner's in-game check. No `[.house-dump]` test
is written.

## Panel and input

**ui: shared widgets, final strings.** `WareCell {icon, count, refused, keptIn, hint}` serves `StorePage` (28 cells)
and `BarracksPage` (11 cells); `UnitChooser {unitName, scrolls, canPrevious, canNext, canAct}` serves school and
barracks. One build/apply helper and one control-id struct each; page ids grouped per page struct. Actions collapse:
`WareCell(slot)` replaces StoreWare and BarracksWare; `ChooserPrevious/Next/Act` replace six school and barracks
actions. Layout constants, text ids and sprite ids stay where they are. Rejected: one `std::variant` page (pages are
not exclusive: woodcutter and school show beside the lines).

**game: one descriptor per role page.** In a new `game/src/house_role_ui.cpp`, each page has a descriptor with
`shows`, `fill`, `click` and its phase in the builder chain. The builder runs the phases in order: the site and
economy guard, woodcutter before the worker row, market and store skip the worker row, barracks keeps it, then school
and lines and orders (review F6, game house_panel.cpp:208-421). A flat list with one `exclusive` flag cannot express
this, so it is not used. `HouseBinding` holds what a click needs from the frame's model, so `ui` stays free of `sim`;
the binding shape and the exact phase values are fixed by slice 9's mapping. GameInput keeps the generic actions
(repair, closed, delivery, demolish) and otherwise asks the shown descriptors. Shared helpers: `wareCellClick` (accept
on LMB, take-out on RMB, Shift for all), `chooserClick` (step or act), `cycleMode(mode, count, click)`. The optimistic
chooser choice stays in `game` (GameInput) and reaches the descriptors through `PanelContext`. A new mechanic then
edits its page widgets and one descriptor, not four sites.

## Slices

The slice list (goal, files, line estimate, check) and the order are in
[ADR-0023](../decisions/0023-house-roles.md), Decision "Slices". The note's side-table slices are dropped.

## Open questions

Decided in the ADR: loader rejection of `market` with `accepts` (slice 1a); work parameters stay in `House`; refusal
is a generic `House` mask; no release or lifecycle; no `[.house-dump]`.

1. **Descriptor shape:** the phase values and the binding a click reads, fixed by slice 9's mapping.
2. **Slice 7 size:** the role fields have many call sites (about 22 files). If the mapping shows more than the slice
   limit, slice 7 is split by role, each part hash-neutral.
