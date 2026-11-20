# Houses, movement, wares, delivery chain (sim local structure)

Scope: civilian movement, entering houses, ware storage, serf delivery chain. Evidence from reading code at HEAD deab57b. Not verified: runtime behaviour, other slices' areas (house_work.cpp beyond the enter/return sites, group/combat).

## 1. Entering and leaving a house

**Primitive is generic.** One `World::enterHouse` (`world.cpp:1633`), `finishEntry` (`world.cpp:1658`) and `leaveHouse` (`world.cpp:1752`) serve every unit and house. Enter takes a unit standing on the door tile, does one step N and hides it. Leave picks S, else SW/SE, else waits. This part works as the owner expects.

**Not generic: the walk to the door and the "enter" phase handshake.** Every flow re-implements "compute door, if on it call enterHouse and retry, else walkUnitTo door, step out first if inside, wait until idle". Variants:

| Flow | Location | Real rule difference? |
|---|---|---|
| Worker/recruit goes home | `citizen_home.cpp:208-229` (`walkHome`), phase `Enter`/`Rest` `:86-100` | Real: W7 idle state, barracks recruit list |
| Serf delivers (to source/target) | `deliver.cpp:274-290`, leave `:243-246`, `:305-309` | Real: pickup/hand-over timings |
| Soldier/citizen eats at inn | `inn.cpp:63-84`, Enter `:85-113`, Leave `:119-125` | Real: seat slots, meals |
| Hungry-walk loop (home -> out -> in) | `inn.cpp:227-294`, door `:278-283` | Real: I-rules |
| Field worker returns with product | `house_work.cpp:1047-1067` | Real: workState, product store |
| Worker steps out to work | `house_work.cpp:966-972` | Plumbing: same leaveHouse |
| Builder at site | `build_task.cpp:94` leaves only; sites are never entered (`deliver.cpp:259-265`) | Real |
| Recruit enters barracks | no own path; `finishEntry` special-cases it `world.cpp:1673` | Real list, but hidden inside generic entry |
| Graduate leaves school | `spawnInHouse` `school.cpp:216-225` creates the unit at the entrance | Real (unit born inside) |

Duplicated plumbing: door formula `x + entranceOffsetX(), y + 1` is recomputed inline at ~22 sites (Grep `entranceOffsetX\(\)`: 30 hits in 11 files; e.g. `house_work.cpp:498,565,607,672,839,937`, `delivery_target.cpp:65,129,141,199,233`, `barracks.cpp:80,98`, `inn.cpp:72,169,186,278`, `deliver.cpp:251`, `citizen_home.cpp:184,210`, `logistics.cpp:26` lambda `doorOf`, `world.cpp:1640,1665,1758`). No `doorOf(house)` on World or on House. Five sites (`deliver.cpp:274`, `citizen_home.cpp:212`, `inn.cpp:73`, `inn.cpp:280`, `house_work.cpp:1052`) are the same 3-line "at door -> enterHouse, set task phase Enter" block, each with its own task enum (`HomePhase`, `DeliverPhase`, `EatPhase`, `HungryPhase`, `FieldStep`). Each also has its own "hiding finished" wait (`citizen_home.cpp:89`, `inn.cpp:86-92`, `house_work.cpp:1069`). Task structs are per-flow, so "go in, do X, go out" is a hand-written state machine every time.

Walking itself is generic: `walkUnitTo(id, RouteGoal, RouteMode)` (`unit_walk.cpp:59`), `walkUnitToHouseBand` (`:79`), `houseGoal` (`:99`), `abandonWalk`. Route modes (Road, RoadLeadIn, Free) are chosen by each caller (`deliver.cpp:281`, `citizen_home.cpp:223`, `inn.cpp:80`, `house_work.cpp:1061` uses Free where the others use RoadLeadIn; not checked whether that is a rule or drift).

## 2. Ware storage

Data side is clean: which ware a slot holds comes from `data::HouseEconomy` inputs/outputs (`ware_slot.hpp:17-46`, `house.hpp:97`). State side is not one container. `House` (`house.hpp:98-200`) holds separate count representations:

