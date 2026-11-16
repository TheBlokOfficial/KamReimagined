Commit c13a21b

# G5 slice 8b mapping: TakeOut delivery mode and the store "no take-out" flag (D1, D3, D5, D6, D8, M12)

## Verdict

**The flag does not block normal supply.** `NotAllowTakeOutFlag` is read in exactly two places, both store-to-store (store) and
barracks-to-store/barracks (barracks) evacuation checks, and both are gated on the source being in TakeOut. Ordinary supply
from a store to houses, barracks or market never reads it (research `economy-store.md:37` 2.6; verified below).

TakeOut is mostly a **filter** for store and barracks, and an **offer source** only for ordinary houses (their inputs) and the
market (its In stock). In our sim offers are derived from state (`offeredWares`), so "offer at flip / at arrival / remove on
leaving" needs no event code, only a wider `offeredWares`. Today a barracks offers nothing and a store never feeds a store.
Save version is 66, adding the flag array bumps it to 67 with a new `kSaveVersions` row (`tests/sim/world_save_test.cpp:317`).
Slices 23 to 25 (store/barracks `notAccept`, recruit accept) are merged, so `SetHouseAccept` is the pattern for the flag command.

## Spec extract (verbatim, `docs/design/economy-g5-market-panel.md`)

`:26` **Tick order.** Verified in `World::tick` (`world.cpp:1794-1826`): regeneration, trees and fields, groups, units, houses,
schools, projectiles, then the commands of the tick, then the sweep. Commands therefore apply after the units and houses
of tick c and are first seen by them at c+1, exactly Remake's order (HP "Gaps closed"). The panel still shows a
command's value at once (the UI keeps the clicked value until the sim value applies, as in G4 §4).

`:62` | M12 | Closed or TakeOut | Per §5 D4 and D5 (M10 holds the accept rule): no new From wares arrive, the trade stays in progress with its `amount`; TakeOut (pending owner) offers the In stock (MK §2) | Observable |

`:138` | D1 | Button | 30 × 30 at (0, 42) on every complete own house of a type that accepts wares (store, barracks, school, market, town hall, houses with inputs), hint 153. Icon by the pending mode: Delivery 37, Closed 38, TakeOut 664. LMB cycles Delivery, Closed, TakeOut, RMB reverses (HP 1.1, 1.2, 1.4). TakeOut is pending the owner (§9 question 9): until decided the cycle has Delivery and Closed only | Observable |

`:140` | D3 | Flip | In `updateHouses` of tick `modeAt` (after `updateUnits`, as in Remake) the real mode becomes `pendingMode`; leaving TakeOut first removes its offers, entering it offers the stock (HP 1.9, 1.13). The same mode as before does nothing. Serfs see the new mode from `c + 11`, except a store or barracks as source (D6). Our tick order gives this without extra code (Tick order above) | Internal |

`:142` | D5 | TakeOut (pending owner) | At the flip, each unlocked input ware in stock becomes an offer for other demands (no loss); a ware that arrives during TakeOut is offered at once; leaving TakeOut removes the offers. Market: its In stock is offered; school: only the gold offer at start or cancel, gold in training stays; barracks and store: offers go only to a market (any mode) or to a store or barracks in TakeOut (HP G1) | Observable |

`:143` | D6 | In-flight serfs | Checked at every step of the walk. A house as target uses the real mode (from `c + 10`); a store or barracks as the source checks `pendingMode`, so from `c + 1` (the store and barracks use the icon mode, HP G2). Before the ware is taken the task ends and the demand stays queued; inside the source the ware is taken even if the target is closed; carrying toward a closed target the serf is redirected to another accepting demand, else an open store, else any store, waits 5 ticks with `?`, then walks on; no store: the ware is destroyed (no stats). Once inside the target door the serf always delivers, and the ware enters a closed house or is offered in TakeOut. A delivery during c to c+10 is unaffected (HP G2). Built in slice 7 (session 106): the source-side checks concern only TakeOut (D5), so a Closed store or barracks keeps supplying wares and the source check waits for TakeOut; a target picked by the "any store" fallback is forced (`DeliverTask` flag, not re-checked), and that fallback may pick the store the serf was already heading to, so with a single closed store the ware is delivered there, not destroyed | Observable |

