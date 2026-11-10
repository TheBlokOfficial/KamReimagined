# Economy construction: road, corn field, wine field (worker tasks)

Source: `D:\Projekty\kam_remake_ref` (r16397 behaviour). `UTB` = `src/units/tasks/KM_UnitTaskBuild.pas`, `TER` = `src/terrain/KM_Terrain.pas`, `HC` = `src/hands/KM_HandConstructions.pas`, `DEL` = `src/units/tasks/KM_UnitTaskDelivery.pas`. Tags: **Obs** = observable in game, **Int** = internal.
Changelog check (`Changelog.txt:17-60`): the unreleased entries (terrain connectivity after brushes, animals blocking diagonals) and the r16397 list do not touch road/field/wine building. No finding is superseded.
Overlay sprites, dig stages: see `tile-overlays.md`. Serf delivery to a unit/site: see `economy-delivery-task.md`.

## 1. Phase machines

Tick = one game tick (10/s). "Action N" = `SetActionLockedStay(N, anim)`, the worker idles N ticks on the spot; the next phase runs when the action ends. The task starts only after a worker is assigned a plan (`HC:1273-1297`, closest idle worker by bid). Phase 0 in all three: walk to the tile itself (`SetActionWalkToSpot(fLoc)`, `UTB:231,376,516`) with the build thought. **Obs**: the worker stands ON the target tile, not beside it. Facing is never set in these tasks, so it keeps the walk direction (**Int**, inference; animation frame data not checked).

### Road (`UTB:218-291`), stone required

| Phase | Ticks | Anim | Terrain / state effect |
|---|---|---|---|
| 0 | walk | walk | thought build |
| 1 | 11 | Work1 | tile lock `tlRoadWork`; plan closed (point of no return); stone demand added (1, once, `diHigh4`) |
| 2 | 11 | Work1 | overlay reset, then dig1 |
| 3 | 11 | Work1 | dig2 |
| 4 | 30, repeated | Work1 | **wait for stone**, thought stone; fires script event "road digged" once |
| 5 | 11 | Work2 | thought off (runs after serf delivers) |
| 6 | 11 | Work2 | dig3 |
| 7 | 11 | Work2 | dig4; `FlattenTerrain` on/around tile; corn/wine object on tile removed |
| 8 | 5 | walk (stay) | `SetRoad` (overlay = road, owner set), objects killed by road removed, lock released |
| 9 | done | | |

Minimum duration with stone already there: 11x7 + 5 = 82 ticks after arrival (phase 4 skipped or shortened, see Q2). **Obs**.

### Corn field (`UTB:503-543`), no ware

| Phase | Ticks | Anim | Effect |
|---|---|---|---|
| 0 | walk | | |
| 1 | 0 | walk | lock `tlFieldWork`; plan closed |
| 2 | 10 actions x 11 = 110 | Work1 | action counter `fPhase2` 1..10 (phase advances after the 10th). Hit 2: overlay reset. Hit 6: corn/wine/grass object removed, dig1. Hit 8: dig2 |
| 3 | 5 | walk (stay) | `SetField(corn)`: terrain plowed, overlay cleared, field age 0; lock released; thought off (thought stays "build" until now) |

Total about 115 ticks. **Obs**. (`fPhase2` is a generic second counter, `KM_Units.pas:57`; `UTB:528-531,542`.)

### Wine field (`UTB:363-435`), wood required

| Phase | Ticks | Anim | Effect |
|---|---|---|---|
| 0 | walk | | |
| 1 | 48 (12x4) | Work1 | lock `tlFieldWork`; plan closed; overlay reset; wood demand added (1, once, `diHigh4`) |
| 2 | 24 | Work1 | dig1 |
| 3 | 24 | Work1 | dig2 |
| 4 | 30 | Work1 | overlay reset; `SetInitWine`: tile becomes plowed-soil terrain 55, owner set, fences updated, no grapes yet; thought wood; script event "winefield digged" once |
| 5 | 30, repeated | Work1 | **wait for wood**, thought wood |
| 6 | 88 (11x8) | Work2 | thought off; demand flag cleared (runs after delivery) |
| 7 | 5 | walk (stay) | `SetField(wine)`; lock released |

