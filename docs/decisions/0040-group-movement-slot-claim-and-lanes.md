# ADR-0040: Group movement: slot claim by depth, then lanes

- **Status:** Accepted
- **Date:** 2026-12-10
- **Decided by:** the owner; deviation [#80](../design/deviations.md#d80) overrides the movement parts of
  [#44](../design/deviations.md#d44) and [#50](../design/deviations.md#d50)
- **Research:** [research.md](../recon/group-movement-recon/research.md) (causes in section 1, slot assignment in 4.5,
  variants in 5, order in 6, measurements in 7)
- **Review:** [adr0040-review.md](../recon/group-movement-recon/adr0040-review.md) (findings behind the rules below)

## Context
Squads jam at corners and gaps: routes ignore moving units, slots are assigned without regard to arrival order, and
arrived members are pushed and sent back (research section 1, causes C1-C3). The ladder of waits and side steps and the
slot assignment were ported from Remake r16397 row for row, so the jams are faithful but unwanted.

## Decision
One movement mechanism for every unit with a route (civilians, soldiers). There is no column or chokepoint logic, no
lock-step and no separate squad movement mode, for the reason given in [ADR-0012](0012-alternative-movement-mode.md).
Units stay local agents with a shared goal; the result must not look like a hive mind or a robot. Animals (`SteerAction`)
have no route: they neither mark nor plan, and need no special case.

1. **MV1, slot claim by projection.** The Hungarian min-sum-of-squares assignment is replaced by a claim in turn. All
   arithmetic is int64; `p_i` is the member's `logicalTile()`.
   - Approach vector `v = Σ(orderTile − p_i)` over the members except the leader. When `v` is zero, when the leader
     stands on the order tile (a reform on the spot), or when the claim runs as a re-assignment after a death, `v` is
     the facing vector of the new `group.direction`.
   - Members claim in order of their projection `p_i·v`, largest first; ties by smaller lateral key `p_i×v`, then by
     member index. Projection (not straight-line distance) keeps rows intact: a pure translation maps every member to
     its own slot for any width and facing, partial rows included.
   - Slots are filled one depth `s·v` at a time, deepest first, by the members with the largest projection. Members
     and slots of one depth are matched in lateral order (signed `p×v`, then member index / slot index), so rows never
     cross. When more equally deep members compete than slots remain, the deeper members keep their lateral order with
     the least sideways travel, and each remaining slot goes to the nearest competitor (squared distance, then claim
     order). After a death the nearest member fills a front hole, and no member walks more than 2 tiles.
   - The leader keeps slot 0. Slots clamped at the map edge may share a tile and stay distinct slots, as today.
   - Cost O(n²), n up to the largest real group (about 200).
   - Remove the Hungarian and greedy solvers, the keys `exactAssignmentMax` and `greedySwapPasses` in
     `assets_src/units/movement.json` with their parser rows and tests; rewrite `formation_assignment_test.cpp` for the
     claim; update `docs/architecture/movement/groups/formations.md`. No save change.
2. **MV2, lanes (V1).** A derived congestion layer is added to the path cost, so later routes run beside earlier ones.
   - **Content.** For every alive, non-dying unit with a `WalkAction`, the tiles of `route[routeIndex ..
     routeIndex+lanes.horizon)` walked from `unit.next`. When a unit plans, it ignores the marks of the members of its own group, its own included; the marks of every other unit
     (other groups, civilians, animals with routes) cost as usual. A unit with no group ignores only its own marks.
     Reason: a squad advancing straight spread out because its members avoided each other's lanes. Fallback if this
     proves insufficient: count the cost only for standing units. The layer is
     rebuilt from this definition at the start of every tick; within the tick a route planned or changed by a unit
     updated earlier applies at once (pool-slot order). Saves happen between ticks, so the rebuild on load equals the
     live layer by construction; there is no save change. Counts are stored unsaturated (`uint16_t` per tile); the cap
     applies when read.
   - **Cost.** A tile costs `lanes.perMark × min(marks, lanes.cap)`, added to `unitPenalty`, never on the target tile.
     It applies only to `planRoute` (a unit's own walk, re-routes and `takeNewGoal`). `routeLength100` and every
     distance query ignore it (a `RouteQuery::congestion` flag, off by default), so logistics distances keep Remake
     behaviour.
   - **Data.** `lanes.horizon`, `lanes.perMark` and `lanes.cap` live in `assets_src/units/movement.json`, with a parser
     test in `tests/data/movement_rules_test.cpp`. Starting values: horizon = whole route, cap 4 (so a one-tile gap
     queues instead of sending later members around the wall), perMark of the order of one straight step (10 path
     units; tuning will confirm). They are tuned with the M1b baseline scenarios (dump command in
     [tools/README.md](../../tools/README.md)).
   - **Scope.** The lane cost applies to every unit with a route, not only to group members: one organic movement
     system for all units.
   - **Start stagger.** Not random, and only when a unit takes a group order, not on every walk start, so the economy
     keeps Remake timing. A member taking a group order starts after a delay of its rank from the front × 1 tick
     (front row first), counted from one common start. The rank is the member's projection rank by position (the MV1
     projection `p_i·v`), not its list index. A modulo gate is not used: it wraps, and rank 4 would start with rank 0.
     If the delay must be stored per member, the save format changes; decided when the field is mapped
     (`MemberOrderTask` already saves `stormDelay`, which could be generalised).
   - **Tie-break.** Rotate the neighbour order (`kNeighbourOrder`) by 0..7 through a `RouteQuery` field, for every unit
     with a route; the default 0 keeps Remake's order, so pathfinder tests are unchanged.
   - **RNG.** The draw uses a new keyed domain `RngDomain::UnitRoute = 15` (append-only) with salt `TieBreak = 1`
     (subject = unit slot, nonce = tick). It never uses `moveRandom`, so ladder draws and pinned ladder tests do not
     shift.
3. **Then measure** with the M1b baseline scenarios (research section 7). Targets, to be confirmed by the owner:
   - `squad_corner` and `squad_detour`: clear time at most 1.3x the unobstructed walk, no stall over 30 ticks;
   - `knownBug` cleared on the anchor scenarios;
   - peak members starting a step in one tick at most ⌈n/4⌉.
4. **V2 "windows"** (space-time reservation, save version bump) only if a target fails after tuning, and only after A1
   and A2.
5. **Storm (infantry storm order).** The same rank-ordered start applies, with two further rules; source
   [ch1-charge-start.md](../recon/group-movement-recon/ch1-charge-start.md).
   - Rows are ranked by position (projection on the group facing), not by member index. Row delays (`rowDelay` ×
     row) count from one common start, so a member that finishes a step late starts no later than its row requires and
     the rows behind keep their gap.
   - A storm run that finds its next tile held by a groupmate still starting (in its delay or its order pending) waits
     for it instead of ending the run. Remake ends the run there; this is a deviation, approved by the owner.
   - A storm step blocked by a tree on a vertex (diagonal step refused by the corner rule), or by any other obstacle on
     the target tile, still ends the run, as in Remake. Storming through forest is hard; that is tactics.
6. **Goal swap** is deferred. It returns only as a rare, rate-limited complement if measurements show shoving.

## Alternatives considered
- V3 PIBT-style local resolution → rejected: high risk of a robotic look (chains step in the same tick) and close to
  the removed `Flow` mode ([ADR-0013](0013-flow-movement-mode.md)).
- V2 windows directly → 4-6 slices and a save bump; C1 and C2 cause the open-ground jams, and V1 removes them with
  derived state only.
- Keep the global optimum (Hungarian) → ignores arrival order; its advantage is invisible in the common case.
- Start stagger on every walk start → rejected: slows every civilian walk by 0-3 ticks and makes movement two
  mechanisms.

## Consequences
- A visible deviation from Remake r16397 in slot choice, path shapes and the first-step tick of order receivers.
- Expected test changes: route shapes and first-step ticks in tests that plan routes (`walkUnitTo`, group orders);
  `formation_assignment_test.cpp`; the hidden `[.hash-dump]` output; `knownBug` removed from `march_column_pass` and
  `march_mountain_detour` when they pass. Must not change: the ladder thresholds in `interaction_test.cpp` and
  `push_test.cpp` and every determinism and save/load test. The economy scenarios may shift where lanes change serf
  routes; they are re-pinned. Logistics distances (`routeLength100`, distance queries) still ignore lanes. If the start
  delay is stored, the save format changes.
- Tests to add: translation identity (widths 1, 5, 9; facings E, NE), leader on slot 0, death re-assignment with the
  facing fallback (a survivor fills a front hole, no member moves over 2 tiles), slot tiles independent of member
  order; a runner check that the live layer equals the rebuilt layer every tick; a scenario saving at order tick + 1
  and mid-walk with the same hash as the uninterrupted run; the `lanes.*` parser test.
- Determinism holds: integer state only, keyed RNG streams, ordering by slot and tick.
