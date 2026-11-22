Pinned to `main` b9c64df.

# G2-9 code map: house construction (roadmap.md:46, sim, roadmap estimate ~280, this map ~450 in 5 slices)

Spec: `docs/design/economy-g2-construction.md` S12-S22 (:86-96), A4/A6-A8 (:62-66), L2 (:139), §10 items 12, 15 (:181, :184), ADR-0018. Research: `docs/research/kam-remake/economy-construction-house.md` 2.1-2.16, 4.1-4.4. G2-8 left: site is `Wood` at walk-out end with `openDemand[0..1]` set (`build_task.cpp:79-90`), wares arrive in `wareIn[0..1]` (`deliver.cpp:168-179`), High4 importance done (`logistics_cost.hpp:18-21`). Today the builder's task simply ends at the walk-out end (`dropBuild`), so a Wood site is never worked on.

## 1. Spec rows

| Id | Rule | Type |
|---|---|---|
| S12 | Hit spots: 4-neighbour cells just outside the footprint, one candidate per footprint edge, facing the house; kept if walkable for the builder; duplicates (corners, notches) kept; list built once per task. Pick at task start and after every 5 hits: drop own cell and unreachable cells, one random pick; empty list ends the task, builder idle | Obs |
| S13 | Per hit about 12 ticks: 5 wind-up, hit at the start of the 6-tick swing, 1 tick stay; 5 hits per spot then a new spot. Exact ticks pinned later by the measured scenario (nominal 5+6+1 stays) | Obs |
| S14 | 5 progress per hit, 50 per ware (10 hits). Ware taken from `wareIn[0..1]` at the first hit of each 50-band (band started = `progress % 50 != 0`), progress arithmetic, no reserve counter. Wood strictly before stone | Obs |
| S15 | `Wood` until `progress = woodCost*50`, then `Stone`; `Done` at `(woodCost+stoneCost)*50` | Obs |
| S16 | While building `HP = max(progress - damage, 0)`; Fenced destroyed by any damage; `MaxHealth = (woodCost+stoneCost)*50` | Obs |
| S17 | Site is a job only while `wareIn` holds a ware of the current phase, or the current band has started. A builder whose site runs dry ends its task at the next check, idle; a delivery makes the site eligible again | Obs |
| S18 | Builders share one progress counter, speed scales with their number. `maxBuilders` per type (data exists: `house_types.hpp:91`, `house_types.cpp:249`, `houses.json`) | Obs |
| S19 | Task ends at once when the house is destroyed, Done or out of wares | Obs |
| S2 (part) | Footprint tiles become `House` at the start of the first hit in state Stone (not when progress reaches `woodCost*50`); completion also sets `House` (stoneCost = 0). A unit still on the footprint at the switch is moved to the tile below the entrance (S22) | Obs |
| S20 | Done: `Locks.houseCreated` unlock (K3), house input demands begin, normal worker search sees the house, `wareIn[0..1]` and build demands zero (asserted), damaged + repair on gives a repair job (G2-10), non-choppable non-field objects blocking the two diagonal tiles left/right of the tile below the entrance cleared (H 2.13), logistics flag set. Fog and `HouseBuilt` later | Obs |
| S21 | Destroyed site: delivered wares lost. `Stone`/`Done` leave rubble (objects 68-73) and dig overlay; `Wood` leaves nothing, entrance road removed if the house created it; `Fenced` per S11 (done G2-7c). Repair off | Obs |
| S22 | Bystander on the footprint at the House-lock switch: moved to the tile below the entrance | Obs |
| L2 | At Done `open = inTransit = wareIn = 0` (asserted) | Int |
| A4/A6/A7/A8 | Cost `100*max + 41*min + 500 per builder already on the site`; tier order repairs, house plans, **house sites**, road/corn/wine; site cap = `maxBuilders`; per-kind matching as in `matchTier` | Obs/Int |
| Tests 12 | A 4 wood + 3 stone house takes 70 hits; HP after 3 hits is 15; band started when `progress % 50 != 0` | Obs |

## 2. Code today (main b9c64df)

