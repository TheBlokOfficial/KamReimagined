# MV2 map: lanes (congestion layer, stagger, tie-break)

Mapping of ADR-0040 point 2 (`docs/decisions/0040-group-movement-slot-claim-and-lanes.md:35-58`) plus Consequences
(`:76-86`). Nothing was built or run. Paths relative to `D:\Projekty\KamReimagined`. Spec rows:

- L1 content: per alive non-dying unit with a `WalkAction`, tiles of `route[routeIndex .. routeIndex+horizon)` walked
  from `unit.next`; a unit ignores its own marks when planning (`:36-38`)
- L2 layer rebuilt at the start of every tick; within the tick a route planned/changed by an earlier unit applies at
  once (pool-slot order); `uint16_t` per tile, unsaturated, cap applied on read; no save change (`:38-41`)
- L3 cost `perMark * min(marks, cap)` added to `unitPenalty`, never on the target tile; only `planRoute` (own walk,
  re-routes, `takeNewGoal`); `routeLength100` and distance queries ignore it via `RouteQuery::congestion` (default off)
  (`:42-45`)
- L4 data `lanes.horizon/perMark/cap` in `movement.json`, parser test in `movement_rules_test.cpp`; starts: horizon =
  whole route, cap 4, perMark ~10 (`:46-50`)
- L5 start stagger: only on a group order; `World::takeMemberOrder` only in a tick with `(tick + phase) % 4 == 0`; pure
  function of saved state (`:51-53`)
- L6 tie-break: `kNeighbourOrder` rotated 0..7 through a `RouteQuery` field; 0 = Remake order (`:54-55`)
- L7 RNG: `RngDomain::UnitRoute = 15`, salts `StartPhase = 0` (subject = unit slot, nonce 0), `TieBreak = 1` (subject =
  unit slot, nonce = tick); never `moveRandom` (`:56-58`)
- L8 tests: runner check "live layer equals rebuilt layer every tick"; scenario saving at order tick + 1 and mid-walk
  with the same hash as the uninterrupted run; `lanes.*` parser test; test churn in route shapes and first-step ticks;
  must not change: `interaction_test.cpp`, `push_test.cpp` ladder thresholds, determinism and save/load tests,
  economy scenarios (`:78-86`)

## 1. Path search

`src/sim/include/kr/sim/pathfinder.hpp:80-105` (L3, L6; add `congestion` and a rotation field to `RouteQuery`, and a
layer pointer to `PathView`; `pathfinder_test.cpp:88,503` build `PathView` by designated initialisers, so new members
need defaults):

```
80    struct RouteQuery {
81        TilePos from;
82        RouteGoal goal;
83        Passability passability = Passability::Walk;
...
86        bool avoidLocked = false;
...
89        bool offRoadCosts = false;
...
93        AreaId toRoadArea = kNoArea;
...
96        const TileMask* extraWalk = nullptr;
97    };
98
99    // Everything a route depends on. Costs are movement.json `pathCost`.
100    struct PathView {
101        const PassabilityCache& passability;
102        const UnitOccupancy& occupancy;
103        const Pool<Unit>& units;
104        const data::PathCostRules& costs;
105    };
```

`src/sim/src/pathfinder.cpp:19-22` (L6) and `:53-72` (L3: the congestion term goes next to the unit penalty):

```
19        // KaM Remake's loop order (y outer, x inner).
20        constexpr std::array<Direction, kDirectionCount> kNeighbourOrder{
21            Direction::NW, Direction::N,  Direction::NE, Direction::W,
22            Direction::E,  Direction::SW, Direction::S,  Direction::SE};
...
57        [[nodiscard]] std::int64_t unitPenalty(const PathView& view, TilePos tile, bool avoidLocked,
58                                               bool avoidWalking) noexcept {
59            const std::uint32_t occupant = view.occupancy.occupantAt(tile);
60            if (occupant == 0) {
61                return 0;
62            }
...
67            const auto* order = std::get_if<MemberOrderTask>(&unit->task);
68            const bool moving = std::holds_alternative<WalkAction>(unit->action) ||
69                                (order != nullptr && order->pending != PendingOrder::None);
70            const std::int64_t standing = moving && !avoidWalking ? 0 : view.costs.unit;
71            return standing + (avoidLocked && unit->isBusy() ? view.costs.locked : 0);
72        }
```