`:145` | D8 | Per-type rules | Store: also abandons wares with a not-accept flag, store-to-store evacuation in TakeOut. Barracks: warfare only, carries out as D5. Town hall: gold only, and it refuses a delivery above the maximum gold counting wares en route (HP G1). Market: M10. Accept flags (store ware flags, barracks accept and recruit-accept) and the armor workshop per-ware toggle are firm G5 work (§8 slices 23 to 25); until they land the flags read as clear | Observable |

(D3's "serfs see the new mode from c + 11" and D4 are in `:141`, not requested; D4's dirty flag is already set in `updateDeliveryMode`.)

## 1. Remake behaviour (read-only, `D:\Projekty\kam_remake_ref\src`)

Existing research already covers it: `docs/research/kam-remake/economy-g5-house-panel.md:12-18,60-63,70` (HP 1.x), `economy-store.md:32-38,53,61`
(2.1 to 2.7, 3.7), `economy-logistics-offers.md:16,70-78`, `economy-g4-barracks.md:40-48`. Re-verified in source below.

**Flip** **Internal**, `houses/KM_Houses.pas:904-918`: `UpdateDeliveryMode`: same mode = exit; `CheckTakeOutDeliveryMode`, then real := new.

**Offers at flip / leaving** **Observable**, `KM_Houses.pas:832-862`:
```pascal
  if fDeliveryMode = dmTakeOut then                      // leaving: remove offers
    for I := 1 to 4 do
    begin
      W := gRes.Houses[fType].WareInput[I];
      resCnt := ResIn[I] - WareInLocked[I];
      if (W <> wtNone) and (resCnt > 0) then
        gHands[Owner].Deliveries.Queue.RemOffer(Self, W, resCnt);
    end;
  if fNewDeliveryMode = dmTakeOut then                   // entering: offer each unlocked input
    ... if not (W in [wtNone, wtAll, wtWarfare]) and (resCnt > 0) then
        gHands[Owner].Deliveries.Queue.AddOffer(Self, W, resCnt);
```
`wtAll` (store) and `wtWarfare` (barracks) inputs are skipped: a store and a barracks add **no** offers at the flip, their stock
is already an offer always (`KM_HouseStore.pas:103,108` AddOffer on add; `KM_HouseBarracks.pas:199` AddOffer on every `WareAddToIn`).
Their TakeOut is only a filter in the pair check (below).

**Ware arriving in TakeOut** `KM_Houses.pas:1866-1878`: `SetWareIn` calls `SetWareInManageTakeOutDeliveryMode`: if `fDeliveryMode = dmTakeOut`
and the ware is not `wtNone/wtAll/wtWarfare` and `aCntChange > 0`, `AddOffer(Self, aWare, aCntChange)` at once (uses the real mode).

**Source check for in-flight serfs** `KM_Houses.pas:1913-1926`, `:1015-1018`: `ShouldAbandonDeliveryFrom = not WareOutputAvailable(ware,1)`;
`WareOutputAvailable` is true for an output slot with stock, else **if `fNewDeliveryMode = dmTakeOut`** (pending mode, hence D6 "c + 1")
true for an input slot with `ResIn - WareInLocked >= count`.

**Target check** `KM_Houses.pas:1001-1004`: `ShouldAbandonDeliveryTo = DeliveryMode <> dmDelivery` (real mode). Store adds `or NotAcceptFlag[w]`
(`KM_HouseStore.pas:260-263`).

