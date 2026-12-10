# MV2b map: rank-ordered start, tie-break, UnitRoute RNG

Mapping of ADR-0040 point 2 as it stands after the lanes were withdrawn
(`docs/decisions/0040-group-movement-slot-claim-and-lanes.md:40-56`), point 3 (`:57-60`) and Consequences (`:83-92`),
against `main` at `bee52e10`. Nothing was built or run. No congestion layer exists on `main` (no `congestion`,
`lanes` or `RngDomain::UnitRoute` anywhere in `src/`). Paths are relative to `D:\Projekty\KamReimagined`.

## Spec rows

- **S1 start stagger, scope.** Only when a unit takes a group order, never on every walk start, so the economy keeps
  Remake timing (ADR `:46-47`).
- **S2 delay.** A member taking a group order starts after `rank × 1` tick, front row first, counted from one common
  start; rank = the member's projection rank by position (MV1 projection `p_i·v`), not its list index; no modulo gate
  (ADR `:47-49`; status row MV2b: "wg rzędu od czoła, nie losowa").
- **S3 save.** If the delay must be stored per member, the save format changes; `MemberOrderTask::stormDelay` may be
  generalised (ADR `:50-51`). Answered below: a field is needed, the existing one suffices, no version bump.
- **S4 tie-break.** Rotate `kNeighbourOrder` by 0..7 through a `RouteQuery` field, for every unit with a route; default
  0 keeps Remake's order, so pathfinder tests are unchanged (ADR `:52-53`).
- **S5 RNG.** New keyed domain `RngDomain::UnitRoute = 15` (append-only), salt `TieBreak = 1`, subject = unit slot,
  nonce = tick; never `moveRandom` (ADR `:54-56`).
- **S6 measure.** After stagger and tie-break, M1b squad scenarios: `squad_corner`, `squad_detour` clear ≤ 1.3x the
  unobstructed walk, no stall over 30 ticks; `knownBug` cleared on the anchor scenarios; peak members starting a step
  in one tick ≤ ⌈n/4⌉ (ADR `:57-60`, "to be confirmed by the owner"). Status row: re-dump metrics and tighten the pins.
- **S7 tests.** A scenario saving at order tick + 1 and mid-walk with the same hash as the uninterrupted run; must not
  change: ladder thresholds in `interaction_test.cpp`, `push_test.cpp`, every determinism and save/load test; expected
  churn: route shapes and first-step ticks of tests that plan routes (ADR `:85-91`).
- **S8 out of scope.** Storm (ADR point 5) is ST1; V2 windows (point 4) only if a target fails.

## Excerpts against main

### E1. The saved delay field that exists today (`src/sim/include/kr/sim/unit.hpp`)

`:317-319`
```
    // An order the member has not taken yet: a walk to orderTile, a fight with attackingUnit, an attack on
    // targetHouse or a storm run after stormDelay. Saved, so values are only ever appended.
    enum class PendingOrder : std::uint8_t { None, Walk, Fight, AttackHouse, Storm };
```
`:350-351` and `:388` (inside `visit`, so saved and hashed)
```
        // ADR-0011 pkt 14 (combat.md E15): the ticks a pending Storm waits for the member's row.
        std::uint8_t stormDelay = 0;
...
            ar.value(self.stormDelay);
```
`src/core/include/kr/core/archive.hpp:199-201` (the save fingerprint has widths, not names, so a rename is free)
```
    // Fingerprints the stream layout a visit() produces, never its values: the kind and width of every
    // value, the name of every marker and the place of every byte array and count. A save format version
    // must change exactly when the layout does; a simulation behaviour change alters values only, so it
```
`src/sim/include/kr/sim/world_save.hpp:18-20`
```
    // Bumped whenever the layout World::visit writes changes (worldSchemaFingerprint() differs); the version
    // test in tests/sim/world_save_test.cpp keeps the history.
    inline constexpr std::uint32_t kWorldSaveVersion = 91;
```
Other `stormDelay` sites: `group_order.cpp:389,428,631,687,954`; tests `group_order_test.cpp`, `storm_state_test.cpp`,
`world_save_test.cpp` (1 each); docs `architecture/combat/groups/storm-and-abandon.md`, `design/combat.md` (2 each).

