Commit 9568393

# G5 slice 7 code map (D6 in-flight serfs, D7 skipped houses)

## Spec extract

`docs/design/economy-g5-market-panel.md:143-144`

| D6 | In-flight serfs | Checked at every step of the walk. A house as target uses the real mode (from `c + 10`); a store or barracks as the source checks `pendingMode`, so from `c + 1` (the store and barracks use the icon mode, HP G2). Before the ware is taken the task ends and the demand stays queued; inside the source the ware is taken even if the target is closed; carrying toward a closed target the serf is redirected to another accepting demand, else an open store, else any store, waits 5 ticks with `?`, then walks on; no store: the ware is destroyed (no stats). Once inside the target door the serf always delivers, and the ware enters a closed house or is offered in TakeOut. A delivery during c to c+10 is unaffected (HP G2) | Observable |
| D7 | Skipped houses | A school or barracks with mode not Delivery is skipped when a recruit or a unit looks for a house (HP 1.16) | Observable |

`:242` | 7 | In-flight serfs with the store and barracks source check on `pendingMode` (D6) and skipped school and barracks (D7) | `deliver.cpp`, `delivery_target.cpp`, `citizen_home.cpp` | 220 | 6b | close a house with a serf on the way: the ware goes elsewhere; close a store: serfs turn back at once |

## 1. Serf delivery task: `src/sim/src/deliver.cpp` `World::updateDeliver`

Phases `DeliverPhase`: ToSource, ToTarget, Rethink, InSource, InTarget. No mode is read anywhere in the file today.

`deliver.cpp:72-87` the common `abandon` lambda (the single exit for "end the task"):
```cpp
const EntityId<Delivery> recordId = task->delivery;
Delivery& delivery = *m_deliveries.get(recordId);
const auto abandon = [&] {
    const DeliveryTarget next = delivery.pickedUp ? findNewTarget(id, delivery) : DeliveryTarget{};
    if (next.house.empty() && next.unit.empty()) {
        static_cast<void>(closeDelivery(recordId));   // before pickup: piece+demand released; after: piece lost
        return;
    }
    retargetDelivery(recordId, next.house, next.unit);
    unit.thought = UnitThought::Quest;
    *task = DeliverTask{.delivery = recordId, .phase = DeliverPhase::Rethink, .ticksLeft = kRethinkTicks};
};
```
Rethink (`:214-221`): counts down `ticksLeft`, then `ToTarget` again (walk on to the new target). So redirect, `?` pause and no-store ware loss already exist; `kRethinkTicks` should be checked to be 5.

`deliver.cpp:89-119` walk phases; inside-the-house branch (pickup/arrival):
```cpp
case DeliverPhase::ToSource:
case DeliverPhase::ToTarget: {
    const bool toSource = task->phase == DeliverPhase::ToSource;
    const EntityId<House> houseId = toSource ? delivery.source : delivery.target;
    House* const found = m_houses.isAlive(houseId) ? m_houses.get(houseId) : nullptr;
    if (found != nullptr && unit.insideHouse && unit.insideOf == houseId) {
        House& house = *found;
        if (const EntityId<House> better = toSource ? findBetterTarget(delivery) : EntityId<House>{};
            !better.empty()) { retargetDelivery(recordId, better); }
        if (toSource && isStore(...)) { --house.stock[..]; --house.reserved[..]; } else if (market) {...} else {...wareOut}
        delivery.pickedUp = delivery.pickedUp || toSource;
        *task = DeliverTask{.delivery = recordId, .phase = toSource ? InSource : InTarget, .ticksLeft = kDeliveryStayTicks};
        return;
    }
```
`:168-212` the per-tick revalidation point for the house walk (reached only when `isIdle(unit)`, i.e. each time a walk segment ended; there is no per-step check while a walk is running):
```cpp
if (!isIdle(unit)) return;
if (unit.insideHouse) { leaveHouse(id); return; }
if (found == nullptr) { abandon(); return; }
const TilePos door{...};
if (unit.tile == door && !toSource && found->buildState != BuildState::Done) {... InTarget, 0; return;}
if (unit.tile == door && !toSource && isMarket(...) && (found->marketAmount == 0 || found->marketFrom != delivery.ware)) {
    abandon();      // M10 precedent: a door check ending in abandon
    return;
}
if (unit.tile == door) { enterHouse(id, houseId); return; }
const RouteMode mode = ...;
if (task->walking || !walkUnitTo(id, RouteGoal{.target = door}, mode)) { abandon(); return; }
task->walking = true;
return;
```
Note: while a walk is in progress `isIdle` is false, so the task is not looked at (`task->walking` marks it). Walk "every step" therefore needs a new check placed before `if (!isIdle(unit)) return;` at `:168` (builder branch `:120-167` has its own; targets there are units, no mode). A walking unit is cancelled with `abandonWalk(id)` (used in `delivery_target.cpp:268`; check its contract, it may refuse mid-step, "a walk it cannot give up yet ends on its own").

