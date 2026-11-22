# House roles in sim: fields, validation, delivery-target ladders

Pinned to main e6ca736, save version 72 (`world_save.hpp:20`). Read-only mapping, sim side only. Slice ran out of budget: items marked "not verified" were not read.

## 1. `House` fields (`house.hpp:98-201`)

Roles: G generic, O orders, S school, B barracks, I inn, M market, T store/stock, A armor-workshop flag, W woodcutter, BE beasts. `kWareCount`=28, `kHouseWareSlots` = data constant (value not read).

| Field | Role | Type / size |
|---|---|---|
| type, owner, x, y, damage | G | u8, u8, i32 x3 |
| wareIn, wareOut, reservedOut, openDemand(u8), inTransitDemand(u8), reservedIn | G | u16/u8 x kHouseWareSlots each |
| worker, workState, workAnimStart, unstaffedTicks, exhausted, buildState, progress, entranceHadRoad, repair, closedForWorker | G | scalars |
| deliveryMode, pendingMode, modeAt | G (only types with `acceptsWares()`) | u8, u8, u32 |
| order[slots], lastOrderProduced, orderCompletedShown | O (flag `orders`) | u16[slots], u8, bool |
| stock, reserved | T, B, M(In side) | u16[28] x2 = 112 B |
| notAccept, notTakeOut | T, B, A (notAccept); T, B (notTakeOut) | bool[28] x2 = 56 B |
| notAcceptRecruit | B | bool |
| recruits, rallyPoint | B | vector<EntityId<Unit>>, optional<TilePos> |
| schoolQueue, trainingStart | S | u8[6] (kNoTrainee=0xFF), u32 |
| eaters | I | InnEater{id,u32 mealStart,u8 ware}[6] |
| marketFrom, marketTo, marketAmount, marketInFlight | M | u8, u8, u16, u8 |
| marketOut, marketOutReserved | M | u16[28] x2 = 112 B |
| beastAge | BE | u8[5] |
| woodcutterMode | W | u8 enum |

Shared across roles: `stock`/`reserved` serve store, barracks and the market's In side (so market has both its own `marketOut*` and the shared pair); `notAccept` serves store, barracks and the armor workshop (input flags); `deliveryMode` serves everyone with wares; `wareIn[0]` holds the school's gold in training (`world.cpp:436-440 takeOutInput` locks 1 piece when `schoolQueue[0] != kNoTrainee`); `reserved` in a barracks may exceed `stock` (equipping uses reserved pieces, `house.hpp:115`).

**`visit` order** (`house.hpp:206-302`): type, owner, x, y, damage(check>=0); per slot {wareIn, wareOut, reservedOut, openDemand, inTransitDemand}; per ware {stock, reserved}; worker id, workState, workAnimStart, unstaffedTicks, exhausted, buildState, progress, entranceHadRoad, repair; order[], lastOrderProduced, orderCompletedShown; beastAge[5] (<=3); schoolQueue[6], trainingStart; recruits (visitIds, cap 1<<18); rallyPoint (flag + x + y, check); eaters[6] (id, mealStart, ware; empty slot must be zero); marketFrom, marketTo (check), marketAmount (check), per ware {marketOut, marketOutReserved (check <= marketOut)}, marketInFlight; deliveryMode, pendingMode, modeAt (check); notAccept[28]; notAcceptRecruit; reservedIn[slots]; closedForWorker; notTakeOut[28]; woodcutterMode. `operator==` is `= default` (member order). Role state is interleaved with generic state, so side tables change the byte layout (version bump).

**Load validation** (run after `Pool<House>::visit`, `world_save.cpp:215-224`, then at `:299-322`):
- `housesMatchTerrain` (`world_check.cpp:57-141`) per house, generic and role mixed: slot occupancy vs held inputs/outputs (:75-83); `stock` nonzero only if `accepts != None || market` (:87); market fields/marketOut only with `market` (:89); deliveryMode non-Delivery only for Done house with `acceptsWares()` (:92); notAccept only store/barracks or `inputToggle` house on its input wares, notTakeOut only stock targets (:97-109); `notAcceptRecruit` only barracks (:110); `reserved <= stock` except barracks (:113); worker only if type has one (:115); `order` only if `orders` (:118); `beastAge` zero unless `economy.beasts` (:120); tile locks.
- `world_save.cpp:299-322`: `schoolMatchesType` + `trainingStart <= tick` (school.cpp:185), `recruitsHold` (world_check.cpp:404, units alive, inside, home = this), `innSlotsHold` (inn.cpp:340), barracks stock/reserved arms only (:308-313), worker link both ways.
- `deliveriesMatchHouses` (`world_check.cpp:~280-379`) recomputes expected reservedOut/reservedIn/inTransit/reserved/marketOutReserved/marketInFlight from the delivery records, branching stock-target / market / slot in the same ladder as deliver.cpp.
- `homeLinkHolds` (:393) uses `hostsRecruit`. woodcutterMode checked only in `visit`.