**Store/barracks as source, the pair check** `hands/KM_HandLogistics.pas:1264-1282`:
```pascal
  Result := Result and ((demand.Loc_House = nil)
                        or not ((offer.Loc_House.HouseType = htStore) and (demand.Loc_House.HouseType = htStore))
                        or not demand.Loc_House.IsComplete
                        or ((offer.Loc_House.DeliveryMode = dmTakeOut) and not TKMHouseStore(offer.Loc_House).NotAllowTakeOutFlag[oWT]));
  //barracks -> barracks only when offer barracks DeliveryMode = dmTakeOut ; barracks -> store likewise (:1272-1282)
```
Plus `Result and not offer.Loc_House.ShouldAbandonDeliveryFromTo(demand.Loc_House, oWT, False)` (`:1234-1236`).
`KM_HouseStore.pas:266-277` (store): abandon if the target is a complete store and (the mode for check <> TakeOut or `NotAllowTakeOutFlag[w]`).
`KM_HouseBarracks.pas:311-322`: abandon if target is nil, or not market/store/barracks, or (target not market and (mode <> TakeOut or
`NotAllowTakeOutFlag[w]`)). `GetDeliveryModeForCheck(immediate)` (`KM_Houses.pas:895-901`): immediate = pending mode (an in-flight serf), else
real mode (the pairing).
The flag appears nowhere else (grep of `NotAllowTakeOut` in `src`: store, barracks, GUI, input process, scripting, the lines above).
So with the flag set and the source in Delivery or Closed nothing changes; in TakeOut only store-to-store (and barracks-to-store/barracks)
for that ware stops; the store still supplies houses/market normally. **Observable**
Remake's own hint text 1260 `TX_HOUSE_TAKEOUT_PROHIBITED_HINT` = "Supply of %s is prohibited" (`KM_TextIDs.inc:1470`; 1259 is the red one).
Barracks to market: allowed in any mode and ignores the flag (`:317`).

**School** `houses/KM_HouseSchool.pas:144-145,237-238`: cancel/start with `DeliveryMode = dmTakeOut`: `AddOffer(wtGold,1)` on cancel, `RemOffer(wtGold,1)` when
training starts (`fHideOneGold`). Locked input (`GetWareInLocked`, `KM_HouseSchool.pas:152`) is the gold in training; all other houses lock 0 (`KM_Houses.pas:1860-1863`).

**Taking from an input slot** `KM_Houses.pas:1939-1970` `WareTakeFromIn`: lowers `ResIn`, and re-adds a demand per piece if `WareDeliveryCnt < GetWareDistribution` (the house re-orders what was evacuated).

**UI** **Observable** `gui/pages_game/KM_GUIGameHouse.pas:341-359` (cell 32x36; red triangle sprite 49 at (dX+20, dY) 12x12; **yellow/orange triangle
sprite 676 at (dX, dY) 12x12**, `Hitable := False`, hint 1260 with the ware title) and `:1545-1569`: store page only; Shift + Left = all wares to the
inverse state (`KM_HouseStore.pas:238-248`: `accepted := not Flag[clicked]` written to all); Right alone = single toggle; **Shift + Right = all
wares take-out flag**. Left and right flags are independent, both triangles can show at once (different corners: red at x+20, orange at x+0). Visibility from the flag on every refresh (`:1682-1683`).
**New store inherits** both arrays from the player's first living store at activation, once (`KM_HouseStore.pas:52-67`).
Barracks has the same flag array and the same right-click (`:1515,1534`); out of the brief's scope but the pair rule above already gates it.

## 2. Our code, exact places

**Enum, state and save.** `src/sim/include/kr/sim/house.hpp:68-72` `enum class DeliveryMode { Delivery, Closed, TakeOut }` already has TakeOut;
fields `:171-183`:
```cpp
        DeliveryMode deliveryMode = DeliveryMode::Delivery;
        DeliveryMode pendingMode = DeliveryMode::Delivery;
        std::uint32_t modeAt = 0;
        std::array<bool, kWareCount> notAccept{};
        bool notAcceptRecruit = false;
```
Archive `:273-282` (`deliveryMode`/`pendingMode`/`modeAt` check `<= TakeOut`, then `notAccept` loop, `notAcceptRecruit`). Add `std::array<bool, kWareCount> notTakeOut{}` after `:282`;
bump `kWorldSaveVersion = 66` (`src/sim/include/kr/sim/world_save.hpp:20`) and add a `SaveVersion{67, ...}` row after `tests/sim/world_save_test.cpp:317`.
Validity of House in `World` (`world.cpp:135-145`): `valid && (isStockTarget(types, house) || none(house.notAccept))` is the pattern for `notTakeOut`.

