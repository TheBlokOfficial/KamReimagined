# Design review: economy G2, construction (simulation)

Subject: [economy-g2-construction.md](../../design/economy-g2-construction.md) (uncommitted version, 2026-11-05), input to
ADR-0018. Criteria: contract, Notes "Design review". Sources: research A (assign), H (house), RF (road-field), PL
(placement), terrain-resources Q7, g2-code-map (7805f3f), ADR-0002 (tick order, RNG), ADR-0015, deviations #31, #34,
#35 (settled, not reopened). Remake code not read; our code spot-checked (`sim/house.hpp`, `sim/delivery.hpp`).

Result: **70 keep, 2 replace, 6 open.** "keep + fix" means the element stays and the note needs the stated correction
before the ADR.

## 1. Verdicts

| Element | Type | Verdict | Reason / proposal |
|---|---|---|---|
| P1-P3 plan pools, tile index | Int. | keep | Pools by slot are deterministic; index rebuilt on load (X5) keeps the save small. Add the load check `plan.builder == u ⇔ u's BuildTask targets that plan` (same style as ADR-0015 §4) |
| P4 no cap, no road | Obs. | keep | PL §3 "Plan count", §1 "Not checked at plan time". Pin: a plan with no road and no reachable builder stays Open |
| P5-P10 placement rules | Obs. | keep | Match PL §1, §2 rule by rule (inset 1/0, slope 18/25 with the 2·limit right side and anti-diagonal, 3x3 lock and plan gap, mine rule, field rule). Pin with scenario 9: slope 17 vs 18 on a plain side and 35 vs 36 on the right side; road under a house plan accepted; own road plan under it refused; plan one tile from a fence refused, two tiles accepted |
| P11 computed predicate | Int. | keep | Point (5). Callers are the command (once per command) and the cursor (≤ 16 tiles × 3x3 per frame); a cached `Build` bit would add 1 bit × 1M tiles and dirty-rect upkeep for every lock and object change, for no gain. Remake's cache exists for its AI scans, out of G2 |
| P12 same check at execution | Obs. | keep | PL §1 |
| P13 marker query | Obs. | keep | One function for UI and command removes the risk of cursor/command drift |
| P14 erase | Obs. | keep + fix | `RemoveHousePlan{x,y}` and `RemoveFieldPlan{x,y}` must act only on a plan of the issuing hand: a non-ally's plan can share the tile (P7), so "the plan covering the tile" is ambiguous |
| P15 old content | Obs. | keep + fix | Road over corn: F1 phase 7 must also erase the field registry entry (F7), else P6/P10 still see a field under a road |
| A1, A2, A3 | Obs. | keep | A §2; #34, #35 settled |
| A4 cost | Int. | keep | ×100 integer keeps Remake's order (`max + 0.41·min`, +5 per builder); O(1) area test is right for 1024² |
| A5 targets | Int. | keep | H 2.10, 4.10 |
| A6 tie-break | Int. (leak) | keep | Point (7). Integer costs make ties common (two sites at equal grid offset), but the player cannot see Remake's list order either; lower slot is stable, saved implicitly and equal across peers. The leak (differs from Remake after slot reuse, LIFO free list) is invisible as a rule. A creation counter would only matter for a bit-exact Remake replay, which is not a goal |
| A7, A8 | Obs. | keep | A §2, H 2.5, 3.4 |
| A9 RNG | Int. | keep + fix | ADR-0002 §5 allows one stream per `(domain, salt, subject)` per tick, several draws from it. S9 "one `RngKey` per candidate" should read "one stream (salt = exit tile), one draw per candidate in neighbour order" |
| S1 site fields | Int. | **replace** | Named alternative "full slot reuse": keep the build supply in `wareIn[0]` (wood) and `wareIn[1]` (stone) while not Done, drop `buildSupply[2]`. With L2 the delivery arrival path then stays the G1 one (increment `wareIn[slot]`), no branch; at Done both are 0 by construction (see L2). Identical observable behaviour. Cost: none; risk: the house panel must not show a site's `wareIn` as inputs (it shows a site page anyway, UI note) |
| S2 lock life | Obs. | keep + fix | Write the switch as "at the start of the first hit in state Stone" (H 2.6), not `progress > woodCost·50` (before that hit progress equals `woodCost·50`). Completion must also set `House` lock on all tiles, for a type with `stoneCost = 0` if any exists |
| S3 locks, invariant | Int. | keep + fix | Point (4). New values instead of reusing `House` are right: walkability differs (Fenced walkable, Digged builder-only). Spell the invariant: state Fenced: every footprint tile Fenced or Digged; Wood: all Digged; Stone, Done: all House. `houseAt` scan: keep until profiled (houses, not tiles, are the scan size) |
| S4 start | Obs. | keep | H 1.5, 1.6. Pin with scenario 7 |
| S5 dig order | Obs. | keep | `House::x,y` is Remake's house position (`house.hpp:26-28`), so H 1.7's `(X+K-3, Y+I-4)` applies unchanged. Pin bottom-right first |
| S6 dig per tile | Obs. | **open** | Digged is "impassable except to the digging builder" (H 4.7, Remake `tpWorker`). The note does not say how our mask-based `PassabilityCache` expresses this. Question: a new `Passability::Worker` mask with its own walk-connect (cost: one more connectivity layer on 1024²), or, recommended, no new mask: the dig and walk-out walks use A* with a predicate that adds the own site's Digged tiles to `Walk`, and "unreachable" (H 1.8) is that A*'s failure. Pin 44 ticks per tile |
| S7 end of tile | Obs. | keep | H 1.9 |
| S8 flatten | Obs./Int. | keep + fix | Q7. Missing for the implementer: `avg` rounding (half-even, as Delphi `Round`), the walking slope limit of the recursion test (25, P9), and the elevate exception for vertices on the right and bottom map edge (Q7 step 3). Integer half-even is fine (Q7 [I]) |
| S9 walk-out | Obs. | **replace** | Timing wrong against research: the site becomes Wood and the demands open at the **end** of the walk-out task (task destructor, H 1.12, A §1 "only after the worker walks away", Q7 "Faza 7 ... dopiero wtedy"), not when the walk starts. Fix: "when the walk-out ends, or the builder dies or is cancelled during it (S10)". Also missing: candidate filter (lock None or Fenced, walkable, diagonal-legal) and integer weights; proposal `score = 4000·free + 100·pushable + below(200)` (Remake 40 / 1 / 2·rand; jam meter dropped as we have none, enemy-tower filter deferred to combat economy). Pin: demand opens N ticks after the last flatten, N = walk-out length |
| S10, S11 | Obs. | keep | H 1.12, 1.13 (S10 consistent once S9 is fixed) |
| S12 hit spots | Obs. | keep | H 4.1-4.4, duplicates kept |
| S13 hit cycle | Obs. | **open** | Already flagged: the measured scenario fixes 12 ticks per hit (H §Open 2); ADR must list it as a separate slice |
| S14-S16 | Obs. | keep | H 2.2, 2.3, 2.12. Pin scenario 2: 4 wood + 3 stone house = 70 hits; HP after 3 hits = 15 |
| S17 dry run | Obs. | keep | Band started = `progress % 50 != 0`; write it so |
| S18 maxBuilders | Obs. | keep | Remake values (O2); real-data test of the JSON |
| S19, S21 | Obs. | keep | H 2.11, 2.16 |
| S20 completion | Obs. | keep + fix | Add the logistics change trigger: site going live (S9), completion (input demands), builder demand added or removed (F1, F4, L7) and site destruction must set the L14 dirty flag (#31), else a gated logistics pass misses them |
| S22 / O1 units on Digged | Obs. | **open** | Point (9), recommendation below (§2) |
| F1-F3 | Obs. | keep | RF §1. Pin scenario 6: road 82, corn ~115, wine 219 ticks after arrival, overlay stages per phase |
| F4 wine | Obs. | **open** | F4 registers the field as Wine at phase 4, F8 says a tile left after death at phase 5+ "can be planned again"; with P10 ("not already a field") both cannot hold. RF §3 leaves `TileIsWineField` after init-wine unread. Question: register at phase 7 (`SetField(wine)`, recommended, matches F8 and RF §1 phase 7), or at phase 4 and refuse re-planning? |
| F5, F6 | Obs./Int. | keep | RF §2, §3 |
| F7 registry | Int. | keep + fix | Point (6). Double source accepted until G3 if every writer writes both: mission import, F3/F4 completion, and the road (P15) and house dig (S7 removes objects) as removers. Add a load check: each registry entry has its crop object (or the init-wine terrain), so drift is caught in debug |
| F8 | Obs. | keep | Depends on F4 |
| F9 hand-over | Obs. | keep + fix | Point (8). Remake inference (RF §2, "not run"), but faithful costs one condition in an explicit state machine; the clean wait changes the road by up to 11 ticks and the stone thought, so it would be a deviation. Keep faithful; reword wine as "once the init-wine phase (30 ticks) has started". Pin: serf arriving during road dig2 finishes the road without phase 4 |
| R1-R3 | Obs. | keep | H 3.1-3.8, A §1 |
| K1-K5 | Obs. | keep | PL §3. Pin scenario 10 (Store → School → Woodcutters ...) and `ctBlockHouse` overriding a grant |
| L1 | Obs. | keep | RF §4 importance |
| L2 counters | Int. | keep + fix | Point (2). Reuse is safe because total demand equals `woodCost + stoneCost` and Done needs all of it consumed, so at Done both build slots have `open = inTransit = wareIn = 0`. Write this as an asserted invariant at completion. All slot↔ware lookups (logistics, arrival, `destroyHouse`, `deliveriesMatchHouses`) go through one function where the build state wins over the type's row, including Store and Barracks, whose finished demand is unlimited stock by ware id |
| L3 target | Int. | **open** | Point (3). House-or-unit target is right, but the note leaves open where the builder's demand lives and how logistics enumerates it (ADR-0015 §8 computes demand from house counters). Recommendation: `Delivery` gets `EntityId<Unit> targetUnit` beside `target` (exactly one set, save check); demand state `wareOpen/wareInTransit` in the `BuildTask`; logistics walks the hand's units in slot order filtered by a waiting `BuildTask` (builders are few, O(units of hand)), no extra list in the save; `deliveriesMatchHouses` extended to units |
| L4 pair validity | Obs. | keep + fix | RF §4: builder target is valid when some tile within radius 1 of the builder is walkable and in the offer's `Walk` area, not the builder's own tile |
| L5-L8 | Obs. | keep | RF §4, A §1 |
| X1 commands | Int. | keep + fix | `DemolishHouse` and `SetRepair` must be dropped when the house's owner is not the issuing hand (multiplayer: a peer could demolish another's house) |
| X2-X5 | Int. | keep | ADR-0015 patterns |
| X6 tick order | Int. | keep + fix | "build fields in the houses phase": say which fields change there; progress changes on hits in the units phase |
| X7 mission houses | Obs. | **open** | O4: does `original_map.cpp:208` → `insertBuiltHouse` flatten and clear objects (Q7 exception)? Mapping slice answers it |

## 2. Units on a freshly Digged tile (O1)

Recommendation: the dig never waits for bystanders (Remake has no such check, H 4.8). When a tile becomes Digged, a
non-builder unit standing on it gets the S9 step-off rule (free 8-neighbour with lock None or Fenced, same integer
score, RNG salt "push"); with no candidate it stays. Its walk planning treats its start tile as passable, so it can
always leave later; nobody enters. At the switch to House lock (S2) a unit still on the footprint is moved to the tile
below the entrance, so no unit ends a tick inside a House tile. Cost: one hook in the lock setter; risk low; observable
effect unverified in Remake, so mark it as such in the ADR and let the user check in game.

## 3. Numbers the implementer would miss (point 10)

Ticks per hit (S13, measured); flatten rounding, recursion limit and edge rule (S8); walk-out filter and weights (S9);
the Stone-lock trigger wording (S2); the band-started formula (S17); the builder pair radius (L4). Everything else has a
number or a data source.

## 4. Proposals

None for `deviations.md`: no element needs a visible change. Choosing the clean F9 wait instead would be one (small
impact, timing ≤ 11 ticks per road).