### E2. Where every group walk order is issued (`src/sim/src/group_order.cpp`)

`:574-583` (issueGroupWalk; the only place all members are ordered together)
```
        if (positioned) {
            return;
        }
        group.order = GroupOrder::WalkTo;
        group.pushbackCount = 0;
        assignGroupSlots(group, afterDeath);
        for (std::size_t i = 0; i < group.members.size(); ++i) {
            orderMember(group, i, forced);
        }
    }
```
`:592-604` (positions read before the reorder; dead slots give `TilePos{}`)
```
        for (std::size_t i = 0; i < group.members.size(); ++i) {
            const Unit* unit = m_units.get(group.members[i]);
            positions.push_back(unit == nullptr ? TilePos{} : unit->logicalTile());
            slots.push_back(slotOf(group, i));
        }
        const std::vector<std::int32_t> assigned =
            assignMembersToSlots(positions, slots, group.orderTile, group.direction, afterDeath);
        std::vector<EntityId<Unit>> reordered;
        reordered.reserve(group.members.size());
        for (const std::int32_t member : assigned) {
            reordered.push_back(group.members[static_cast<std::size_t>(member)]);
        }
        group.members = std::move(reordered);
```
`:610-633` (orderMember; also called alone by `checkOrderDone` `:995` and `barracks.cpp:250`, where no delay applies)
```
    void World::orderMember(const Group& group, std::size_t index, bool forced) {
        Unit* unit = m_units.get(group.members[index]);
        if (unit == nullptr) {
            return;
        }
...
        unit->task = MemberOrderTask{.pending = PendingOrder::Walk,
                                     .orderTile = slot,
...
                                     .stormDelay = 0,
                                     .faceAny = !group.orderFacing};
    }
```
Callers of `issueGroupWalk`: `group_order.cpp:141` (walk), `:228` (halt), `:250` (formation), `:300` (attack walk),
`:813,816` (`orderRepeat`, reached from `barracks.cpp:246`, `group_combat.cpp:119,170`, `group_link.cpp:47`,
`group_split.cpp:83,148`, `unit_death.cpp:198` with `afterDeath`).

### E3. Taking the order, where the countdown goes (`src/sim/src/group_order.cpp`)

`:639-643`
```
    void World::takeMemberOrder(EntityId<Unit> id, Unit& unit, core::RandomStream& combat) {
        auto* order = std::get_if<MemberOrderTask>(&unit.task);
        if (order == nullptr || order->pending == PendingOrder::None) {
            return;
        }
```
`:692-700` (the Walk branch: a standing member starts, a walking one is redirected)
```
        auto* walk = std::get_if<WalkAction>(&unit.action);
        const bool walking = walk != nullptr && (walk->flags & WalkAction::kDoExchange) == 0;
        const bool onNode = walking && !unit.isStepping() && walk->status != InteractionStatus::Pushed;
        const bool fight = order->pending == PendingOrder::Fight;
        if (walk != nullptr ? !walking || (fight && !onNode)
                            : !canInterruptAction(*this, unit, order->forced)) {
            return;
        }
        order->pending = PendingOrder::None;
```
`:798-802` (called every tick for every live member of every live group, in `updateGroups`)
```
            for (const EntityId<Unit> member : group.members) {
                if (Unit* unit = m_units.get(member); unit != nullptr && m_units.isAlive(member)) {
                    takeMemberOrder(member, *unit, combat);
                }
            }
```
`:67-82` (a pending member is neither idle nor done, so the order check neither re-sends nor finishes it while it
waits)
```
        [[nodiscard]] bool isIdleMember(const Unit& unit) noexcept {
            const auto* stay = std::get_if<StayAction>(&unit.action);
            const auto* order = std::get_if<MemberOrderTask>(&unit.task);
            return stay != nullptr && !stay->locked &&
                   (std::holds_alternative<NoTask>(unit.task) ||
                    (order != nullptr && order->pending == PendingOrder::None));
        }
...
            return order == nullptr ||
                   (order->pending == PendingOrder::None && (!order->exact || unit.tile == order->orderTile));
```
`src/sim/src/world.cpp:991-994` (groups before units, commands last: an order applied in tick T is taken from T+1)
```
        // Groups, then units (ADR-0002 point 2, phases 4-5, ADR-0009 pkt 4), projectiles after the units
        // fired this tick (ADR-0011 pkt 2, phase 7), then commands last (phase 8).
        updateGroups();
        updateUnits();
```