`:222-304` InSource: leave the house and go ToTarget (ware already taken, target not checked: matches D6 "inside the source the ware is taken even if the target is closed"). InTarget (`:234-304`): hands over to `delivery.target` with no mode check; goes to `wareIn`/`stock` etc (`:263-279`): matches "once inside the door the serf always delivers". Missing: entering a house in TakeOut, "offered in TakeOut" (stock of a TakeOut house is offered) belongs to slice 6/D5, not to this file today.

## 2. `src/sim/src/delivery_target.cpp`

Three loops iterate `m_houses.forEachAlive` with `openDemand` (demand only, no mode):

- `findNewTarget` (`:28-106`, used by `abandon`): two rounds, `stores=false` (houses with `openDemand>0`), then `stores=true`. Filter `:61-67`:
```cpp
if (house.owner != carrier.owner || id == delivery.target ||
    isStore(m_houseTypes, house) != stores || (stores && barred) ||
    (!stores && openDemand(id, delivery.ware) == 0) || ...area...) return;
```
  Hook: add `house.deliveryMode != DeliveryMode::Delivery` rejection for non-store round (D6 "another accepting demand"). Store round: "an open store, else any store" needs a third round (stores in Delivery first, then any store); today stores have no flags and every standing store is accepted. No `wait 5 ticks then walk on` special case: abandon sets Rethink with `?` already. Fallback "no store: ware destroyed" is `closeDelivery` in `abandon` (check `closeDelivery` emits no stats).
- `findBetterTarget` (`:108-161`, only at pickup from `deliver.cpp:98`): filter `:130-134`; add reject for `deliveryMode != Delivery` of a non-old target. For the old target (`old`) it competes as if booked; a closed old target should not be kept (but then retarget requires better != target, `:159`: returns empty when best is the old one; if the old target is closed and nothing else is found the delivery stays on it, which is correct per "inside the source the ware is taken even if the target is closed").
- `takeOrderFrom` (`:163-273`): own order from the house the carrier stands in; demand filter at `:205-210` (`openDemand(id, ware)==0 ...`): add `house.deliveryMode != Delivery` to reject. The source `houseId` check in `offeredWares(houseId, ware)` at `:201`: a source in Closed (e.g. a store) should not give orders: D6 source check uses `pendingMode` here too (the takeover path `:241-264` also takes over a ToSource delivery; add the source pendingMode check there).

`logistics.cpp:136-141` (slice 6a, done): the pass rejects `target.deliveryMode != DeliveryMode::Delivery`; the source side is not checked (in-flight source reads pendingMode in D6; for the pass see below).

## 3. `src/sim/src/world.cpp`

`:825-842` `World::openDemand(id, ware) const noexcept`: store returns `kUnlimitedDemand`, barracks `kUnlimitedDemand` for arms wares else 0, market `marketDemand`, else `house->openDemand[slot]`. No mode there (left deliberately). `:844-871` `openDelivery(source, ware, target)`: returns `{}` unless `offeredWares(source)>0 && openDemand(target)>0` and not store-to-store/barred; reserves source (`sourceReservation`) and books target (`openDemand--`, `inTransitDemand++`, or market in flight). No mode there either. Hook options: a single filter in `openDelivery` for the target (real mode) would cover `takeOrderFrom`, the pass, and `retargetDelivery` indirectly; the design in 6a kept it out so the redirect paths could add it explicitly. `retargetDelivery`/`closeDelivery` at `world.cpp:873+` were not read (outside brief).

