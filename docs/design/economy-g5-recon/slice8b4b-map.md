# Slice 8b-4b map: scenarios for store/barracks TakeOut evacuation, no-take-out flag, storeBarred

Pinned to commit 5f1307d (HEAD at the start of the slice; no shell was available, taken from the git log in the brief).

## Format and registration

**Format.** `format: 1` JSON, specified only in `tests/data/scenarios/README.md` (Polish). Top-level keys: `description`, `seed`, `localHand`, `terrain {legend, rows}`, `roads [[x,y]]`, `players [{hand}]`, `houses [{id,type,owner,at,wares,deliveryMode,refuse,...}]`, `units [{id,type,owner,at}]`, `orders [{tick, hand, <kind>}]`, `expect [{at|by|during, house|unit, ...}]`.

**Registration.** None needed. `tests/game/scenario_files_test.cpp:36` iterates every `*.json` in `KR_TEST_SCENARIOS_DIR` at run time (`tests/CMakeLists.txt:213`); two cases, `[game][scenario]` and a `[slow]` one (`slow: true` in the file). README:466-472. Each file also gets the shared checks (replay hash, save/load, terrain, stall).

**Running.** `ctest --preset debug -L scenario` (all scenarios; fast set `-LE slow`). It needs `KR_KAM_REMAKE_DIR`, otherwise SKIP. Viewing: `kam_reimagined --scenario tests/data/scenarios/<file>.json`. I could not find a per-file filter in the test; the Catch2 case runs the whole directory (unverified whether an env filter exists).

## Vocabulary relevant here (README line refs)

- Placement: `houses[].type` `store`, `barracks`, `weapon_workshop`, etc. (README:90-93); `houses[].wares` seeds store stock or barracks stock (arms), or a non-store input slot (93).
- Mode at start: `houses[].deliveryMode` `delivery|closed|takeOut` (README:98), real and pending, no timer; an error for a house without `acceptsWares` (`scenario.cpp:488`).
- Start flags: `houses[].refuse` (store/barracks, barracks arms only; README:99). There is no start key for the no-take-out flag, so the flag is set with an order.
- Orders (README:195-197, `hand` form): `setDeliveryMode {house, mode}` (mode switches 10 ticks after the order, observed at order tick + 11), `setHouseAccept {house, ware, accept, all}`, `setHouseTakeOut {house, ware, allow, all}` (immediate, `allow: false` sets `notTakeOut`), `housePlan {type, at}` (a site, for the "barracks site" case).
- Roads/serfs: `roads` tiles (the door tile is at y+1 of `at`, e.g. houses at y=10 use road row y=11), `units` type `serf`.
- Reads (`expect`): `house` + `outputMin/outputMax {ware: n}` (store and barracks: stock; README:306), `deliveryMode`, `pendingMode` (314), `noTakeOut [wares]` (exact set; 316), `destroyed`; unit `carrying`. Barracks stock is read with `outputMin/Max` (as in `barracks_refuse_ware.json:36-38`).
- No `construction` key for houses (README:101); use the `housePlan` order for a site and read it by the `tile` subject (`houseState`).

## Template: tests/data/scenarios/delivery_mode_takeout_house.json (sawmill TakeOut to store; 8b-1)

Terrain 20x16 grass, `roads` row y=11 x=3..11, store at [4,10], sawmill at [10,10] with `wares {trunk: 3}`, one serf at [6,11], order `{ "tick": 100, "hand": 0, "setDeliveryMode": { "house": "mill", "mode": "takeOut" } }`, expects deliveryMode flip at tick 111, mill input 0 and store `outputMin/Max {trunk: 3}` at 800, serf `carrying: none`. Flag-order example: `store_refuse_runtime.json:38` (`setHouseAccept` at tick 40). Barracks/store example with arms: `barracks_refuse_ware.json` (store [4,10] with `axe: 2`, barracks [10,10] with `refuse`, barracks [16,10], roads x=3..17 on y=11, serf [6,11], `by 1500` expects).

## Coverage by existing scenarios

- (a) store evacuation in TakeOut: not covered (no scenario sets a store/barracks to TakeOut; `grep takeOut` hits only sawmill, market, school and production-race scenarios).
- (b) barracks evacuation in TakeOut: not covered.
- (c) `setHouseTakeOut` / `noTakeOut`: not covered; used only in the README and `tests/data/scenario_file_test.cpp` (parser). Codec test `tests/sim/command_codec_test.cpp` only encodes.
- (d) `storeBarred`: only the positive half is touched. `serf_arms_to_barracks.json` and `barracks_refuse_ware.json` have a complete Delivery barracks and show arms going to it; no scenario pins the non-blocking cases (barracks site, Closed, TakeOut, accept flag off) or that the store then accepts.
- Evacuation to a barracks as a target, and the market evacuation of a barracks: not covered.

## Missing vocabulary