Minimum with wood present: 48+24+24+30+88+5 = 219 ticks. **Obs**. (`TER:2422-2430,3377`.)

## 2. Wares, terrain, passability

| Item | Road | Corn | Wine | Tag |
|---|---|---|---|---|
| Ware | 1 stone | none | 1 wood (`wtTimber`) | Obs |
| Requested | phase 1, on arrival (not at plan time) | - | phase 1, on arrival | Obs; `UTB:241,388` |
| Worker waits | phase 4 loop (30 ticks), after dig2 | - | phase 5 loop, after the init-wine terrain swap | Obs |
| Demand priority | `diHigh4` | - | `diHigh4` | Int |
| Consumed | at hand-over by the serf (`WareConsumed`, `DEL:520`), not on completion | - | same | Obs/Int |

Serf-to-worker hand-over (`DEL:499-513`): the serf walks to the worker, and if the worker is still before the wait phase (road phase <4, wine phase <5) the serf waits 5 ticks and retries. On hand-over it sets the worker phase +1 and resets his action to 0 ticks, so work resumes at once. **Int**, quirk: road wait phase is reached once phase 3 has been *started* (counter incremented at its end of `Execute`), so a serf arriving during the 11 ticks of phase 3 can skip phase 4 (no stone thought, no "digged" script event). Inference, not run.

Terrain state per phase **Obs**:

| Moment | Road | Corn | Wine |
|---|---|---|---|
| Plan placed | plan marker only (no terrain change) | same | same |
| Worker arrived | tile locked (`tlRoadWork`), still walkable, not buildable, not road-plannable | `tlFieldWork`, same | same |
| Digging | overlay dig1, dig2, [wait], dig3, dig4 | dig1 at hit 6, dig2 at hit 8 | dig1, dig2, then overlay removed and terrain 55 (bare soil) |
| Done | overlay = road; `tpWalkRoad` added; passability + walk-connect refreshed (`TER:2410-2419,2401-2407`) | plowed terrain, stage 0; no object | terrain 55, grape object appears later (not by the builder); the grape object blocks diagonal moves, so walk-connect is recomputed with the diagonal flag (`TER:2406`) |

Lock effect on passability (`TER:3773-3813`, `4852-4863`, `1275-1284`): `tlRoadWork`/`tlFieldWork` keep `tpWalk` (units may cross), but remove `tpBuildNoObj`, `tpBuild`, `tpMakeRoads`; `CanAddField` for road needs `tpMakeRoads` (no lock, not already road); corn/wine need soil, no blocking object, no lock, no road-like overlay, no existing field, walkable slope. Lock/unlock refreshes a 3x3 passability rect (tree planting is blocked next to locked tiles to the top-left). **Int**.

Road side effects: roads erase corn/wine/grass objects on the tile (phase 7) and, at completion, objects marked kill-by-road on the sides and on 2x2 corners fully surrounded by road (`TER:3309-3339`). **Obs**.

## 3. Interruptions

The plan is "closed" when the worker reaches phase 1 (`CancelThePlan`, `UTB:239,384,522`; list entry cleared `HC:421-431`). From then the player has no plan to remove and no other worker can take the tile.

| Event | Before phase 1 (walking) | From phase 1 on |
|---|---|---|
| Player removes plan | `HC:562-575`: assigned worker task cancelled, entry closed. Worker stops, goes idle. Nothing was changed on terrain. Obs | Not possible; plan is gone, the tile is locked and digging proceeds. Obs |
| Tile becomes invalid (other plan/house/road, lock) | `WalkShouldAbandon` (`UTB:207,352,492`) checked every tick: task ends, plan not reopened if `CanAddField` false (closed), else reopened. Obs | Not checked at all; work finishes. Int |
| Worker dies / task cancelled | Destructor: plan reopened if still valid (another worker takes it) else closed (`UTB:182-191,332-338,476-482`). Obs | Plan is not reopened. Lock released (`tile lock` flag), ware demand removed (road, wine). Dig overlay and, for wine, the init-wine terrain stay as they are. Obs |
| Worker can be dismissed/cancelled | Only while phase-1 <= 0 (`UTB:140-144`) | No (dismissal waits) |
| Unit standing on the tile | Not tested anywhere in these tasks or in `CanAddField`; units do not block planning or work. Worker himself stands on it. Not verified further. Int | same |

