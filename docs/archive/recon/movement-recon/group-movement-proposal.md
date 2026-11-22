# Group movement into formation: design proposal

## 1. Core idea

Treat the order as **unlabeled (anonymous) MAPF with a one-shot assignment, executed by a time-independent local rule**:

1. **On order issue:** generate slots, compute integer distance fields, solve one **min-cost assignment on squared path distance** (CAPT / SCRAM style).
2. **Per tick:** each soldier that finishes a step takes one step down its guidance field, using the **TSWAP** rules (Okumura & Défago, ICAPS 2022 / AIJ 2023). If the next tile holds a groupmate already on its slot, **swap goals instead of pushing**. If a waiting chain loops back on itself, **rotate the goals** along the loop.
3. **Strangers** get a small escalation ladder: wait, push, exchange, local detour, stall.
4. **A progress monitor** ends the order cleanly when no progress is made any more.

Why TSWAP fits: it is complete for unlabeled MAPF on any graph. It is *time-independent*: it needs no synchronized turns and stays correct under arbitrary delays. That matches asynchronous 10/14-tick steps and strangers that stop at random. It needs no space-time search, and its per-decision cost is O(1) amortized.

## 2. Evaluating the raised ideas

**"Take my slot instead of pushing me."** This is correct, and it is exactly the TSWAP goal-swap rule. Between interchangeable units, a push or a physical swap is *never* better than a goal swap: it produces the same tiles at lower cost and without a backward step. The idea needs a restriction, though. Swap goals only when the blocker **is on its own goal**, or when the blocker is part of a detected wait-cycle (then rotate). If goals were swapped freely between two moving units, the pair could trade goals back and forth (livelock). TSWAP's proof relies on this restriction. Physical exchange steps stay useful only for the **commander**, who is labeled, and for **strangers**.

**"Front soldiers take the farthest slots, via squared cost."** This is also correct, and the reason is precise:
- If all paths enter the formation through a common entry e, then D(u,s) = a_u + c_s, where a_u = dist(u,e) and c_s = dist(e,s).
- Linear cost Σ(a+c) is the *same for every permutation*. Ties are then broken arbitrarily, which makes soldiers cross and block each other.
- Squared cost Σ(a+c)² = const + 2·Σ a_u·c_s. By the rearrangement inequality this is minimized by pairing the smallest a with the largest c: the front soldier goes to the deepest slot.
- In open space, CAPT (Turpin, Michael, Kumar, IJRR 2014) proves that minimizing the sum of squared distances gives non-crossing straight trajectories.
- Squared cost also penalizes stragglers, which pulls the result toward minimum makespan.

Caveat: on a grid this is a strong heuristic, not a guarantee. The SCRAM refinement (minimize the maximum distance first, then sum of squares; MacAlpine, Price, Stone, AAAI 2015) gives better makespan and is listed as an upgrade.

**A corollary that matters a lot:** a 90° or 180° turn in place needs almost no movement. The rotated block covers nearly the same tiles, so the anonymous assignment is close to the identity. Only the commander and the edge differences move; everyone else just turns to face. A labeled scheme would make the whole block march through itself.

## 3. Architecture

### 3.1 On order issue (bounded, ~1–40 ms per group)