**The flip.** `src/sim/src/world.cpp:1230-1239` `updateDeliveryMode` (called from `citizen_home.cpp:106`, the houses update); no offer code needed in our model, it only needs the dirty flag it already sets:
```cpp
        house.modeAt = 0;
        if (house.pendingMode != house.deliveryMode) { house.deliveryMode = house.pendingMode; m_logisticsDirty = true; }
```
**Command gate.** `world.cpp:1170-1178`: `command.mode > DeliveryMode::Closed` drops TakeOut. Remove it (the codec already allows TakeOut, `command_codec.cpp:131`); update the comment at `command.hpp:198-200` and `world.hpp:660`.
Add a command beside `SetHouseAccept` (`command.hpp:205-213`, `world.cpp:1180-1202`, `command_codec.cpp:132`, `world.cpp:43` `kNeedsHand` list, variant at `command.hpp:236-237`).

**Offer side.** `world.cpp:862-878` `offeredWares` is the single offer read (`logistics.cpp:44,128,227`, `delivery_target.cpp:209`, `world.cpp:903,997`):
```cpp
        if (isStore(m_houseTypes, *house)) { return house->stock[ware] - house->reserved[ware]; }
        if (isMarket(m_houseTypes, *house)) { return house->marketOut[ware] - house->marketOutReserved[ware]; }
        const std::size_t slot = wareSlot(m_houseEconomy, house->type, false, ware);   // output slot only
        return slot < data::kHouseWareSlots ? wareOut[slot] - reservedOut[slot] : 0;
```
A barracks falls into the last branch and offers nothing (`ware_slot.hpp:54` "offers none"; its stock is `house.stock`). TakeOut needs: barracks (arms stock - reserved, only in TakeOut),
market In stock (`stock`/`reserved`, only in TakeOut), ordinary house input slot (`wareIn[slot]`, minus a reserved count, only in TakeOut; school minus the gold in training).
The pickup in `deliver.cpp:107-118` decrements `stock`/`reserved` for a store, `marketOut` for a market, `wareOut`/`reservedOut` for an output slot; it needs the matching
branches for barracks stock, market In stock and input slots (`wareIn`, new `reservedIn`, and a re-request through `updateInputDemand`, cf. Remake `WareTakeFromIn`).
Which mode the source test reads must be the **real** mode in the pairing, the **pending** mode for in-flight (D6): `sourceReservation(source, ware)` (`world.cpp:918`) picks the counter to reserve and will need the same branches.

**Pair filter (store/barracks source).** `logistics.cpp:137-142` (pass), `delivery_target.cpp:136-139` (`findBetterTarget`), `:215-218` (`takeOrderFrom`), `world.cpp:910` (`openDelivery`),
`delivery_target.cpp:65-67` (any-store fallback, `isStore(house) != stores`): all carry `(storeSource && storeTarget)`. This is the store-to-store ban; replace by
`storeSource && storeTarget && !(source.deliveryMode == TakeOut && !source.notTakeOut[ware])`, plus the barracks rule (barracks source to barracks/store only in TakeOut and flag clear; to market any mode).
`target.deliveryMode != DeliveryMode::Delivery` (`logistics.cpp:138`) already rejects a TakeOut target for ordinary pairs, but Remake allows the target store when the source is in TakeOut,
and the target of an evacuation is a store **in Delivery** (`ShouldAbandonDeliveryTo`), so no change there. Market as target of a store/barracks source: unchanged (market demand `marketDemand`, `world.cpp:893`).
The "store in TakeOut" rule `Closed store keeps supplying` (D6 note) stays.

