# Ware hand-over timing: Remake vs ours

Pinned to `main` f0909eb. Static code reading only, nothing run or measured; "tick" = one sim update. N = tick in which the serf's go-in action finishes. Remake runs the task in the same UpdateState as the action's end (`KM_Units.pas:2667-2674`), so a phase starts in the tick the previous stay or action ended. Ours does the same through `updateUnit` order: action, then `updateWork/updateDeliver/updateBuild` (`unit_walk.cpp:303-334`), then step increment and `finishEntry` (`unit_walk.cpp:341-350`).

## 1. Taking a ware from a house output or store (Observable)

| Event | Remake | Ours |
|---|---|---|
| Serf finishes walking in, unit hidden | N (`KM_UnitActionGoInOut.pas:444-451`, `arActDone`) | N: `finishEntry` sets `insideHouse` at the end of the tick (`world.cpp:1141-1156`, called `unit_walk.cpp:350`) |
| Phase 2: house count -1 and ware in hands (`WareTakeFromOut` + `CarryGive`, same step) | N (`KM_UnitTaskDelivery.pas:383-386`) | **N+1** (`deliver.cpp:83-103`: `--wareOut` / `--stock`, `pickedUp = true`; carry from `carriedWareOf`, `snapshot.cpp:61-68`) |
| Stay inside | 5 (`:383`), phase 3 GoOut at N+5 | 5 (`kDeliveryStayTicks`, `unit.hpp:551`), `leaveHouse` at N+6 (`deliver.cpp:188-194`) |

**Mismatch M1 (Observable, 1 tick, unit still hidden).** The count on the house (panel and pile via `world_sprite_layer.cpp:226-227`) drops, and the ware is in hands, one tick after the serf vanished into the door. Remake does both in the vanish tick. Cause: `updateDeliver` runs before `finishEntry` in `updateUnit`, so it first sees `insideHouse` in the next tick; the in-house branch is keyed on `unit.insideHouse` (`deliver.cpp:83`). Likely side effect: the whole inside sequence (pickup, stay, exit) is shifted by 1 relative to Remake. Whether the shift was chosen on purpose (Q1 entry row comment `world.cpp:1138`) is unknown; the Q1 note only says the vanish tick matches.

## 2. Delivering into a production house or store (Observable)

| Event | Remake | Ours |
|---|---|---|
| Hidden inside | N | N (`finishEntry`) |
| Phase 7 locked stay 5 | starts N (`:421`) | starts N+1 (`deliver.cpp:100-102`, `InTarget`, 5) |
| Phase 8: `WareAddToIn`, `CarryTake` (ware leaves hands), demand closed, all same tick | N+5 (`:422-427`) | **N+6** (`deliver.cpp:219-246`: `wareIn`/`stock` +1, `closeDelivery` clears carry in the same tick) |
| Count and hands change together | yes | yes (same tick, verified) |
| Next order taken from inside | same tick (`TryDeliverFrom`, `:442-445`) | same tick (`takeOrderFrom` then `updateDeliver`, `deliver.cpp:243-245`) |
| No order: walk out starts | same tick N+5 (`SetActionGoIn gdGoOutside`, `:448`) | **N+7**: no order returns at `:246`; the free-carrier branch leaves the house in the next update (`deliver.cpp:42-45`) |

**M2 (Observable, 1 tick).** Count rise and ware leaving hands are one tick later than Remake, the same shift as M1. The count and hands do change together, so there is no relative gap between them.
**M3 (Observable, 1 tick, no-order case).** After a hand-over with no follow-up order the serf starts walking out one tick later than Remake (relative to the hand-over: +1 vs 0). Cause: `deliver.cpp:243-246` returns without trying `leaveHouse` in the hand-over tick. Uncertain how visible: he is hidden until the step out begins, and the door tile stays free.

## 3. Delivery to a construction site (confirm only)

| Event | Remake | Ours |
|---|---|---|
| Arrive at the tile below the door, face door, ware added to build, `CarryTake` | same tick (`:472-477`), phase 7 | same tick (`deliver.cpp:153-160`, `ticksLeft = 0`, recursive `updateDeliver`; hand-over `:219-237`) |
| Serf free | next tick (`SetActionStay(1)`, `:480`, task done at the following Execute) | same tick (`closeDelivery`, `:236`) |

Confirmed: ware leaves hands and lands on the site in one tick. Residual **M4 (Internal, 1 tick):** ours frees the serf in the hand-over tick, Remake holds him 1 tick. Visible only as the next order starting 1 tick earlier; not a hand-over gap.

## 4. Builder using wares from a site (Observable)

Remake: at phase 3 (the hit) `IncBuildingProgress` takes one ware from supply only if the reserve is 0, adds 5 progress, and switches Wood to Stone or to Done in the same call (`KM_Houses.pas:1234-1270`, called from `KM_UnitTaskBuild.pas:882`). Ours: stage 1 of the hit, on the swing start: `--wareIn[slot]` only when no band is started, `progress += kProgressPerHit`, wood-to-stone state change and `completeSite` in the same tick (`build_hit.cpp:154-194`). **Match**: pile, progress and stage change together, ware taken only for a band's first hit. Not checked: the exact tick offsets of the 5-tick start and 6-tick hit stays against `kHitStageTicks` (not read).

## 5. Delivery to a unit

Only builders are targets (`targetUnit` in `logistics.cpp:174`, handled in `deliver.cpp:105-138, 198-213`); no soldier food path. Remake hand-over to a builder (`KM_UnitTaskDelivery.pas:493-526`): `CarryTake`, builder resumes via locked stay 0, serf stays 5. Ours: `handOverBuildWare` (`build_field.cpp:307-321`) cuts the builder's stay and `closeDelivery` clears the hands in the same tick, so no gap between hands and builder. The builder's resumed phase runs in the same tick if his slot is later than the serf's, else the next, in both games (both update in list order; uncertain, not traced in Remake). Not compared: Remake's post-hand-over 5-tick stay vs ours (ours has no stay after the hand-over at `deliver.cpp:207-208`: `closeDelivery`; **M5 Internal, serf frees at once instead of 5 ticks later**, visible only as the serf leaving earlier).

## Summary

| ID | Place | Effect | Code |
|---|---|---|---|
| M1 | take from house | count and hands change 1 tick after the vanish tick | `deliver.cpp:83` vs `unit_walk.cpp:333,350` |
| M2 | put into house | whole inside sequence +1 tick | same |
| M3 | after put, no order | exit starts +1 tick | `deliver.cpp:243-246` |
| M4, M5 | site, builder | serf freed earlier than Remake | `deliver.cpp:236, 207-208` |

Nothing found for the site count vs build progress (section 4) or for hands vs count in one hand-over.
