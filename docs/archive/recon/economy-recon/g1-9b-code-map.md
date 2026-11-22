# G1-9b code map (pinned to commit 982e8e1, not updated)

Scope: logistics spec rows L17, L19, L20, L22, L23 + store-to-house loop determinism test. Spec: `docs/design/economy-g1-logistics.md` (Polish; paraphrased here). Research: `docs/research/kam-remake/economy-delivery-task.md` (E11), `economy-logistics-cost.md` (E9).

## 1. Spec extract

| Row | Rule (numbers) | Spec line |
|---|---|---|
| L17 from the spot | After a hand-over into a house the carrier at once takes an order that leaves THAT house (start from the stay inside, no step out). None: may take over a delivery from that house whose carrier is still walking to the source. Pick among them: highest demand importance, then lowest FAST cost with the new carrier. A carrier that lost its task is free where it stands (L16, L23) and sets `m_logisticsDirty` (L14). E11: hungry carrier / Inn rule is out of G1. | md:65 |
| L19 better target at pickup | At the start of the 5-tick pickup stay: re-rate demands of this ware with importance >= best so far; old demand re-rated with NEW noise; carrier NOT in the cost (pair cost only). Change: old house demand `inTransit-1, open+1`, new `open-1, inTransit+1` (stores: no counters); the record's `target` changes. No pause: goes straight on. Noise key: `LogisticsSalt::BetterTarget` (exists, unused). | md:75, rng_domain.hpp:37 |
| L20 abandonment | Check every walking tick at tile middle and at action borders, only while visible (`!insideHouse`), until the hand-over phase. Before pickup (walk to source): task ends, ware stays, record closes, carrier free in place. With ware, target destroyed or walk failed: new target = another demand, else a store, else any non-destroyed store; stay 5 ticks with `?` thought; walk on from where it stands (not back to source). No target: ware is lost. Cost of the new target: from carrier position, foot route allowed, no store penalty on the offer side, no rules 5-8 (no `+20*In`). Noise: `LogisticsSalt::NewTarget` (exists, unused). A target destroyed while the carrier is inside it: normal hand-over (E11 s.3 row "inside"). | md:76, E11 s.3 |
| L22 carrier death | Ware in hands is lost; reservations released once (L21). Already done: `dropDelivery`. Needs only a test. | md:78 |
| L23 no order | Step out to the tile below the door, `Stay(60)`, `?` thought with ~50% chance; does not go home. Loop: after each `Stay(60)` ends again free, again chance of `?` (E11: `Stay(60)` in a loop, `U:933-942`). Chance form (per stay or once) is not pinned by the spec. | md:79, E11 s.1 |
| L12 extras (referenced) | `+Rnd(10)` finished house; `+1000` store demand/offer; `+20*pieces in target`. Fixed-point x100: `below(10)*100`, `+100000`, `+2000/piece`. | md:55; logistics.cpp:24-29 |
| L11/L15 (referenced) | fast `max+0.41min`; exact for 5 best when `d<40`: route length x 0.9; Road mode for offer->demand. | md:54,63 |

Test rows (md:130-138): determinism (same seed and commands, same hash in a loop with several carriers); "Zmiana celu" L19 counters after re-booking; "Ratunek" L20 destroyed target, carrier with ware goes to a store; invariant counters = sums of records (already `deliveriesMatchHouses`, world.cpp:251).

## 2. Current code