### E4. Trap: a pending Walk set on an old task keeps its old delay (`src/sim/src/group_combat.cpp:159-166`)

```
            auto& order = std::get<MemberOrderTask>(unit->task);
            order.pending = ranged ? PendingOrder::Fight : PendingOrder::Walk;
            order.attackingUnit = offender;
            if (!ranged) {
                order.orderTile = m_units.get(offender)->next;
                order.exact = false;
                order.forced = true;
            }
```
After a storm the task still holds the row's `stormDelay`; if the field becomes the walk delay, this site must zero it.

### E5. The projection to rank by (`src/sim/src/formation_assignment.cpp`)

`:28-44` (claimVector, in the anonymous namespace; the rank function belongs in this file to reuse it)
```
        Vector64 claimVector(std::span<const TilePos> members, TilePos orderTile, Direction facing,
                             bool afterDeath) noexcept {
            Vector64 v;
            // A reform on the spot keeps the leader on the order tile; its sum would point along the old
            // facing, so the new one decides.
            if (!afterDeath && members.front() != orderTile) {
                for (std::size_t i = 1; i < members.size(); ++i) {
                    v.x += std::int64_t{orderTile.x} - members[i].x;
                    v.y += std::int64_t{orderTile.y} - members[i].y;
                }
            }
            if (v.x == 0 && v.y == 0) {
                const TilePos step = neighbour({}, facing);
                v = {step.x, step.y};
            }
            return v;
        }
```
`:100-103` (claim order: largest projection first)
```
        std::ranges::sort(pending, [&](std::size_t a, std::size_t b) {
            return std::tuple{-dot(members[a], v), cross(members[a], v), a} <
                   std::tuple{-dot(members[b], v), cross(members[b], v), b};
        });
```
Public API: `src/sim/include/kr/sim/formation_assignment.hpp:25-28` returns only the permutation.

### E6. Tie-break site (`src/sim/src/pathfinder.cpp`, `src/sim/include/kr/sim/pathfinder.hpp`)

`pathfinder.cpp:19-22`, `:213`, `:236-241` (a tie keeps the first parent, so the loop order decides the shape)
```
        // KaM Remake's loop order (y outer, x inner).
        constexpr std::array<Direction, kDirectionCount> kNeighbourOrder{
            Direction::NW, Direction::N,  Direction::NE, Direction::W,
            Direction::E,  Direction::SW, Direction::S,  Direction::SE};
...
            for (const Direction direction : kNeighbourOrder) {
...
                if (!known) {
                    open(index, g, estimateOf(next), static_cast<std::uint8_t>(direction));
                } else if (g < m_cost[index]) { // a tie keeps the first parent found
                    m_cost[index] = g;
                    m_step[index] = static_cast<std::uint8_t>(direction);
                }
```
`pathfinder.hpp:94-97` (end of `RouteQuery`; a new member needs a default, tests build it by designated initialisers)
```
        // Tiles walkable on top of `passability`: a digging builder's own Digged tiles (S6). Their areas
        // are unknown to WalkConnect, so a query with them skips the WalkConnect test.
        const TileMask* extraWalk = nullptr;
    };
```
`pathfinder.hpp:125-126` (doc comment to update): "Ties: the search runs from the start / with KaM Remake's neighbour
order and heap (pathfinding.md L1b), so the shape depends on the start."