**Create / destroy** (where side tables would be allocated and freed):
- Create: `insertBuiltHouse` (`world_houses.cpp:48-70`, `m_houses.create(House{...})` at :54, then `updateInputDemand`, hand stats) and `plan.cpp:235` (construction site, `m_houses.create(House{...})`). Load creates through `Pool<House>::visit`. Only these two `create` calls exist in `src/`.
- Site to Done: `completeSite` (`world_houses.cpp:72-133`); a new store or barracks copies `notAccept`, `notTakeOut`, `notAcceptRecruit` from the hand's first complete house of its kind (:80-95). A role state must exist at Done, not at site creation (role predicates require `buildState == Done`).
- Destroy: `destroyHouse` (`world_houses.cpp:402-~560`) copies `const House destroyed = *house` first (:407), clears `recruits` and `eaters` (:411-413), closes delivery records, `m_houses.kill` (:446), `countTraining(destroyed, -1)` (:458), then unit loop (inn eaters, homes). Side tables must be readable after the kill through the copy, or freed after those steps.
- `World::isBarracks(const House&)` (`world.cpp:752`) differs from `sim::isBarracks(types, house)`: the first is `!equips.empty()` and ignores buildState (used for recruits, `hostsRecruit`, recruitsHold, releaseWorker assert), the second is `accepts == Arms && Done` (stock role). A design must keep both meanings (recruit host vs arms stock target).

## 2. Role predicates and delivery-target ladders

Predicates (`ware_slot.hpp:49-81`, all require `buildState == Done`): `isStore` = `accepts==Any`; `isBarracks` = `accepts==Arms`; `isStockTarget` = store or barracks; `isMarket` = `market`; `refusesInputs` = `inputToggle`; `usesDemandSlot` = not stock target and not market (so also sites). Other capability tests: `trains` (school), `equips` (barracks recruits), `inn`, `maxGold` (town hall), `orders`.

Hot paths run these per (source x target x ware) inside `forEachAlive` loops (`logistics.cpp:128-194`), so the predicates must stay O(1) on `HouseTypeDefinition` plus `buildState`.

### 2a. Accepts ware / has demand (decision: how many pieces does the target ask for)

| Site | Predicate | Rule |
|---|---|---|
| `world.cpp:442-462 openDemand` | store; barracks; market; else slot | store: unlimited unless `notAccept[ware]`; barracks: unlimited if arms ware and not refused; market: `marketDemand` (market.cpp:90: only `marketFrom`, `amount*ratio.from - stock - marketOut - inFlight`, capped by `kMaxMarketInFlight - inFlight`); else `openDemand[slot]` unless `notAccept` |
| `world.cpp:353-382 updateInputDemand` | `maxGold` | town hall: queued cap `kTownHallQueuedCap`, total cap `maxGold`, no `markClosing` on lowering; others: `kInputDemandCap` and `distributionCap` |
| `world.cpp:290-296 addStoreWares` | `accepts` Any / Arms+arms ware | scenario/mission stock add |
| `world_check.cpp:336` | barracks target, non-arms ware | invalid record |
| `logistics.cpp:149`, `delivery_target.cpp:72,151,251`, `world.cpp:473` | `isStore(target) && storeBarred(owner, ware)` | no arms ware to a store while the hand has a barracks accepting it (`world.cpp:756 storeBarred`: scans all houses per call; `logistics.cpp:115-118` precomputes per ware) |

### 2b. Offers ware (decision: pieces a source offers)