1. **Slots.** Build the rotated block. Snap each slot on a blocked tile to the nearest walkable tile with a BFS ring search; ties go to a fixed direction order. Drop duplicates. Drop slots whose *connected component* (global `uint16` label map, 2 MB) contains no group member. Then re-add snapped replacements until #slots = #soldiers, or stop when no reachable tile is left. The commander's slot is fixed: front row, centre.
2. **Clusters.** Within the formation window W (bounding box plus a margin of about 4), split the slots into connectivity clusters. Normally there is 1 cluster; with a river or wall there are 2–3.
3. **Approach field F_c per cluster.**
   - Multi-source Dijkstra from the cluster's slots with integer costs 10/14 and no corner cutting. The values are then real travel ticks.
   - Use a bucket queue (Dial's algorithm). Settle nodes FIFO, iterate neighbours in a fixed order.
   - **Goal-bounded:** stop once every member's tile is settled, then extend by a margin of +160 cost. Store the stop radius R_c, a single integer.
   - Store the field in lazily allocated 16×16 chunks of `uint16` costs, with saturation and a rare `uint32` fallback. Typical: 20k–200k cells. Worst case on 1024²: ~1M cells, about 10–25 ms.
4. **Local slot fields L_s.** BFS/Dijkstra per slot, restricted to window W: 150 slots × ~1.5k–3k cells × 2 B ≈ 0.5–1 MB.
5. **Assignment cost.**
   - Unit u inside W: D(u,s) = L_s(u).
   - Unit outside W: trace u's descent along F_c until it enters W at entry tile e_u (O(path length), deterministic). Then D(u,s) = F_c(u) − F_c(e_u) + L_s(e_u).
   - D = ∞ if s is in a cluster u cannot reach.
   - Cost = D² as `int64`. Ties are broken lexicographically by (unit index, slot index): add an `(i·n+j)` epsilon in a scaled cost, or use stable pivoting.
6. **Solve.** Use Hungarian or Jonker–Volgenant (LAPJV) in integer arithmetic. For 150×150 that is ~3.4M basic ops, ≤5 ms. The commander is excluded and pinned to its slot.

### 3.2 Per tick (event-driven)

Only soldiers whose step finishes at tick t make a decision, so with 2000 soldiers about 170 decide per tick. Process ready units in a sorted list ordered by (group id, unit id). Never iterate hash containers.

**Guidance:** g(u) = L_goal(u) if u is in W, otherwise F_{c(goal)}(u). Both fields decrease strictly along their best edges.

**Decision for a soldier u that is not on its goal:**
1. **Pick the next tile v.** Among neighbours with the minimum g, prefer:
   - (a) the same direction as the last step (inertia; kills zig-zag between equal 10/14 mixes);
   - (b) then the fixed direction order.

   Check that the diagonal is legal: no corner cut, and no unit currently executing the crossing diagonal. That second check reads the step state of the occupants of the two orthogonal tiles.
2. **v is free:** reserve v and start the step.
3. **v holds a groupmate w that is on its goal:** swap goals (u gets v, w gets u's goal). w now moves on toward its new goal, deeper into the formation. u waits for v to free up. This is TSWAP rule 3.
4. **v holds a groupmate that is moving:** wait. It will vacate v.
5. **v holds a groupmate w that is waiting:** follow the "wants" chain u→w→… for up to 32 links.
   - If the chain returns to u, **rotate the goals** along the cycle. This is TSWAP's deadlock rule.
   - Otherwise wait.
   - **Equal-cost sidestep:** if some other neighbour v′ has g(v′) ≤ g(u), is free, and its g is minimal among the free neighbours, take it. This allows flow spreading without backward steps. Allow at most 1 consecutive sidestep.
6. **Commander blocked by a groupmate:** an exchange step with that groupmate. The groupmate keeps its goal and recovers within one step. The commander has top priority for exchanges.
7. **v holds a stranger:** go to §4.

**On its goal:** a soldier stands and faces the order direction. It reacts only to goal swaps and rotations.

### 3.3 On terrain change

The building event marks dirty chunks. For each group whose F_c or W intersects them, recompute the fields and slots (same procedure, same R_c). Recomputation is either immediate, or goes through a serialized, deterministic queue: at most K groups per tick, in group-id order. Meanwhile units treat new obstacles as occupied and wait.

If a slot becomes blocked, snap it again and run the assignment again for the unsettled units only. That is cheap, because n is small. The component labels are recomputed by a flood fill (~5 ms on 1024²; buildings are rare). An incremental update is an optional upgrade.

## 4. Strangers, head-on groups, and orders mid-march

**Escalation ladder** for a soldier u that wants tile v held by a stranger x:
1. **x is moving:** wait up to about 2 step durations.
2. **x is idle and pushable** (own player): push x. x steps to a free neighbour that is not u's next tile. It prefers tiles off u's field descent, then lower own-goal distance. If x has no free neighbour, run a PIBT-style inheritance chain with depth ≤ 4 (Okumura et al., IJCAI 2019 / AIJ 2022).
3. **Mutual head-on:** x is an own-player soldier whose next tile is u's tile. Make an **exchange step**. In a 1-tile corridor, two own groups then zip through each other one pair at a time. Every exchange moves both units forward, so no deadlock arises. If x is idle and pushing failed, an exchange is also allowed: x is displaced by one tile, which is acceptable.
4. **x is not pushable** (animal, worker, enemy) or the wait has expired: run a local detour. Use A* with node cap 512 and radius 8, with tiles held by strangers marked blocked. Serialize the found path, follow it, then rejoin the field.
5. **No detour:** wait with backoff (20, 40, 80 ticks), re-checking. After about 300 ticks without progress the unit becomes **stalled**.

**Two enemy groups head-on in a corridor** are unresolvable by movement alone. Both stall, and combat AI should engage instead. Movement stops cleanly, it never oscillates.

**New order mid-march:** steps in flight finish atomically. Discard the old fields and assignment and run §3.1 from the current positions. There is no history dependence.

**Joins and leaves:**
- **Join:** add one slot (the next one in row order) and assign the newcomer to the nearest free slot by D².
- **Leave:** remove the *last-row* slot. If that slot was occupied, give its unit the vacated slot (cheap). If the vacated slot was in the front, propagate a "vacancy shift": it is just goal reassignment along a chain of nearest units.

**Termination monitor (requirement 5).** Per group, track:
- the arrived count A;
- the best Φ = Σ g(u) seen so far.

"Progress" means A rises or Φ falls below its best. If there is no progress for T = 200 + 2n ticks, end the order. Units stop on their current tiles and release their reservations, and the leftover slots are reported unreachable. The order also ends when A + stalled = n.

## 5. Determinism, save and load

- All state is integer.
- Fields are a pure function of (terrain, slot list, R_c).
- Assignment ties are broken by indices, and units are processed in sorted order.

**Serialize:** the order (target, facing, row width), the snapped slot list, the goal per unit, R_c per cluster, per-unit step state (from, to, start tick), wait/backoff counters, the detour path, the monitor counters, and the terrain-recompute queue.

**Do not serialize** the fields: recompute them on load. They must be recomputed on terrain change *before* any unit reads them, so the in-memory field is always f(current terrain).

## 6. Requirements check

| # | Requirement | Met by | Not fully met |
|---|---|---|---|
| 1 | No formation march | Free march along F; formation forms only in W | – |
| 2 | Fast arrival | Fields measured in travel ticks; D² assignment lowers crossings and makespan; goal swaps mean no waiting on arrived units | No space-time planning, so merges at chokepoints are first-come; about 10–25% above optimal makespan in heavy corridors |
| 3 | Natural look | Strict field descent, so backward steps come only from pushes by strangers; direction inertia; goal swaps replace pushes | Units at merges idle briefly; units arriving early stand while others fill in (inherent) |
| 4 | No deadlocks | TSWAP completeness inside the group; corridor exchanges; strangers via timeouts | Mixed cycles with strangers resolve only by timeout, which costs visible waiting |
| 5 | Order always ends | Progress monitor; component check at issue | A pathological stranger can stall a unit for T ticks before the clean stop |
| 6 | Assignment invisible | Interchangeable units; HP ignored; commander fixed | – |

## 7. Costs

- **Per tick:**
  - Decisions: about 170 decisions × (8 neighbour reads + occupancy + occasional chain walk ≤ 32) ≈ 30–80 µs for 2000 soldiers.
  - Detour A* (≤ 512 nodes, ~20 µs): rare, capped by a per-tick budget.
  - Total: well under 0.2 ms in a typical battle.
- **Order issue (150 units):**
  - field 1–25 ms;
  - slot fields ≈ 2–4 ms;
  - descent traces < 1 ms;
  - LAPJV ≤ 5 ms.

  Typical total: ~5–10 ms. Worst case: ~40 ms.
- **Memory:**
  - Approach field: 2 B/cell over touched chunks, ~40 KB–2 MB per active group, freed when the order completes.
  - Slot fields: ≤ 1 MB per group.
  - Global: 2 MB component labels plus a 1024² occupancy/reservation grid (4 MB, unit index).

## 8. Failure modes and mitigations

- **Single-lane funnelling.** The field ignores congestion, so a wide group squeezes into one corridor even when a parallel one is equally good. Mitigations: the equal-cost sidestep. Upgrade: split the assignment over portals with min-cost flow and capacities.
- **Convoy waves at corners.** Diagonal and straight steps desynchronize the column. Mitigation: inertia tie-break, and allow a step into a tile whose occupant has *started* leaving (the reservation transfers at step start).
- **Bad entry estimate.** e_u is wrong when units come from several sides. The cost stays admissible and only quality drops. Upgrade: per-unit exact distances for units within 2× the window size.
- **Goal-swap ping-pong with a stalled groupmate.** Count swaps per unit pair, and forbid re-swapping the same pair within 1 step.
- **Large field on a huge maze map.** Use goal-bounded Dijkstra with an A*-style heuristic toward the group's bounding box (explores an ellipse, not a disk). Upgrade: HPA*/portal graph for orders across the map.
- **Terrain change storm.** Many buildings placed at once. The recompute queue has a budget and units wait meanwhile.

## 9. Alternatives (ranked lower)

1. **WHCA\* with a space-time reservation table** (Silver, AIIDE 2005). Gives better merge ordering, but costs more per tick and is fragile with asynchronous 10/14 timing and unpredictable strangers: reservations break constantly. It is incomplete, and it still needs an assignment. Possible later only as a short-horizon add-on at chokepoints.
2. **Pure flow field plus local steering** (Treuille et al. "Continuum Crowds", SIGGRAPH 2006; Emerson, "Flow Field Tiles", Game AI Pro 2013). The cheapest option, but with one unit per tile and 1-tile corridors it gives no completeness. Units jam into a nearest-slot free-for-all, and docking needs an assignment anyway. This proposal keeps its good part (the shared field).
3. **Optimal unlabeled MAPF via max-flow on a time-expanded graph** (Yu & LaValle, WAFR 2012; Ma & Koenig TAPF, AAMAS 2016). Makespan-optimal, but the graph is far too large for a 1024² map, assumes synchronous steps and a static world, and must be replanned whenever a stranger moves. Useful offline as a benchmark for the metrics harness.
4. **(Briefly) labeled PIBT or Push-and-Rotate** (Luna & Bekris 2011; de Wilde et al. 2013). Works, but throws away anonymity: more pushes, more backward steps, and visible reshuffles. TSWAP is its unlabeled counterpart.

## 10. Build order (expected value per effort)

**V1 (minimal):**
- slot snapping plus the component check;
- one approach field per cluster (no goal-bounding, no chunks yet: a full field is acceptable at first);
- window slot fields and the D² assignment with LAPJV;
- TSWAP execution: move, goal swap, wait, cycle rotation;
- commander exchange;
- strangers: wait, then push, then mutual exchange, then stall;
- progress monitor.

Measure with the metrics harness: completion tick, reversals, backward steps, idle ticks, stalls.

**Upgrades:**
1. Direction inertia plus the equal-cost sidestep. Tiny effort, large visual gain.
2. Local detour A* for unpushable strangers.
3. Goal-bounded chunked fields. Needed for memory and big maps.
4. SCRAM bottleneck pre-pass: binary-search the threshold, then D² over the admissible edges. Better makespan for scattered groups.
5. Terrain-change recompute queue and incremental component labels.
6. Portal-capacity flow split across parallel passages.
7. Short-horizon reservations at chokepoints for zipper merging. Only if the metrics show merge idling.