| Item | Place |
|---|---|
| `BuildPhase {Walk, Dig, WalkOut}` (append-only, saved), `BuildTask {kind, housePlan, fieldPlan, phase, walking, site, tileIndex, ticksLeft}`, visit check `onSite != site.empty()`, `(house || !onSite)`, `phase <= WalkOut`; `UnitTask` variant | `unit.hpp:530-574` |
| `updateBuild` (phase != Walk goes to `updateDig`); `dropBuild` (Dig+Fenced demolishes the site; WalkOut+Fenced sets `Wood`, `openDemand[0]=wood`, `[1]=stone`, dirty, then clears task); `releasePlanBuilder` | `build_task.cpp:20-111` |
| `updateDig` returns via `dropBuild` unless `site->buildState == Fenced` (`build_dig.cpp:41`); `updateWalkOut` ends in `dropBuild` (:107-122); dig order `digOrder` (:23-31); unreachable dig tile: `unit.task = NoTask{}`, site stays Fenced, no owner (:55-60) | `build_dig.cpp` |
| `openSite` creates the Fenced `House`, task becomes `{phase Dig, site}`, 2-tick locked stay | `plan.cpp:179-219` |
| `builderLinksHold`: every non-Walk task needs a Fenced site of the unit's hand, and site slots must be unique across tasks (S18 needs many builders per Wood/Stone site) | `plan.cpp:131-155` |
| `assignBuilder(unit, HousePlan/FieldPlan)`, `linkBuilder`, `isFreeBuilder` | `world.cpp:707-738`, `world.hpp:256-260, 566-567` |
| Assignment pass: early return when no plans (`:104`), `IdleBuilder` (id, hand, tile, area), `BuildJob` has only plan ids, `matchTier` (A6), tier loop with comments "House sites come here ... G2-9" (:163-164) and repairs G2-10 (:158); cost `jobCost` (no +500 yet) | `build_assign.cpp:16-172` |
| `House`: `damage`, `wareIn[4]`, `openDemand`, `inTransitDemand`, `buildState`, `progress` (saved, `check(progress >= 0)`), `entranceHadRoad`; no HP field and no HP accessor (HP is derived: `maxHealth` in `m_unitDefinitions.houseMaxHealth`, `world.cpp:966`) | `house.hpp:51-118` |
| Done-only code: `updateInputDemand` returns unless Done (`world.cpp:555`); `insertBuiltHouse` = the model of "a house becomes Done": locks House, passability update, `updateInputDemand`, `unlockReleasedHouses(owner,type)`, dirty | `world.cpp:492-520`, `553-570` |
| Worker/home seeking and unstaffed counter already skip non-Done: `updateHouses` (`citizen_home.cpp:89`), `seekHome` (:112), `assignWorker` guard (`world.cpp:814`); both see the house the tick `buildState = Done` | |
| `offeredWares`/`openDemand` guards on Done, store build-state aware | `world.cpp:580-584`, `ware_slot.hpp:35-50` |
| `housesMatchTerrain`: locks allowed per state via `footprintLocks` (Wood: Digged; Stone, Done: House), slots 0-1 on a non-Done site, so the Stone switch must change the lock on all tiles in one step | `world.cpp:59-75, 96-120` |
| `damageHouse`: Fenced destroyed at once; otherwise cap and destroy at `maxHealth[type]` (wrong for a site: S16 needs `damage >= progress`) | `world.cpp:961-980` |
| `destroyHouse`: closes deliveries, releases worker, unlocks tiles, Dig3 overlay and road restore only when Fenced; **no rubble anywhere, not even for Done houses**; clears `BuildTask`s naming the site (:1064-1073); `HouseDestroyed` event; evicts units inside | `world.cpp:982-1091` |
| Render: sites not drawn (`buildState == Done` guard), nothing to change | `src/game/src/unit_sprites.cpp:396` |
| Evict a unit to the tile below the entrance: `evictWorker(unitId, entrance)`; `siteExitTile`, `pushOffDugTile` | `world.cpp:1088-1090`, `unit_interaction.cpp:845-893` |
| RNG: `core::RandomStream(RngKey{seed, domain Work, salt, subject = unit slot, nonce = tick})`; `WorkSalt` last value `Push = 6` | `unit_interaction.cpp:849-853`, `rng_domain.hpp:25-33` |
| Builder runs in `updateUnit` via `updateBuild` after `updateDeliver`; houses phase `updateHouses` before `updateBuilderAssignment` before logistics | `unit_walk.cpp:334`, `world.cpp:1175-1201` |
| Save `kWorldSaveVersion = 38`; table last row `{38, 0x270B'404D'00F4'F969}` (append `{39, ...}`; the test prints the new value on failure) | `world_save.hpp:20`, `tests/sim/world_save_test.cpp:277-278, 983` |
| Costs `m_houseEconomy[type].cost {wood, stone}`; `m_buildWares {wood, stone}` optional ids | `build_task.cpp:84-88` |