**In-flight source check.** `deliver.cpp:173-181` computes `closed` for targets only (`!toSource`); the comment says "TakeOut (D5) will end a walk to a store or barracks source here".
Add a `toSource` branch: a store or barracks source whose `pendingMode != TakeOut` while the serf's target is a store or barracks, or whose `notTakeOut[ware]` set, ends the task before pickup (`abandon()` at `:77-92`, before the pickup `delivery.pickedUp` is false so it closes the record). A target in TakeOut (`found->deliveryMode != Delivery`) is already handled by `closed`.

**Fallback store** `delivery_target.cpp:52-67` already uses `house.deliveryMode == Delivery` (the Remake `:1868` condition) and `openDemand(id, ware)` honours `notAccept`; no change.

**Inheritance.** `world.cpp:686-699` `completeSite` copies `site.notAccept` and `notAcceptRecruit` from the first complete store or barracks; add `site.notTakeOut = first.notTakeOut;`.
**Scenario setup** `world.hpp:307-324` `setHouseTerms(house, mode, notAccept, notAcceptRecruit)`: sets real and pending mode, so `houses[].deliveryMode: "takeOut"` already works as initial state (`tests/data/scenarios/README.md:98`);
add a `refuseTakeOut` list like `refuse` (`scenario.cpp:448-484`, `data/include/kr/data/scenario_file.hpp:109-110`) and an order `setHouseTakeOut` like `setHouseAccept` (`scenario_file.cpp:759-773`, `scenario.cpp:661,929-934`, `README.md:195` row).

**Scenario vocabulary today.** `setDeliveryMode` already parses `"takeOut"` (`src/data/src/scenario_file.cpp:746-758`; `ScenarioDeliveryMode::TakeOut`, `scenario.cpp:925`; expectation names `scenario_expect.cpp:367-369`); the world drops it (`README.md:195`: "world rejects takeOut for now"; update that row).
No offer-count expectation is checked here; verify the expectation list in `scenario_file.cpp:1070,1418` for wares in houses/`stock` before writing tests.

**Button cycle.** `src/game/src/game_input.cpp:263-271` (TakeOut dropped, both buttons toggle):
```cpp
            if (click.action == ui::HouseAction::CycleDelivery) {
                const sim::DeliveryMode next = house->pendingMode == sim::DeliveryMode::Delivery
                                                   ? sim::DeliveryMode::Closed : sim::DeliveryMode::Delivery;
                session.enqueue(m_options.localHand, sim::SetDeliveryMode{m_house, next});
```
Make it Delivery -> Closed -> TakeOut -> Delivery for the left button and the reverse for the right (`click.button == platform::MouseButton::Right`, as `:282`; the `HousePanelAction` comment `house_panel.hpp:164` says "the mouse button says the direction"). Icon table `src/ui/src/house_panel.cpp:70` already has `{37, 38, 664}` and `:373` selects by `*model->delivery` (`game/src/house_panel.cpp:229` fills it from `pendingMode`); no UI change for the icon.

**Store page triangle.** `src/ui/src/house_panel.cpp:49-51` (`kRefusedBox{20,0,12,12}`, `kRefusedIcon = 49`), created `:277` (`cell.refused = tree.addImage(...)`, no hint so clicks pass), shown `:606` (`tree.control(cell.refused).visible = data.notAccept`; barracks `:448`).
Add `kNoTakeOutBox{0,0,12,12}`, icon 676, a second `Cell` image (`house_panel.hpp:261` `ControlId refused`), `StoreCell::notTakeOut` (`house_panel.hpp:35`), filled in `game/src/house_panel.cpp:249` next to `.notAccept = placed->notAccept[ware]` (and `:302` for barracks if wanted). Hint "Supply of %s is prohibited" has no text table entry in our texts: unverified, see below.
**Click handler** `game_input.cpp:288-299` (`StoreWare`, only Left handled; comment "the right button's take-out flag is not in yet"): add `click.button == Right` -> `SetHouseTakeOut{.house, .ware, .allow = house->notTakeOut[slot], .all = click.shift}`. `ui::HousePanel::actionOf` (`house_panel.cpp:669-673`) already maps the cell for any button.
**Interaction with the red triangle:** independent flags and independent triangles (different corners); Shift does the "all" variant on the same side as the button; a red-flag store still offers its stock normally.

