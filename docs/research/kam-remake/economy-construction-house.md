# G2 research E14: house construction and repair (Remake r16397)

Sources: `UT` = `src/units/tasks/KM_UnitTaskBuild.pas`, `RH` = `src/houses/KM_Houses.pas`, `HC` = `src/hands/KM_HandConstructions.pas`, `RT` = `src/terrain/KM_Terrain.pas` (all in `D:\Projekty\kam_remake_ref`). Tick counts: a stay action of N ticks ends after N ticks (`KM_UnitActionStay.pas:117-118`, decrement then `<= 0`); 0 ends on the first tick. Task phases run one per finished action, so phase tick sums below are nominal (+/-1 per phase).

**Changelog check.** Top section (r_____ unreleased, r16397, r16020) has no entry about house building, repair, build task or house plans; findings below are r16397 behaviour. Older entries (`Changelog.txt:672-674`, `:1990`) only concern AI repair mode and scripting events. Remake-specific deviations from KaM are flagged below.

## 1. Site preparation (plan to site)

Lifecycle: plan (player command) -> open plan in HousePlanList -> worker walks to entrance -> plan closed, house object created in state `NoGlyph` ("fence") -> worker digs every tile -> worker walks away -> state `Wood`, demands issued.

| # | Finding | Tag | Source |
|---|---|---|---|
| 1.1 | Plan = list entry `{type, loc, status open/empty}`; free-slot reuse. Not a house yet: no wares requested, no HP, no terrain lock | Internal | `HC:686-705` |
| 1.2 | Plan job assignment: idle worker bids by diagonal distance to plan loc, only plans the worker can walk to. One worker per plan | Internal | `HC:708-727`, `HC:1301-1326` |
| 1.3 | Worker takes a plan only when idle. Priority in Remake: repairs, plans, fields, houses (KaM was plans, fields, houses, repairs; Remake moved repairs first). Order is run each tick | Observable (deviation vs KaM) | `HC:1406-1417` |
| 1.4 | Phase 0: walk to house entrance tile (`HouseLoc.X + EntranceOffsetX`, `Y`), thought bubble "build" shown | Observable | `UT:701-704`, `UT:654-658` |
| 1.5 | If the area is no longer placeable on arrival/during walk (another player built there), task ends and plan is closed/removed with stats update. If still valid when task is cancelled before start, plan re-opens | Observable | `UT:647-651`, `UT:608-640` |
| 1.6 | Phase 1 (on arrival): plan closed, house object created with `NoGlyph`; terrain fenced (`tlFenced`, "fence" visual); house now exists and is destroyed with the worker if he dies mid-dig (`fHouseNeedsWorker`). Stay 2 ticks | Observable | `UT:705-716`, `RH:568-569`, `RT:4641`, `UT:626-630` |
| 1.7 | Cell order: footprint cells (`BuildArea[I,K] <> 0`, I row 1..4, K col 1..4) listed left-to-right, top-to-bottom; worker digs from the END of the list, so bottom-right to top-left. Cell world pos = `(X + K - 3, Y + I - 4)` | Observable | `UT:571-580`, `UT:699-745` |
| 1.8 | Per tile: walk to the cell (if unreachable because it became too steep, task ends and the site stays unfinished), then work animation `uaWork1`: 11 ticks idle swing (no terrain change), then 3 x 11 ticks with a flatten call each; the third also flattens a second time. Total 44 ticks of work per tile, plus walking. Flattening itself: see `terrain-resources.md` | Observable (timing) | `UT:717-745` |
| 1.9 | End of each tile (phase 6): tile lock `tlDigged` (impassable for others, worker may still walk on dug tiles), entrance tile gets a road, ALL objects on the tile removed (trees, stones, corn, etc.), pointer to next cell | Observable | `UT:737-746`, `UT:661-666` |
| 1.10 | Objects/trees need no separate clearing step; clearing happens tile by tile at the moment it is dug. Units standing on the area: not handled in this task; only the worker steps aside at the end (placement rules in `house-placement.md`; not verified here) | Internal | `UT:744` |
| 1.11 | After the last tile: worker walks away to `GetOutOfTheWay` tile or tile below entrance ("before we get trapped when house becomes stoned"). Walk starts: house no longer needs him, ready flag set | Observable | `UT:747-756` |
| 1.12 | Site becomes live on task END (task destructor): state `Wood`, house added to build job list, two demands added, both `dtOnce`, priority `diHigh4`: timber = WoodCost, stone = StoneCost (full count at once, wood and stone requested in parallel, not sequentially). Script event `HousePlanDigged`. Done in the destructor, so it also happens if the worker dies while walking out | Observable (when the wares are requested: after digging, not at plan time) | `UT:632-640` |
| 1.13 | Cancelled dig after digging started: house demolished (no rubble for `NoGlyph`, tiles unlocked); entrance road removed unless the house was placed over an existing road, leaving dug-earth overlay `toDig3` | Observable | `RH:730-778`, `RT:4946-4953` |