1. `wareIn[slot]`, `wareOut[slot]`, indexed by slot of the type table (`house.hpp:105-106`).
2. `stock[ware]` indexed by ware id: store, barracks, and the market's In (`:114`).
3. `marketOut[ware]` the market's Out (`:170`).
4. Construction site: reuses `wareIn[0/1]` with a different meaning via `BuildWares` (`ware_slot.hpp:36-46`, `house.hpp:79`).
5. Inn: eaten food is `wareIn` plus `eaters[].ware` (`house.hpp:162`); school: gold in `wareIn[0]` plus a lock (`world.cpp:996-1000`, `school.cpp:176`).
6. Reservations, one set per representation: `reservedIn[slot]`, `reservedOut[slot]`, `reserved[ware]`, `marketOutReserved[ware]` (`house.hpp:108,117,173,197`).
7. Demand, three representations: `openDemand`+`inTransitDemand` per slot (`:110-111`), `marketInFlight` (`:174`), `kUnlimitedDemand` computed for store/barracks (`world.cpp:1008-1014`), plus builder/warrior demands in `m_foodDemands` and `BuildTask` (`logistics.cpp:100-112`).
8. Per-ware flags `notAccept`, `notTakeOut` (`:184,187`), applying to ware-id space, while slots use slot space.

Result: about 3 count spaces (slot-in, slot-out, ware-id x2 for market) x up to 3 counters (count, reserved, demand). All `House` fields are always allocated (arrays of `kWareCount` x6 per house regardless of type), and a type-specific validity check runs on load (`world.cpp:142-168`).

Consequence: the same "add one piece / remove one piece" is hand-written per representation. Take-out branch ladder at `deliver.cpp:126-146` (store/barracks, market, out slot, in slot) and put-in ladder at `deliver.cpp:339-357` (market traded, market out, stock, slot, site). 73 direct count accesses across 10 files (Grep `.wareIn[|.wareOut[|.stock[|.marketOut[`; `world.cpp` 22, `market.cpp` 20, `deliver.cpp` 9, `house_work.cpp` 7).

## 3. Delivery chain

The pipeline is one: offers -> `updateLogistics` pass (`logistics.cpp:25`) -> `openDelivery` (`world.cpp:1024`) -> `DeliverTask` state machine (`deliver.cpp:34`) -> `closeDelivery` (`world.cpp:1052`), with `retargetDelivery`, `findNewTarget`, `findBetterTarget`, `takeOrderFrom` (`delivery_target.cpp:29,123,193`). `Delivery` record is `{source, ware, target, targetUnit, carrier, pickedUp, closing}`. The serf walk/leave/enter code is a single path. Rules that really differ (store never to store, barracks arms-only, market trade, site hand-over outside, builder/warrior hand-over beside the unit, town hall max, TakeOut/Closed modes) are real KaM rules (D4-D8, M8-M10, L5).

But endpoints are not an interface. Endpoint kinds: ordinary house, construction site, store, barracks, market, builder (unit), warrior wanting food (unit) = 7. The kind is not a type, it is re-derived from `HouseTypeDefinition::accepts/market`, `buildState` and `targetUnit.empty()` in each place:
- Predicates `isStore/isBarracks/isStockTarget/isMarket/usesDemandSlot/refusesInputs` (`ware_slot.hpp:49-81`). 97 uses in 10 files; `world.cpp` 55, `deliver.cpp` 10, `delivery_target.cpp` 6, `logistics.cpp` 3, `market.cpp`, `barracks.cpp`.
- Three-way ladders on "market / demand slot / stock" repeated verbatim: `openDelivery` `world.cpp:1042-1048`, `closeDelivery` `:1062-1074`, `retargetDelivery` `:1091-1113` (old and new target), `openDemand` `:1005-1021`, `offeredWares` `:970-993`, `sourceReservation`, load validation `:142-168`, `:556-613`. Adding a flow that changes demand needs edits in all.
- A second pair path for unit targets (`logistics.cpp:198-230` builder, `:235-270` warrior), duplicated bodies with different salts; `openBuilderDelivery` separate from `openDelivery`; `deliver.cpp:153-200` is the unit-target branch inside the walking phase.
- `isBarracks` exists twice: free function with `accepts == Arms` (`ware_slot.hpp:56`) and `World::isBarracks` with `!equips.empty()` (`world.cpp:1681`), two definitions of the same concept.