## 4. D7: `src/sim/src/citizen_home.cpp` `World::seekHome` (`:113-157`)

Filter `:119-130`:
```cpp
m_houses.forEachAlive([&](EntityId<House> houseId, const House& house) {
    if (house.owner != unit.owner || house.buildState != BuildState::Done || house.type >= m_houseEconomy.size()) return;
    const bool barracks = hostsRecruit(house, unit.type);   // world.cpp:1387
    if (!barracks && (!house.worker.empty() || m_houseEconomy[house.type].worker != static_cast<std::uint8_t>(unit.type))) return;
```
Hook: after the first `return`, skip houses with `house.deliveryMode != DeliveryMode::Delivery` when the house is a school or barracks (`isBarracks(house)` `world.cpp:1371`; schools identified through `m_houseEconomy[house.type].worker` is a school, e.g. via a school type test; I did not find a `isSchool` helper, only `updateSchools` in `school.cpp:147`). Which mode (real or pending) for D7: spec says "mode not Delivery"; `acceptsWares()` is the gate in `SetDeliveryMode` (`world.cpp:1108`). Other places where a unit seeks a barracks: `world.cpp:1406` (`hostsRecruit` home check for an existing home, not a search) and `barracks.cpp` (commands, `:40,75,106`, not search). Only `seekHome` is a search. Also the recruit already in the Walk phase is not re-checked (`walkHome` `:159+`); the spec says only "looks".

## 5. D6 source identification

In `deliver.cpp` the source is `delivery.source` (EntityId<House>), the task phase ToSource. Store/barracks tests are `isStore(m_houseTypes, house)` and `isBarracks(m_houseTypes, house)` (`ware_slot.hpp:55,62`, the pair helper at `:62` is store-or-barracks). There is no place yet that reads the source's mode. Hook: at the revalidation point (before `:168`) for `toSource` and source store/barracks with `pendingMode != Delivery`: end the task before pickup, leaving demand queued via the `abandon` path (`delivery.pickedUp` false so `closeDelivery`, which releases the reservation and returns the demand to `openDemand`, `closeDelivery` `world.cpp:873`). Inside the source (`unit.insideHouse && insideOf == source`) no check: takes the ware. For targets: `!toSource` and the target not `Delivery` (real `deliveryMode`) and the serf not yet at the door tile: `abandon()` (picked-up: `findNewTarget`). At the door tile (`unit.tile == door`) and later: no check. Market as source not named in D6.

## Findings

- Already true: ware loss with no store, 5-tick `?` pause (verify `kRethinkTicks == 5`), redirect to another demand then store, inside-source pickup and always-deliver inside the door (no mode reads in `deliver.cpp`); the demand stays queued on pre-pickup `closeDelivery`.
- Missing: every mode read in `deliver.cpp` and `delivery_target.cpp`; the "open store, else any store" order (stores have no mode filter, G1 says every store accepts); a check while a walk runs (the task is only looked at when idle, so "every step" means every walk segment end, unless a mid-walk hook is added with `abandonWalk`); D7 filter in `seekHome`.
- Possible conflicts to settle: `openDemand` returns `kUnlimitedDemand` for a store even in Closed mode, so the store round in `findNewTarget` needs the mode explicitly; `takeOrderFrom` runs from a house the serf stands in, whose own `pendingMode` should gate orders out of a Closed store/barracks (spec D6 covers the "source" only for in-flight, orders on the spot are not specified); `findBetterTarget` at pickup runs even when the source is Closed, consistent with "inside the source the ware is taken".
- School detection helper missing; `seekHome` is a recruit/unit search for a worker post, a school is such a post (a house with `worker` set).