## 2. Construction

States: `NoGlyph` (fenced, digging) -> `Wood` -> `Stone` -> `Done` (`KM_Defaults.pas:762`).

| # | Finding | Tag | Source |
|---|---|---|---|
| 2.1 | Wares needed = house data `WoodCost`, `StoneCost` (see `economy-house-data.md`). `MaxHealth = (WoodCost+StoneCost)*50` | Observable | `RH:1255-1259`, `economy-house-data.md:14` |
| 2.2 | Progress unit: one worker hit adds 5 progress; one ware = 50 progress = 10 hits. A ware is "taken from supply" (supply -1, reserve +50) when the reserve is 0 at hit time; the current ware is consumed as soon as its first hit lands | Internal (observable as: first hit eats the ware) | `RH:1234-1252` |
| 2.3 | Order: all wood first (progress 0..WoodCost*50), then stone. `Wood -> Stone` when progress = WoodCost*50; `Stone -> Done` when progress = (Wood+Stone)*50. No interleaving. Stone hits only start once wood is complete | Observable | `RH:1254-1262` |
| 2.4 | Delivered wares go to a supply counter (cap = cost per type); shown on site as stacked wares; `GetBuildWoodDelivered` etc. feed UI | Observable | `RH:1805-1817`, `RH:1197-1222`, `RH:2402-2411` |
| 2.5 | House can be worked on only while the needed supply or reserve is > 0 (`CheckResToBuild`). When out, workers drop the task and become idle; they are re-assigned when a delivery arrives | Observable | `RH:1655-1660`, `UT:831-834`, `HC:277-302` |
| 2.6 | At the start of the first stone hit the terrain tile lock switches from fence to house (`hsBuilt`, `tlHouse`, only once) | Observable (fence -> building visuals at stone phase) | `UT:871-879`, `RT:4641-4645` |
| 2.7 | Hit cycle (per worker): choose random free spot around the house (`GetListOfCellsAround`, walkable cells with direction), walk there, turn to face the house; per hit: 5 ticks `uaWork` wind-up, hit applied at start of the 6-tick `uaWork` swing, 1 tick stay. About 12 ticks per hit. After 5 hits from one spot pick a new random spot (walk again). 5 hits = 25 progress | Observable | `UT:858-901` |
| 2.8 | Derived: 1 ware = 10 hits = ~120 ticks; 4 wood + 3 stone house = ~840 ticks for one worker, walking excluded | Observable | `UT:871-901` |
| 2.9 | Multiple workers: all hit the same shared progress counter; per house cap `MAX_WORKERS[type]` (e.g. 8 for most production houses, 3 gold mine, 4 iron mine, 6 woodcutter/quarry/fisher/tower, 10 school/inn/store/market/stables/town hall, 12 barracks) "so they all fit around". Each extra assigned worker adds `BID_MODIF = 5` tiles of distance penalty to the bid. The work speed scales linearly with workers | Observable | `HC:222-234`, `HC:277-302`, `HC:1329-1355` |
| 2.10 | Job pick: from idle workers; if more jobs than workers each worker takes the best bid (nearest house by diagonal distance + 5 per assigned worker); else each house takes the nearest idle worker walking to the tile below the entrance. Worker must be able to walk to that tile | Internal | `HC:1253-1270`, `HC:1329-1355` |
| 2.11 | Task abandons (immediately, any phase) if house destroyed, out of wares, or complete; cancellable only in walking phases | Observable | `UT:831-841` |
| 2.12 | HP while building: `Health = max(progress - damage, 0)`, so HP rises 5 per hit; a house hit during construction loses HP (damage capped at MaxHealth) and is destroyed at 0. A `NoGlyph` house (MaxHealth 0) is destroyed instantly on damage | Observable | `RH:1173-1176`, `RH:1274-1280`, `RH:1296-1329` |
| 2.13 | Completion (last hit): state `Done`; build stats; ready flag off; `Activate(True)`: unlocks (`Locks.HouseCreated`), reveals fog of war from every footprint tile with the house's `Sight`, creates idle house action with flagpole + 3 flags, shows damage fire, adds the house's input-ware demands (`AddDemandsOnActivate`), clears non-choppable non-field objects blocking the diagonal tiles left/right of the tile below entrance. Then script event `HouseBuilt` | Observable | `RH:1261-1270`, `RH:669-717` |
| 2.14 | No completion message or sound found in `IncBuildingProgress`/`Activate` (not verified in GUI/sound code). Workers: the task ends on the next phase check (`IsComplete`), the worker returns to the idle pool (`RemWorker`); no serf involvement. House with a resident worker: the worker is requested separately (`CanHasWorker`), not part of construction (not verified here) | Observable / Internal | `UT:826-834`, `UT:816-823`, `HC:324-339` |
| 2.15 | Damage during construction: if the house has damage on completion and repair is on, it enters the repair list at once | Observable | `RH:1265-1267` |
| 2.16 | Destroying a `Stone`/`Done` house leaves rubble objects (68-73) on interior tiles and dug-earth overlay; destroying a `NoGlyph`/`Wood` house leaves nothing on tiles (road under entrance removed if the house created it). Delivered build wares are lost (irreversibly consumed) | Observable | `RT:4922-4959`, `RH:750-751`, `RH:766-778` |