The expansion loop that must change, `pathfinder.cpp:209-247` (neighbour order at 213, entry cost at 226-235):

```
213            for (const Direction direction : kNeighbourOrder) {
214                const TilePos next = neighbour(tile, direction);
...
226                // Entering a tile costs its penalty; the target itself has none.
227                const std::int64_t entry =
228                    next == target
229                        ? 0
230                        : unitPenalty(view, next, query.avoidLocked, roadRoute) +
231                              (query.offRoadCosts && !map.passable(next.x, next.y, Passability::WalkRoad)
232                                   ? view.costs.offRoad
233                                   : 0);
234                const std::int64_t g = m_cost[node] + entry +
235                                       (isDiagonal(direction) ? view.costs.diagonal : view.costs.straight);
```

Notes: `unitPenalty` returns early at an unoccupied tile (line 60-62), so the congestion term must be added outside it
(in `entry` at 230). The heuristic `estimate()` (`:47-51`) stays admissible since marks only add cost. The `next ==
target` rule (L3 "never on the target tile") is already in the ternary. "A unit ignores its own marks": the search has
no unit id; either add `ownSlot`/`ownMarks` to `RouteQuery`, or take the own route off the layer before the call
(see A2). Pathfinder doc comment `pathfinder.hpp:118-126` states the penalties; update it.

## 2. Planning entry points (L3 flag on/off, L1 own-mark handling, layer refresh)

`src/sim/src/unit_walk.cpp:135-208` (planRoute, pathView, routeLength100; planRoute builds `RouteQuery` at 142-143
and calls `findRoute` at 166 (lead-in) and 176; `routeLength100` builds its own query at 195 and must leave
`congestion` false):

```
135    std::optional<std::vector<std::uint8_t>> World::planRoute(const Unit& unit, TilePos from, RouteGoal goal,
136                                                              bool avoidLocked, RouteMode mode) {
137        std::vector<std::uint8_t> codes;
138        if (walkGoalReached(from, goal)) {
139            return codes;
140        }
141        const PathView view = pathView();
142        RouteQuery query{
143            .from = from, .goal = goal, .passability = passabilityOf(unit.type), .avoidLocked = avoidLocked};
...
187    PathView World::pathView() const noexcept {
188        return PathView{.passability = m_passability,
189                        .occupancy = m_occupancy,
190                        .units = m_units,
191                        .costs = m_unitDefinitions.pathCost};
192    }
193
194    std::optional<std::int32_t> World::routeLength100(TilePos from, TilePos to, RouteMode mode) {
195        const RouteQuery query{.from = from,
196                               .goal = RouteGoal{.target = to},
197                               .passability =
198                                   mode == RouteMode::Free ? Passability::Walk : Passability::WalkRoad};
```

`planRoute` takes `const Unit&` (no `EntityId`), so the unit slot (needed for own-marks, RNG subject, L7) must be
derived or added as a parameter. All callers of `planRoute` (the only "own walk" planners, L3):

| site | role |
|---|---|
| `unit_walk.cpp:121` | `startWalkTo` (all `walkUnitTo`, economy, group walks) |
| `unit_walk.cpp:216` | `takeNewGoal` |
| `unit_interaction.cpp:481` | interaction row 6 re-route around a busy unit (`avoidLocked = true`) |
| `unit_interaction.cpp:582` | `checkForObstacle` re-route |
| `group_ranged.cpp:25` | ranged leader station probe (`planRoute(*leader, leader->next, ...)`, route only read for its end; see A9) |
| `build_assign.cpp:120` | comment only |