None blocking. Notes: (1) no `houses[].noTakeOut` start key; use `setHouseTakeOut` at tick 0 (acts at tick 1, immediate) or accept the 1-tick lag. (2) A barracks site needs a `housePlan` order (plan gate: map placement must be valid), observed via `tile` `houseState`; since a site never gets builders in the scenario unless a builder/materials exist, it stays a site. (3) For a barracks with the ware's accept flag off use `houses[].refuse`. (4) `houses[].wares` on a barracks seeds arms (used in `barracks_refuse_ware`-style scenarios as `refuse` target only; seeding barracks stock with `wares` is permitted by "dom przyjmuje towar", not verified by an existing scenario).

## Code excerpts (for predicting outcomes)

`src/sim/src/world.cpp:1584-1605`

```cpp
bool World::storeBarred(std::uint8_t owner, std::uint8_t ware) const {
    if (ware >= kWareCount || !isArmsWare(m_wares, ware)) {
        return false;
    }
    // Remake KM_HandLogistics.pas:1239-1259 scans the completed barracks only (FindHouse's default).
    bool barred = false;
    m_houses.forEachAlive([&](EntityId<House>, const House& house) {
        barred = barred || (house.owner == owner && house.buildState == BuildState::Done &&
                            sim::isBarracks(m_houseTypes, house) &&
                            house.deliveryMode == DeliveryMode::Delivery && !house.notAccept[ware]);
    });
    return barred;
}

bool World::stockPairAllowed(const House& source, const House& target, std::uint8_t ware,
                             DeliveryMode mode) const noexcept {
    const bool evacuates = mode == DeliveryMode::TakeOut && ware < kWareCount && !source.notTakeOut[ware];
    if (sim::isBarracks(m_houseTypes, source)) {
        return isMarket(m_houseTypes, target) || (evacuates && isStockTarget(m_houseTypes, target));
    }
    return !isStore(m_houseTypes, source) || !isStore(m_houseTypes, target) || evacuates;
}
```

Reading: a barracks source gives only to a market, or (when its real mode is TakeOut and the ware is not flagged) to any store or barracks. A store source gives to a non-store anywhere, but to another store only when evacuating (TakeOut and not flagged). `mode` is `source.deliveryMode` in pairing (`logistics.cpp:149`, `world.cpp:943`, `delivery_target.cpp:255`) and `pendingMode` in the walk's withdrawal check (`deliver.cpp:217-219`).

Offer rule, `src/sim/src/world.cpp:880-907` (stores and barracks):

```cpp
if (isStockTarget(m_houseTypes, *house)) {      // D5: a barracks offers in every mode too
    return max(house->stock[ware] - house->reserved[ware], 0);
}
```

A store/barracks always offers its whole free stock regardless of mode; the mode only limits the allowed targets through `stockPairAllowed`. Demands (`world.cpp:921-927`): a store demands every ware unlimited unless `notAccept[ware]`; a barracks demands only arms wares unlimited unless `notAccept[ware]`; `logistics.cpp:142-150` requires the target to be in real Delivery mode, `stockPairAllowed`, `!(storeTarget && barred[ware])` and a road connection `roadConnected(from, to)` between the doors. A pair into a barracks is never barred.

Consequences for scenarios:
- A store in TakeOut with wares and no other store or barracks in Delivery: nothing moves. Evacuation needs a second store (or, for arms, a Delivery barracks that accepts them) in Delivery mode, road-connected, plus a free serf.
- Arms in an evacuating store go to a Delivery barracks (barracks target is not barred); they do not go to another store while `storeBarred` holds (complete Delivery barracks accepting the ware). With no such barracks they go to another store.
- A TakeOut store as a target: no (target must be Delivery, `logistics.cpp:148`), so two stores both in TakeOut do not swap.
- A barracks in TakeOut: arms may go to a market always, to a Delivery store/barracks only when evacuating; a barracks in Delivery or Closed gives only to a market.

Walk-time guards, `src/sim/src/deliver.cpp:201-220`: a target stops taking when it leaves Delivery (unless forced) or when it now refuses the ware (`notAccept`, forced too); a TakeOut source's pending mode leaving TakeOut, or the pair no longer allowed under `pendingMode` (e.g. `notTakeOut` set), makes the serf drop the walk (`withdrawn`).

Orders, `src/sim/src/world.cpp:1204-1256`: `SetDeliveryMode` sets `pendingMode` and `modeAt = tick + kDeliveryModeDelay` (needs a complete house that `acceptsWares()` and own hand); `SetHouseTakeOut` writes `notTakeOut[ware] = !allow` immediately (store/barracks only; barracks only arms wares; `all` covers every ware, arms only for a barracks) and sets `m_logisticsDirty`.

Other `storeBarred` call sites: `delivery_target.cpp:58` (any-store fallback), `:137` (retarget), `:250` (own-order pass), `logistics.cpp:118`, `world.cpp:944` (openDelivery).

## Attention

- Git was unavailable (no shell), so the commit pin comes from the brief's log, not `git rev-parse`.
- The `deliveryMode` start option and `houses[].wares` for a barracks were not exercised by an existing scenario in the cases above; the scenario writer should run the file to confirm the translator accepts them.
