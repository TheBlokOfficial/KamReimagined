# House record, ware slots, delivery kind

Part of the [economy architecture](../README.md). Today's code: `house.hpp`, `ware_slot.hpp`, `world.cpp`
(`updateInputDemand`). Decision: [ADR-0023](../../../decisions/0023-house-roles.md).

## The House record

`House` is one flat struct for every type and every site, in the house registry of `World`. It is saved and hashed
through `House::visit`, which also holds the cheap range checks; `World` validates cross-links on load. Field groups:
identity (`type`, `owner`, position, `damage`); generic state (`buildState`, `progress`, `worker`, `workState`,
`exhausted`, `closedForWorker`, `deliveryMode`, `pendingMode`, `modeAt`); ware state; role state (order, beast,
woodcutter, school, barracks, inn, market), zero or empty without the role.

- **Build state** `Fenced`, `Wood`, `Stone`, `Done`. A house not made by a builder is `Done`. A non-`Done` house is a
  site: it takes only the build wares in input slots 0 and 1 (`BuildWares`, resolved in `World` from the ware keys
  `timber` and `stone` of `wares.json`), has no worker, offers nothing and has no delivery mode.
- **Work state** `Empty`, `Idle`, `Work`: the worker's arrival sets `Idle`, the work cycle `Work`, only `Work` smokes.
  `workAnimStart` anchors the animation step, so render derives the frame from the tick; never above the tick.
- **Exhaustion** (`HouseExhaustion`) records why the last search found nothing, so a message is raised once until the
  resource reappears ([deposits.md](../production/deposits.md)).

## Ware slots

Three shapes, picked by the type's `data::HouseEconomy` ([data-files.md](../data-files.md)):
- **Slots**: up to `kHouseWareSlots` input and output slots; the ware of a slot is the type's `inputs` and `outputs`
  order, so only counts are state (`wareIn`, `wareOut`). `wareSlot` and `inputSlot` map ware to slot; `inputSlot` lets
  the build state win over the type.
- **Stock**: a store (any ware) and a barracks (arms) hold counts by ware id in `stock`.
- **Market lanes**: `stock` is In, `marketOut` is Out.

Saved counters make the delivery pass deterministic: `reservedOut`, `reserved`, `marketOutReserved` (pieces an open
delivery will take from an output, stock or Out lane), `reservedIn` (input pieces a TakeOut delivery will take),
`openDemand` (demand not yet matched), `inTransitDemand` (deliveries on the way). Logistics writes them.

`updateInputDemand` is the one place that sizes demand: per input slot as much as keeps queued demand under a fixed cap
and stock plus queued demand under the hand's distribution value (a town hall uses `maxGold`). A negative change cancels
open demand first, then marks in-flight deliveries `closing` (`markClosing`, highest record slot first). It runs on
insertion, completion, `SetWareDistribution` and when a ware is consumed or added. Mission setup adds wares through
`addInputWares`, `addOutputWares` and `addStoreWares`, clamped at the field width, marking logistics due.

**A reservation may exceed its stock.** Production, meals and training use reserved input pieces and equipping uses
reserved barracks stock, as in Remake; a serf that finds no piece abandons before the pickup. Checks therefore do not
demand `reserved <= stock` there (only the market Out lane has it).

## Delivery kind

`deliveryKind(types, house)` replaced delivery ladders restated at about ten sites with one derived value:

| Kind | Rule | Takes wares as |
|---|---|---|
| `Slots` | any site, and every house with neither `accepts` nor `market` | input slots, per-slot demand |
| `Store` | `accepts` is `any`, `Done` | any ware into `stock`, unlimited unless refused |
| `Barracks` | `accepts` is `arms`, `Done` | arms into `stock`, offered as `World::stockPairAllowed` lets it |
| `Market` | `market` set, `Done` | by its trade |

- The kind is derived, not saved; a site is always `Slots`, so a store under construction takes build wares.
- The loader rejects a type with both `accepts` and `market`; the store is tested before the barracks, as in Remake.
- A site that depends on more than one kind switches over all four with no `default`, so `-Wswitch` lists every site
  when a kind is added; single-kind wrappers (`isStore`, `isBarracks`, `isStockTarget`, `isMarket`, `usesDemandSlot`)
  stay one-liners.
- `pairPossible` is the mode-free pair rule for load validation only (an evacuation record stays valid until its serf
  sees the source leave TakeOut); `stockPairAllowed` is the run-time rule.
- `refusesInputs` marks the armor workshop (`inputToggle`): a refused input gets no new delivery while its queued
  demand stays.
- `World::isBarracks(house)` means "hosts recruits" (type has `equips`, any build state); `sim::isBarracks` means the
  arms stock target; `hostsRecruit(house, unitType)` adds that the unit type is the house's `resident`.
- Roles outside the kind (school, inn, town hall, farm, woodcutter, order houses) are told apart by type data: `trains`,
  `inn`, `maxGold`, `orders`, `fieldWork`, `beasts`.

## Inputs and outputs

Reads: `House` fields, `offeredWares`, `openDemand` ([offers-and-pass.md](../logistics/offers-and-pass.md)). Writes:
logistics owns the counters, `updateInputDemand` the demand. No event.

## Invariants

`House::visit` bounds enums and counts; only a type of the matching role holds school, barracks, inn, market,
accept-flag or order state; `schoolMatchesType` (waiting slots fill from slot 1, a slot-0 trainee holds a gold, an empty
slot 0 has no start tick); `housesMatchTerrain` (locks lie exactly on footprints whose state allows them; a Fenced or Done
house holds no wares in slots 0 and 1, a Wood or Stone one only those two). Reservation sums are in
[offers-and-pass.md](../logistics/offers-and-pass.md).

## Gaps

- Role state sits on every `House` (about two dozen fields) and role tests are ladders (`schoolOf` on `trains`,
  `innSeats` on `type.inn`, `isMarket` and `isBarracks` repeated in `deliver.cpp`, `world.cpp`, `world_check.cpp`,
  `completeSite`). ADR-0023's role structs are not built and its amendment dropped the slice; revisit if a profile shows
  `House` size matters or a role needs a struct. sim.md lists the per-role row as a target.
- Two `isBarracks` with different meaning; the ADR names the rename to `hostsRecruits(type)`, not done.
- `kWareCount` is checked against `wares.json`, so a data file cannot add a ware; `kMaxLockableHouseTypes` (a u32 mask per
  hand) caps types and a type past it is never buildable.

## Tests

`house_test`, `house_types_test`, `houses_kam_remake_test` (the `market` with `accepts` rejection), `ware_types_test`;
`mission_houses_test` in `tests/content`. The `pairPossible` case of an evacuation record whose source returned to
`Delivery`, which ADR-0023 asks for, was not found among the tests.