### E7. planRoute has no unit id (`src/sim/src/unit_walk.cpp`, `world.hpp`)

`unit_walk.cpp:135-143`
```
    std::optional<std::vector<std::uint8_t>> World::planRoute(const Unit& unit, TilePos from, RouteGoal goal,
                                                              bool avoidLocked, RouteMode mode) {
        std::vector<std::uint8_t> codes;
        if (walkGoalReached(from, goal)) {
            return codes;
        }
        const PathView view = pathView();
        RouteQuery query{
            .from = from, .goal = goal, .passability = passabilityOf(unit.type), .avoidLocked = avoidLocked};
```
The lead-in query copies `query` (`:163`), so a rotation set at `:142-143` reaches both `findRoute` calls (`:166`,
`:176`). `routeLength100` (`:194-199`) builds its own query and keeps rotation 0 (distance only).

Callers and whether the id is at hand:

| site | function | id |
|---|---|---|
| `unit_walk.cpp:121` | `startWalkTo(EntityId<Unit> id, ...)` | yes |
| `unit_walk.cpp:216` | `takeNewGoal(const Unit&, WalkAction&)` (`world.hpp:1357`), called `unit_walk.cpp:471` inside `updateWalk(id, ...)` | add param |
| `unit_interaction.cpp:481` | `tryAvoid(InteractionContext&)`; `context.id` (`unit_interaction.cpp:29-30`) | yes |
| `unit_interaction.cpp:582` | `checkForObstacle(Unit&, WalkAction&, RandomStream&)` (`world.hpp:1380`), called `unit_walk.cpp:486` in `updateWalk` | add param |
| `group_ranged.cpp:25` | leader station probe `planRoute(*leader, leader->next, ...)`; route read only for its end | leader id from `group.members[0]` |

`world.hpp:1348-1351` (declaration to extend)
```
        [[nodiscard]] std::optional<std::vector<std::uint8_t>> planRoute(const Unit& unit, TilePos from,
                                                                         RouteGoal goal,
                                                                         bool avoidLocked = false,
                                                                         RouteMode mode = RouteMode::Free);
```

### E8. RNG (`src/sim/include/kr/sim/rng_domain.hpp:36-39`, `src/sim/src/unit_interaction.cpp:188-194`)

```
        // enemy-ai.md "Randomness": an AI controller's draws through PlayerView::aiRandom; subject = barracks
        // house slot (type pick) or the hand (town building), salt = the pick, nonce = tick.
        Ai = 14,
    };
```
```
    core::RandomStream World::moveRandom(EntityId<Unit> id) const noexcept {
        return core::RandomStream(core::RngKey{.seed = m_seed,
                                               .domain = static_cast<std::uint16_t>(RngDomain::UnitMove),
                                               .salt = 0,
                                               .subject = id.slot,
                                               .nonce = m_tick});
    }
```
Salt enums follow `WorkSalt` (`rng_domain.hpp:41-53`). `RandomStream::below(max)` is at
`src/core/include/kr/core/random.hpp:69`. No test enumerates the domains.

### E9. Scenario runner save points (`tests/content/scenario_files_test.cpp`)

