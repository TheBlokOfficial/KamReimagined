# Citizen home

Part of the [economy architecture](../README.md). Today's code: `citizen_home.cpp`. The task is `GoHomeTask` (`unit.hpp`)
with phases `Seek`, `Walk`, `Enter`, `Rest`.

## Mechanism

- **Who**: a non-animal unit outside a group whose type is the worker or resident of some house type. It starts when the
  unit is idle with no task, after the unit's action, so a walk given in tick T starts in T+1.
- **Seek** (`seekHome`) scans houses by slot (ties to the lower slot). A candidate is the hand's `Done` house with this
  `worker` type, no worker, not closed for its worker, or a recruit host; a school or barracks not in `Delivery` mode and a
  barracks refusing recruits are skipped. Distance is squared distance to the house position, a barracks counting
  `kBarracksDistanceFactor` times, so a free post wins. The door must be on the unit's walk-connected area. A found house
  is taken in the same tick (`assignWorker`), so the next citizen's search skips it; a barracks takes the recruit as
  `home` only, and it joins the list when inside. Nothing found: a quest thought and a fixed wait.
- **Walk and enter**: `walkHome` goes by road (`RouteMode::RoadLeadIn`) to the door tile, then `enterHouse`, retried every
  tick while the entrance is held; no route, a fixed wait. Waits and the rest after entry are Remake's values, constants
  in the file. On entry the house becomes `Idle` and the unit rests a few ticks; the work task takes over
  ([work-cycle.md](../production/work-cycle.md)).
- **Home destroyed** during `Walk` or `Enter` abandons the walk and restarts the search. A recruit whose barracks starts
  refusing recruits seeks again; one inside stays. `leaveClosedHome` releases a worker back in a house closed for its
  worker so it seeks another house at once.
- **Staffing**: `updateHouses` (phase 8) first flips the delivery mode (`updateDeliveryMode`), raises house work and beast
  sound events for `Done` houses, then counts the unstaffed timer: a house with a worker post and no worker raises
  `HouseUnstaffed` every fixed period, unless closed for its worker.

## Inputs and outputs

In: units, houses, `SetClosedForWorker`, `SetBarracksRecruitAccept`. Out: `home` and `worker` links, `HouseUnstaffed`,
`HouseWorkSound`, `BeastNoise`.

## Invariants

`workerLinksHold`: a unit's `home` is its worker house or, for a recruit, a barracks of its hand where it is on the list
while inside (`homeLinkHolds`); a house's `worker` is a unit whose `home` is that house. `recruitsHold` is in
[barracks.md](../people/barracks.md).

## Deviations from Remake

Waits and the barracks distance factor are Remake's; the scan order (house slot) is this project's choice, with Remake's
tie behaviour unverified.

## Tests

`citizen_home_test` (two houses take two of three citizens, a save during the walk home, a destroyed house with a worker
inside, the unstaffed report period); scenarios `findhome_nearest`, `findhome_taken`, `closed_worker_*`,
`closed_for_worker_vocabulary`; `hungry_idle_serf_save_test`.