`routeLength100` callers (must not see congestion, L3): `delivery_target.cpp:55,182,270`, `logistics.cpp:34`, all via
`routeLength100`; no other `findRoute` caller exists (grep `findRoute`: `unit_walk.cpp:166,176,199`).

Places the layer must be refreshed within the tick (L2 "applies at once"), where a unit's route is assigned:

```
unit_walk.cpp:82       unit->action = std::move(walk);                 // walkUnit (test/API; routes handed in)
unit_walk.cpp:126-131  unit->action = WalkAction{.route = std::move(*route), ...   // startWalkTo
unit_walk.cpp:220-221  walk.route = std::move(*route);  walk.routeIndex = 0;       // takeNewGoal
unit_interaction.cpp:495-496  walk.route = std::move(*route); walk.routeIndex = 0; // re-route row 6
unit_interaction.cpp:587-591  walk = WalkAction{.route = std::move(*route), ...}; // obstacle re-route
unit_interaction.cpp:787,806  unit.action = walkAside(...) / WalkAction{.route = {one step}, ...}
unit_interaction.cpp:99,101,159,174  walk.route.insert / erase                     // side-step edits
unit_interaction.cpp:401      walk.routeIndex = walk.route.size();                 // walk ended
```

Plus the steps themselves: `WalkAction::stepTaken()` (called `unit_walk.cpp:513`) advances `routeIndex` at the step
start, so while stepping `route[routeIndex..]` starts at `unit.next` (this is why L1 says "walked from unit.next").
Roughly 100 other `unit.action = ...` assignments replace walks with Stay/Fight/etc (grep: `unit.action =` in 25 files).
Maintaining the layer exactly at all of them is not feasible; see A1/A2.

## 3. WalkAction

`src/sim/include/kr/sim/unit.hpp:135-180` (fields the layer reads: `route`, `routeIndex`; `Unit::next` at `:831`):

```
158        // Direction codes (Direction values) of the steps, 1 byte each, so a walking unit costs little in
159        // the save and the per-tick hash.
160        std::vector<std::uint8_t> route;
161        std::uint16_t routeIndex = 0; // the next step to take; route.size() once the last one is taken
...
164        TilePos target;
165        std::int32_t distance100 = kNoGoal;
...
830        TilePos tile;           // the node last processed
831        TilePos next;           // the reserved tile: what UnitOccupancy holds
```

Marks for unit U = start at `U.next`, then for `k = routeIndex ..` apply `neighbour(tile, route[k])`, the visited tiles
(excluding `U.next` itself, which U already holds: A3). Dying/dead units: `isDeadOrDying(unit)` (used in
`scenario_checks.hpp:55`), animals have no `WalkAction` route (SteerAction), so no extra case.

## 4. takeMemberOrder and the stagger (L5)

`src/sim/src/group_order.cpp:787-791` (the single call site, inside `updateGroups`, phase "before the units"):

```
787            for (const EntityId<Unit> member : group.members) {
788                if (Unit* unit = m_units.get(member); unit != nullptr && m_units.isAlive(member)) {
789                    takeMemberOrder(member, *unit, combat);
790                }
791            }
```

`group_order.cpp:628-639` (declaration `world.hpp:1144`): `takeMemberOrder` handles `Walk`, `Fight`, `AttackHouse`,
`Storm` pendings. The ADR's gate says "takes its pending order"; gating all kinds also delays fights and storms (A4).
The gate belongs at the call site (line 789) or at the top of `takeMemberOrder` for `PendingOrder::Walk` only.
`PendingOrder::Walk` is set in `orderMember` (`group_order.cpp:610-621`) and counted as "moving" for the pathfinder
penalty (`pathfinder.cpp:67-69`), i.e. a delayed order keeps the member's tile cheap for others: fine.

Group-order check cadence: `age % orderDoneEvery(7) == 0` (`group_order.cpp:778`); a delay of up to 3 ticks is below
that, and `checkOrderDone` must still see the pending order as "not done" (it reads the unit task; verify before
coding, A4).