| Site | Rule |
|---|---|
| `world.cpp:407-434 offeredWares` | stock target: `stock - reserved` in every mode; market: `marketOut - marketOutReserved` plus `stock - reserved` in TakeOut; else `wareOut - reservedOut`; else in TakeOut inputs `takeOutInput - reservedIn` |
| `world.cpp:770-777 stockPairAllowed` (pair filter, called in logistics.cpp:148, delivery_target.cpp:150,250, deliver.cpp:213) | source barracks: only to market, or stock target when evacuating (TakeOut and `!notTakeOut`); source store: not to a store unless evacuating; else allowed |
| `world_check.cpp:304-308` | same pair rule restated for load validation |
| `world.cpp:97-102 market.cpp:102 sourceReservation` | which counter a reservation uses: stock target `reserved`; market `reserved` (In) or `marketOutReserved` (picks In first when releasing, Out first when taking); else `reservedOut`/`reservedIn` |

### 2c. Bidding (decision: cost of a pair; Remake-faithful, RNG-keyed, order-sensitive)

| Site | Rule |
|---|---|
| `logistics_cost.hpp:49-65 pairExtra` | barracks target: 0, or +10000 tiles (`kBarracksFullExtra`) from a store source when `stock > 50`; store target: +1000 (`kStoreExtra`); else store source +1000, plus 20 per piece in `wareIn`. `storeSource` = `isStore(source)` computed by the callers (`logistics.cpp:133`, `delivery_target.cpp:131,203`) |
| `logistics_cost.hpp:125-136 sharesScarceOffer` + `:145-153 ironSmithyType` | Done target with `orders` OR `type == ironSmithy` (found by `key == "iron_smithy"`), offer <= 2 and own input <= 1: bid ignores distance (`noDistance`), base `sharedShareBase(distr)` |
| `delivery_target.cpp:62-95 NewTarget` | 3 rounds: round 0 non-store in Delivery, round 1 store in Delivery, round 2 store not in Delivery (forced); `isStore(house) != stores`; barred skips stores |
| `delivery_target.cpp:140-176 findBetterTarget`, `:247-263 takeOrderFrom` | same ladders: `storeTarget && barred`, `isStockTarget` demand always counts as open for the old target (:152) |
| `logistics.cpp:162-173` pass | stock target takes `remaining` whole (unlimited demand); others `min(remaining, untaken demand)` |

Call-order constraints: `ironSmithyType` is computed once per pass/call by scanning all types (4 sites). Each pair's key is `{seed, Logistics, salt, (source<<16)|target, tick}`; changing the order of `forEachAlive` visits or RNG draws changes results. A role interface must return the same numbers in the same visit order.

### 2d. On-deliver effect (decision: what the arriving or leaving piece changes)

| Site | Rule |
|---|---|
| `deliver.cpp:122-142` pickup (inside source) | stock target: `--stock, --reserved`; market: In or Out chosen by `sourceReservation` ptr compare; else `--wareOut/--reservedOut`; else TakeOut input `--wareIn, --reservedIn`, `updateInputDemand` |
| `deliver.cpp:330-350` hand-over | market and ware == From and amount > 0: `stock++` (then `exchangeMarket` after `closeDelivery`, :360); market else: `marketOut++`; stock target: `stock++`; else slot: `wareIn++` and `startTraining(target)` (school, gold) |
| `deliver.cpp:363-372` after hand-over | hungry carrier and `innSeats(target)`: becomes `EatTask` in the inn |
| `world.cpp:481-483, 500-514, 531-553` openDelivery / closeDelivery / retargetDelivery | market target: `marketInFlight++/--`; `usesDemandSlot`: `openDemand--/inTransitDemand++` (and reverse, `releaseDemand`) |
| `world.cpp:320, school.cpp:127 startTraining` | `addInputWares` also calls `startTraining` |

### 2e. Walk-time gates in the delivery task (`deliver.cpp:196-266`)

| Site | Rule |
|---|---|
| :202-206 `refused` | `notAccept[ware]` at target (store, barracks, armor workshop) stops a walk, forced too |
| :207-215 `withdrawn` | source `pendingMode != TakeOut` and (market with `reserved[ware] > 0`, or TakeOut input slot), or `!stockPairAllowed(...)`, or `consumed` |
| :106-109 `consumed` | TakeOut input slot has no piece; barracks `stock < 1` |
| :219-227 `overMax` | town hall: `wareIn + inTransit > maxGold` (not forced) |
| :260-266 | market target at door with `amount == 0 || from != ware`: abandon (M10) |
| :97-102 `takeOutSlot` | non-stock, non-market source and ware not an output: TakeOut input slot |