## 3. Repair

| # | Finding | Tag | Source |
|---|---|---|---|
| 3.1 | Per-house flag `BuildingRepair`, default OFF. Player toggles it with the house panel wrench button (icon 39 on / 40 off) via command `gicHouseRepairToggle` (a replayed command, so deterministic) | Observable | `RH:112,532`, `KM_GameInputProcess.pas:1024`, `KM_GUIGameHouse.pas:672` |
| 3.2 | Not automatic. Mission scripts can set it (`SET_HOUSE_REPAIR_MODE`, `Standard.pas:393-398`); computer players get it from the AI setup (always/never/..) | Observable | `KM_AIMayor.pas:971-973`, `KM_MissionScript_Standard.pas:396` |
| 3.3 | Original KaM: the human toggle existed (house panel has a "Repairing house" text, `gui-texts.md:144`). Changelog 1990: only the AI could not repair in KaM (inference) | Observable | `Changelog.txt:1990` |
| 3.4 | House enters the repair list when it is complete, damaged, and the flag is on: on damage, on toggle, on completion with damage. Not for houses under construction | Observable | `RH:1305-1308`, `RH:1366-1378`, `RH:1265-1267` |
| 3.5 | Leaves the list when it is undamaged, flag off, or destroyed, and no worker is assigned. Workers drop the task at their next phase check on any of these | Observable | `HC:1068-1079`, `UT:957-962` |
| 3.6 | Who: the same idle builders (workers) as for construction, same `MAX_WORKERS`, same bid (distance + 5 per assigned). Repairs get the highest assignment priority in Remake (KaM: lowest) | Observable (priority is a Remake change) | `HC:996-1058`, `HC:1358-1386`, `HC:1406-1414` |
| 3.7 | Hit cycle identical to building (5 ticks wind-up, 6 ticks swing, 1 tick; 5 hits per spot, then random new spot); each hit repairs 5 HP (`AddRepair(5)`), damage floored at 0 | Observable | `UT:972-1018`, `RH:1334-1344` |
| 3.8 | No wares are used or delivered for repair. Repair is free; only worker time | Observable | `UT:999-1003`, `RH:1334-1344` |
| 3.9 | Fire visuals: 8 levels, step `MaxHealth div 8`, level k shown when `damage > k*step` | Observable | `RH:1348-1363` |

## For the design (G2)

**Must keep (observable):**
- Plan costs nothing and requests nothing; wares are requested only after the whole footprint is dug (1.12), both wood and stone at once (priority high), a plan can be removed or lost without losing wares.
- Digging order (bottom-right to top-left), 44 work ticks per tile, objects removed per tile, entrance road, fence -> house visuals at stone phase (1.7-1.9, 2.6).
- 10 hits per ware at 5 progress, wood strictly before stone, about 12 ticks per hit, 5 hits per spot then a new random spot, `MAX_WORKERS` table, HP = progress - damage (2.2, 2.3, 2.7, 2.9, 2.12). Pin with tests: wares to progress, total ticks for a single worker, completion tick.
- Workers idle when out of wares and resume on delivery (2.5); house destroyed if the worker dies mid-dig (1.6).
- Repair: per-house toggle, default off, free, 5 HP per hit, same worker cap and cycle (3.1-3.8).

**Internal and replaceable:** plan list and job bidding structures (1.2, 2.10), supply/reserve counters (2.2: can be replaced by progress arithmetic with identical results), task phase machine.