Refund and leftovers:
- Ware already handed to the worker is consumed (counted as `WareConsumed`); there is no refund if the worker then dies. A serf still carrying the ware when the demand is removed abandons the delivery (see `economy-delivery-task.md`). **Obs/Int**.
- Road, human player: a worker dying after phase 1 leaves the half-dug tile (overlay dig1..4), no plan, nothing rebuilds it. AI with `AutoBuild` re-adds a road plan if the worker dies with phase <9 (`UTB:194-197`), only when the plan id was already -1. **Obs/Int**.
- Nothing found in `TER` that clears a leftover dig overlay later (grep of `toDig*` shows only `IncDigState` and house-dig code). Not exhaustively verified; a later road/field plan on the tile resets the overlay (phase 2 road; phase 1 wine; hit 2 corn). **Int**.
- Wine worker death after phase 4 leaves the tile as init-wine terrain 55, owned, with no field; whether it counts as a field tile for a later plan is not checked (`TileIsWineField` not read).

## For the design

G2 must keep:
- Worker walks onto the target tile, work happens on it; the plan becomes uncancellable once the worker arrives.
- Ware (stone for road, wood for wine) is requested on arrival, not at plan time. The worker digs first, then waits at a fixed phase, so the dig overlay is visible before the ware arrives.
- Tick budgets: road 7x11+5 = 82 (+ wait), corn 110+5, wine 219 (+ wait); dig overlay sequence per table in Q2; road becomes road at the end of phase 8; corn at the end of its 10 hits.
- Locked tile stays walkable but not buildable or plannable.
- Reopen the plan when the worker dies/aborts while walking; abandon silently when the tile became invalid.
- Corn needs no ware.

Open questions:
- Facing and animation frame counts of Work1/Work2 (11 ticks per action may be one cycle or part of it); read from assets, not from code.
- Hand-over timing quirk (serf arriving while phase 3 runs). Faithful, or a clean "wait until phase 4"?
- Leftover dig after worker death: kept as in Remake, or cleaned (visible deviation, goes to `deviations.md`)?
- `diHigh4` priority meaning and who wins ware competition with houses: see `economy-delivery-task.md`; not repeated here.
- `FlattenTerrain` (`TER:4472`) was not read; its effect on heights and passability needs a separate look if heights are modelled.

## 4. Ware delivery to sites and builders

Paths: `HL` = `src/hands/KM_HandLogistics.pas`, `D` = `src/units/tasks/KM_UnitTaskDelivery.pas`, `TER` = `src/terrain/KM_Terrain.pas`. Changelog top section (r16397+) has nothing changing these rules.

| Target | Validity check (`HL:1217-1226`) | Tag |
|---|---|---|
| Site (`Loc_House`, no completion needed) | `RouteCanBeMade(offerHouse.PointBelowEntrance, site.PointBelowEntrance, tpWalkRoad)`: both tiles must be road-walkable and in the same road `WalkConnect` component (`TER:4088-4103`) | Obs |
| Builder / soldier (`Loc_Unit`) | `RouteCanBeMade(offerHouse.PointBelowEntrance, unit.Position, tpWalk, 1)` (`HL:1223-1225`): walk passability from the tile below the offer's entrance to some walkable tile within radius 1 of the unit in the same `tpWalk` component (`TER:4107-4152`); the unit's own tile need not be walkable. No road needed at the store door or at the unit; road only for house-to-house (`HL:1218-1220`, `HL:1541`, `HL:1800-1811`) | Obs |
| Cost (bid) | Site: `tpWalkRoad` offer to site's below-entrance (`HL:1541-1544`); unit: `tpWalk` to unit position (`HL:1559-1561`) | Int |

