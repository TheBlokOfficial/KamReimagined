# MV0: group movement, jams, cooperative reservation and slot assignment

Research note (2026-12-09), read-only, at commit `fbc1d6c1` (`.git/refs/heads/main`). Paths relative to
`D:\Projekty\KamReimagined`; `ref:` = `D:\Projekty\kam_remake_ref` (c24539f, r16397, behaviour reference only, not run).
Tags: **Observable** (player sees it) / **Internal** (how Remake does it, context only). **[F]** fact from code or
source, **[W]** own inference or estimate, to be measured in M1b.

## 1. Causes of jams in our code

All verified in code; the jam situations themselves are inferred from the rules plus the two `knownBug` scenarios.

| # | Cause | Where |
|---|---|---|
| C1 | **Routes ignore moving units.** The path cost of a tile with a walking unit, or a group member with an order still to take, is 0; only standing units cost +15 (`pathCost.unit`). Every member's route is planned alone (`avoidLocked=false`), so all members of a squad take the same shortest line and hug the same corner tile. A* ties fall out of a fixed neighbour order, so routes from neighbouring starts merge onto the same shape. | `src/sim/src/pathfinder.cpp:53-72, 226-235, 19-22`; `src/sim/src/unit_walk.cpp:121, 216`; `assets_src/units/movement.json:3` |
| C2 | **Slot assignment ignores obstacles and arrival order.** Cost = (10·octile)² straight-line, leader fixed on slot 0, exact Hungarian up to 25 members, else greedy + 4 swap passes; done once per order and again on a death. Around a corner the straight-line cost is wrong, and nothing makes the first arrivals take the deepest slots, so early members stop on near slots and stand in the paths of the rest. | `src/sim/src/formation_assignment.cpp:60-65, 71-130, 172-197`; `src/sim/src/group_order.cpp:556-595`; `src/sim/src/unit_death.cpp:200`; `movement.json:22-23` |
| C3 | **Arrived members are obstacles that bounce back.** A member on its slot is an idle unlocked `Stay` (turning costs a 50-tick stay), so it gets pushed aside after 1 tick of a walker's wait. Every 7 ticks `checkOrderDone` sends a pushed or off-slot idle member back to its slot, up to `pushbackLimit` (≈ 2.5·n^1.07) times per order. Pushing and then sending back is the visible shoving. | `src/sim/src/group_order.cpp:67-75, 953-988, 100-120`; `unit_interaction.cpp:319-352`; `movement.json:6, 17-21` |
| C4 | **A walker behind a waiting walker only waits.** A walking unit cannot be pushed. The follower's count is max(own, the blocker's), so both reach a side step only at count 10 (1 s), then every 15. Dodge works only for a unit beside it that wants its tile (5, then every 8). A forced exchange needs the blocker `Waiting` (count ≥ 40, 4 s). Head-on exchange is immediate. | `unit_interaction.cpp:64-71, 358-379, 409-442, 503-558, 618-632`; `movement.json:4-12` |
| C5 | **Reservation is one step ahead only.** `startStep` takes the next tile and frees the current one at once. Units are updated by pool slot, so a follower with a lower slot than its leader sees the tile still held and loses the tick; along a chain this adds up. Nobody knows anyone's later intent. | `unit_walk.cpp:252-264, 517-529` |
| C6 | **Re-routing is narrow.** A new route is planned only for a truly impassable tile (`checkForObstacle`) or a *busy* blocker (row 6 avoid, count 10, every 50); a jam of walking mates never re-routes. | `unit_interaction.cpp:458-497, 560-587` |

Evidence in tests: `tests/data/scenarios/march_column_pass.json:34` (stalls of 50+ ticks at a pass mouth, on slots
only after tick 300 against an expected 260) and `march_mountain_detour.json:39` (rows set off one after another, 45-60
ticks instead of ~20); backlog B-002 (`docs/backlog.md:10`).

