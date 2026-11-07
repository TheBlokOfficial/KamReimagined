Pinned to `main` 3ef56b2.

# G2-6 code map: builder assignment, `BuildTask` skeleton

Slice (roadmap.md:36): cost, two strategies, order #34, cadence #35, `BuildTask` skeleton, sim, ~250 lines. Not in scope: digging (G2-7), building (G2-9), roads/fields (G2-11/12), ware demand (later).

## 1. Spec rows (verified)

| Id | Row | Source |
|---|---|---|
| A1 | builder = unit key `builder` (id 9), citizen, no home; idle = no task and standing; no wandering, no thought | economy-g2-construction.md:59 |
| A2/#34 | order: repairs, house plans, house sites, then road/corn/wine plans; idle builders only; a busy builder is never pulled off | :60 |
| A3/#35 | every hand, every tick, right before logistics (after commands, sweep, passability update); skipped if no idle builder or no job. #35 (deviations.md:40) accepted, session 64; original: only `tick mod hands = hand` | :61 |
| A4 | cost `100*max(dx,dy) + 41*min(dx,dy)` + 500 per builder already on the site/repair; no path length; unreachable excluded by `WalkConnect` area | :62 |
| A5 | target tile: house plan = entrance tile; field plan = its tile; site/repair = house position (reach: tile below entrance) | :63 |
| A6 | per kind: J jobs, W idle builders. J > W: builders in unit slot order take their cheapest job. Else jobs in slot order take the nearest builder. Ties: lower slot | :64, ADR-0018 pkt 7 |
| A7 | caps: plan 1 builder; site/repair `maxBuilders` | :65 |
| A8 | eligibility: plan while Open (no builder); site only if S17; repair if Done, damaged, repair flag | :66 |
| A9 | assignment uses no RNG | :67 |
| ADR pkt 3 | load check: `plan.builder == u` iff u's `BuildTask` targets the plan | 0018:28-30 |
| ADR pkt 8 | `BuildTask` = one appended `UnitTask` alternative, kind (house dig, house build, repair, road, corn, wine) + explicit phase machine with ticks-left, hooked in `updateUnit` after `updateDeliver` | 0018:52-54 |
| X6 | builder tasks run in the units phase, assignment before logistics | design:156 |
| S4 | builder cancelled before arrival leaves the plan Open; death while walking reopens it | design:78 |

Nothing open for G2-6 in research; none consulted. Repairs and sites do not exist yet (G2-8/9/10), so only plan jobs are real in G2-6; repair and site kinds must be reserved in the order and kind enum, not implemented.

## 2. Plans today (landed 1711a99)

- `HousePlan` `src/sim/include/kr/sim/plan.hpp:16-33`, `FieldPlan` :36-54: both have `EntityId<Unit> builder{}` (:21, :40), saved by `EntityId<Unit>::visit` (:31, :52).
- Pools `m_housePlans`, `m_fieldPlans` (`Pool<...>`, `forEach`/`forEachAlive`/`idAt`/`kill`); removal `World::removeHousePlan` plan.cpp:147-167, `removeFieldPlan` :169-187. Both only kill the plan and emit `PlanRemoved`; neither knows a builder. G2-6 must release the builder here (S4/P14: "frees its builder").
- Load check `World::plansMatchWorld` plan.cpp:88-106; the two `plan.builder.empty()` conjuncts are at :92 and :102, comment :90 names G2-6. Called from `visitFields` world.cpp:1346 after `Pool<...>::visit` of the plans (world.cpp:1339-1343, "after the units, so a builder id could name one").
- Plan command path: `apply` plan.cpp:189-203, queued commands applied in `tick()` world.cpp:1090-1101.

## 3. Unit task model