Answers:
- **Site needs a road link.** Its below-entrance tile must be road and connected by road to the offering house's below-entrance. A site with no connected road gets nothing. Obs. The entrance tile itself becomes road when the builder digs it (phase 6, `UTB:742-743`); the tile below is not made road by the site. Int.
- **Road builder gets stone on a non-road tile.** Yes. The check is `tpWalk` only, the offer house just needs a walkable below-entrance (no road) with a walkable connection to the builder's neighbourhood. The same holds for a wine builder (wood). Obs.
- **Carrier destination, site** (`D:459-470`): phase 5 walks to the below-entrance tile with tolerance 1.42 (may stop diagonal), phase 6 re-walks to exactly the below-entrance tile, or to the entrance tile (tolerance 1.42) if a builder stands below with `BuildHouse` phase >= 1. Last legs are free walking via normal pathing (not road-bound), the earlier leg runs on roads because of the pair check. Obs/Int.
- **Carrier destination, unit** (`D:490-498`): walks to within 1.42 of the unit; if the unit moves > 1.5 away before hand-over, walks again. Free walking, `tpWalk`. Obs.
- **Importance is strict.** Bids below the best importance are skipped (`HL:561`, `1716`), ties compared by cost only (`HL:2364-2367`: importance first, then lower cost). Site and builder demands are `diHigh4`, the top level (`HL:32`; `UTB:241,388,637-638`). Only gold to schools (`diHigh1`) and food to inns (`diHigh3`) are overridden (`HL:1164-1171`). Obs.
- **Demand shape.** `AddDemand` with count N creates N separate single-ware demands (loop `HL:1136`): a site makes wood-cost and stone-cost demands (`UTB:637-638`), a builder one demand of count 1 (`UTB:241,388`). Int.

Not verified: how `WalkConnect` classes treat the locked site footprint tiles, and whether placing a site next to a road ever auto-extends it.

## 5. Objects removed by road, corn and wine tasks

`KRE` = `src/res/KM_ResMapElements.pas`. No changelog entry after r16397 touches this. Only the `WineOrCorn` flag matters for the tasks; `CanBeRemoved` and `AllBlocked` are not read by them.

| Task / moment | Removed | Predicate | Tag | Source |
|---|---|---|---|---|
| Road phase 7 (after dig4, before the road exists) | object on the tile | `WineOrCorn` only (flag from the map-elements file; known: wine 54-57, corn 58-59; "grass" is only the code comment, ids not checked) | Obs | `UTB:277-278`, `KRE:18` |
| Road phase 8 (after `SetRoad`) | see the kill-by-road rule below | `KillByRoad` | Obs | `UTB:283` |
| Corn hit 6 of 10 (with dig1) | object on the tile | `WineOrCorn` only | Obs | `UTB:529-530` |
| Corn phase 3 (`SetField` stage 0) | object 58 or 59, if still there (already gone by hit 6) | `Obj` is 58 or 59 | Int | `TER:3397-3405,3422` |
| Wine phases 1-7 | nothing; `SetInitWine` sets terrain 55 only. The final `SetField(wine)` writes object 54 over whatever stands there | none; overwrite | Obs/Int | `TER:2422-2430,3454-3456` |

**Rubble and other objects.** Rubble 68-73 and any other non-`WineOrCorn` object (trees, stones, bushes) survive the road and corn tasks. Rubble is not `WineOrCorn` and has `KillByRoad` = never (table index 68-73 are 0, `KRE:107-123`). The road overlay stays under it. A wine field replaces it by object 54 (`TER:3456`). The 'every `canBeRemoved` object' reading is wrong for r16397. Whether placement can allow a road on such a tile is outside this slice (`CanAddField`).

**Kill-by-road (Q3).** The table `OBJ_KILL_BY_ROAD` is hardcoded by object id (`KRE:107-123,141`): 0 never, 1 `kbrNWCorner`, 2 `kbrWest` (`KRE:11`). The existing text is right in substance; the precise rule (`TER:3309-3339`), T = tile of the object:
- West: object on T is removed when T and T-1 (x) both have road. Candidates after building road R: T = R (if R-1 is road) and T = R+1 (if R+1 is road).
- Corner: object on T is removed when T, (x-1), (y-1) and (x-1,y-1) are all road. Candidates: T = R, R+(1,0), R+(0,1), R+(1,1).
- Both rules remove the object on the tile T, which can itself be a road tile, including R. Obs.