`:120-122`
```
        // Mid-run and before the last order, so the loaded run still has an order to issue; a scenario
        // whose orders all come at tick 0 is saved halfway.
        const std::uint32_t saveTick = lastOrderTick > 0 ? lastOrderTick / 2 : end / 2;
```
`:193-218` checks, for that one tick: loaded tick count, `stateHash` equal to the saved world's, re-saved bytes equal,
and the resumed run's hash at `end` equal to the continuous run's. `:220-229` adds a save right after the first
orders are queued, before `World::tick()` applies them:
```
        // mid-tick save/load: saved right after the first orders are queued and before World::tick() applies
        // them, so the queue is in the save (ADR-0024); the loaded run ends as the first run.
        if (!scenario.orders.empty() && scenario.orders.front().tick < end) {
```
Neither point falls inside the start window. Scenario time (`tests/data/scenarios/README.md:269-271`): "Rozkaz z
`tick: t` jest kolejkowany właśnie w tym stanie, a działa w ticku `t+1`, więc `at: t` widzi jeszcze świat sprzed jego
skutku." So for an order with `tick: t`: state `t+1` = order applied, every member pending with its delay; state `t+2`
= rank 0 has taken it and stepped, the others still pending.

Top-level keys (`src/content/src/scenario_parse.cpp:150-152`; a new key such as `saveAt` goes here and in
`ScenarioFile`, `scenario_file.hpp:606` area):
```
                  {"format",  "description", "seed",   "localHand", "defaultGoals", "fog",     "explored",
                   "terrain", "roads",       "fields", "players",   "houses",       "units",   "groups",
                   "events",  "orders",      "expect", "checks",    "slow",         "knownBug"}) ||
```
Group conditions are one table row each (`src/content/src/scenario_expect_table.cpp:962-966`), e.g.
```
            {"movedSince", kGroup, parseMovedSince, groupMovedSince},
            {"conditionMin", kGroup, parseInt<g, &GE::conditionMin>, groupCondition},
```

### E10. Pins to re-measure and tighten (`tests/data/scenarios/*.json`)

| file | checks | start / end expects |
|---|---|---|
| `squad_corner.json:49-53` | stallTicks 57, maxStalls 10/114 | movedSince by 53; done by 601; pushbacksMax 2 |
| `squad_crowd.json:40-45` | 55, 10/35 | by 14; by 424; 6 |
| `squad_detour.json:49-53` | 38, 10/58 | by 44; by 463; 7 |
| `squad_gap1.json:39-43` | 143, 10/61 | by 14; by 501; 9 |
| `squad_gap2.json:39-43` | 105, 10/41 | by 14; by 439; 10 |
| `squad_head_on.json:41-48` | 68, 10/115 | by 14 (x2); by 447 / 439; 2 / 1 |
| `squad_reform180.json:35-38` | 25, 10/8 | by 93; 2 |
| `squad_reform90.json:35-38` | 24, 10/3 | by 54; 1 |
| `march_column_pass.json:30-34` | 30 | by 260; `knownBug` |
| `march_mountain_detour.json:33-39` | 30 | by 600; `knownBug` |

All squads are 20 members in 5 columns (4 rows); march files 12/2 and 9/3. `scenario_files_test.cpp:261-266` fails a
`knownBug` scenario that passes ("passes now: remove knownBug"), so whichever slice makes one pass removes the key.
Metrics: `tests/content/scenario_metrics_test.cpp:76` (`[.metrics]`, env `KR_METRICS`, prints clear, first step,
spread, longest stand, stalls, pushbacks, peak starts).

## Saved field for the rank-ordered start

**Yes, a saved per-member value is needed.** The rank is a function of member positions at the moment the order is
issued (E2, E5). From the tick after the order the front ranks step (E3: rank 0 takes in the first `updateGroups`),
so at any later save the positions no longer give the original ranks; the list index is excluded by the ADR (`:48`).
Nothing derived (no cache rebuilt on load) can recover it, so it must be state, saved and hashed.

**The existing field is enough; no save version bump.** Generalise `MemberOrderTask::stormDelay` (E1) into the start
delay of any pending order: rename it (for example `startDelay`; the fingerprint has widths, not names, E1), set it in
`orderMember` from the rank for members ordered by `issueGroupWalk`, and count it down at the top of
`takeMemberOrder` while `pending == Walk` (decrement and return; take when 0). `uint8_t` caps the rank at 255, above any
real group's rank count. Storm keeps its current use until ST1. A new `uint32_t` absolute start tick would also work
but changes the layout (version 92 plus a row in `world_save_test.cpp`) for no gain.