| Thing | Place |
|---|---|
| Phase machine | `World::updateDeliver` deliver.cpp:29-118; called last in the unit update after `updateWork`, unit_walk.cpp:325 |
| Free serf inside steps out (L23 part) | deliver.cpp:31-38: `leaveHouse` only when `insideHouse && isFreeCarrier && isIdle`. No `Stay(60)`, no `?`, no L17 |
| Pickup (reservation spent, `pickedUp=true`) | deliver.cpp:47-63; L19 hook belongs here, before `--stock/--wareOut` (target choice) |
| Walk fail / lost-after-pickup | deliver.cpp:84-89: `closeDelivery` (ware lost). L20 hook: replace for `pickedUp`; before pickup keep the close |
| Hand-over | deliver.cpp:105-116: add piece, `closeDelivery`. Carrier is left `NoTask` inside target = L17 hook (call "take order from here" right after) |
| `DeliverTask` {delivery, phase, ticksLeft<=5, walking} | unit.hpp:504-521; `DeliverPhase` ToSource/InSource/ToTarget/InTarget unit.hpp:496-501 (append-only, saved); `kDeliveryStayTicks=5` :503; task variant :522 |
| `Delivery` {source, ware, target, carrier, pickedUp} + visit | delivery.hpp:14-34; `Pool<Delivery> m_deliveries`, saved world.cpp:1119 |
| `openDelivery` (reserves source piece, target `open-1,inTransit+1`) | world.cpp:508-537 |
| `closeDelivery` (releases once, `updateInputDemand` re-open, carrier -> `NoTask`, dirty) | world.cpp:539-568. Never resets `thought`/action |
| `assignCarrier` / `isFreeCarrier` | world.cpp:570-582 (declared world.hpp:440,442) |
| `dropDelivery` (death, evict, remove) | unit_death.cpp:113-118; used unit_death.cpp:42,122, world.cpp:739 |
| `destroyHouse` records loop: closes every record of the house, stops walkers (`WalkAction`) | world.cpp:770-793; comment at 778 "lost until G1-9b". L20 hook: for a destroyed TARGET with `pickedUp` retarget instead of close; destroyed SOURCE before pickup keeps closing |
| `evictWorker` (stale name, evicts any unit; calls `dropDelivery`, `thought=None`, `findPlace`, else `removeUnit`) | world.cpp:726-750; decl world.hpp:576 |
| Counters check | `deliveriesMatchHouses` world.cpp:251-305: requires `pickedUp == (phase >= InSource)` (:267), source != target, not store->store (:265). A retarget keeps these true |
| Pass / cost code | logistics.cpp: constants :24-29, `FreeCarrier/Pair/Bid` :31-57, `better`, `chooseBest` :61-88, `updateLogistics` :92-291 (lambdas doorOf/wareInOf/walkArea/exactLeg/carrierLeg/open at :93-125 are local to it) |
| Dirty gate | `m_logisticsDirty` world.hpp:748; run world.cpp:922-925 (after sweep and passability, before snapshot) |
| RNG | `RngDomain::Logistics`; `LogisticsSalt::{Pass,BetterTarget,NewTarget}` rng_domain.hpp:35-39; key `{seed,domain,salt,subject=(src<<16)|tgt,nonce=tick}` as logistics.cpp:192 |
| Thought | `Unit::thought` unit.hpp:630 (saved, `ar.check(thought <= Home)` :681); enum None/Quest("?" homeless)/Home unit.hpp:526-530. `Quest` is the "?" glyph already. NOT in the snapshot or render (no `thought` hits outside `src/sim`; sim snapshot.cpp has none) so `?` is state only until a render slice |
| Stay action | `StayAction{ticksLeft, locked, anim, animate}` unit.hpp:83-101; limited stay ends in `updateUnit` unit_walk.cpp:295-302 (tick it reaches 0 it becomes open `StayAction{}`). `isIdle` (deliver.cpp:17) = open stay, not stepping. Pattern for a timed stay: `unit.action = StayAction{.ticksLeft=60}` (house_work.cpp uses the same) |
| Door step out | `leaveHouse` world.cpp:669-710 (returns false while the way is held; retried each tick); `enterHouse` :627-646 |
| Visible | `isVisible(unit) = !unit.insideHouse` combat_policy.cpp:26 |
| Route helpers | `walkUnitTo`, `roadConnected` unit_walk.cpp:58,68; `routeLength100`, `diagLength100` (used logistics.cpp) |
| Save | `kWorldSaveVersion = 30` world_save.hpp:20. Bump to 31 only if `DeliverPhase`/`DeliverTask` gains a field/value (L20 pause needs one, see below) |
| Tests | `tests/sim/delivery_test.cpp` (8 cases, no loop/determinism test: L21 save, L14 gate, kill before pickup, holding ware save). Scenario vocabulary: `tests/data/scenarios/README`; G1-9c scenario `serf_store_to_sawmill.json` is not yet written |

Missing entirely: any cost function from a carrier position to a demand (the pass has `Pair` only for source->target), `retargetDelivery`, L17 "orders leaving this house" search, L17 takeover of a walking carrier, `Stay(60)` + thought for the idle serf, pause phase for L20, loop determinism test.

## 3. Proposed slices

