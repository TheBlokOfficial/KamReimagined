# Design note: economy G2, construction

Status: input to ADR-0018; review applied.

Stage G2 of phase 3 ([roadmap](../roadmap.md)): the player plans houses, roads, corn and wine fields, builders dig and
build them, houses unlock along the original tree. This note is the behaviour spec of the simulation: plans and
placement, builder assignment, the dig, build and repair tasks, site state, delivery of build wares, locks, commands and
save. The Build tab, cursors, markers, plan ropes and construction render are in the sibling note
[economy-g2-build-ui.md](economy-g2-build-ui.md). The G1 model (house with wares, tasks as explicit state machines,
logistics) is [ADR-0015](../decisions/0015-economy-g1.md) and [economy-g1-logistics.md](economy-g1-logistics.md).

**Sources.** Research reports in `docs/research/kam-remake/`: [assign](../research/kam-remake/economy-construction-assign.md)
(A), [road-field](../research/kam-remake/economy-construction-road-field.md) (RF, §4 delivery),
[house](../research/kam-remake/economy-construction-house.md) (H, §4 hit spots),
[placement](../research/kam-remake/economy-construction-placement.md) (PL, §4 objects),
[terrain-resources.md](../research/kam-remake/terrain-resources.md) Q7 (flatten),
[economy-house-data.md](../research/kam-remake/economy-house-data.md) §3 (unlock tree); current code:
[g2-code-map.md](../archive/recon/economy-recon/g2-code-map.md); owner decisions: deviations
[#34 and #35](deviations.md), session note `docs/archive/sessions/2026-11/2026-11-05-economy-g2-research.md`. Tick = 100 ms. Pointers
like "H 1.8" mean report H, finding 1.8. Type: Observable (the player can see it) or Internal (free to implement
differently).

## 1. Scope

| In G2 | Out of G2 (later hook) |
|---|---|
| house plans, field plans (road, corn, wine), placement checks | "revealed tile" placement rule: phase 4 (fog of war) |
| builder assignment, dig, build and repair tasks | build sounds: phase 5; the sim emits `PlanPlaced`, `PlanRejected`, `PlanRemoved` events instead |
| site state, delivery of build wares to sites and builders | thought bubbles: G4; the task tables mark the thought points |
| house locks and unlocks, commands, save | crop growth and grapes: G3 |
| the `builder` unit | AI auto-build; completion fog reveal (phase 4) |

## 2. Plans and placement

| # | Element | Design | Type |
|---|---|---|---|
| P1 | House plan | `Pool<HousePlan>` in `World`: `{hand, type, x, y, builder}`, `x,y` use the anchor convention of `House`. A plan has no lock, costs nothing, requests nothing (H 1.1, 1.12). Load check: `plan.builder == u` if and only if u's `BuildTask` targets that plan | Internal |
| P2 | Field plan | `Pool<FieldPlan>`: `{hand, kind Road/Corn/Wine, tile, builder}` | Internal |
| P3 | Tile index | Sorted sparse index tile to plan reference (house plans listed under each footprint tile) for "plan on tile" queries from placement, erase and render | Internal |
| P4 | Limits | No cap on plan count, no road required at plan time; a plan with no reachable builder stays Open (PL §1, §3 "Plan count") | Observable |
| P5 | House footprint test | Every footprint tile (4x4 plan, values 1 and 2) must pass the computed build predicate of P6 and the plan rules P7. Mines use P8 instead | Observable |
| P6 | Build predicate | Roadable (strict: no water, swamp, ice, lava, abyss), not a corn or wine field, lock None, inside inset 1, slope below 18 (`hpBuilding`), no Fenced/Digged/House lock in the 3x3 around, object absent or `canBeRemoved` (PL §1, §4). Slope: with corner heights TL,TR,BL,BR, sides and diagonals need `|diff| < limit`, except the right side (TR-BR) and the anti-diagonal (TR-BL), which allow `< 2·limit` | Observable |
| P7 | Plan rules | No own or allied field or road plan on the tile; no own or allied house plan on the tile or in its 3x3 (plans keep a one-tile gap). Plans of non-allies, units on the tile, an existing road and ownership do not block a house plan (PL §1) | Observable |
| P8 | Mine | Own ore rule (PL §1: ore terrain, horizontal mountain edge or corner rule), object absent or `canBeRemoved`, inset 1, no House lock in 3x3, lock None, slope below 25 | Observable |
| P9 | Road plan | Inset 0, roadable (strict), object not `allBlocked`, lock None, no road yet, slope below 25 (PL §2) | Observable |
| P10 | Corn and wine plan | Soil rule (`TileGoodForField`: strict-less corner rule), object not `allBlocked`, lock None, overlay not Road or Dig4, not already a field (F7), slope below 25. Same rule for both; no distance rule to farm or road. A different kind on an existing plan is refused (PL §2) | Observable |
| P11 | No cached Build bit | `Passability` gets no `Build` value; P6 is computed on demand from terrain, because only commands and the cursor need it | Internal |
| P12 | Same check at execution | The command runs the same check as the cursor; an invalid command is dropped silently and the sim emits `PlanRejected`. The accepted plan emits `PlanPlaced` (PL §1 "same pair runs on click and again") | Observable |
| P13 | Sim query | One sim query serves the UI and the command check, so one rule serves both: marker kind per tile for a candidate house plan (outline, entrance, block, block-entrance, block-mine; plus block on footprint tiles outside inset 1, PL §1 table). Neighbour marks come only from a failing footprint tile: in the terrain pass each of its 8 neighbours with a Fenced/Digged/House lock gets block (479, also for mines) and the first non-outline mark on a tile wins; then the hand pass (fog, own or allied field plan on the tile, own or allied house plan in the 3x3, which also marks that neighbour) replaces any earlier mark (Remake `KM_Terrain.pas:3048-3120`, `KM_Hand.pas:1881-1949`); validity of a field plan per kind (road, corn, wine); `planAt(tile)`; `houseAt(tile)`. `PlaceHousePlan{type,x,y}` carries the anchor as `House` uses it; the UI converts the cursor tile to the anchor with one shared footprint helper from the data module | Observable |
| P14 | Erase | `RemoveHousePlan` removes the issuing hand's plan covering the tile (any of the 4x4 cells) and frees its builder; `RemoveFieldPlan` likewise (a non-ally's plan can share the tile, P7). Started houses are not erased but demolished with `DemolishHouse` (R3). Finished roads and fields cannot be erased (PL §2 "Deleting") | Observable |
| P15 | Old content kept | A road planned over a corn tile wins (PL §2, house-placement.md:164, not re-verified); F1 phase 7 also erases the field registry entry (F7). A finished house overwrites the road under it (PL §1) | Observable |

