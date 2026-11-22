# Assessment: the code-quality program in `sim` (pinned to 27eb9d6)

**Verdict.** Cleanliness: **gain, small**. Real copies are gone (six `isIdle`, the door formula, the dirty-flag
writes) and `world.cpp` is navigable, but the delivery ladders were only reworded. Modularity: **neutral**. `World`
has the same 338 member definitions and the same flat state, so every system still reaches everything. Its code now
sits in more files, so one mechanic is spread over more files than before.

**Baseline.** The session-116 notes were committed in a0b8d52 and read at main `deab57b` (houses-logistics.md,
houses-special-cases.md). The sim commits since then are ten non-merge commits. Together they change 32 files, +1999/−1867, a net of +132 lines.

## 1. Change cost

**Walk-through: a new house role that holds a stock and refuses wares** (a second kind of store). Today it touches:

- `house.hpp`: the field and its `visit` lines.
- `world_save.hpp`: the version.
- Load checks in two files, `world_save.cpp` (42 `ar.check`, including the arms check at :307) and `world_check.cpp`
  (the rights and recount, the ranges in map-6).
- The command: `command.hpp` (struct and variant), `command_codec.cpp`, the `world.hpp` declaration,
  `world_commands.cpp` (the apply) and the hand-trait list at `world.cpp:26-42`.
- `DeliveryKind` in `ware_slot.hpp:51-61`.
- The ladder sites: `world.cpp` (`offeredWares`, `openDemand`, `openDelivery`, `closeDelivery`, `retargetDelivery`,
  `stockPairAllowed`, `storeBarred`, `addStoreWares`), `market.cpp` (`sourceReservation`), `logistics_cost.hpp`
  (`pairExtra`), `deliver.cpp` (six kind tests, map-4), `logistics.cpp` and `delivery_target.cpp` (`storeSource`,
  `barred`).
- The completion flag inheritance at `world_houses.cpp:80-88`.
- Scenarios in `content`: `scenario_file.hpp`, `scenario_order_table.cpp`, `scenario_orders.cpp`,
  `scenario_setup.cpp` and `scenario_expect_table.cpp`.
- The panel: `ui/house_panel.hpp/.cpp`, `game/house_panel.cpp` and `game_input.cpp`.

That is about 15 sim files, 5 content files and 4 ui/game files. By concept it is the same 8 places as at the
baseline, and none was removed. By file it grew. `notAccept` is in 14 files (11 at baseline), `notTakeOut` in 11 (8),
`stock[` in 13 (11) and `SetHouseAccept` in 11 (9). The `world.cpp` cut and the `content` split each turned one edit
site into several.

**A silent trap remains.** The kind tests are `if` chains that fall through to `Slots` (for example `world.cpp:414-421`,
`447-458`, `480-486`). No `case DeliveryKind` exists anywhere. A new enumerator therefore compiles
cleanly and acts as `Slots` at every site that was missed. A `switch` without `default` would let `-Wall -Werror`
(`cmake/KrModule.cmake:14`) list those sites. ADR-0023 asked for switches, but slice 3 did not use them.

## 2. Coupling

**`World` is still the god class, spread over more files.** There are 338 `World::` definitions in `src/sim/src` at
both commits. `world.hpp` has 1375 lines (1371 at baseline) and about 61 data members (62). The whole class still has
no `friend` and no per-system header. The new files touch many World members (out of 56 in the header):

| File | Members |
|---|---|
| `world_houses.cpp` | 18, from terrain, passability, occupancy, units, deliveries, stats, events and fields; it also calls about 35 other members (`closeDelivery`, `retargetDelivery`, `evictWorker`, `joinGroupOnExit`, …) |
| `world_save.cpp` | 34 |
| `world_check.cpp` | 13 |
| `world_commands.cpp` | 11 |
| `world_fields.cpp` | 5, the only cohesive one |

**What narrowed.** Two free load checks over explicit pools (`world_internal.hpp:61-64`), the `markLogisticsDirty()`
setter (`world.hpp:1336`) and three helper headers (`door_walk.hpp`, `unit_idle.hpp`, `footprint_pos.hpp`). The
dirty flag has one writer but still 36 call sites, so each site must still remember to call it. No state struct,
`WorldView` or `WorldBuilder` exists yet. The recon order was split files (4), then state structs (2); step 2 was
skipped.