| # | Slice | Production files | ~Lines | Notes |
|---|---|---|---|---|
| 0 | Split `logistics.cpp` (no behaviour change) | logistics.cpp, new `src/logistics_cost.hpp` | +25 net (move ~80) | Seam: the anonymous namespace :16-88 (constants, `Bid`, `better`, `chooseBest`, `FreeCarrier`, `Pair`) goes to an internal header; keeps logistics.cpp ~215, and lets slices 2-3 share `Bid/better/chooseBest/noise` without a third copy. Also move the doorOf/exactLeg lambdas into small free helpers taking `World` accessors only if cheap; otherwise leave. Do first. |
| 1 | L23 + `?` | deliver.cpp (+ unit.hpp if needed) | ~50 | Free serf inside: `leaveHouse`; on stepping out set `StayAction{.ticksLeft=60}`, with ~50% (`RngKey` WorkSalt-like new salt, subject unit slot, nonce tick) `thought=Quest`; clear thought when a task is assigned (`assignCarrier`). New salt value appended to an RngDomain enum (append-only). No save-format change if no new field. |
| 2 | L20 + L22 retarget | world.cpp (`retargetDelivery`, destroyHouse loop), new `src/delivery_target.cpp` (`findNewTarget`), deliver.cpp (walk-fail path, pause), unit.hpp (+phase) | ~220 | `retargetDelivery(id,newTarget)`: old `inTransit-1` + `updateInputDemand`, new `open-1,inTransit+1`, `delivery.target=`; stores no counters. Search order: demands (cost from carrier tile, foot route allowed, `+noise` with `NewTarget` salt, no `+20*In`, no `+1000` offer-side), then open store, then any store; none -> `closeDelivery` (ware lost). Pause: append `DeliverPhase::Rethink` (`Stay(5)`, `thought=Quest`, then `ToTarget` with `walking=false`) = save v31 and the visit check `<= InTarget` at unit.hpp:516 to update. Hook destroyHouse so a destroyed target with `pickedUp` retargets (needs the carrier's position; retarget only if carrier visible, inside-target carrier hand-over unaffected because the house is gone then evictWorker->`dropDelivery` loses it: decide). Test: destroyed target -> ware reaches a store; no target -> lost, counters equal. |
| 3 | L19 better target | deliver.cpp pickup block, delivery_target.cpp | ~70 | At pickup before the ware comes off: candidates = demands of the ware with importance >= current (all Norm in G1 so: all open demands), cost = source->demand pair cost with `BetterTarget` noise, old demand gets fresh noise, old open counted as `+1`; if strictly better then `retargetDelivery`. Reuse slice 2's helper. |
| 4 | L17 from the spot | deliver.cpp hand-over end, logistics.cpp or new file | ~130 | After hand-over: scan houses' offers from the target house (`openDelivery` for pairs with `source==thisHouse`, best by importance then fast cost, start = door), `assignCarrier` straight into `ToSource`-already-inside (phase `InSource` with pickup done at once: needs care, `unit.insideOf==source` branch deliver.cpp:47 already handles pickup when inside). Takeover: a record whose carrier walks to the source (`ToSource`, `!pickedUp`) is reassigned (`Delivery::carrier` switch, old carrier `NoTask`, dirty). Reuses the pass's `Pair/Bid` from slice 0. Split further (4a own order, 4b takeover) if >150. |
| 5 | Determinism test | tests/sim (scenario if G1-9c exists, else `delivery_test.cpp`) | tests ~80 | Same seed+commands twice -> same hash; several carriers, store->sawmill loop; plus save mid-loop. Counter invariants are asserted in debug by `deliveriesMatchHouses` automatically. |

Order: 0, 1, 2, 3, 4, 5. Slices 2-3 share the new-target helper; 4 is independent and largest risk.

## 4. Ambiguities and owner decisions

- Player-visible: `?` probability (~50%, per stay or once per idle spell) and whether a serf idling a long time keeps re-rolling every 60 ticks; with no render of thoughts yet nothing is seen until a render slice (suggest tell the owner).
- Destroyed target with serf inside it: Remake hands over normally; here `destroyHouse` evicts inside units via `dropDelivery` so the ware is lost. Spec L26/E11 say normal hand-over only if the house still stands. Recommend: lost (house gone), no rule change.
- L17 vs L16: a carrier "free throughout" `Stay(60)` is taken by the pass; spec does not say whether L17 from-the-spot beats the global pass when both apply (E11: from-the-spot first). Recommend from the spot first.
- L19 "importance >= best": all demands are `Norm` in G1, so the rule collapses to cost only; construction (G2) adds importance.
- Hungry carrier / Inn branch (E11) is not in L17; skipped.