Revealed-tile rule (PL §1 rule 3): one hook inside the P13 query, always true until phase 4 (fog of war); the UI has no fog check of its own.

## 3. Builder assignment

| # | Element | Design | Type |
|---|---|---|---|
| A1 | Builder unit | `builder` (id 9, `units.json`), a citizen without a home; idle means no task and standing. Idle builders stand, no wandering, no thought (A §2) | Observable |
| A2 | Job order | Repairs, house plans, house sites, then road, corn and wine plans ([#34](deviations.md)). Only idle builders are assigned; a builder never leaves running work for a higher-priority job | Observable |
| A3 | Cadence | Assignment runs for every hand in every tick ([#35](deviations.md)), right before logistics: after commands, sweep and the passability update; skipped when there is no idle builder or no job | Observable (latency) |
| A4 | Cost | Integer `100·max(dx,dy) + 41·min(dx,dy)`, plus 500 per builder already assigned to the site or repair. No path length. Unreachable targets excluded by `WalkConnect` area (O(1)) | Internal |
| A5 | Targets | Plan: the entrance tile (house plan) or the tile itself (field plan). Site and repair: cost to the house position, reachability to the tile below the entrance, then a walk to a hit spot (S12). Builders walk freely, not road-bound | Internal |
| A6 | Per-kind matching | J = jobs of the kind, W = idle builders. If J > W: builders in unit-pool slot order each take their cheapest job at once. Else: jobs in pool slot order each take the nearest idle builder. Ties go to the lower pool slot. This closes the ADR-0015 TODO on slot ties; it differs from Remake (which scans sites backwards) only after slot reuse (A §2) | Internal |
| A7 | Caps | House plan and field plan: one builder. Site and repair: `maxBuilders` of the house type (S18) | Observable |
| A8 | Eligibility | A plan is a job while Open. A site is a job only while S17 holds. A repair is a job while the house is Done, damaged and the repair flag is on (R1) | Observable |
| A9 | Randomness | Stateless `RngKey` ([ADR-0002](../decisions/0002-simulation-core.md), ADR-0015 §6): domain "work", subject = unit, nonce = tick, salt = purpose (hit spot, exit tile); one stream per key, several draws from it. Assignment itself uses none | Internal |

## 4. Site: dig and build

A site is a `House` in a build state, so delivery targets, damage, `destroyHouse` and `houseAt` keep working.

| # | Element | Design | Type |
|---|---|---|---|
| S1 | State | `House` gets `BuildState {Fenced, Wood, Stone, Done}`, `progress` (int), `entranceHadRoad`. Delivered build wares live in `wareIn[0]` (wood) and `wareIn[1]` (stone) while the state is not Done; delivery arrival stays on the G1 path; both are cleared on completion before the normal input demands start (L2). Mission-placed and loaded old houses are Done. All fields in `visit` (save and hash) | Internal |
| S2 | Lock life | Plan: no lock. Builder arrives at the entrance: plan closed, House created Fenced, footprint locked `Fenced` (walkable for all). Each dug tile gets `Digged` (impassable except to the digging builder). At the start of the first hit in state Stone all footprint tiles become `House`: the fence disappears (H 2.6, 4.7). Completion also sets `House` on all tiles, for a type with `stoneCost = 0`. A unit still on the footprint at the switch is moved to the tile below the entrance (S22) | Observable |
| S3 | Locks and index | `TileLock` gains `Fenced` and `Digged`. The load invariant `housesMatchTerrain` becomes: Fenced/Digged/House on a tile if and only if it lies in the footprint of a house in the matching state: Fenced: every footprint tile Fenced or Digged; Wood: all Digged; Stone, Done: all House. `houseAt` works through all three locks; its linear scan stays until profiled | Internal |
| S4 | Start | Phase 0: walk to the entrance tile. On arrival, if P5 still holds the plan closes and the site appears (stay 2 ticks); if it no longer holds the plan is removed (`PlanRemoved`); a builder cancelled before arrival leaves the plan Open if valid. Builder death while walking reopens the plan (H 1.5, 1.6; A §1) | Observable |
| S5 | Dig order | Footprint cells in the order top-left to bottom-right, taken from the end: bottom-right first, top-left last. Cell = `(X + K - 3, Y + I - 4)` for row I and column K in 1..4 of the 4x4 plan (H 1.7) | Observable |
| S6 | Dig per tile | Walk to the tile (the digging builder walks over its own site's Digged tiles: the A* of the dig and walk-out walks takes a passability predicate that adds them to `Walk`, no new passability layer; if the tile became unreachable the task ends and the site stays unfinished, H 1.8), 11 ticks swing without terrain change, then 3 x 11 ticks each with one flatten, the third with two. 44 work ticks and 4 flattens per tile | Observable |
| S7 | End of tile | Lock `Digged`, all objects on the tile removed, entrance tile gets a Road overlay (record `entranceHadRoad` before), next tile (H 1.9) | Observable |
| S8 | Flatten | In integers per call on tile (X,Y): average of up to 12 vertices (the 4 corners of the tile always, the 8 outer ones only where all 4 surrounding tiles are inside the map and not iron, gold, lava, abyss or custom terrain); `avg = round_half_even(sum / n)` (as Delphi `Round`); on each of the 4 corners where elevation is allowed (no adjacent tile with House lock; Fenced and Digged do not block; vertices on the right and bottom map edge are an exception, Q7 step 3), `h' = round_half_even((avg + h) / 2)`. After the change, for the 3x3 tiles around: a tile that was walkable but fails the walking slope test (limit 25, P9) is flattened recursively (depth 32, from depth 16 ignoring the elevate rule). Passability, walk-connect and light updated through the dirty rect (Q7) | Observable (shape), Internal (rounding) |
| S9 | Walk-out | After the last tile the builder walks to a free 8-neighbour of its tile: candidates are walkable, diagonal-legal, lock None or Fenced; one stream (salt = its tile), one draw per candidate in neighbour order; `score = 4000·free + 100·pushable + below(200)`, highest wins, fallback the tile below the entrance. The site becomes `Wood` and both demands open (wood = `woodCost`, stone = `stoneCost`) when the walk-out ends (task end), not when it starts (H 1.11, 1.12, 4.9) | Observable |
| S10 | Death on walk-out | Same as S9: the site goes live at once if the builder dies or the task is cancelled during the walk-out (H 1.12, A §1) | Observable |
| S11 | Cancel or death while digging | Before the walk-out the Fenced site is demolished: no rubble, tiles unlocked, entrance road removed unless `entranceHadRoad`, overlay Dig3 left on the tiles (H 1.13). `DemolishHouse` on a Fenced site does the same (R3, S21) | Observable |
| S12 | Hit spots | The 4-neighbour cells just outside the footprint, one candidate per footprint edge, facing toward the house; kept if walkable for the builder; list built once per task. Corners and notches may give the same cell twice, duplicates kept so the odds match Remake. Pick at task start and after every 5 hits: drop own cell and unreachable cells, then one random pick; empty list ends the task and the builder is idle (H 4.1-4.4) | Observable |
| S13 | Hit cycle | Per hit about 12 ticks: 5 wind-up, the hit at the start of the 6-tick swing, 1 tick stay. 5 hits per spot, then a new spot. Ticks per hit are pinned by the measured scenario (H §Open 2); the nominal 5+6+1 stays until then | Observable |
| S14 | Progress | 5 per hit, 50 per ware (10 hits). A ware is taken from `wareIn[0..1]` at the first hit of each 50-progress band (band started = `progress % 50 != 0`), as progress arithmetic with no separate reserve counter. Wood strictly before stone | Observable |
| S15 | Phases | `Wood` until `progress = woodCost·50`, then `Stone`; `Done` at `(woodCost + stoneCost)·50` (H 2.3) | Observable |
| S16 | HP | While building `HP = max(progress - damage, 0)`; a Fenced site is destroyed by any damage (MaxHealth 0). `MaxHealth = (woodCost + stoneCost)·50` (H 2.1, 2.12) | Observable |
| S17 | Eligibility, dry run | A site is a job only while it holds a ware of the current phase in `wareIn`, or the current 50-band has started. A builder whose site runs dry ends its task at the next check and goes idle; a delivery makes the site eligible again (H 2.5) | Observable |
| S18 | Builders per site | Several builders share one progress counter, speed scales with their number. `maxBuilders` per house type moves to `houses.json`: barracks 12; inn, marketplace, school, stables, store, town hall 10; gold mine 3; iron mine 4; coal mine, fisher, quarry, watch tower, woodcutters 6; all others 8. Remake values, not verified for the original (A §2) | Observable |
| S19 | Abandon | Any phase: the task ends at once when the house is destroyed, Done or out of wares (H 2.11) | Observable |
| S20 | Completion | State `Done`; `Locks.houseCreated` unlock (K3); the house input demands begin; the normal worker search sees the house; `wareIn[0..1]` and the build demands are zero (asserted); damaged with repair on gives a repair job at once; non-choppable non-field objects blocking the two diagonal tiles left and right of the tile below the entrance are cleared (H 2.13, 2.15). Fog reveal and the `HouseBuilt` script event are later hooks. Construction events (site opened, ware demand opened or closed, builder demand added or removed, site destroyed) set the logistics change flag of [deviation #31](deviations.md) | Observable |
| S21 | Destroying a site | Delivered wares are lost. `Stone` and `Done` leave the Dig3 overlay on every footprint tile and rubble (objects 68-73) on each tile whose 2×2 block with its left and upper neighbours is all footprint (H 2.17); `Wood` leaves nothing but Dig3 on the entrance where the dig laid its road (the road is removed); `Fenced` follows S11 (no rubble, tiles unlocked, Dig3 overlay left). Repair switches off (H 2.16; A §1) | Observable |
| S22 | Units on the footprint | The dig never waits for bystanders (H 4.8). A non-builder on a freshly Digged tile steps off by the S9 filter and score (salt "push"), staying if there is no candidate; its walk planning treats its start tile as passable, nobody enters. At the switch to House lock (S2) a unit still on the footprint is moved to the tile below the entrance. Unverified in Remake: the user checks it in game | Observable |

Thought points for G4: builder walking to a plan, site or field (hammer from assignment to the end of the task); road and wine builder waiting for the ware (stone or wood thought).

## 5. Road, corn and wine tasks

One builder per tile, the builder stands on the tile. Tick counts are those of RF §1. A phase writes its tile
state when it starts and its tick count is how long the builder then stays, so the finished tile appears at the
start of the last 5-tick phase, 5 ticks before the totals below (scenarios `build_road_work`, `build_corn_field`,
`build_wine_field`).

| # | Element | Design | Type |
|---|---|---|---|
| F1 | Road | Walk to the tile. Phase 1 (11 ticks): lock `RoadWork`, plan closed, demand 1 stone with importance High4 on the builder. Phase 2 (11): overlay reset, Dig1. Phase 3 (11): Dig2. Phase 4: wait for the stone in 30-tick loops (stone thought, G4). Phase 5 (11), phase 6 (11, Dig3), phase 7 (11, Dig4, flatten on the tile, corn/wine/grass object on the tile removed). Phase 8 (5 ticks): overlay Road, WalkRoad and walk-connect update, `killByRoad` objects removed, lock released. 7·11 + 5 = 82 ticks of work after arrival; a stone handed over during phase 3 cuts that phase short (F9), so a serf already waiting (5-tick retries) gives about 61 to 66 ticks | Observable |
| F2 | Road completion | Objects with `killByRoad` (table in `assets_src/objects/map_objects.json`, rules `map_object_rules.hpp`) on the sides and on 2x2 corners surrounded by road are removed at completion (RF §2; PL §4) | Observable |
| F3 | Corn | Phase 1: lock `FieldWork`, plan closed, no ware. Phase 2: 10 hits x 11 ticks; hit 2 overlay reset, hit 6 corn/wine/grass object removed and Dig1, hit 8 Dig2. Phase 3 (5 ticks): terrain tile 62, overlay cleared, field registered with age 0, lock released. About 115 ticks | Observable |
| F4 | Wine | Phase 1 (48 ticks): lock `FieldWork`, plan closed, overlay reset, demand 1 wood (High4). Phase 2 (24): Dig1. Phase 3 (24): Dig2. Phase 4 (30): overlay reset, terrain 55, no grapes (G3). Phase 5: wait for the wood in 30-tick loops. Phase 6 (88): work. Phase 7 (5): field registered as Wine, lock released; a tile left half-dug (terrain 55) is not a field and can be planned again (F8). 48+24+24+30+88+5 = 219 ticks when the wood arrives after phase 4; wood handed over during phase 4 ends it at once (F9), so the true minimum is 48+24+24+88+5 = 189 plus the elapsed part of phase 4 | Observable |
| F5 | Locks | `RoadWork` and `FieldWork` are new `TileLock` values: walkable, not buildable, not plannable (no Build, MakeRoads, field plan). Same style as Fenced and Digged | Internal |
| F6 | Plan closing | The plan closes at arrival and cannot be removed after. Before arrival: `RemoveFieldPlan` frees the builder, who goes idle, nothing changed on terrain. A tile that became invalid ends the task silently (plan closed if no longer valid, else reopened). Builder death while walking reopens the plan if still valid (RF §3) | Observable |
| F7 | Field registry | Sorted sparse map tile to `{kind Corn/Wine, age}`, saved and hashed. Filled by mission import (`SET_FIELD`, `SET_WINEFIELD`) and by builders. It is the source of truth for "is a field" in placement; crop objects stay the visual stage until G3 unifies them. Every writer writes both: mission import, F3/F4 completion, and as removers the road (P15) and the house dig (S7). Load check: each entry has its crop object (or the init-wine terrain). G3 item: the double source | Internal |
| F8 | Death after arrival | The plan is not reopened. Lock released, ware demand removed, the dig overlay (and for wine terrain 55) stays; the tile can be planned again, which resets the overlay. Owner decision, as in Remake (RF §3) | Observable |
| F9 | Ware hand-over to the builder | A ware already handed over is consumed (no refund). The serf waits 5 ticks and retries while the builder is before the wait phase; once the builder has started the dig2 swing (road phase 3, wine once the init-wine phase of 30 ticks has started) the hand-over is accepted, ends the current swing at once and work resumes. Faithful to Remake (RF §2). A clean "wait for phase 4" would skip the stone thought only; the faithful quirk is chosen | Observable |

## 6. Repair

| # | Element | Design | Type |
|---|---|---|---|
| R1 | Flag | Per-house `repair` flag, default off, set by `SetRepair`. Not automatic. A house is a repair job while Done, damaged and the flag is on (H 3.1, 3.4) | Observable |
| R2 | Task | Same builders, hit spots, cycle and `maxBuilders` as building; each hit repairs 5 HP, damage floored at 0; no wares, free. The task ends when the house is undamaged, the flag is off or the house is destroyed (H 3.5-3.8) | Observable |
| R3 | Demolish | `DemolishHouse` destroys a site or a house; a Done house leaves rubble, a site as in S21 (Fenced as in S11). Repair switches off (A §1) | Observable |

## 7. Locks

| # | Element | Design | Type |
|---|---|---|---|
| K1 | State per hand | `unlocked[29]` and `lockMode[29]` with `{Default, Blocked, Granted}`; Store unlocked at start. Effective: Default gives the unlocked flag, Blocked never, Granted always (PL §3). Saved | Observable |
| K2 | Plan check | `PlaceHousePlan` for a type that is not effectively unlocked is dropped like any invalid command. Remake has no such check on the command path, only the disabled build button; the player cannot tell the difference | Internal |
| K3 | Unlock | When a house of type X is created (built or placed by a mission) every house type with `releasedBy = X` becomes unlocked, permanently, also if X is destroyed. A plan alone unlocks nothing. Tree: Store to School, Inn; School to Woodcutters, Quarry; Woodcutters to Sawmill; Sawmill to Barracks, Coal mine, Farm, Fisher, Gold mine, Iron mine, Marketplace, Weapon workshop, Vineyard; further in [economy-house-data.md](../research/kam-remake/economy-house-data.md) §3. `releasedBy` per type goes to `houses.json` | Observable |
| K4 | Mission | `ctBlockHouse` sets Blocked (overrides unlock and grant), `ctReleaseHouse` sets Granted, `ctReleaseAllHouses` sets Granted for all (PL §3) | Observable |
| K5 | UI | Locked slots look the same for both reasons (PL §3); the UI reads the effective flag | Observable |

## 8. Logistics hook

| # | Element | Design | Type |
|---|---|---|---|
| L1 | Demand | Build demands of a site and of a builder have importance High4: strictly above Norm, importance before cost (L7, L10 of the G1 logistics note). Builder demand is 1 ware, site demand is `woodCost` wood and `stoneCost` stone, all single-ware demands (RF §4) | Observable |
| L2 | Counters | Site demand reuses the house demand slot counters: slot 0 wood, slot 1 stone while the state is not Done, then the real input slots; it keeps `destroyHouse`, `deliveriesMatchHouses` and save on one path. Safe because total demand equals `woodCost + stoneCost` and Done needs all of it consumed, so at Done both slots have `open = inTransit = wareIn = 0` (asserted, S20). All slot-to-ware lookups (logistics, arrival, `destroyHouse`, `deliveriesMatchHouses`) go through one function where the build state wins over the type's row, including Store and Barracks, whose finished demand is unlimited stock by ware id. The house panel shows a site page, never `wareIn` as inputs | Internal |
| L3 | Target | `Delivery` gets `EntityId<Unit> targetUnit` beside `target`, exactly one set (save check). The builder's demand state (ware, open or in transit) lives in its `BuildTask`; logistics walks the hand's units in slot order, filtered by a waiting `BuildTask` (no extra list in the save); `deliveriesMatchHouses` is extended to units | Internal |
| L4 | Pair validity | Site: a road route from the offer's tile below the entrance to the site's tile below the entrance (`WalkRoad` area, O(1)). Builder: valid when some tile within radius 1 of the builder is walkable and in the offer's `Walk` area, not the builder's own tile (RF §4) | Observable |
| L5 | Carrier to a site | Walks to the tile below the entrance (to the entrance tile when a digging builder stands there), no entering, turns to the door and hands over in the tick he arrives (ware leaves his hands and appears on the site together), then stands 1 tick. Last legs are free walking | Observable |
| L6 | Carrier to a builder | Walks within 1.42 of the builder, re-walks if the builder moved more than 1.5, then a 5-tick hand-over | Observable |
| L7 | Builder death | The builder's demand is removed; a serf carrying the ware abandons the delivery per the G1 rule | Observable |
| L8 | Destroyed site | Open deliveries to it close; delivered wares are lost (S21) | Observable |

## 9. Data, save and commands

| # | Element | Design | Type |
|---|---|---|---|
| X1 | Commands | Appended to the `Command` variant and to the codec, never reordered: `PlaceHousePlan{type,x,y}`, `RemoveHousePlan{x,y}`, `AddFieldPlan{kind,x,y}`, `RemoveFieldPlan{x,y}`, `DemolishHouse{house id}`, `SetRepair{house id, on}`. Applied in the command step; the owner is the issuing hand, and `DemolishHouse` and `SetRepair` are dropped when the house belongs to another hand. Explicit add and remove instead of Remake's toggle, so two clicks in one tick cannot race; the UI keeps the toggle feel | Internal |
| X2 | Events | `PlanPlaced`, `PlanRejected`, `PlanRemoved` for later audio and the UI | Internal |
| X3 | Task | New `UnitTask` alternative(s) appended: one `BuildTask` with a kind (house dig, house build, repair, road, corn, wine) and an explicit phase state machine with ticks-left, like the G1 tasks. Hooks into `updateUnit` after `updateDeliver` | Internal |
| X4 | Data | `houses.json` gains `maxBuilders` (S18) and `releasedBy` (K3); costs come from `houses.dat` through the existing importer | Internal |
| X5 | Save | `kWorldSaveVersion` bump without migration. In `visit` (so save and hash): both plan pools, field registry, house build fields, lock arrays, builder task, new `TileLock` values and overlays. Reload invariants: `housesMatchTerrain` (S3), plan index rebuilt on load, not saved | Internal |
| X6 | Tick order | Builder tasks run in the units phase (progress changes on hits there), site state and demands in the houses phase, assignment after commands, sweep and passability update, before logistics (A3) | Internal |
| X7 | Mission import | Mission-placed finished houses flatten their area at map start and clear objects in it (Q7 first exception). Open check for the implementation mapping slice: whether our mission import does this (`original_map.cpp:208` → `insertBuiltHouse`); if not, it becomes a G2 slice | Observable |

## 10. Tests

Critical tests written with the implementation slices: determinism (same seed and commands give the same state hash,
with builders working), save and load in the middle of digging and of building, codec round trip for the six new
commands, the `houses.json` transform for `maxBuilders` and `releasedBy` (real-data test with `KR_KAM_REMAKE_DIR`).

Scenario tests for the review session, as files in `tests/data/scenarios/` ([ADR-0017](../decisions/0017-scenario-expectations.md)):

1. Dig ticks and order: 44 work ticks per tile, bottom-right first (S5, S6).
2. Wares to progress: 50 per ware, wood before stone (S14, S15).
3. Single-builder build ticks, from the measured hit cycle (S13).
4. Two builders on one site (S18).
5. Run dry and resume on delivery (S17).
6. Road, corn and wine ticks and overlay stages (F1, F3, F4).
7. Plan removal before and after arrival (F6, S4).
8. Builder death mid-dig (S11), on the walk-out (S10), after arrival on a field (F8).
9. Placement rules (P5-P10) including the one-tile gap and the road that does not block.
10. Unlock chain (K3).
11. Job order of [#34](deviations.md): repairs, house plans, house sites, then fields (A2).

Numbers and edge cases to pin inside these scenarios (design review):

12. Progress: a house of 4 wood and 3 stone takes 70 hits; HP after 3 hits is 15 (S14-S16). The lock switches to `House` at the start of the first hit in state Stone, not when `progress` reaches `woodCost·50` (S2). A band counts as started when `progress % 50 != 0` (S17).
13. Slope: 17 passes and 18 fails on a plain side; 35 passes and 36 fails on the right side and the anti-diagonal (P6). A road plan under a house plan is accepted, an own road plan on the tile is refused; a house plan one tile from a fence is refused, two tiles away accepted (P6, P7).
14. A plan with no road and no reachable builder stays Open (P4).
15. Walk-out: the demands open N ticks after the last flatten, N = the walk-out length (S9). The site going live, completion, a builder demand added or removed and a site destroyed each set the logistics change flag, so a gated pass sees them (S20).
16. Road, corn, wine: 82, about 115 and 219 ticks after arrival (F1, F3, F4); a wine tile left half-dug is not a field and can be planned again (F4, F8). Road over a corn tile also removes the registry entry (P15, F7).
17. A serf arriving during road dig2 finishes the road without phase 4 (F9).
18. Locks: `ctBlockHouse` overrides a grant (K4).
19. Commands: `DemolishHouse` and `SetRepair` on another hand's house are dropped; `RemoveHousePlan` and `RemoveFieldPlan` touch only the issuing hand's plan (X1, P14).
20. Consistency: over a grid of positions the marker query (P13) is all-OK exactly when `PlaceHousePlan` is accepted (P12, P13).
21. Pair validity of a builder: some walkable tile within radius 1 of the builder, not its own tile, in the offer's `Walk` area (L4).

A separate measured scenario pins the ticks per hit. Vocabulary to add first: plan commands in scenarios, expectations
on build state and progress, overlay and terrain tile at a tile, the field registry, lock state at a tile.

## 11. Open

1. **`maxBuilders` original values.** Remake values are used (S18); the original is unverified.
2. **Per-id `canBeRemoved` and `allBlocked`.** The values live only in `mapelem.dat`; a tool run over the install must dump them. Until then P6, P9 and P10 are not testable with real ids (PL §4).
3. **Mission-placed finished houses.** The importer check of X7, in the implementation mapping slice.
4. **Exact hit ticks** (S13), by the measured scenario, a separate slice.
5. **Hand-over quirk** (F9): the faithful rule is kept; the clean wait would be a deviation of up to 11 ticks per road.
6. **Flags:** the builder facing and animation frames of Work1 and Work2 (RF §Open).