## 3. Duplication

**Removed for real.** Six file-local `isIdle` copies (`build_task`, `citizen_home`, `deliver`, `group_order`,
`house_work`, `inn` at deab57b) became one in `unit_idle.hpp:10`. The door formula became `doorOf` (29 uses).
Walk-to-door and leave-house became `door_walk.hpp`, used by 11 files. `scarceOffer` replaced a key-string scan.

**Still copied.**

- *Book and release.* The target booking (market `marketInFlight`, otherwise the slot `openDemand`/`inTransitDemand`)
  is written twice: `openDelivery` `world.cpp:480-486` and `retargetDelivery` 545-551. The release with the `closing`
  rule is written twice too: `closeDelivery` 500-512 and `retargetDelivery` 529-538.
- *Recount.* The load recount in `world_check.cpp` restates the `sourceReservation` ladder (map-6).
- *Kind predicates.* `isStore`, `isBarracks`, `isStockTarget`, `isMarket` and `usesDemandSlot` are kept as wrappers
  (`ware_slot.hpp:63-86`). They have 61 calls outside the header (80 at baseline), against 5 `deliveryKind` calls.
- *Updater list.* The task updater list in `updateUnit` is still written twice (sim.md, no step planned).

## 4. What is going wrong

**The line estimates assume long ladders, but the ladders are short.** Each ladder site is two to four lines.
Swapping `isMarket(...)` for `kind == DeliveryKind::Market` is one line for one line, and a switch over four
enumerators is no shorter. So slice 3 came out at +37/−37 (550dc52) and maps 3–6 forecast +15, −5, 0 and −15 to −25,
against the ADR's −30, −20, −25 and −70. The lines that could go are in repeated sequences: the book/release copies,
the recount and the rights rule stated in both `world_commands.cpp` and `world_check.cpp`. The ADR slices target the
form of the ladders, not these copies, so they keep them.

**The cuts are orthogonal to sim.md.** Moving `World::` definitions into `world_*.cpp` keeps full access for every
function, so it neither approaches nor blocks owned state structs. File size went down, but the obligations per
mechanic did not. Side tables were rejected and the role structs (slice 7) stay inside `House` with no own `visit` or
validation block, so a role's state still has no owner that saves and checks it. The step that moves ownership
(roadmap step 5) is deferred to "only what phase 4 needs" (`WorldBuilder`). Net result: the program optimises file
size and line balance, while the stated problem was edit sites per mechanic and reach. Neither metric is tracked.

## 5. What would reduce change cost or coupling

**A. Book/release helpers and real switches.** Add two private World functions, `bookTarget(House&, ware)` and
`releaseTarget(Delivery&, House&)`, used by `openDelivery`, `closeDelivery` and `retargetDelivery`. Turn every
`DeliveryKind` chain into a `switch` without `default`, and delete the single-kind wrappers as their callers move. A
new kind then fails the build at every site that misses it. Cost: one slice, about −25 lines, checked by the hash
dump.

**B. A `LogisticsState` with delivery functions over explicit references.** This is the first real step-5 boundary.
Move `m_deliveries`, `m_foodDemands` and `m_logisticsDirty` into a struct. Have open, close, retarget and
`sourceReservation` take that struct plus `Pool<House>&`, and make `World` forward to them. Logistics owns the ware
counters per sim.md, so ware moves have one door and the dirty flag is set inside it. Cost: 2–3 slices, net about 0
lines.

**C. Each role struct saves and validates itself.** This is the bump ADR-0023 left undecided. `StockPool`,
`MarketTrade` and the other role structs each get their own `visit` and `validate`, called from `House::visit` and from
one load hook. A new stock role then edits its struct file and one registration line, not `house.hpp`, `world_save.cpp`
and `world_check.cpp`. Cost: an ADR plus about 2 slices and one save-version bump. Old saves are rejected unless a
migration is written, which is the owner's call.

**Measure differently.** Before the planned heat-map rerun, count edit sites per mechanic (the walk-through above) and
World members per file.