Rules the implementer must keep:
- Rank 0 has delay 0, so a front member starts in the same tick as today; rank r starts r ticks later, counted from the
  issue (the countdown runs even while the action cannot be interrupted).
- Zero the delay wherever a pending Walk is set without `orderMember`: `group_combat.cpp:160` (E4); `orderMember`'s
  single-member calls (`group_order.cpp:995`, `barracks.cpp:250`) pass 0.
- A member already in a `WalkAction` at issue time is redirected at once (delay 0): the stagger is about starting, and
  delaying a redirect would keep it on its old route.
- Ranks are computed after the reorder (indices of the new `group.members`), from the positions `assignGroupSlots`
  read; a missing member (`TilePos{}`) gets delay 0.

## Save test at order tick + 1

What the test must show is that the delay survives a save/load inside the start window. For an order with scenario
`tick: t`, the tick to save is **state `t+2`** (the order applied in `t+1`, rank 0 took it and is mid-step, ranks ≥ 1
still pending with their remaining delays); add **state `t+1`** too if cheap (all delays live, nobody started). Checks:
1. The loaded world is at the save tick, its `stateHash` equals the saved world's and re-saving gives the same bytes
   (as `scenario_files_test.cpp:197-206`).
2. The loaded run continued to the end has the same final hash as the uninterrupted run (`:208-216`). This is the
   check that fails if the delay were kept in unsaved or derived state; check 1 alone would not.
3. The save point is not vacuous: at the save tick some members of the group have started and some still have a
   pending order. Today's vocabulary cannot say "pending"; add a group condition (for example `pendingOrders: k`, the
   number of live members whose `MemberOrderTask::pending != None`) and expect, for a 5x4 squad ordered straight
   ahead, `{"at": t+2, "pendingOrders": 15}` and `{"at": t+3, "pendingOrders": 10}` (one row per tick).
4. Mid-walk: a second save point a few ticks later, while every rank walks, with the same checks 1-2.

Vehicle: a top-level `saveAt: [ticks]` key that repeats the existing save/load block (`:193-218`) at each listed tick,
used by one new scenario (a 5x4 squad on open ground, one walk order). Cheaper and in line with CLAUDE.md's
"vocabulary first" than adding two more save points to all 255 scenarios (each resume re-runs the rest of the file).

## Lines to read and write; size

Read = lines beyond the excerpts above; write = new or changed lines.

| piece | read | write |
|---|---|---|
| **Vocabulary:** `saveAt` (parse `scenario_parse.cpp` ~140-220, `scenario_file.hpp`, `scenario.hpp`, `scenario_build.cpp` ~470-490), runner loop over save ticks, `pendingOrders` row (`scenario_expect_table.cpp` pattern ~60), `scenario_file_test.cpp` cases, README rows | ~340 | ~125 |
| **Rank function** in `formation_assignment.cpp/.hpp` + tests in `formation_assignment_test.cpp` (translation, facing E/NE, ties = same rank) | ~80 | ~90 |
| **Delay wiring:** rename field (22 sites incl. docs), `issueGroupWalk`/`orderMember` delay, countdown in `takeMemberOrder`, zero at `group_combat.cpp:160`; read `group_order.cpp` 359-432, `world.hpp` 1140-1152 | ~90 | ~60 |
| **Stagger tests and churn:** new scenario with `saveAt` + `pendingOrders`; fix first-step ticks in `group_order_test.cpp` (49 cases), combat anchor tests if fights start later | ~350 | ~110 |
| **Stagger docs:** `orders-and-member-task.md` 10-80, `formations.md`, deviation #80 sentence "Zapis może się zmienić" | ~120 | ~30 |
| **Tie-break:** `UnitRoute` domain + salt, `RouteQuery` field + loop index, id through `planRoute`/`takeNewGoal`/`checkForObstacle` (read `unit_walk.cpp` 440-520, `unit_interaction.cpp` 464-510, 566-595, `group_ranged.cpp` 15-35, `world.hpp` decls) | ~205 | ~45 |
| **Tie-break tests and churn:** default-0 unchanged, a rotation changes the shape on open ground (`pathfinder_test.cpp`); fix route-shape tests (19 `walkUnitTo` uses in 5 files) and any economy scenario that shifts; `astar.md` | ~280 | ~95 |
| **Measure:** `[.metrics]` dump on the 10 files in E10, tighten pins, remove `knownBug` where it passes | ~110 | ~25 |

