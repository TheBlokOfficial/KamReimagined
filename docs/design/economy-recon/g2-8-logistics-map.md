Pinned to `main` 870f624.

# G2-8 code map: construction logistics (roadmap.md:41, sim, ~220 lines)

Spec: `docs/design/economy-g2-construction.md` §8 L1-L8 (:136-145), S1 (:75), S9/S10 (:83-84), S20 (:94), ADR-0018 pt 11 (`0018-economy-g2.md:67-71`). Wares: stone id 1, timber id 2 in `assets_src/wares/wares.json:4-5` (build "wood" is timber).

## 1. Spec rows

| Id | Rule | Slice |
|---|---|---|
| L1 | Site and builder demands are High4, strictly above Norm, importance before cost (G1 L7, L10). Site: `woodCost` wood + `stoneCost` stone, single-ware; builder: 1 ware | G2-8 |
| L2 | Site reuses house slots: slot 0 wood, slot 1 stone while not Done, then real inputs. All slot-to-ware lookups go through one function where build state wins over the type row (also Store, Barracks). At Done `open = inTransit = wareIn = 0` (asserted) | G2-8 (the assert at Done: G2-9) |
| L3 | `Delivery.targetUnit` beside `target`, exactly one set (save check). Builder demand state (ware, open/in transit) lives in `BuildTask`; logistics walks the hand's units in slot order filtered by a waiting `BuildTask`; `deliveriesMatchHouses` covers units | G2-8 |
| L4 | Site pair: road route offer door to site door (`WalkRoad`). Builder pair: a walkable tile within radius 1 of the builder, not its own tile, in the offer's `Walk` area | G2-8 |
| L5 | Carrier to site: walks to the tile below the entrance, does not enter, hands over facing the door, 1 tick | G2-8 |
| L6 | Carrier to builder: walks within 1.42, re-walks if the builder moved > 1.5, 5-tick hand-over | G2-8 |
| L7 | Builder death removes its demand; a carrier with the ware abandons per G1 L20 | G2-8 |
| L8 | Destroyed site: open deliveries close, wares lost (S21) | G2-8 (code exists) |
| S9 | Demands open (wood, stone) when the walk-out ends; S10 same on death/cancel | G2-8 |
| S1 | Delivered build wares in `wareIn[0]`/`[1]`; arrival on the G1 path | G2-8 |
| S20/spec:184 pt 15 | Site live, builder demand add/remove, site destroyed set the logistics flag | G2-8 |
| S14, S17, S15, S20 clear | Taking wares at hits, eligibility, wood to stone switch, clear at Done | G2-9 |
| F1 (:106), F4 (:109) | Road: builder demands 1 stone High4 in phase 1; wine: 1 wood High4 in phase 1; wait for the ware in 30-tick loops | demand producers G2-11/G2-12 |

## 2. Code today (main 870f624)