**Open questions:**
1. Repair priority first (Remake) or last (KaM): affects when builders leave plans and houses for repair. Needs the user's call if G2 chooses KaM order (deviation, `deviations.md`).
2. Exact tick length per phase: nominal values come from stay counts; verify the 12 ticks per hit by a scenario with measured ticks (also covers the walking and facing phase at 0 ticks).
3. Units standing on the footprint when the worker digs (1.10): placement research (`house-placement.md`) and unit-pushing rules, not covered by this slice.
4. Completion message/sound and resident-worker request at completion (2.14): not located in the files read; needs a GUI/sound grep if G2 needs them.
5. Delivery interplay: the delivery task depends on build-task phase 1 (`UT:865` comment); see `economy-delivery-task.md`.

## 4. Hit spots, units on the site, walk targets

Extra sources: `KU` = `src/units/KM_Units.pas`, `KH` = `src/houses/KM_Houses.pas`, `KD` = `src/common/KM_Defaults.pas`. Changelog top section: no entry on any of this.

| # | Finding | Tag | Source |
|---|---|---|---|
| 4.1 | Hit-spot list = 4-neighbour (no diagonals) cells just outside the footprint (`BuildArea` cells), one candidate per footprint edge: above (builder faces S), below (N), right (W), left (E). Corners/concave notches can yield the same cell twice with different directions (no dedup). Ring outside the footprint, not inside it | Observable | `KH:1076-1106` |
| 4.2 | Cell kept only if it has the builder's passability (`DesiredPassability`, so road/walk-only terrain rules; blocked terrain next to the house drops the spot). Built once when the task is created and reused for the whole task | Observable | `KH:1082-1087`, `UT:792-793`, `UT:924-925` |
| 4.3 | Pick (task phase 0, again after every 5 hits): filter list to cells that are not the builder's current cell and are reachable (`CanWalkTo`); then ONE `KaMRandom(count)` over the filtered list (duplicates from 4.1 weight that cell double). Facing taken from the picked entry | Observable (spot spread), Internal (RNG call) | `KU:997-1017`, `UT:858-862`, `UT:868` |
| 4.4 | Empty filtered list: no RNG call, task ends (`trTaskDone`), builder goes idle and re-bids for a job. No retry timer | Observable | `KU:1014`, `UT:858-864` |
| 4.5 | Other builders' spots are not reserved; two builders may pick the same cell (they then push each other via normal walking rules) | Internal (inference: no exclusion code in the list or pick) | `KU:1006-1012` |
| 4.6 | Repair uses the same list, pick and facing (phase 0 identical) | Observable | `UT:984`, `UT:924-925` |
| 4.7 | Tile locks: `tlFenced` (while NoGlyph, before/while digging) stays walkable for everyone; `tlDigged` is impassable for everyone except builders in the digging task (`tpWorker`, active from task phase 2 = whole dig and walk-out); `tlHouse` blocks all | Observable | `KD:797-809`, `KU:2030-2034`, `UT:661-666`, `UT:741` |
| 4.8 | Units on the site: the dig task has no code that moves them. Source comment says the digging builder "will push out any unit on his way"; pushing happens through normal walk interaction (`GetOutOfTheWay`, which only picks tiles with lock none/fenced). What happens to a bystander left standing on a freshly `tlDigged` tile is not verified (no handling found in the task or `SetTileLock`) | Internal; observable effect unverified | `KD:800-802`, `UT:741`, `RT:2173-2187` |
| 4.9 | Walk-away step (phase 7): `GetOutOfTheWay(builder, pusher none, tpWalk)` scores the 8 neighbour tiles (lock none/fenced, walkable, diagonal-legal, not nearer to enemy towers): +40 if no unit on it, +1 if a pushable unit, -0.3 x jam meter, +2 x `KaMRandom` (one RNG call per candidate). Highest wins, i.e. a random free neighbour. If none or it equals the current tile, walks to the tile below the entrance | Observable (random free neighbour, fallback below entrance), Internal (weights) | `UT:747-756`, `RT:3963-4043` |
| 4.10 | Walk targets: site plan job = house entrance tile (`X + EntranceOffsetX`, `Y`) before anything exists; digging cells = each footprint cell in turn; build/repair job = a hit spot from 4.3 (not the entrance or tile below it). Tile below entrance is only used for job assignment/reachability checks (see 2.10) and the 4.9 fallback | Observable | `UT:654-658`, `UT:702`, `UT:719`, `UT:861`, `UT:752` |
| 4.11 | Roads: no road requirement. Builder passability is from unit data (`DesiredPassability`); the build walk is ordinary pathing, not restricted to roads. Whether it prefers roads is a pathfinder-cost matter, not read here | Internal (unverified preference) | `UT:793`, `KU:2019-2021` |

**Design note.** Keep: ring-outside 4-neighbour spots, random spot per 5 hits, facing toward the house, random free neighbour on dig exit. A replacement may dedup corner duplicates (changes spot odds slightly; propose in deviations.md if wanted).