Chain of events at a corner [W]: C1 funnels 20 routes onto one line; C2 lets the front arrivals stop on near slots;
C3 makes them pushable, then sends them back; C4 and C5 make every link of the queue wait about 1 s before a side step.
So a 4×5 squad moves as a one-wide column with stop-and-go.

## 2. How Remake r16397 does it

The interaction ladder, the thresholds and the slot solver are a row-for-row port, so the jam is the original's own
behaviour (`docs/recon/unit-actor-recon/actor-model-comparison.md` §5.2-5.3).

- **Observable / Internal**: path cost +15 only for a unit that `PathfindingShouldAvoid`: not walking, and for a
  warrior also no pending order (`ref:src/pathfinding/KM_PathFinding.pas:274-307`, line 301;
  `ref:src/units/KM_Units.pas:2399-2402`; `ref:src/units/KM_UnitWarrior.pas:641-645`). Same as C1.
- **Observable**: slot assignment by `HungarianReorderMembers`: leader excluded, cost `Sqr(10·GetLengthDiag)` with
  the comment "20 members take 1 step rather than 1 member 10 steps", Hungarian up to `HUNGARIAN_MAX`, else
  `TSimpleSolver` (`ref:src/units/KM_UnitGroup.pas:2071-2115`; `ref:src/utils/algorithms/KM_Hungarian.pas:442-476`).
  Called on `OrderWalk` (`KM_UnitGroup.pas:1928`), on a ranged attack's walk (`:1376, 1395`) and after a member dies
  (`:823-825`). Nothing re-assigns during the walk.
- **Observable**: the group has no speed or formation logic while marching; the formation forms only on the slots;
  pushed and idle off-slot members are sent back, with a bounded count (`docs/research/kam-remake/unit-group-orders.md:48, 64`).
- **Internal**: no space-time reservation and no group-aware step rule exist. The walk only knows the next tile
  (`ref:src/units/actions/KM_UnitActionWalkTo.pas:1012-1080` ladder; constants `:125-131`). The only member
  "exchange" in the group is the leader swap on the leader's death (`KM_UnitGroup.pas:816`).
- Changelog after r16397 (`ref:Changelog.txt:17-21`) lists one movement fix: "animals blocking units when walking back
  and forth diagonally". Not adopted; it touches animal diagonal U-turns, not squads.

## 3. Owner's extra questions

### 3.1 How slots are assigned (owner recalls "each takes the farthest slot")

Neither our code nor Remake does that. Both minimise the sum of squared straight-line distances. The leader is fixed.
A move order re-assigns once (`group_order.cpp:568`, `KM_UnitGroup.pas:1928`); a re-form (turn or row change) uses
the same solver through the same walk order. A death re-matches the survivors (`unit_death.cpp:200`,
`KM_UnitGroup.pas:825`). Between those points nothing is dynamic: `checkOrderDone` re-sends the *same* slot
(`group_order.cpp:979-987`). On a pure translation the squared cost keeps everyone on their own index
(`formation_assignment.cpp:67-70, 156-168`), so the front row stays the front row. The "farthest/deepest slot first"
idea is a good rule (§4.5), but it is not in the code.

### 3.2 The "pushed groupmate takes over the pusher's slot" rule

- **Not in the current code [F].** Grep of `unit_interaction.cpp`, `group_order.cpp`, `unit_walk.cpp`: the only swaps are
  the tile exchange (`kDoExchange`, `unit_interaction.cpp:358-379, 639-693`) and the greedy solver's swap passes.
  A pushed member gets an aside tile (`getOutOfTheWay`, `:704-734`) and is later sent back to its own slot.