Manual `m_logisticsDirty = true` sites: 38 (Grep), spread over `world.cpp` (16), `market.cpp` (5), `build_*.cpp` (3), `deliver.cpp`, `delivery_target.cpp`, `school.cpp`, `inn.cpp` (2), `house_work.cpp` (2), `plan.cpp`, `unit_walk.cpp`. They mark "offer or demand changed" and are written by the code that changed `wareOut`, `openDemand`, a free carrier, etc.; forgetting one produces a delay only visible as a late delivery (a stall until the next trigger or `m_logisticsEveryTick`, `world.hpp:869`). Other hand-kept invariants: `updateInputDemand(house)` must follow every `wareIn` change (`deliver.cpp:145`, `inn.cpp:144`, `school.cpp:177`); `closeDelivery` must undo `inTransitDemand` exactly once with `closing` (`world.cpp:1069-1073`, `markClosing` `:944`); reservation counters may exceed stock for TakeOut/barracks and the serf "abandons at source check" (`house.hpp:112-117,194-197`, `deliver.cpp:110-113`); `world.cpp:142-168` validates these by hand on load.

## 4. Verdict and target shape

**Verdict.** The owner's thesis holds for the state and the endpoint, not for the walking: the generic movement mechanisms (`enterHouse`, `leaveHouse`, `walkUnitTo`, the single delivery pipeline) exist, but the layer between them is per flow: door computation, "enter then wait" handshake, ware add/remove by representation, endpoint kind ladders. A new house that uses only slots (most of them) is data-only; a new ware flow or a house-like entity (market-style, inn-style) touches `ware_slot.hpp`, `world.cpp` ladders, `deliver.cpp`, `logistics.cpp`, load validation. That matches the "from scratch" feeling.

**Keep as is.** `enterHouse/finishEntry/leaveHouse`; `walkUnitTo` + route modes; data-driven slots (`HouseEconomy`); the single `Delivery` record and `DeliverTask` phases; the `findNewTarget/findBetterTarget` costing; pure helpers in `logistics_cost.hpp`; deterministic RNG keys per pass.

**Target primitives.**
1. `doorOf(const House&)` / `entranceOf` on World or House (the entry tile for house x type), replacing ~22 inline formulas. Trivial, risk low.
2. One `GoInside` sub-task: "walk to door (mode), enter, wait for hiding, report Done/Failed", used by home, inn, hungry walk, field return, deliver. Callers keep their own post-entry rule. Medium: five state machines change; timing-sensitive (tick-exact phases such as `deliver.cpp:262-264`, `citizen_home.cpp:96`), covered by scenario tests.
3. `WareContainer` per house: one count store with `add/remove/count/reserve/offered/open demand` over the ware-id space, with the slot table as an optional view (inputs capped, outputs). Replaces `wareIn/wareOut/stock/marketOut/*reserved*` and the ladders in `deliver.cpp:126-146,339-357`, `offeredWares`, `openDemand`. High risk: touches save format (`world_save.cpp`, snapshot, HandStats), the site wood/stone overlay, school gold lock, and `kHouseWareSlots`-indexed UI.
4. `DeliveryEndpoint` as a small struct computed once from type data (`{acceptPolicy, offerPolicy, demandPolicy, door}`) with the unit target as a second implementation; `openDelivery/closeDelivery/retargetDelivery` call it instead of `isMarket/usesDemandSlot` ladders. Medium; deliverable first as a refactor of the three ladders in `world.cpp:1024-1115` without format change.
5. Dirty marking inside the container/endpoint mutators instead of at the call site (removes 38 manual sites). Pairs with 3.

**Cost order (cheapest first).** 1, then 4 (behind the same state), then 2, then 3+5. Each can be a behaviour-preserving refactor checked by existing scenario tests and state-hash replays; item 3 changes save format, so needs an ADR.

**Not duplication, keep distinct.** Store/barracks evacuation rules (`stockPairAllowed` `world.cpp:1699`), market trade (`market.cpp`), inn seats and meals (`inn.cpp:129`), school queue and gold lock, builder/warrior hand-over beside the unit (`deliver.cpp:153-200`), site hand-over outside the door (`:259-265`), recruit list (`world.cpp:1673`). These are the ones the owner listed as genuinely distinct; they should become policy hooks of the generic pieces, not separate code paths through the pipeline.
