# Design review: ADR-0040 group movement, slot claim by depth, then lanes

Reviewed 2026-12-10 at `635ae70f` (main, clean), read-only. Paths relative to `D:\Projekty\KamReimagined`. The target is
`docs/decisions/0040-group-movement-slot-claim-and-lanes.md`. It was checked against
`docs/recon/group-movement-recon/research.md`, `m1b-map.md`, the contract's Design review rule, CLAUDE.md (Simulation,
Tests) and the code it changes.

**Verdict: approve with fixes.** 0 blockers, 7 major, 6 minor.

The direction holds. A destination rule (MV1) and derived routing cost (MV2) are local, uniform and cheap, and the
owner chose them. The ADR text is too thin to implement deterministically, though. Five things are left undecided: the
claim's order key and tie chain, where the stagger lives, the RNG key, what the layer contains and when it updates,
and K and the penalty. Each one hides either a "no save change" claim that does not hold or a corner case that does
not improve. All fixes below are text additions to the ADR. None of them changes the owner's decision.

## Findings, most severe first

### [major] ADR:24-27: the start stagger needs saved state, so "no save change" does not hold as written

- **Defect.** A per-unit delay of 0-3 ticks before the first step has to be remembered across ticks. Today nothing
  holds it. `WalkAction` (`src/sim/include/kr/sim/unit.hpp:160-181`) has no start tick. `MemberOrderTask` has
  `stormDelay` (`unit.hpp:351`) but no walk delay. `Group` saves no order tick (`src/sim/include/kr/sim/group.hpp:43-76`).
- **Failure.** The obvious implementation is an in-memory countdown, or a reused field. A save taken during the stagger
  then loads with the delay lost or restarted. The continued game and the loaded game diverge, and the scenario
  runner's mid-run save/load hash fails (`tests/content/scenario_files_test.cpp:217-242`). The other way out is a new
  saved field, which breaks the ADR's "no save change".
- **Fix.** Add to Decision 2 the stateless gate below, which keeps "no save change" true. Also add the tests listed
  under "Tests to require" (save at order tick + 1).
  > "The stagger is a stateless gate: a member takes a pending walk order (`World::takeMemberOrder`,
  > `group_order.cpp:628`) only in a tick where `(tick + phase) % 4 == 0`, with `phase` drawn from a keyed stream of
  > the unit's slot (see the RNG finding). It is a pure function of saved state, so nothing is saved."

  If the owner prefers a true delay counted from the order, the ADR must name the saved field, for example
  `MemberOrderTask::startDelay` like `stormDelay`, and the save version bump. In that case, drop "no save change" from
  Decision 2 and from deviation #80.

### [major] ADR:24-27: K and the per-mark penalty are undecided, and a small K does not fix corners

- **Defect.** The ADR says "the next K tiles" but sets neither K, nor the cost per mark, nor a cap. Routes are planned
  once at the order and re-planned only in narrow cases (research C6: `unit_interaction.cpp:458-497, 560-587`). So
  when members plan, in ticks 0-3 after the order, only the first K tiles of the earlier routes are marked.
- **Failure 1.** In `squad_corner` and `squad_detour` the corner is 10-20 steps from the start. With K = 8, nobody's
  marks reach the corner tile, every route still hugs it, and C1 survives exactly where the ADR says V1 fixes it
  (ADR:35-36).
- **Failure 2.** Without a cap, `squad_gap1` puts 19 marks on the one gap tile. At any useful per-mark cost, the
  later members' A* picks a long detour round the whole wall rather than queueing. Remake never does that, and it
  looks wrong.
- **Fix.** Add to Decision 2:
  > "A unit marks the tiles of its remaining route up to `lanes.horizon` steps (data, `movement.json`; default: whole
  > route). A tile's cost is `lanes.perMark × min(marks, lanes.cap)`, added to `unitPenalty` but never on the target
  > tile."

  Also name the three keys as data (CLAUDE.md: game data in data files) with a parser test in
  `tests/data/movement_rules_test.cpp`. MV2's tuning step then sets them from M1b.

### [major] ADR:24-25: the layer's content and update rule are undefined, so "rebuilt on load" may not equal the live layer

- **Defect.** The research's "+1 on plan, −1 as passed" (research:190) is an incremental scheme, and the route and the
  action change in many places:
  - inserted by side steps (`unit_interaction.cpp:99, 101, 174`)
  - erased (`:159`)
  - rewritten by smoothing (`:618-619`)
  - jumped to the end (`:401`)
  - re-planned (`:495-496, 587`, `unit_walk.cpp:220-221`)
  - replaced in 63 action writes over 18 files (grep `action = `)
  - ended by death, house entry and fights

  Each missed −1 leaks a mark or leaves it on a stale tile.