- **It existed in the removed `Flow` mode**: ADR-0013 pkt 9 "goal swap": member A, whose best tile is the goal of
  member B standing on it, takes B's goal and B gets A's; executed by swapping `group.members[i] ↔ [j]`
  (`docs/decisions/0013-flow-movement-mode.md:90-96`). Pkt 15 `flow2` used TSWAP between groupmates (`:140-151`).
  Both modes were removed in session 52 (2026-10-29), and their code is only in git history (`0013:3`, `0012:3`).
  ADR-0012 states the reason that stuck: "movement (paths, passing) is common to all units, without a squad-mode branch"
  (`docs/decisions/0012-alternative-movement-mode.md:3`). Deviations #25/#26 were removed and #44/#50 hold
  (`docs/design/deviations.md:24, 128, 141`).
- **Remake has no such rule [F]** (§2).

### 3.3 Does a goal swap look robotic in big squads?

[W] It can, and in two ways:
- **Conveyor effect.** Arrivals come from behind into a block of members already standing. Each arrival swaps goals
  with the stander in its way, and that stander then walks one slot deeper and may swap again. In a 10×10 block
  this makes a wave running through the rows (`0013:167` already records "the stander moves deeper, the newcomer
  takes his place"). Many such waves look like a belt, not like soldiers.
- **Same-tick shifts.** Swaps decided in one phase run in the same tick. `flow2` had to add "a tile left in this phase
  is busy until the next tick, so a row does not move at once" (`0013:143-144`). PIBT chains show the same effect.

What replaces, reduces or complements it:
- A depth-ordered slot claim (§4.5) removes most cases where an arrival needs a stander's tile, because the first
  arrivals go deepest. That **reduces** the need for swaps a lot.
- Time reservation (§4.1) cannot remove the case "my slot lies behind a mate who already stands", since a stander
  holds its tile forever. That case can only be solved by pushing (today) or by a swap.
- Verdict: keep the goal swap at most as a **rare, rate-limited complement**: only when blocked longer than a
  threshold, at most one swap per member per N ticks, a per-unit random delay, never for the leader. It is a
  *destination* rule, which the owner allows for soldiers; movement stays uniform. Leave it out of the first slice
  and add it only if M1b still shows shoving after the slot claim.

## 4. Techniques

### 4.1 Cooperative space-time reservation (WHCA*, SIPP)

- Cooperative A* / WHCA* (Silver, AIIDE 2005): each agent in turn plans in (x, y, t) against a reservation table of the
  plans before it. It is windowed (W steps) and re-planned every ~W/2. It is incomplete, and agents that have arrived
  block their tiles (`docs/research/tech-stack/group-movement-algorithms.md:29-31`).
- Our steps last 10/14 ticks and differ per type (`actor-model-comparison.md` §1.3), so unit time steps do not
  fit. **SIPP** (Phillips & Likhachev, ICRA 2011; `group-movement-algorithms.md:33`) plans over *safe intervals*
  per tile, with states (tile, interval) and the earliest arrival. It handles uneven durations without enumerating
  wait ticks. This is the right core for our grid [W].
- What a reservation means here: a unit holds tile X from the tick its step *into* X starts until the tick its step
  *out of* X starts. That is exactly today's occupancy (`unit_walk.cpp:517-529`). A diagonal also reserves its
  vertex for the step (`VertexOccupancy`, `unit_walk.cpp:304-309, 453-457`).
- Decentralised use (owner constraint): **each unit plans its own window when it is on a node**, against the
  intervals already reserved. First come, first served; a tie in the same tick goes by pool slot, which is today's
  update order. There is no central planner and no group plan.

### 4.2 Conflict resolution and priorities

- First-come priority with a re-plan when a plan breaks is the simplest and is decentralised. Rotating or "waited
  longest first" priority avoids starvation (Silver); our `interactionCount` is already a waited-ticks measure.
- **Occupancy stays the truth; reservations are advisory.** A step starts only if the tile is free now (today's
  check, `unit_walk.cpp:505-511`). A plan that broke (late, pushed, new order, fight, death) is released and
  re-planned. The ladder (push, exchange, dodge, side step) stays as the fallback for units without a plan and for
  surprises. This keeps Remake-pinned rows alive and limits the risk [W].
- Idle units have no plan: their tile is reserved [now, ∞) as *soft*, so the planner may route through it at the
  push cost, as now.
- Animals (`SteerAction`, one step at a time, `animal_steer.cpp:86`) reserve only their current step. That is the
  same mechanism with a window of 1, so no special case.

### 4.3 Determinism and save

- State that must be saved and hashed: the per-unit plan in `WalkAction`, for example `planTicks` (the start tick of
  each planned step, or the wait before it) for up to W steps, about 2W bytes. Plus the plan's tick base. `WalkAction`
  is visited for both save and hash (`unit.hpp:193-224`; `world_save.cpp:561-564`), so a new field means a schema
  fingerprint change and a save version bump (`world_save.cpp:57-73`).
- The reservation table is **derived** from the saved plans and rebuilt on load, like `UnitOccupancy` and
  `VertexOccupancy` (`actor-model-comparison.md:105-111`). It is never iterated for a decision. A unit releases its
  intervals by walking its own plan. Lookups may use an open-addressing map keyed by tile index, because
  iteration order never matters.
- **Trap:** a cache that is not a pure function of saved state (e.g. a distance field computed at order time over
  the terrain *then*) diverges between a continued game and a loaded one, once terrain changes. ADR-0013 hit this:
  pure-function caches plus a passability epoch (`0013:62-64`; rejected deferred rebuild, `:161`). Any field used
  by the new rules must follow the same rule.
- RNG: start delays and tie-breaks draw from `moveRandom(id)` (`unit_interaction.cpp:188-195`), never from the
  table's state.

### 4.4 CPU and memory (hundreds of units, 1024² map) [W]

| Item | Estimate |
|---|---|
| SIPP window W=8 steps on an 8-grid | ~100-300 expanded states per plan, ~30-150 µs |
| Re-plans | every ~W/2 steps (≈40-56 ticks); 500 moving units → ~10-12 plans/tick → 0.3-1.8 ms per 100 ms tick |
| Order spike | 200 units ordered in one tick → 200 plans (6-30 ms) on top of today's 200 A*; spread by the start stagger (§5) |
| Table | 500 units × 8 intervals × 16 B ≈ 64 KB; per-tile head index 4 MB dense or ~100 KB sparse |
| Congestion layer (variant 1) | 1 B/tile = 1 MB at 1024²; K ±1 updates per step start |
| Depth-ordered slot claim | O(n²) per order; optional bounded Dijkstra (node limit) for path-aware depth |

The long-range route stays today's A* (the window follows it, so the window's heuristic is the distance to the
route point at the window's end). The cost does not grow with the length of the walk.

### 4.5 Slot assignment

| Rule | Crossing | Arrival order | Local? | Notes |
|---|---|---|---|---|
| Today: min Σ (octile)², Hungarian | squared cost can cross on a rotation; none on a translation | ignored | global | Remake parity (`KM_Hungarian.pas:457-462`) |
| min Σ octile (not squared) | straight segments never cross (triangle inequality) [F, classic] | ignored | global | loses Remake's "many short moves" |
| **Depth-ordered greedy claim** | few crossings: front units go deep, rear units stay near | **yes** | **local**: each member claims in turn | owner's "farthest slot" intuition |
| Sort by projection on the travel axis | none on open ground | yes | local | equals the row above when depth = projection |

Proposed claim [W]: depth of a slot = its distance along the approach (projection on the vector from the members'
centroid to the order tile; optionally path distance from a bounded Dijkstra seeded at the members, for corners).
Members claim in order of their own distance to the order tile, nearest first, ties by slot index. Each takes the
**deepest free slot**, ties by the smallest lateral offset to itself. The leader keeps slot 0 (as Remake). The result
is saved as today (the order of `members` plus `orderTile`), so no new state. On a pure translation it gives the same
rows as today; it differs around corners and on turns, where it is a visible change (deviation). The global optimum's
advantage is invisible to the player in the common case, so the owner's "local" preference costs nothing [W].

### 4.6 Multiplayer lockstep

Everything above is integer, ordered by slot and tick, with per-unit RNG streams, so it fits lockstep. The only
lockstep concern is tick time: a peak on big orders must stay well under the tick budget on the slowest client, so
the start stagger is also a CPU measure. No new commands are needed.

## 5. Variants (each against the owner's constraints)

Common to all: the **depth-ordered slot claim** (§4.5), one slice, `group_order` plus `formation_assignment` only. It
does not touch movement, so it fits "destinations only" and comes first. Each variant needs a deviation entry
overriding #44/#50 (`deviations.md:24, 141`). Tests pinned to Remake timing will move: `tests/sim/interaction_test.cpp`,
`push_test.cpp`, the mission determinism hashes and the two `knownBug` scenarios.

### V1 "Lanes": congestion-aware routing (spatial reservation, no time)

Each walking unit marks the next K tiles of its own route in a derived congestion layer (+1 on plan, −1 as passed).
`unitPenalty` adds cost per mark, so a unit planning later routes beside earlier ones, not through them. Members then
spread into parallel lanes around a corner, and they still queue in a true one-wide gap. The layer is rebuilt on load
from `route` and `routeIndex` (`unit.hpp:160-161`), so there is no save change.
- Local agent: high. Every unit plans alone against others' visible intent, first come first served; it is the same
  for citizens, soldiers and animals (an animal marks one tile).
- Robotic risk: members planned in the same tick in slot order form a neat fan of lanes. Avoid it with a start delay
  of 0-3 ticks per member from `moveRandom(id)` and a small per-unit random tie-break in A*. Both are
  deterministic.
- Fixes C1, and with the slot claim C2. Leaves C4/C5 at chokepoints.
- Size: 2 slices (layer and penalty; then tuning with M1b). Risk low-medium: path shapes and the Remake
  tie-break shape change.

### V2 "Windows": time reservation (SIPP window) for every moving unit

V1's slot claim, plus each unit on a node plans a W-step window along its route against the interval table and
reserves it. Occupancy stays the truth, and the ladder is the fallback (§4.2). Followers know when the tile ahead
frees, so they slow down or take a side lane instead of stopping and counting to 10.
- Local agent: high (own plan, first come; no group planner). Same mechanism for all units, animals with W=1.
- Robotic risk: perfect spacing. Followers arrive exactly one step behind, like a conveyor, and units released by
  the same interval start in the same tick. Avoid it with the per-unit start stagger, W varied by id (e.g. 6-9),
  and a random choice among equal-cost windows; also allow a 1-2 tick slack so plans are not tick-exact.
- Fixes C1 (with V1's layer or the window), C4, C5 for planned units; C3 remains (standers are soft obstacles), so
  the slot claim and optionally the rate-limited goal swap (§3.3) handle it.
- Size: 4-6 slices (table + plan state + save bump; SIPP planner; execution/re-plan/release hooks; tuning;
  optional goal swap). Risk medium-high: save format, many timing anchors, release on every action change
  (62 writes of `unit.action` in 18 files, `actor-model-comparison.md:49-51`).

### V3 "Local resolution": PIBT-style steps replacing the ladder

Each unit on a node takes its best neighbour. A held tile is resolved at once by priority inheritance (ask the holder
to move, with backtracking), Causal-PIBT for asynchronous steps (Okumura et al., AAAI 2021). This replaces the count
thresholds.
- Local agent: one-step decisions, but chains of inheritance move several units as one decision.
- Robotic risk: high. Chains and rows step in the same tick (the `flow2` fix at `0013:143-144` shows it). It needs
  explicit staggering, and it replaces Remake's observable ladder as a whole.
- Size: 3-4 slices. Risk high: it is close to the removed `Flow` design (ADR-0013 pkt 8) and rewrites the
  interaction tests.

| | V1 Lanes | V2 Windows | V3 PIBT |
|---|---|---|---|
| Fixes | C1, C2 | C1, C2, C4, C5 | C2, C3, C4, C5 |
| Uniform for all units | yes | yes | yes |
| Local agents / robotic risk | high / low | high / medium | medium / high |
| Save change | none | plan field, version bump | small (priority) |
| CPU | negligible | ~0.3-2 ms/tick at 500 movers [W] | O(n)/tick |
| Slices | 2 (+1 slot claim) | 4-6 (+1) | 3-4 (+1) |
| Risk | low-medium | medium-high | high |

**Recommendation:** slot claim, then V1, measured with M1b. Go to V2 only if a corner or crowd still shows stalls
above the owner's target. V2 reuses the slot claim and the congestion layer (as its heuristic cost), so nothing is
thrown away. **Runner-up:** V2 directly. **Deciding reason:** C1 and C2 cause the jam in open ground and around
corners, and V1 removes both with derived state only, no save change, and the least disturbance to the
Remake-pinned ladder. Time reservation pays off mainly at true chokepoints, where a queue is unavoidable anyway.

## 6. Order with A1-A4 (`docs/status.md:56-59`)

- Slot claim: independent of A1-A4; it can go right after M1b.
- V1: touches the pathfinder cost and step start, not the action gate; it can go before A1.
- V2: needs one place where every walk ends or is replaced, to release its reservations. That is A2 ("one start
  point of each action, interrupts declared"). So A1 → A2 → V2. A3 is independent. A4 (step as action, route as
  controller) is not required: do V2 inside `WalkAction` first, and A4 later moves the plan into the route
  controller mechanically. Doing A4 first would rewrite the riskiest code twice.
- Proposed order: M1b → MV1 slot claim → MV2 lanes → measure → A1 → A2 → (MV3 windows if needed) → A3/A4 when
  needed.

## 7. What M1b must measure

Scenarios (no `sim` code; `tests/data/scenarios/`), each with the same seed run twice for a hash:

1. `squad_corner`: 4×5 (20 militia, 5 per row), order around a 90° mountain corner, slots out of sight of the start.
2. `squad_gap`: 4×5 through a 2-wide gap in a wall; and a 1-wide variant (true chokepoint, a queue expected).
3. `squad_crowd`: 4×5 crossing an idle 4×5 squad standing across the path; and crossing a stream of serfs on a road.
4. `squad_head_on`: two 4×5 squads swapping sides through a 3-wide corridor.
5. `squad_reform`: rotate 90° and 180° in place (tests the slot rule alone).
6. The existing `march_column_pass.json`, `march_mountain_detour.json` as anchors.

Metrics per scenario:
- Clear time: tick of `orderDone`/`onSlots` (exists; `scenario_expect_table.cpp:199-206, 494-514`).
- Longest stand of any unit (bisect `stallTicks`, `scenario_file.hpp:553-556`) and **number of stalls** (units
  standing ≥ 10 and ≥ 30 ticks while having a walk): needs a new read-out.
- Counts of pushes, exchanges, side steps, re-routes, pushbacks used (`group.pushbackCount`): needs a new
  read-out or event counter (not verified whether events exist for each).
- Path overhead: steps taken vs the static route length; reversals (a step back onto the previous tile).
- Robotic look: start spread (ticks between the first and the last member's first step) and the **peak number of
  members starting a step in the same tick**.
- Missing vocabulary is added first (CLAUDE.md, Tests); a metrics dump per scenario run is the cheapest form.

## 8. Not verified / open

- The real in-game length of Remake jams (Remake is never run); the anchors will be this sim's numbers.
- Whether event types exist to count pushes, side steps and re-routes in scenarios.
- The CPU figures are estimates; measure the planner on the poligon harness if V2 is chosen.
- The exact reason the owner dropped `Flow` beyond ADR-0012:3 ("no squad-mode branch") is not in the docs read.