## 5. Tick loop (L2)

`src/sim/src/world.cpp:972-994` (the rebuild goes at the start of the tick, before `updateGroups()` at 993; the tick
number is incremented at 973 before it, so the layer is stamped with the new `m_tick`):

```
972    void World::tick() {
973        ++m_tick;
974        m_events.clear();
...
993        updateGroups();
994        updateUnits();
```

`updateUnits` (`unit_walk.cpp:254-264`) iterates people then animals by slot, which is the "pool-slot order" of L2.
Caches rebuilt on load live in `World::rebuildCaches` (`world.cpp:156-174`, occupancy at 163-167): the layer is a
derived member next to `m_occupancy` (`world.hpp:1550-1553`, comment "Derived from the state above, never saved or
hashed."), reset there. Existing debug check pattern, `world.cpp:1046-1050` plus `world_check.cpp:182-187`:

```
182    bool World::occupancyMatchesUnits() const {
183        UnitOccupancy rebuilt(m_terrain.width(), m_terrain.height());
184        VertexOccupancy rebuiltVertices(m_terrain.width(), m_terrain.height());
185        return rebuilt.rebuild(m_units) && rebuilt == m_occupancy && rebuiltVertices.rebuild(m_units) &&
186               rebuiltVertices == m_vertexOccupancy;
187    }
```

Occupancy is maintained incrementally, so "live equals rebuilt" is meaningful for it. The lane layer as specified is
rebuilt wholesale each tick, so the same check is not (A1).

## 6. Data and parser (L4)

`src/data/include/kr/data/movement_rules.hpp:70-73,97-106` (add `LanesRules` and a `lanes` member):

```
70    struct WalkRules {
71        std::uint16_t attackHouseRetry = 0; // 1..10000 ticks between re-paths of a warrior attacking a house
72        std::uint16_t closestTileDepth = 0; // 1..4096 spiral tiles searched for the closest walkable tile
73    };
...
97    struct MovementRules {
98        SpeedRules speed;
...
104        GroupRules group;
105        AnimalRules animal;
106    };
```

`src/data/src/movement_rules.cpp:98-105` (reader pattern) and `:186-189` (the allowed top-level keys, which must gain
`"lanes"`, plus the `readLanes` call next to `readWalk` at ~193):

```
98        bool readWalk(const JsonValue& root, WalkRules& rules, JsonError& error) {
99            JsonValue s;
100           return readSection(root, "walk", {"attackHouseRetry", "closestTileDepth"}, s, error) &&
101                  readIntegerMember(s, "attackHouseRetry", rules.attackHouseRetry, error, std::uint16_t{1},
102                                    kMaxTicks) &&
103                  readIntegerMember(s, "closestTileDepth", rules.closestTileDepth, error, std::uint16_t{1},
104                                    std::uint16_t{4096});
105       }
...
186        if (!expectObject(root, "the file", error) ||
187            !checkKeys(root,
188                       {"speed", "pathCost", "interaction", "outOfTheWay", "jam", "walk", "group", "animal"},
189                       error) ||
```

`assets_src/units/movement.json:15`: `"walk": {"attackHouseRetry": 40, "closestTileDepth": 256},` (add a `"lanes"` line;
a key missing from the file is an error, so every consumer file must carry it). Consumers of the rules: units reach
the sim through `sim::UnitDefinitions` (`src/sim/include/kr/sim/unit.hpp:44-60`, one field per section, zero default =
"no data"), filled in `src/content/src/world_assembly.cpp:206-212` (`units.walk = rules.walk;` etc.) and defaulted in
`src/sim/src/unit.cpp:12-18` (designated list `.animal = {}, .walk = {}, .group = {}, ... .jam = {}`). All unit tests
build `UnitDefinitions` without lanes: zero defaults must mean "layer off" (perMark 0) so existing tests keep route
shapes; scenarios use the shipped data and so get lanes.

`tests/data/movement_rules_test.cpp:48-76` (shipped-values test; add `lanes` checks) and `:78-104` (error cases via
`errorOf(from, to)`; add range cases for the new keys, e.g. cap 0 or horizon over the route bound):

```
69        CHECK(rules.walk.closestTileDepth == 256);
...
85        CHECK(errorOf(R"("offRoad": 25)", R"("offRoad": 25, "extra": 1)") == "unknown key 'extra'");
```

## 7. RNG (L7)

`src/sim/include/kr/sim/rng_domain.hpp:10-39` (append `UnitRoute = 15` after `Ai = 14`; salts go in a new
`UnitRouteSalt` enum like `WorkSalt` at `:42-53`):

```
36        // enemy-ai.md "Randomness": an AI controller's draws through PlayerView::aiRandom; subject = barracks
37        // house slot (type pick) or the hand (town building), salt = the pick, nonce = tick.
38        Ai = 14,
39    };
```

Keyed stream pattern (`src/sim/src/unit_interaction.cpp:188-194`; `moveRandom` is what L7 forbids):

```
188    core::RandomStream World::moveRandom(EntityId<Unit> id) const noexcept {
189        return core::RandomStream(core::RngKey{.seed = m_seed,
190                                               .domain = static_cast<std::uint16_t>(RngDomain::UnitMove),
191                                               .salt = 0,
192                                               .subject = id.slot,
193                                               .nonce = m_tick});
194        }
```

`RandomStream::below(max)` (`src/core/include/kr/core/random.hpp:69`) consumes exactly one u32 and is the draw for both
the phase (`below(4)`) and the rotation (`below(8)`). `kr::core::RngKey` is `{seed, domain, salt, subject, nonce}`
(`random.hpp:46-52`). The phase draw has nonce 0 and is stateless, so it can be computed at every gate check (no
stored phase), as the ADR intends.

## 8. Scenario runner and save/load (L8)

`tests/content/scenario_checks.hpp:36-64` (UnitWatch, `observe()` called at tick 0 and after every tick; where the
layer check would hook in next to `checkOccupancy`, `:174-189`):

```
174        void checkOccupancy(const sim::World& world, std::uint32_t tick) {
175            if (m_occupancyReported) {
176                return;
177            }
...
182            const bool valid = tiles.rebuild(world.units()) && vertices.rebuild(world.units());
183            if (!valid || tiles != world.occupancy() || vertices != world.vertexOccupancy()) {
```

`tests/content/scenario_files_test.cpp:100-250` (`checkFile`): the replay hash check (`:169-191`), the mid-run
save/load at `saveTick = lastOrderTick > 0 ? lastOrderTick / 2 : end / 2` (`:122`, compare `:193-218`), and the mid-tick
save/load at the first order tick (`:220-250`):

```
122        const std::uint32_t saveTick = lastOrderTick > 0 ? lastOrderTick / 2 : end / 2;
...
222        if (!scenario.orders.empty() && scenario.orders.front().tick < end) {
223            const std::uint32_t queueTick = scenario.orders.front().tick;
```

So every scenario already saves mid-run and mid-tick; neither is "order tick + 1" or "mid-walk" in general. The runner
vocabulary has no `saveAt` key (`grep saveAt` in `tests/content`: none). A save at order tick + 1 needs either a new
scenario check key (vocabulary first, per CLAUDE.md "missing scenario vocabulary is added first") or a C++ test with
`saveToMemory`/`loadFromMemory` + `ScenarioRun` (`tests/data/scenarios/README.md:565`). The baseline scenarios to tune
against exist: `tests/data/scenarios/squad_corner.json`, `squad_detour`, `squad_gap1`, `squad_gap2`, `squad_crowd`,
`squad_reform90`; `knownBug` is set in `march_column_pass.json` and `march_mountain_detour.json` (remove when they
pass, ADR `:80`). Metrics dump command: `tools/README.md` (hidden dump, M1b).

## 9. Size

| piece | read beyond excerpts | write |
|---|---|---|
| Layer type (`congestion_layer.hpp/.cpp`, rebuild, per-unit mark list, `==`, add to `src/sim/CMakeLists.txt`) | ~60 (`occupancy.hpp/.cpp` as pattern) | ~110 |
| Data (`LanesRules`, parser, json, `UnitDefinitions`, `unit.cpp`, `world_assembly`) | ~30 | ~55 |
| Cost in `findRoute`, `RouteQuery::congestion`, own-mark ignore, `planRoute` flag, `routeLength100` off | ~80 (`pathfinder_test.cpp` 80-115, `unit_walk.cpp` 1-60) | ~45 |
| World wiring: tick rebuild, load reset, refresh at the 6 assignment sites, audit accessor | ~120 (`unit_interaction.cpp` 85-175, 395-405, 780-810; `group_ranged.cpp` 15-40; `world.hpp` ~1550) | ~60 |
| Runner check (`scenario_checks.hpp`) | ~20 | ~30 |
| Tests (parser rows, pathfinder cost cases, layer rebuild/save test, fixes of shifted tests) | ~150 (`pathfinder_test.cpp` 145-190, `group_order_test.cpp` helpers) | ~110 + unknown fixes |
| Docs (`docs/architecture/movement/*` pathfinding and group docs, `tools/README.md` if the dump changes) | ~60 | ~40 |
| Stagger + `UnitRoute` domain + salts + gate | ~40 | ~35 |
| Tie-break rotation field + draw in `planRoute` | ~20 | ~25 |
| Stagger/tie-break tests, save-at-order+1 test or scenario | ~80 | ~110 |

Full MV2: read ~650, write ~620 plus an unknown number of expectation fixes in route-shape tests (budget ~22k tokens
for lines): it does not fit one agent. Split MV2a / MV2b below.

## 10. Proposed split (each leaves `main` green)

- **MV2a: layer + cost + flag + data.** Layer type, rebuild at tick start (and after load), `lanes.*` keys, parser
  test, `RouteQuery::congestion` + `PathView` layer, cost in `findRoute`, `planRoute` enables it, runner check,
  doc. Read ~400, write ~330. Route shapes change only where marks exist; fix the shifted tests here. The stagger and
  rotation do not exist yet, so `takeMemberOrder` timing and neighbour order are untouched.
- **MV2b: stagger + tie-break + RNG.** `RngDomain::UnitRoute` + salts, gate at `group_order.cpp:789`, rotation field
  and draw, tests, the save-at-order+1 / mid-walk scenario or C++ test, `knownBug` removal when the scenarios pass,
  tuning with the squad scenarios. Read ~250, write ~210. First-step ticks of order receivers change here.

Order a before b: the tie-break rotation is useful only once marks create ties, and the stagger only matters once
lanes exist; MV2b needs `planRoute`'s unit slot (decided in MV2a, see A2).

## 11. Ambiguities and conflicts

- **A1, "live layer equals rebuilt layer every tick" is not well defined.** ADR `:38-41` says the layer is rebuilt at
  the start of every tick; `:83-84` asks a runner check that live equals rebuilt every tick. Within a tick, units
  step (`routeIndex` advances at the step start, `unit_walk.cpp:513`), die or change actions (about 100 sites), so
  after the tick the live layer (rebuild + plan patches) differs from a rebuild of the end state; right after the
  rebuild they are equal trivially. A meaningful check exists only if the layer is maintained incrementally (as
  `UnitOccupancy`, check `scenario_checks.hpp:174`). Recommendation: keep the layer wholesale-rebuilt (cheap: marks are
  O(sum of route lengths), but with horizon = whole route and 200 members x ~100 tiles that is 20k writes per tick) and
  define the check as: at the start of tick T+1, after the rebuild, the layer equals a second rebuild of the loaded
  world, i.e. do the equality in the save/load test rather than per tick. The per-tick runner hook then reduces to the
  existing save/load hash equality (L8 scenario). Needs the owner's wording.
- **A2, `planRoute` has no unit id.** `planRoute(const Unit&, ...)` (`unit_walk.cpp:135`, `world.hpp:1342`): "own
  marks ignored" (L1), L7's subject (unit slot) and the layer refresh all need `EntityId<Unit>`. Callers have it
  (`updateWalk(id, unit, ...)`, `startWalkTo(id, ...)`, `takeNewGoal` takes `const Unit&` only: needs the id added,
  `unit_walk.cpp:212`, called `unit_interaction.cpp:471`). Own marks are not constant either: the layer holds the unit's
  marks as of its last patch, which may predate this tick's step. Recommendation: the layer stores, per unit slot, the
  tile list it marked (`std::vector<std::vector<uint32_t>>`, derived, unsaved); planning subtracts exactly those, and
  assignment sites call `refresh(slot)`.
- **A3, the first marked tile.** L1: "tiles of route[routeIndex..] walked from unit.next": whether `unit.next` itself
  is marked is not said. The unit already holds it in `UnitOccupancy`, so marking it is double counting for everyone
  planning through it (they pay `unitPenalty` if the unit stands). Recommendation: mark only the tiles after `next`.
- **A4, the stagger gates all pending kinds.** `takeMemberOrder` (`group_order.cpp:628`) also takes `Fight`,
  `AttackHouse`, `Storm` pendings; the ADR names "its pending order". A 0-3 tick delay on a fight or a storm (storm
  delay is itself tuned, `group_order_test.cpp:1265-1297`) breaks pinned tests. Recommendation: gate only
  `PendingOrder::Walk`, and the rule not at all when `lanes` is off.
- **A5, test worlds and the stagger/tie-break need a switch.** Unit tests build `UnitDefinitions` with zero rules, no
  json; the ADR makes the gate a constant 4 and the rotation unconditional. With them always on, every
  `group_order_test.cpp` timing changes, not only the "expected" shapes. Recommendation: both active only when
  `lanes.perMark != 0` (a zero `lanes` section is "off"), or add `lanes.stagger` (0 = off); the owner decides whether
  this extra key is accepted.
- **A6, tie-break scope vs "economy scenarios must not change".** ADR `:80-81` forbids changes to economy scenarios,
  but the neighbour rotation by a per-unit-per-tick draw (`:54-58`) and the lane cost both apply to every `planRoute`
  (`:42-45`: "a unit's own walk"), including serfs and workers. Serfs on one road see marks of other serfs; the
  rotation changes route shapes on open ground. Recommendation: rotation only for units of a group (soldiers) and
  lane cost for all, then run the economy scenario subset first; if timing shifts, restrict the lane cost to group
  members too. Whichever, the deviation text needs the scope.
- **A7, between-tick API calls.** `walkUnitTo` and `planRoute` are public/test entry points called between ticks
  (`pathfinder_test.cpp:324-440`). The layer is current as of the last tick's rebuild plus patches; after a load it is
  whatever `rebuildCaches` built. To keep live and loaded runs equal, `rebuildCaches` must rebuild the layer, and a
  tick must rebuild first (the ADR's rule); both are cheap. Alternatively stamp the layer with `m_tick` and rebuild on
  first use.
- **A8, `Unit::next` for a unit not stepping.** Standing walkers have `next == tile`; `route[routeIndex]` then starts
  one step from `tile`, consistent with L1.
- **A9, `group_ranged.cpp:24-33` is a probe.** It plans the leader's route only to read where it ends (the station)
  and never starts a walk. Planning is the only thing the ADR says the flag changes, so a congested probe could move
  the station by marks of units that are gone next tick. Recommendation: the probe passes `congestion = false` (needs
  a parameter on `planRoute`, which A2 already extends); the owner may prefer the congested route since the leader
  will walk it.
