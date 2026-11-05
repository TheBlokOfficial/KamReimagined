# Construction jobs and builder assignment (KaM Remake r16397)

Sources: `src/hands/KM_HandConstructions.pas` (HC), `src/hands/KM_Hand.pas` (H), `src/units/tasks/KM_UnitTaskBuild.pas` (TB), `src/houses/KM_Houses.pas` (HS), `src/common/KM_Points.pas` (P) in `D:\Projekty\kam_remake_ref`. Changelog top section (`Changelog.txt:17-21`, unreleased after r16397): terrain connectivity, replay, animal fixes only; **no finding below is touched by later entries**. Delivery of wares: see `economy-delivery-task.md`.

## 1. Job lists and life cycle

Four job lists plus one worker list per hand (HC:175-210). Entries live in index-stable arrays; a freed slot (empty) is reused by the next add (first free index), because workers hold the index (HC:514, 258-274).

| List | Entry | States | Observable |
|---|---|---|---|
| House plans | type, loc, status, worker | Open, Taken, Empty | Internal (HC:43-51) |
| Field plans (road, corn, wine) | loc, type, status, worker | Open, Taken, Empty | Internal (HC:91-96) |
| Houses being built | house ref, count of workers assigned | present until done/destroyed AND 0 workers | Internal (HC:18-27) |
| Repair | house ref, count assigned | same | Internal (HC:148-154) |

**House plan to house (Observable).** Plan Open, then Taken when a worker is assigned (HC:791-796). Worker walks to the house entrance (TB:702). At phase 1 the plan is closed and the real house (site) appears (TB:706-709). Worker then digs/flattens each cell of the 4x4 build area (flatten x4, 11-tick work swings, tile locked "digged"), then walks out (TB:726-756). Only after the worker walks away is the site added to the "houses being built" list and the wood and stone demands created at `diHigh4` (TB:633-638). So one worker only does the terrain; building starts afterwards with any worker(s). Delivery of wares starts only then (Internal, consequence).

**Plan cancelled by player** (H:1338-1350, HC:827-843): if a worker is Taken on it, its task is cancelled; plan closed. Observable: plan vanishes at once. No wares involved: plan has no wares. If worker is already digging (plan already closed at phase 1), the player removes the site by demolishing the house instead.

**Plan unreachable/blocked while walking (Observable):** `CanPlaceHouse` false on arrival, or task destroyed before start: plan is closed and stats "plan removed" if the spot is no longer valid, else re-opened for other workers (TB:615-624, 650). Worker died while walking: plan re-opened (same code path).

**Worker dies or task ends while digging (Observable):** the site is demolished if the worker still was needed (`fHouseNeedsWorker`), "no mechanics to resume" (TB:626-630). If worker was already on the walk-out step, the site proceeds as complete-flatten without him (TB:633-640, 754-755).

**House site destroyed / completed:** entry removed in next UpdateState only when no workers are assigned to it (HC:332-339, "e.g. stuck on their way"). Builders walking to it abandon when destroyed, complete, or `CheckResToBuild` is false (TB:831-834).

**Wares on destroyed site (Observable).** Delivered build wares are lost: `Demolish` does not return them, and notes they were irreversibly consumed upon delivery (HS:750-751). Rubble is left (HS:765-767). Entrance road is removed and dig overlay left if state was no-glyph/wood (HS:770-777). Repair is switched off on destroy (HS:769). Stats of wares in progress (HS:1808-1813): supply wood/stone are Byte counters per site, capped to the cost.

**Field plans (Observable).** Added by player (`AddField`, HC:515-537), status Open. Task: walk to tile, then on phase 1 the plan is closed (the job "can no longer be cancelled", TB:211-215, 239) and, for **road**, a stone demand of 1 is made on the worker itself (TB:241); worker digs (3 swings), waits at phase 4 repeating 30-tick work until the serf brings stone (TB:256-264), then finishes road (TB:265-287). Cornfield and winefield tasks are the same shape (TB:329-500; not read for wares). Removal by player: worker cancelled (if any), slot closed (HC:562-575). If the plan is invalid on arrival, it is closed; otherwise reopened when the worker's task dies unstarted (TB:182-191). Tile lock is released on task destroy (TB:178-180).

**Repair (Observable).** House joins the repair list when repair is on and it is complete and damaged (HS:1366-1373; also HS:1267, 1308). Worker builds in strokes of +5 repair (HS:1334-1339, TB:1000). Removed when not damaged / repair off / destroyed and 0 workers (HC:1068-1079). Task abandons on same conditions (TB:957-962).

**Worker died (Internal):** removed from worker list in next UpdateState (HC:1178-1185); its job is reopened (fields, plans, TB destructors) or its assigned count decremented (HC:324-328, 1061-1064; TB:819, 950).

## 2. Matching rules