## 3. Checklist

1. `BuildPhase` append `Approach` (walk to a hit spot) and `Hit` (wind-up, swing, stay); `BuildTask` appends `hits` (0..5), spot tile and facing, cycle ticks (reuse `ticksLeft`, raise its check from `kDigTicks`=44 only if the cycle needs more; it does not). Hit-spot list is recomputed from the footprint on demand (deterministic), not saved. visit checks per phase (site set, housePlan empty, kind House).
2. `World::assignBuilder(unit, EntityId<House> site)`: free builder of the site owner's hand, site Wood/Stone, below `maxBuilders`, no plan field to write.
3. `builderLinksHold`: Dig/WalkOut tasks need Fenced and unique site; Approach/Hit tasks need Wood or Stone, same hand, and may share a site up to `maxBuilders`.
4. Hit loop (new `build_hit.cpp`): pick spot (salt `WorkSalt::HitSpot = 7`, one draw over the filtered list), walk, turn, 12-tick cycle, hit: S17 check, take ware at band start, `progress += 5`, `m_logisticsDirty` not needed. End task on dry, Done, destroyed, empty spot list.
5. Wood to Stone: `progress == woodCost*50` sets `Stone`; first hit in Stone sets all footprint tiles `House`, `m_passability.update`, evicts units on the footprint (S2, S22).
6. Done at `maxHealth`: `buildState = Done`, locks House (stoneCost 0), `wareIn[0..1]` assert zero, `updateInputDemand`, `unlockReleasedHouses`, clear diagonal objects (H 2.13), dirty, end all builders' tasks (S19). One function `completeSite(House&)` beside `insertBuiltHouse`.
7. Tiers (`build_assign.cpp`): site job list in pool slot order; eligibility S17; cost +500 per builder on the site (count by scanning units' tasks, or a count array built once per pass); cap `maxBuilders`; early return widened; orphan Fenced site (gap 3) as a job.
8. `damageHouse`: site destroyed when `damage >= progress` (Wood/Stone), Fenced as today; HP accessor `World::houseHealth(id)` = `max(progress - damage, 0)` while building, `maxHealth - damage` when Done.
9. `destroyHouse`: Wood branch removes the road at the entrance when the house created it (`!entranceHadRoad`; today only Fenced), Stone/Done rubble (gap 1).
10. Save v39 + fingerprint row; one place each: `unit.hpp` visit, `tests/sim/world_save_test.cpp`.

## 4. Proposed split (≤ ~150 production lines, ≤ 4 files each)

| Slice | Content | Files | Lines |
|---|---|---|---|
| G2-9a | Task model + hit spots + hit cycle without progress: phases `Approach`/`Hit`, spot filter and pick, 5 hits per spot, `assignBuilder(unit, site)`, links relaxed, save v39. Entered only by the direct call (tiers in 9d); the builder cycles until the site dies | `unit.hpp`, `build_hit.cpp` (new), `world.cpp` (assign), `plan.cpp` (links); +1 line `rng_domain.hpp`, decls `world.hpp` | ~140 |
| G2-9b | Progress: S17 dry-run end, band start takes the ware, `progress += 5`, Wood to Stone at `woodCost*50`, House-lock switch at the first Stone hit, S22 eviction, `houseHealth`, HP | `build_hit.cpp`, `world.cpp`, `world.hpp` | ~100 |
| G2-9c | Completion: `completeSite` (Done, locks, assert zero, `updateInputDemand`, unlock, diagonal object clearing, builders freed) | `build_hit.cpp` or new `build_done.cpp`, `world.cpp` | ~80 |
| G2-9d | Assignment tiers: site jobs, eligibility, +500, `maxBuilders`, orphan Fenced re-dig, early return; the whole chain runs by itself from here | `build_assign.cpp`, `world.cpp`, `build_dig.cpp` (resume index) | ~100 |
| G2-9e | Damage and destruction of a site: `damageHouse` by progress, Wood road removal, wares lost check, rubble if gap 1 chooses it | `world.cpp`, `terrain` (rubble objects) | ~50 (+40 rubble) |

Order a, b, c, d, e: a, b, c work through the direct assign; d turns on automation; e is independent after b. The roadmap's ~280 is low; the whole is ~470.

## 5. Tests

Helper: `tests/sim/site_supply_test.cpp:123-174` `Supply` (a 3x3 sawmill site cost 3 wood + 2 stone, quarry 2+1, store with stock 5, serf, builder; `runUntil`, `siteHouse()`, `task()`). `Supply` ends its constructor with `runUntil(task() == nullptr)` and a Wood site (:143-145); it still holds after 9a-9c (no tier yet) but breaks at 9d, when the builder takes the site (update the constructor then, it should wait for `buildState == Wood` instead). `makeWorld` (:59) has `maxBuilders = 1` default for all types.

| Slice | Critical tests (C++) |
|---|---|
| 9a | Same seed gives the same state hash with a builder cycling at spots; save/load in the middle of a hit cycle; hit-spot list of the 3x3 plan has duplicates at corners kept (count) and the pick never is the own cell; an empty list ends the task |
| 9b | 4 wood + 3 stone type: 70 hits, HP after 3 hits is 15, ware taken at the first hit of each band, dry site ends the task and a delivery lets it resume, tile lock switches to `House` at the first Stone hit (not at 200), a bystander is on the tile below the entrance afterwards |
| 9c | At Done: `wareIn[0..1] = open = inTransit = 0`, input demand opens, unlocks, a Workshop-like type gets a worker, save/load of a Done site; `housesMatchTerrain` accepts it |
| 9d | Two builders: one site, progress faster, cap respected (`maxBuilders`), +500 spreads builders over two sites, builder at an orphan Fenced site resumes the dig |
| 9e | Damage kills a site at `damage >= progress`, deliveries closed and wares lost, no stale `BuildTask`, Wood site entrance road removed |

## 6. Gaps and recommendations

| # | Gap | Recommendation |
|---|---|---|
| 1 | Rubble (objects 68-73) exists nowhere: a destroyed Done house leaves none today either (`world.cpp:982-1091`); which tiles and which object per tile unspecified (RT:4922-4959 in research 2.16) | Drop Stone/Done rubble from G2-9, add to the roadmap with the Done-house case as its own slice (needs the research lines); G2-9e keeps Wood/Fenced behaviour only |
| 2 | S17 says the dry builder "ends at the next check"; the check is at each hit start | End the task at the start of the next hit when the band is not started and the ware is absent (after the current 5-hit spot cycle does not apply) |
| 3 | A Fenced site with no builder (dig tile unreachable, `build_dig.cpp:55-60`) is no job in A8; spec silent | Treat an ownerless Fenced site as a job in the site tier; resume at the first footprint tile in dig order whose lock is not `Digged` (derive, no new field), and a builder going to a dig task starts in `Dig` phase. Flag to the user as an observable guess |
| 4 | Speed with N builders: shared counter makes it automatic; the ware take at band start by whoever hits first | Keep: the hit-time check on shared `progress`, so no race inside one tick (units update in slot order) |
| 5 | A type with `woodCost = 0`: `Wood` at walk-out with progress 0 equals the boundary at once (S15) | Set `Stone` directly at walk-out end when `woodCost == 0` (`build_task.cpp:83`), and `stoneCost = 0` goes Done at the Wood end |
| 6 | `matchTier` takes one job per builder (A6) but a site's cap is `maxBuilders`: one site job = many slots | Expand a site into `maxBuilders - assigned` job entries, all with the +500 cost per builder already on it |
| 7 | HP has no accessor; the UI will need it (house panel G2-17) | Add `houseHealth(id)` in 9b |
| 8 | `Supply` helper breaks in 9d (gap in section 5); `BuildTask.ticksLeft <= kDigTicks` check | Adjust in 9d |
| 9 | Hit animation frames (RF Open 6) and exact hit ticks (S13 Open 4) | Use `UnitAction::Work` for wind-up and swing, nominal 5+6+1; the measured scenario comes later |
| 10 | S2/S3 `Fenced`-lock units: at the Stone switch, units on Digged tiles can only be on the footprint if pushed in; S22 evict is then rare | Implement via `evictWorker`, one test |

## 7. Decisions (session 70)

All gaps are taken as recommended. Gap 3 was put to the owner, who accepted it: a Fenced site left without a builder
becomes a job, and the next builder resumes digging at the first tile not yet Digged, so the player's plan is kept.
Gap 1: rubble gets its own roadmap slice, covering destroyed Done houses as well.