- `Unit::task` is `UnitTask = std::variant<NoTask, VanishTask, MemberOrderTask, DieTask, GoHomeTask, WorkTask, DeliverTask>` unit.hpp:527-528; `Unit::task` field :619; saved in `Unit::visit` via `detail::visitVariant` :680 (alternative index u8 then `Alt::visit`; `ar.check(index < kSize)` :578). New alternative = append at the end (indices are saved).
- Task struct pattern to copy: `DeliverTask` unit.hpp:509-526 (enum phase "values only ever appended", `operator==` defaulted, static templated `visit` with `ar.check`s). Id-holding task checks: `ar.check(!self.delivery.empty())` :519.
- Cross-check of a task's link on load: `Delivery` vs `DeliverTask` world.cpp:314-320 (`deliveriesMatchHouses`) and :362. Unit-field load checks block: world.cpp:1292-1318 (inside the `forEach` after `Pool<Unit>`; GoHome/Work/Order checks as `ar.check`).
- Dispatch: `updateUnit` unit_walk.cpp:260-346: action first, then `updateHouseAttack`, `updateGoHome`, `updateWork`, `updateDeliver` (:322-325). Hook `updateBuild(id, unit)` after :325. `updateUnits` :246-256 iterates people in slot order, `m_updating = id`.
- Death: `dropDelivery` unit_death.cpp:113-118 called by `removeUnit` :120-126 (also by the death path); a `BuildTask` release (plan.builder cleared, S4) goes next to it. Verify the DieTask path also calls `dropDelivery` (grep before use; I saw only the call in `removeUnit`).
- `updateGoHome` citizen_home.cpp:29-34 skips units whose type is no house's `worker`, so a builder gets no GoHomeTask; no change needed.
- Idle test: `isIdle(unit)` is a file-local copy in deliver.cpp:20-23, citizen_home.cpp:20, house_work.cpp:94, group_order.cpp:64: `StayAction` with `ticksLeft == 0` and not stepping. G2-6 would add a fifth copy; recommend exposing one.

## 4. Builder type and data (G2-1)

- `units.json:12` `{"id": 9, "key": "builder", "kind": "citizen", ... "passability": "walk"}`; `houses.json` `maxBuilders` per type, parsed into `data::HouseType::maxBuilders` house_types.hpp:91 (`uint8`, required 1..255; doc :41). In sim: `m_houseTypes.types[type].maxBuilders`.
- No `m_builderType` in `World` yet. Precedent `m_serfType` (`std::optional<UnitType>`, world.hpp:830) set in the constructor by key `"serf"` world.cpp:263-267. Add `m_builderType` the same way (key `"builder"`); derived, not saved. World loaded via `visit` constructs a fresh `World` (world.cpp:1374) so the constructor covers load.

## 5. Precedent: serf delivery assignment