| Item | Place |
|---|---|
| Pass: per owner, free carriers by slot; pairs = source house x ware x target house (`forEachAlive` slot order) with `openDemand`, `roadConnected(from,to)`, `reaches`, noise `RngKey{Logistics, Pass, subject src<<16|dst, nonce tick}`, extras store +100000, `kWareInExtra*wareIn` | `logistics.cpp:25-217`; wareIn lookup by `slotOf(inputs)` :29-34 (not build-aware) |
| Selection: `possible > carriers` each carrier bids, else rounds best pair then nearest carrier; `chooseBest` exact cost for 5 best | `logistics.cpp:144-215`, `logistics_cost.hpp:79-99` |
| Importance today: `enum DemandImportance {Norm = 0}` ("lower is more important"), `demandImportance()` returns Norm, used as the first tuple key in `better` (it is not stored per pair/bid) | `logistics_cost.hpp:17-20, 72-75`; `Pair`/`Bid` have no importance :39-56; G1 L19 comment `delivery_target.cpp:88` |
| `openDemand` (0 unless `buildState == Done`; store = `kUnlimitedDemand`; else `openDemand[inputSlot]`), `offeredWares` (0 unless Done) | `world.cpp:559-584` (the 8013aac guards: a site has no demand and no offer today) |
| `updateInputDemand` (cap `kInputDemandCap = 5`, loops the type's `inputs`; sets `m_logisticsDirty` on increase); called on insert Done and Done-only :525 | `world.cpp:129, 541-557, 495, 525-537` |
| `openDelivery` (reserves source `reservedOut`/`reserved`, target `--openDemand[slot] ++inTransitDemand[slot]`), `closeDelivery`, `retargetDelivery` (empty target allowed, L20), `assignCarrier`, `isFreeCarrier` | `world.cpp:586-681`; slot lookups :610, 633, 652, 657 |
| `Delivery {source, ware, target, carrier, pickedUp}` and `visit` (check pickedUp implies carrier); only `openDelivery`/`closeDelivery` change reservations | `delivery.hpp:14-34` |
| Consistency: expected `reservedOut/stock/inTransit` per house from records; target-null-but-nonempty fails; slot via `wareSlot(...true...)` | `world.cpp:308-370`; run every `kOccupancyCheckInterval` :1191, on load :1422 |
| `housesMatchTerrain` requires slots at or past `inputs` to have `wareIn == openDemand == inTransitDemand == 0` | `world.cpp:96-102`; a site of a type with no input slots (quarry) would fail once slot 0/1 hold build wares |
| Carrier task: `DeliverTask {delivery, phase ToSource/InSource/ToTarget/InTarget/Rethink, ticksLeft, walking}`; `kDeliveryStayTicks = 5` | `unit.hpp:506-529`; `deliver.cpp:32-172` |
| ToTarget: walks to `door` (= house.y+1, tile below the entrance), `enterHouse` at the door, InTarget 5 ticks inside, then `wareIn[slot]++` and `closeDelivery`, `takeOrderFrom` | `deliver.cpp:75-132, 154-170`; slot :159 |
| Abandon (L20): `findNewTarget` (houses only, noise per carrier x house, houses with demand first, then stores) else delivery closed | `deliver.cpp:63-73`; `delivery_target.cpp:27-79` |
| `findBetterTarget` at pickup: "importance >= current", all Norm; `takeOrderFrom` after hand-over | `delivery_target.cpp:81-129, 131-241` |
| Site goes `Wood` at WalkOut end (task end, death, cancel); "Its wood and stone demands open here with G2-8" | `build_task.cpp:79-85` (sets `m_logisticsDirty`) |
| `destroyHouse` closes records with the house as source or target (carrier outside with the piece keeps it and retargets to empty) | `world.cpp:969-996`; site wares lost with the `House` |
| Unit death/removal: `dropDelivery` (closes the record), then `dropBuild` | `unit_death.cpp:42-44, 115-129` |
| `BuildTask {kind, housePlan, fieldPlan, phase, walking, site, tileIndex, ticksLeft}`; `visit` checks; `UnitTask` variant append-only | `unit.hpp:543-574`; links `plan.cpp:107-150` (`builderLinksHold`: non-Walk task needs a Fenced site, so Wood-state sites have no builder task) |
| `House` already has `wareIn[4]`, `openDemand[4]`, `inTransitDemand[4]`, `buildState`, `progress`; `kHouseWareSlots = 4`, `kWareCount = 28` | `house.hpp:51-74`, `data/house_dat.hpp:37` |
| Costs: `m_houseEconomy[type].cost {wood, stone}` (u8 each) | `data/house_types.hpp:61`, `work_plans.hpp:107` |
| Wood/stone ware ids: sim has no constant (no `kWare*`); wares.json order | gap, see §6 |
| Dirty flag: `m_logisticsDirty` set by hand; `logisticsDue()` gates the pass; pass runs after `updateBuilderAssignment` every tick | `world.hpp:582, 916`; `world.cpp:1177-1182` |
| Save `kWorldSaveVersion = 38`; table last row `{38, 0x270B'404D'00F4'F969}` | `world_save.hpp:20`; `tests/sim/world_save_test.cpp:277-278`; append `{39, ...}` |

## 3. Checklist

1. Add one `buildAwareSlot(house, ware)` (G2-8a; site: Wood to slot 0, Stone to slot 1, ware ids from a data-driven constant); route every lookup through it: `logistics.cpp:29`, `delivery_target.cpp:109, 159`, `world.cpp:346, 582, 610, 633, 652, 657`, `deliver.cpp:159`; build state wins over `isStore` in `openDemand` (store sites must not report unlimited).
2. `openDemand` for a non-Fenced, non-Done site returns `openDemand[slot]`; `offeredWares` stays 0 for sites; the `world.cpp:96-102` check allows slots 0/1 on sites.
3. `openSiteDemand(house)` at `build_task.cpp:83`: `openDemand[0] = woodCost`, `[1] = stoneCost` (no `kInputDemandCap` here; `updateInputDemand` must not run on a site), `m_logisticsDirty`.
4. Importance: `Pair.importance`/`Bid.importance` set from the demand; `better` uses it; enum order must put High4 before Norm (today Norm = 0 and "lower wins": make High4 = 0, Norm = 1); `findBetterTarget` filters "importance >= current" (`delivery_target.cpp:88`).
5. Site hand-over: ToTarget at a site's door does not `enterHouse`; 1-tick stay then `wareIn[slot]++`, `closeDelivery`; no `takeOrderFrom`.
6. `targetUnit`: `Delivery` field plus visit check (exactly one of target/targetUnit, or both empty while `pickedUp` rethinks); `openDelivery`/`closeDelivery`/`retargetDelivery` unit branch; `deliveriesMatchHouses` checks the builder's task agrees; builder death (`kill`/`dropBuild`) closes records naming it.
7. Builder demand state in `BuildTask`: appended fields (`waitWare`, `demandState {None, Open, InTransit}`), saved, visit checks; pass step "demands of builders" in unit slot order after house pairs.
8. Unit leg: ToTarget walks within 1.42 of the builder, re-walk if it moved > 1.5, InTarget 5 ticks, hand-over writes to the task.
9. Save v39, fingerprint row, `m_logisticsDirty` on builder demand add/remove.

## 4. Proposed split

| Sub-slice | Content | Files | Lines |
|---|---|---|---|
| G2-8a | Checklist 1, 2, 3, 5: build-aware slot function, site demand opens at the walk-out end, wood and stone delivered to a site, hand-over at the door | `ware_slot.hpp`, `world.cpp`, `build_task.cpp`, `deliver.cpp` (+ one-line lookups in `logistics.cpp`, `delivery_target.cpp`) | ~90 |
| G2-8b | Checklist 4: High4 above Norm in pass, `better`, `findBetterTarget` | `logistics_cost.hpp`, `logistics.cpp`, `delivery_target.cpp` | ~45 |
| G2-8c | Checklist 6-9: `targetUnit`, builder demand state, unit pairs and legs, death rule, save v39 | `delivery.hpp`, `unit.hpp`, `world.cpp`, `deliver.cpp`, `logistics.cpp`, `unit_death.cpp` | ~110 (5-6 files, see gap 4) |

Order a, b, c: a works alone, b changes only ordering, c has no producer before G2-11/12 (see gap 4).

## 5. Tests

`tests/sim/delivery_test.cpp` (48 hits for Delivery/logistic) is the style; the scenario vocabulary has no plan, builder or site commands before G2-14 (roadmap.md:44), so C++. Critical: save/load with a site holding wareIn, open and in-transit demand; hash determinism of a pass with a site and a Norm house competing; `deliveriesMatchHouses` after destroy of a site with an in-flight delivery; High4 beats a nearer Norm demand (G2-8b); a Wood-state site of a type without input slots loads (`world.cpp:96`). 8c: round trip with a `targetUnit` record.

## 6. Gaps

| Gap | Recommendation |
|---|---|
| 1. Wood/stone ware ids have no constant in sim; build "wood" is `timber` (id 2), stone id 1 | Add two ids read from wares.json at assembly (as `m_serfType` is set, `world.cpp:265`), not literals |
| 2. L5 "to the entrance tile when a digging builder stands there": the demand opens only at Wood, when the entrance tile is Digged and no builder digs | Drop the clause; carrier always goes to the tile below the entrance |
| 3. Importance enum has "lower wins" with Norm = 0 | Renumber High4 = 0, Norm = 1 (not saved); note stays "lower is more important" |
| 4. Builder demands have no producer until road/wine tasks exist (G2-11/12; `BuildTask` has no field phase) and house builders never wait for a ware in G2-8 (hits are G2-9) | Do 8c's mechanism in G2-8, test it by a C++ test that writes a `BuildTask` demand directly, producers come with G2-11/12. Alternative: move 8c to G2-11 and keep G2-8 at ~135 lines |
| 5. `kInputDemandCap = 5` vs site demand up to 255 (wood cost e.g. 5-10) | Site demand is not capped (own function), `openDemand` is u8 so max 255 holds |
| 6. `wareIn[0..1]` clear at Done and the L2 assert belong to completion | Leave to G2-9; G2-8 only guarantees `updateInputDemand` is never called on a site |
| 7. Determinism | Pairs iterate pools in slot order (`forEachAlive`); builders in unit slot order; the noise key for a unit target needs `subject = src.slot<<16 | unit.slot` with a new `LogisticsSalt` value (append, `rng_domain.hpp:37-42`) |

## 7. Orchestrator decisions (session 69)

Gaps 1, 2, 3, 5, 6 and 7 as recommended: the build ware ids are resolved by name from wares.json at assembly, the L5
entrance clause is dropped, `Importance` is renumbered High4 = 0 and Norm = 1. `housesMatchTerrain` (`world.cpp:96-102`)
accepts `wareIn[0..1]` on a non-Done site of any type, including one without input slots (G2-8a). Gap 4 takes the
alternative: **G2-8c moves to G2-11**, where the road builder is the first producer of a builder demand, so the
mechanism is built and tested with a real producer instead of a hand-written task. G2-8 is G2-8a then G2-8b.