## 3. Proposed split (sim first, then UI)

**8b-1 sim: TakeOut mode, ordinary houses and market and school** (~250 lines; `world.cpp`, `deliver.cpp`, `house.hpp`, `world_save.hpp`; tests `world_save_test.cpp` row, 1 scenario).
Open the SetDeliveryMode gate; `offeredWares` for an ordinary house's input slots (unlocked, school gold in training locked) and the market In stock in TakeOut; `reservedIn` (new field, save v67) plus pickup branches; `deliver.cpp:173-181` source check for a pending-mode switch; leaving TakeOut with unpicked reservations. Scenario files for a sawmill, school and market.

**8b-2 sim: store/barracks evacuation and the flag** (~200 lines; `logistics.cpp`, `delivery_target.cpp`, `world.cpp`, `command.hpp`/`command_codec.cpp`; save v67 field `notTakeOut` goes here or in 8b-1, whichever lands first).
Barracks offers in TakeOut; replace the `(storeSource && storeTarget)` rules in the five places by the TakeOut-and-flag-clear rule and the barracks rules; `SetHouseTakeOut` command; inheritance in `completeSite`; scenario vocabulary (`scenario_file.cpp`, `scenario.cpp`, README) `refuseTakeOut`, `setHouseTakeOut`; test: evacuation scenario, flag blocks only evacuation, determinism.

**8b-3 UI** (~100 lines; `game/src/game_input.cpp`, `game/src/house_panel.cpp`, `ui/src/house_panel.cpp`, `ui/include/kr/ui/house_panel.hpp`): button cycle with TakeOut and RMB reverse, orange triangle (sprite 676 at (0,0)), right-click handler, hint text.

## Decisions for the implementer

- TakeOut offers derive from state in `offeredWares`; no "AddOffer/RemOffer" events. Real mode for the pairing, pending mode for in-flight serfs (D6).
- The flag is a filter only in the TakeOut evacuation of store and barracks; never read for houses, markets or normal supply.
- A TakeOut store as a **target** stays closed (`deliveryMode != Delivery`); evacuation targets are stores in Delivery.
- The flag array and command mirror `notAccept` and `SetHouseAccept` (absolute `allow`, `all` for Shift; barracks arms only if the barracks flag is added later).
- Barracks TakeOut (arms offers, barracks-to-barracks/store rule) is part of D5, but Remake's barracks flag UI is out of the brief; the sim rule can read the same array on `House::notTakeOut`.

## Missing or unverified

- Whether the barracks cell gets the orange triangle in 8b (not in the brief; spec D8 lists only store accept flags).
- Hint text "Supply of %s is prohibited" (id 1260) in our text resources: not checked.
- `reservedIn` design and Remake's behaviour when an offered input piece is picked while the house wants it again (`WareTakeFromIn`: demand re-added per distribution): not mapped in our `updateInputDemand`; the distribution rows (G5 slice 12) must be re-read.
- Pickup of a TakeOut serf's input piece in our `deliver.cpp:107-118`: only the store, market-out and output branches exist; the exact market In and barracks reservation counters (`marketInFlight`, `reserved`) were not traced.
- Scenario expectations for the new state (`scenario_expect.cpp`, `scenario_file.cpp:1070,1418`) were not read.
- Hash of save fingerprint and `kNeedsHand` entry list at `world.cpp:43` not verified for the new command.
- Research read was budget-limited: Remake `HandLogistics.pas` pair check was read at `:1226-1283` only, not the cost/bid path (`:1630-1637`).