**Worker pool (Internal):** all builders of the hand (added on creation/training, H:508-509, 555-556). Only `IsIdle` workers are candidates: no task and a non-locked Stay action (units HC:1248, `KM_Units.pas:2428-2431`). Reachability: `CanWalkTo(target, 0)` (Internal).

**Cost (Observable-ish; Internal formula).** `GetLengthDiag` = max(dx,dy) + 0.41 * min(dx,dy) (P:273-284), Single. No path length, no travel time.

| Job kind | Target point | Cost | Cap |
|---|---|---|---|
| House plan | plan loc | diag | 1 worker (status Taken) (HC:708-727) |
| Field plan | tile | diag | 1 worker per tile (HC:389-407) |
| House site | site position (not entrance) | diag + assigned * 5 (`BID_MODIF`) | MAX_WORKERS per type (HC:226-234, 277-302) |
| Repair | house position | diag + assigned * 5 | same MAX_WORKERS |

MAX_WORKERS (HC:226-234): barracks 12; inn, marketplace, school, stables, store, town hall 10; goldmine 3; ironmine 4; coal mine, fisher, quarry, watchtower, woodcutters 6; the rest 8. (Remake data; "todo move to gRes.Houses", not asserted for original KaM.)

**Site eligibility.** A site is a job only if `CheckResToBuild`: in wood phase, wood supply > 0 or reserve > 0; in stone phase, stone > 0 or reserve > 0 (HS:1655-1663). Without delivered wares, no builder is sent; a worker on a site that runs dry stops and returns to the pool (TB:833). Reserve: one ware gives 10 hits (50 units / 5 per hit) (HS:1240-1252). Hits come in 5 per spot, then a random new spot around the house (TB:894-899, 858).

**Two strategies per kind (Internal, HC:1396-1404).** Let W = idle workers, J = available jobs (open plans/fields; sites with wares; all repair houses). If W*J = 0, nothing. If J > W: iterate workers in list order, each idle worker takes its lowest-cost job immediately (so later workers see updated counts/status). Else (J <= W): iterate jobs in index order, each takes the nearest idle worker. Ties: first minimum found wins (strict `<`); sites scan the list backwards, so higher index wins ties (HC:287). Not optimal matching (Hungarian dismissed).

**Priorities between kinds (Internal order, Observable consequence).** Remake order: repairs, house plans, fields, house sites (HC:1414-1417). Original KaM order was plans, fields, sites, repairs; Remake deliberately moved repairs first (HC:1406-1413). **Remake deviation from original.** Since each kind consumes idle workers in turn, a free builder goes to a plan before a field before a site.

**Priority set by player:** none found in HC; no per-site priorities. Repair toggle exists (`BuildingRepair`).

**Idle behaviour (Observable).** Worker with no task stands (Stay 20 ticks repeatedly), no thought bubble (`KM_Units.pas:1053-1056`). No wandering. Thought hammer shown from assignment to the end.

## 3. Timing and randomness

| Fact | Source | Tag |
|---|---|---|
| Hand UpdateState runs constructions + deliveries only when `tick mod handCount = handID`, i.e. each hand assigns once per N ticks (N = number of hands, staggered) | H:2115-2120 | Internal (Observable as latency: up to N ticks, 100 ms each; with 1 hand every tick) |
| Order in a hand tick: unit groups, base (units), houses, fog, then constructions, then deliveries, then AI | H:2107-2123 | Internal |
| Constructions: house-list cleanup, repair-list cleanup, dead workers removed, then Assign: repairs, plans, fields, sites | HC:1389-1417 | Internal |
| Assignment itself has no randomness; random only for the stand spot around a house (`KaMRandom`) | `KM_Units.pas:1016`, TB:858 | Internal, must be deterministic RNG |

## For the design

**G2 must keep (Observable):**
- Plan placed, then nearest idle builder digs the site alone (one per plan), site appears when he starts; wares requested only after flattening is done.
- Sites accept several builders (per-type cap), but a builder only goes to a site that has wares in hand for the current phase; one ware = 10 hits of 5 per spot.
- Field plans: one builder per tile; road needs 1 stone delivered to the worker while he waits.
- Distance is straight-line (diag, 0.41 factor), +5 per builder already on a site; unreachable targets excluded.
- Removing a plan frees the builder; destroyed site loses delivered wares; worker death during digging demolishes the site, and a worker dying on the way reopens the job.
- Idle builders just stand.

**Open questions (for the user / original research):**
1. Remake repairs-first order is Remake's deviation; original order is plans, fields, sites, repairs (per HC comment only, unverified in original).
2. Is the staggering `tick mod handCount` observable enough to reproduce (G2 can assign every tick or every N)?
3. MAX_WORKERS per type: original value unverified.
4. Tie break by list index (adds order-dependence): G2 needs a stable key (job id).
5. Cornfield/winefield wares and exact digging timings (TB:329-500) not read here.