Whole MV2b: **read ~1575 / write ~580**, plus an unknown number of expectation fixes (the tie-break draws on every
`planRoute`, the economy included).

## Fit and split

One opus agent at 150k does not fit: fixed ~88k plus ~40k build and test leaves ~22k for lines; ~1575 read (~19k
tokens with the excerpts) plus ~580 written (edits carry old and new text, ~12k) is ~31k before any churn, and the
measuring step needs repeated scenario runs on top. Split along topic seams, each leaving `main` green, in this order:

| slice | content | size | agent |
|---|---|---|---|
| **MV2b1** (Content/tests) | `saveAt` key and `pendingOrders` group condition, runner loop, parser tests, README. No sim change. | 340/125 | sonnet |
| **MV2b2** (Sim) | Rank-ordered start: rank function + tests, field generalised (no version bump), countdown, trap at `group_combat.cpp:160`, new save scenario (`saveAt` at `t+1`, `t+2`, mid-walk; `pendingOrders` at `t+2`, `t+3`), fixes of shifted group tests, docs, deviation #80 wording; remove a `knownBug` only if it starts passing | 640/290 | opus |
| **MV2b3** (Sim) | Tie-break: `UnitRoute`/`TieBreak`, `RouteQuery` rotation, id through `planRoute`, pathfinder tests, route-shape fixes, `astar.md`; then the ADR point 3 measurement, pin tightening, `knownBug` removal | 595/165 + churn | opus |

MV2b3 measures last because the ADR targets are judged after both stagger and tie-break. If MV2b3's churn proves large
(economy scenarios shifting), cut the measurement into its own slice (`~110/25`).

## Open points for the orchestrator

- **Q1, what "rank" is.** The MV1 projection `p·v` uses the raw approach vector, which is rarely axis-aligned (for
  `v = (40, 3)` the members of one row differ by 3), so a dense rank of the exact projection gives almost every member
  its own rank: a 20-member squad would start over ~20 ticks, the back member ~19 ticks late, and the pins `movedSince
  by 14` (E10) would break. Recommendation: rank by the projection on `v` quantised to the nearest of the 8 directions
  (integer comparison), equal projections share a rank, ranks dense; a row then starts together, one tick per row.
  Needs the owner's word since the ADR says "projection `p_i·v`".
- **Q2, the peak target.** With a row starting together, "peak starts ≤ ⌈n/4⌉" holds only for formations of 4 rows or
  more (5x4: 5 ≤ 5; a 9x3 group: 9 > 7). The owner should restate the target per row, or accept it failing for
  shallow formations.
- **Q3, tie-break scope.** The ADR applies it to every unit with a route; it changes serf and worker route shapes on
  ties (rarely their timing, since equal-cost routes mostly have the same step mix). Recommendation: keep the ADR's
  scope and let MV2b3 report the economy scenarios it shifts; restrict to group members only if the churn is large.
- **Q4, walking members.** Recommendation above: a member already walking takes a group order at once (no delay). The
  ADR says "a member taking a group order starts after a delay"; this reads "starts" literally.