- `World::updateLogistics` logistics.cpp:25-217, run in `tick()` world.cpp:1114-1117 only when `logisticsDue()` (`m_logisticsDirty || m_logisticsEveryTick`, world.hpp:551); builders need an unconditional per-hand pass (#35) placed before it, i.e. between world.cpp:1112 and :1114 (after `m_passability.update` :1106, so it sees this tick's terrain).
- Per-owner loop over `kMaxPlayers` with free carriers collected in unit slot order (logistics.cpp:53-61); free test `isFreeCarrier` world.cpp:673-677 (type, `NoTask`, not dying, not nature, no group); idle in addition by `isIdle` in `updateDeliver`.
- Same two strategies: more work than carriers -> each carrier in slot order bids (logistics.cpp:145-176); else rounds of best pair then nearest carrier (:178-215). Tie-break by tuple `(importance, cost, key0, key1, key2)` with slots in `better` logistics_cost.hpp:72-75; `chooseBest` :79-99 (exact cost for the 5 best; G2-6 needs none, cost is final).
- Commit step `assignCarrier` world.cpp:660-671: sets `carrier.task`, clears thought, ends the Stay (`stay->ticksLeft = 0`). Builder analogue: set `plan.builder`, set `unit.task = BuildTask{...}`, end the Stay.
- Reachability: `m_passability.walkConnectAt(x, y, Passability::Walk)` / `kNoArea` (logistics.cpp:35-39); same call serves A4.
- Determinism of ties: slot order throughout; no RNG; no hashed containers.

## 6. Tick order, save, hash

- `World::tick` world.cpp:1072-1131: regenerate, trees, `updateGroups`, `updateUnits`, `updateHouses`, `updateProjectiles`, commands, `sweepUnits`, passability update, [new: builder assignment], logistics, debug asserts :1122-1126 (add a builder-link assert here, cf. `workerLinksHold` world.cpp:293-304), snapshot.
- Hash = `visit` over `HashArchive` (world.cpp:1398-1401), so new `BuildTask` fields hashed automatically. Debug asserts run every `kOccupancyCheckInterval`.
- Save: `kWorldSaveVersion = 36` world_save.hpp:20; bump to 37, no migration. Fingerprint table world_save_test.cpp:232-276 (append `SaveVersion{37, 0x...}`, never edit; the last row is :275, the check :934-946 prints the new fingerprint). `schemaWorld()` world_save_test.cpp:137-167 has plans at :164-165 but no builder unit and no `BuildTask`; fingerprint adds unit variants itself (:136) so a new alternative changes it; adding a builder + plan link to `schemaWorld` is optional (the fingerprint reads the layout, not values).

## 7. `BuildTask` at the skeleton stage

Hold now: `PlanKind kind` (House plan / Road / Corn / Wine; later House site, Repair; reuse or extend `PlanKind` plan_kind.hpp, check its values before appending), `EntityId<HousePlan>` / `EntityId<FieldPlan>` target (two ids, exactly one set; or a `uint32 slot` plus kind), `phase` enum (G2-6: `Walk` to the target only), `ticksLeft`. A site/repair target will be `EntityId<House>` (G2-8/9): reserve by appending later, since the layout is saved and versioned per slice. Load checks: kind in range; the target id names a live plan of that kind whose `builder` is this unit (the iff), builder is a living unit of the plan's hand and `builder` type. Walking: reuse the `WalkAction` start used by the other tasks (see deliver.cpp `ToSource` for how a walk is issued); arrival and the plan closing are G2-7.

## 8. Checklist

1. `BuildTask` + `BuildKind`/`BuildPhase` in unit.hpp (append to `UnitTask`, `visit` with checks). 2. `m_builderType` in world.hpp/.cpp (ctor). 3. `isFreeBuilder`/`assignBuilder` next to `assignCarrier` (world.cpp:660), writes `plan.builder` and the task together. 4. New `build_assign.cpp`: `updateBuilderAssignment()` per hand, order #34 (plans only live; repair/site tiers present but empty), cost A4, strategies A6, caps A7, reach A4. 5. Call it in `tick()` before `logisticsDue()`. 6. `updateBuild` stub after `updateDeliver` (walk to target, then keep the task; completion in G2-7). 7. Release on plan removal (plan.cpp:147-187: `removeHousePlan`/`removeFieldPlan` end the builder's task to `NoTask` before `kill`), on builder death/removal (next to `dropDelivery`), and cancel before arrival (S4). 8. Replace `builder.empty()` at plan.cpp:92 and :102 with the iff check (scan the units once: for each `BuildTask` the target plan names this unit and no other unit; for each plan with a builder that unit holds the matching task) and update the comments plan.cpp:90, plan.hpp:21, world.hpp:497. 9. Bump `kWorldSaveVersion` 37 + fingerprint row. 10. Tests.

## 9. Tests

Pattern: tests/sim/plan_test.cpp:39-105 (anonymous-namespace `makeWorld`, `issue(world, hand, command)` enqueues + ticks and returns events, `hashOfState` compare). `makeWorld` there has `{}` unit definitions, so G2-6 tests need a builder type: copy `unitDefinitions()` from world_save_test.cpp (used at :149; check its units include `builder`). Cases (critical only, per CLAUDE.md): save/load round trip of a world with an assigned builder (`world_save_test.cpp` pattern), load rejects a plan whose `builder` has no matching task and the reverse, hash determinism (same seed and commands -> same hash), assignment order (house plan before road plan), two strategies and slot ties, plan removal frees the builder.

Scenario vocabulary: tests/data/scenarios/README.md (Polish) has only `walk/halt/formation/attackUnit/attackHouse/storm` orders (lines 144-155) and no plan commands, no builder units, no house-lock fields (not verified in the units section; I read only the orders table). Plan commands are G2-14 (roadmap.md:44). Recommendation: do not pull vocabulary into G2-6; test with a small C++ file in the plan_test.cpp style (a deviation from the scenario-first rule, justified because the vocabulary does not exist) and say so in the slice report. Pull forward only if G2-14 is within the same session.

## 10. Gaps and recommendations

| Gap | Recommendation |
|---|---|
| Deviation #34 row text not read (only #35, deviations.md:40); the order is taken from A2/ADR | Treat A2 as the spec; the implementer should open deviations.md:39 if in doubt |
| No sites or repairs in code yet | Skeleton: keep tiers in the order, implement plan jobs only; do not invent `House` build fields |
| Task end/cancel semantics of S4 (plan reopened) need the walk, not yet written | G2-6 ends the task and clears `plan.builder` when the plan vanishes or the builder dies; arrival and plan closing stay for G2-7 |
| `isIdle` copied in four files | Expose one `isIdleUnit` in a shared header (small refactor), else a fifth copy |
| A5 target = entrance tile: house plan has no stored door | Compute from `m_houseTypes.types[type].entranceOffsetX()` as `doorOf` logistics.cpp:26-28 does (door x = x + offset, y = y + 1; the plan's entrance tile vs the tile below it is ambiguous, confirm in A5/P-rows) |
| Per-tick pass cost: all hands, all plans | O(builders x jobs), skip when no idle builder or no job (A3); count idle builders first |
| Builder spawn source (school/store, mission) not in sim | Tests insert builders via `insertUnit`; spawning is outside G2-6 |