- **Failure.** A leaked mark changes later routes in the live game, while a loaded game rebuilds without it. That is
  the pure-function cache trap that research §4.3 (research:137-140) warns about. No hash catches it, because the
  layer is derived and unhashed. It shows up as a rare desync after a save.
- **Fix.** Add to Decision 2 the following definition and check.
  > "Content: for every alive, non-dying unit with a `WalkAction`, the tiles reached by `route[routeIndex ..
  > routeIndex+horizon)` walked from `unit.next` (equal to `unit.tile` on a node; `routeIndex` is already past the
  > step in progress). A unit does not count its own marks when it plans. The layer is rebuilt from this definition at
  > the start of every tick (O(walkers × horizon)). Within the tick, a route planned or changed by a unit updated
  > earlier is applied at once, by pool slot, so later units see it. Saves happen between ticks, so the rebuild on
  > load equals the live layer by construction."

  Also require a check in the scenario runner. Next to `checkOccupancy` (`tests/content/scenario_checks.hpp:61`), it
  rebuilds the layer every tick and compares it with the live one, as `mission_units_test.cpp:672-674` already does
  for `UnitOccupancy`.

  If the implementer keeps an incremental layer instead, this per-tick comparison becomes mandatory, and the ADR must
  list every mutation site as a hook.

### [major] ADR:24-27 with `unit_interaction.cpp:188-194`: the RNG key is unspecified, and the obvious choice disturbs the ladder

- **Defect.** "From the simulation RNG" names no stream. `moveRandom(id)` is a stateless keyed stream with the key
  `(seed, UnitMove, salt 0, unit slot, tick)`.
  - `updateWalk` builds one at `unit_walk.cpp:482` and passes it to `checkForObstacle`, which can re-route through
    `planRoute`, and to `interact`.
  - If the tie-break draws from that object, every later ladder draw in that tick shifts: side-step tile and
    `getOutOfTheWay` choices change even where no tie exists.
  - If it builds a fresh `moveRandom(id)`, it gets the same first value the ladder uses, so the two choices are
    correlated.
- **Failure.** Pinned ladder tests (`interaction_test.cpp:759`, a side step leaves a random tile; `push_test.cpp:173`)
  change for no movement reason, or lanes and side steps lean the same way.
- **Answer to brief item (2).** Keyed streams never shift other units' or other domains' draws, so mission
  determinism stays intact either way. The risk is limited to the same unit in the same tick.
- **Fix.** Add to Decision 2:
  > "Both draws use a new domain `RngDomain::UnitRoute = 15` (append-only, `rng_domain.hpp:38`) with salts
  > `StartPhase = 0` (subject = unit slot, nonce = 0, so the phase is fixed per slot) and `TieBreak = 1` (subject =
  > unit slot, nonce = tick). They never use `moveRandom`."

  Also state the tie-break mechanism. For example: "rotate `kNeighbourOrder` (`pathfinder.cpp:20-22`) by a value in
  0..7 passed in `RouteQuery`; the default 0 keeps Remake's order." Pathfinder unit tests then keep the default.

### [major] ADR:20-23: claim order "own distance to the order tile" crosses rows on a plain translation

- **Defect.** Members claim by distance to the order tile, and each takes the deepest free slot. Rows are 10 path
  units apart, but a lateral offset d adds 4·d (octile, `pathfinder.cpp:47-51`).
  - From d = 3 on, a rear-row centre member is nearer than a front-row flank member and claims first. That happens at
    `unitsPerRow` ≥ 7, since `half = perRow/2`, `placement.cpp:92-95`.
  - The front-row flank then finds its row taken and drops back.
  - With Euclidean distance, the same happens on short moves and re-forms.
- **Failure.**
  - A 9-wide squad moved straight ahead swaps members between rows, so paths cross. Research §4.5 (research:171-172)
    promises "same rows as today on a pure translation", and that is the Observable Remake behaviour: the squared cost
    and the identity rule keep every index (`formation_assignment.cpp:156-168`).
  - The ADR's "ties by smallest lateral offset" also has no final tie (left and right slots at equal offset) and does
    not say "to itself".
- **Fix.** Replace Decision 1's second and third sentences with:
  > "Approach vector `v = Σ(orderTile − p_i)` over the members except the leader (int64; `p_i` =
  > `unit->logicalTile()`). Members claim in order of their own projection `p_i·v`, largest first; ties by smaller
  > lateral key `p_i×v`, then by member index. Each takes the free slot with the largest `s·v`; ties by smallest
  > `|(s − p_i)×v|`, then by lower slot index. All arithmetic is int64."

  With projection as the order key, a pure translation maps every member to its own slot for any width and facing.
  Pin that with a test (see Tests).

### [major] ADR:20-23 with `unit_death.cpp:195-200`: no fallback for a zero or meaningless approach vector

- **Defect.** The claim also runs after a death in a fight (`unit_death.cpp:200`) and on repeat orders (`:198`). In a
  melee, members surround the order tile, so `v` is about 0. A re-form in place, `squad_reform90/180`, has `v` set by
  the leader's front position alone. The ADR gives no fallback.
- **Failure.** With `v = 0`, every depth ties. The claim falls through to lateral and index ties, so survivors get
  arbitrary slots and walk across the melee to reach them, a visible shuffle that Hungarian avoids today.
- **Fix.** Add: "When `v` is zero, or when the claim runs for a re-assignment after a death, use the formation facing
  vector of `group.direction` as `v`." Pin it with an M1b scenario (death in formation) or a unit test: a survivor
  fills a front hole from the row behind, with no member moving more than 2 tiles.

### [major] ADR:24-25: the layer would leak into logistics distances and the interaction ladder's re-routes

- **Defect.** The ADR adds the layer "to the path cost". All searches share one `PathView` and `unitPenalty`
  (`unit_walk.cpp:187-192`, `pathfinder.cpp:57-72, 226-233`), including `routeLength100`
  (`unit_walk.cpp:194-208`). The logistics pass uses `routeLength100` to choose delivery targets
  (`logistics.cpp:34`, `delivery_target.cpp:55, 182, 270`).
- **Failure.** Serfs choose different sources or targets, depending on where soldiers happen to be walking. That is a
  Remake-observable economy change that neither the ADR nor deviation #80 covers.
- **Fix.** Add: "The congestion cost applies only to `planRoute` (a unit's own walk, including re-routes and
  `takeNewGoal`). `routeLength100` and every distance query ignore it (a `RouteQuery::congestion` flag, off by
  default)." List the economy scenarios as unchanged, and require them to stay green unchanged.

### [minor] ADR:41-42: the test list invites rewriting checks that must not change

- **Defect.** "Tests pinned to Remake timing change on purpose: `interaction_test.cpp`, `push_test.cpp`, the mission
  determinism hashes."
  - `mission_determinism_test.cpp` compares runs with each other and holds no stored hash (lines 238-305). If it
    fails, that is a determinism bug, not an expected change. Only the hidden `[.hash-dump]` output
    (`state_hash_dump_test.cpp:1-8`) changes.
  - V1 does not touch the ladder (C4/C5 stay, research:199). In interaction tests only the route shapes and first-step
    ticks may move, never the counts 1, 5, 10, 15, 40 and 50.
- **Fix.** Replace the sentence with:
  > "Expected changes: route shapes and first-step ticks in tests that plan routes (`walkUnitTo`, group orders);
  > `formation_assignment_test.cpp`; the `[.hash-dump]` output; `knownBug` removed from `march_column_pass` and
  > `march_mountain_detour` when they pass. Must not change: the ladder thresholds in `interaction_test.cpp` and
  > `push_test.cpp`, and every determinism and save/load test."

### [minor] ADR:20-23: the fate of the Hungarian data and docs is not stated

- **Defect.** `movement.json:22-23` `exactAssignmentMax` and `greedySwapPasses` and their parser
  (`movement_rules.cpp:111-125`, test `movement_rules_test.cpp:72-96`) are left unnamed. The same goes for
  `formations.md:19-26` and `formation_assignment_test.cpp`.
- **Fix.** Add to MV1: "Remove the Hungarian and greedy solvers, the two `movement.json` keys with their parser rows
  and tests, rewrite `formation_assignment_test.cpp` for the claim, update `docs/architecture/movement/groups/formations.md`."

### [minor] ADR:16 versus research:195: animals neither mark nor read the layer, which the ADR does not say

- **Defect.** Research says "an animal marks one tile", but animals run `SteerAction` with no route
  (`unit.hpp:228-239`) and never plan with A*. Under the content definition above they mark nothing.
- **Fix.** Add: "Animals (SteerAction) neither mark nor plan; the rule is the same for every unit with a route."
  Without this, an implementer may build an animal special case.

### [minor] Research:151: a 1-byte saturating counter breaks the rebuild invariant

- **Defect.** "1 B/tile" saturates at 255. With a whole-route horizon, a bridge crossed by big armies passes that.
  After saturation, +1/−1 sequences differ from a fresh count.
- **Fix.** Store `uint16_t` per tile, or apply the cap only when the count is read. Never saturate the store.

### [minor] ADR:28-29: no acceptance numbers for "measure" or for "stalls remain"

- **Defect.** Decision 3 and 4 give no definition of done for MV2's tuning and no trigger for V2. M1b pins ceilings
  only (`m1b-map.md:118-133`) and does not pin peak simultaneous starts (`:126`), which is the robotic-look metric.
- **Fix.** Add a short target table, as a recommendation for the owner to confirm:
  - `squad_corner` and `squad_detour`: clear time at most 1.3× the unobstructed walk; no stall over 30 ticks.
  - The anchors' `knownBug` cleared.
  - Peak members starting a step in one tick: at most ⌈n/4⌉.
  - V2 is triggered if any of these fails after tuning.

### [minor] ADR:20-23: complexity bound and slot duplicates

- **Defect.** The claim is O(n²), with `Group::kMaxMembers` = 65535 (`group.hpp:39`). Slots clamped at the map edge
  can share a tile (`placement.cpp:102-104`).
- **Fix.** State: "O(n²) for n up to the largest real group (≈200); clamped duplicate slots stay distinct slots, as
  today." Or use the sort-and-zip form of the claim, which equals the claim with the key chain above and is
  O(n log n).

## Brief items answered

1. **Determinism of the claim.** Integer-only is achievable: int64 dot and cross products. Coordinates are at most
   about 2^18 and sums at most about 2^34, so products stay under 2^53. The ADR still lacks:
   - a full tie chain (major, crossing finding);
   - the `v = 0` fallback (major);
   - leader exclusion from `v` (in the fix).

   On the other cases:
   - Deaths and re-forms reuse the claim through `assignGroupSlots`, which has 2 callers: `group_order.cpp:568` and
     `unit_death.cpp:200`.
   - Slots always equal members, since `slotOf` is by index, so "more members than slots" cannot occur. Only clamped
     duplicate slots exist.

   Congestion layer:
   - Update by pool slot is fine.
   - As written, rebuild-equals-live is not guaranteed. Mid-step, death, house entry and re-route are covered only by
     the per-tick-rebuild definition plus the runner check (major).
   - It need not be saved or hashed if it is a pure function of saved state.
2. **RNG.** Use keyed stateless streams in a new domain. That shifts no other consumer and no mission hash.
   `moveRandom` itself must not be used (major).
3. **Uniformity and look.**
   - The layer and the tie-break are uniform for every unit with a route. Animals are excluded by construction (minor).
   - The stagger is the open point: as a walk-start delay for every unit it slows every civilian walk by 0-3 ticks, an
     economy-wide timing change not listed in Consequences. The gate in the first finding limits it to pending orders
     (order delivery), which is not a movement mode.

   The owner should confirm the scope (Question below).

   Robotic look:
   - The phase gate spreads starts over 4 ticks.
   - The tie-break spreads equal-cost shapes.
   - Lanes planned in slot order can still form a neat fan. Pin peak starts (minor, acceptance).
4. **Observable changes and pins.**
   - Changed on purpose:
     - slot choice on turns and corners;
     - path shapes, through the tie-break and the layer;
     - first-step tick of order receivers.
   - Kept and pinned:
     - on a pure translation every member keeps its index, for `unitsPerRow` 1, 5 and 9 and facing E and NE
       (unit test, `formation_assignment_test.cpp`);
     - the leader stays on slot 0;
     - the ladder thresholds are unchanged (existing tests stay as they are);
     - logistics distances ignore the layer (an economy scenario hash before and after, via `[.hash-dump]`, unchanged
       for a map without soldiers).
   - M1b scenarios get their ceilings tightened per `m1b-map.md:128-130`.
5. **Implementer traps.** They are the findings above:
   - the stagger state;
   - K, penalty and cap;
   - the layer definition;
   - the RNG key;
   - the claim key;
   - `v = 0`;
   - query scope;
   - data keys and docs;
   - the counter width.

## Tests to require (CLAUDE.md critical tests)

- MV1 unit tests:
  - translation identity (widths 1, 5 and 9; facings E and NE);
  - the leader stays on slot 0;
  - the death re-assignment with the facing fallback;
  - a permutation of `members` gives the same slot tiles.
- MV2 runner check: the live layer equals the rebuilt layer every tick, in every scenario.
- MV2 save/load: a scenario that saves at order tick + 1, which is inside the stagger, and mid-walk; its hash equals
  the uninterrupted run's.
- MV2 data: a parser test for `lanes.*` keys.

## Question for the owner

The start stagger: does it apply to every walk start (all units, which slows the economy by 0-3 ticks per walk), or
only to taking an order (group members)? **Recommendation: only to taking an order.** It is a delay in how the order
reaches each member, not a movement rule, so movement stays one mechanism and the economy timing stays Remake's.