### 2f. Commands, citizen homes, misc

| Site | Rule |
|---|---|
| `world_commands.cpp:40-67 SetHouseAccept` | `refusesInputs`: per input slot; stock target: all or one ware, barracks arms only |
| `world_commands.cpp:71-88 SetHouseTakeOut` | stock target; barracks arms only |
| `world_commands.cpp:91-98, 104` | `SetBarracksRecruitAccept` barracks; `SetClosedForWorker` refuses `isBarracks` |
| `world_houses.cpp:80-95 completeSite` | store/barracks inherit flags from first complete same-kind house |
| `citizen_home.cpp:166-177 seekHome` | `hostsRecruit` (equips + `economy.resident == unit.type`): no worker post check; school (`trains`) or barracks not in Delivery is skipped; barracks with `notAcceptRecruit` skipped |
| `house_work.cpp:1105-1111 trainingPhase` | `trains.empty()` or empty queue: none (animation) |
| `world_houses.cpp:166,215`, `world_check.cpp:399,408` | recruit joins `recruits` on entry; `releaseWorker` drops it |
| `school.cpp:23,32,128,153`, `inn.cpp:86-350`, `barracks.cpp:43-163`, `market.cpp:45` | role code already in own files, tests `trains`/`inn`/`isBarracks`/`market` once per entry |
| `world.cpp:104-113` | first type with `trains` / `equips` defines the unit-chooser lists |
| `house_work.cpp:885` `economy.beasts`; `:403-418,674-730` fieldWork kinds + `woodcutterMode` | role data driven, not delivery |

Role interface the ladders imply (sim only): `accepts(house, ware) -> demand count or unlimited`; `offers(house, ware, mode) -> count`; `pairAllowed(source role, target role, ware, mode)`; `pairExtra`; `scarceOffer` flag; `reservationCounter(ware, release)`; `takeFromSource` / `giveToTarget` (on-deliver, incl. market trade trigger, school start, inn seat); `demandBooking` (market in-flight vs slot counters); `walkGate` (refused, overMax, market From); `validateReservations` (load).

## 3. String-key sites (sim and data)

| Site | Key | Replacement flag |
|---|---|---|
| `logistics_cost.hpp:148` (`ironSmithyType`, used `:131`, 4 callers: logistics.cpp pass, delivery_target.cpp:61,138, :210) | house `"iron_smithy"` | `scarceOffer: true` in houses.json (like `orders`, which already triggers case A) |
| `world.cpp:98,100` | unit keys `"serf"`, `"builder"` | not a house; unit-data role field (`role: carrier/builder`) if wanted |
| `world.cpp:135,137` | ware keys `"timber"`, `"stone"` as build wares | global build-ware config in wares.json (`buildWare: wood/stone`); not per house |

No `key ==` in `src/data` or `src/content` (grep found none). Outside the brief: `render/src/world_sprite_layer.cpp:287` and `game/src/game_input.cpp:34` (see houses-special-cases.md).

## 4. Counts verified against current code (vs the older recon)

Predicate calls (`isStore|isBarracks|isStockTarget|isMarket|maxGold|trains|equips|inn`) in sim: ware_slot.hpp 5 defs; deliver.cpp 14; delivery_target.cpp 5; logistics.cpp 4; logistics_cost.hpp 2; world.cpp ~25; world_check.cpp ~15; world_commands.cpp 6; world_houses.cpp 6; market.cpp 3; barracks.cpp 5; school.cpp 5; inn.cpp 12; citizen_home.cpp 1; house_work.cpp 1; world_save.cpp 1. Field uses by file (count of files with role fields): `stock|marketOut|notAccept|notTakeOut|reserved`: 77 hits in 12 files (market.cpp 24, deliver.cpp 9, world_check.cpp 12); `schoolQueue|eaters|recruits|rallyPoint|trainingStart|marketInFlight`: 72 hits in 10 files (school.cpp 25).

Not verified: size of `kHouseWareSlots`, `EntityId` size, whether a state hash exists apart from `visit`, `HandStats` role fields, `snapshot.cpp` reads of role fields, scenario/content plumbing.
