# CH1: front row starts late on a charge (storm)

Scope: Remake r16397 (`D:\Projekty\kam_remake_ref`, checkout `c24539f`) and our `src/sim`. "Charge" = the storm order
(owner's correction); walk and attack-unit are covered briefly where the same cause applies. Nothing was run; tick
sequences are read from code. Step ticks for a sword fighter: storm 7 straight, walk 10 straight (12-tile run = 87
ticks, 13 = 94, per `docs/architecture/combat/groups/storm-and-abandon.md:93`); diagonal walk about 14, storm about 10
(inferred from `src/data/src/movement_rules.cpp:213-224`, not measured).

No `Changelog.txt` entry after r16397 (lines 1-23, above the r16397 header at line 24) touches storm, group walk or
formations; the storm entries (lines 1507, 1536, 1864) predate r16397.

## 1. Remake: when does each member start?

**Storm order**

- **Observable** `KM_UnitGroup.pas:1880-1896`: `OrderStorm` gives member `I` the row `I div fUnitsPerRow`, so the row
  comes from the member's index, not from where it stands. Index order matches the slot order only while members stand
  on their slots.
- **Internal** `KM_UnitWarrior.pas:309-319`: the member only stores `fNextOrder := woStorm` and the row.
- **Internal** `KM_UnitWarrior.pas:1107-1108`, `964-978`: the order is taken in the member's own `UpdateState`. A
  walking member first calls `AbandonWalk` and finishes its current step. Only once `CanInterruptAction` passes is
  `SetActionStorm(row)` called.
- **Observable** `KM_UnitActionStormAttack.pas:48`: `fDelay := aRow * 5`. The delay counts down from the tick this
  member took the order (`:127-132`), not from the order tick.
- **Observable** `KM_UnitActionStormAttack.pas:149-175`: on each node the run checks for an enemy, the first node
  (`fTileSteps = 0`) included (`:151-167`). It ends at once (`arActDone`, the unit stands) when the next tile cannot be
  entered (`:174`). `CanStepTo` (`KM_Units.pas:2144-2151`) is false whenever `IsUnit <> nil`, so the next tile counts
  as blocked as soon as any unit holds it. **The run never waits for that unit to move.**
- **Internal** `KM_Terrain.pas:4266-4274`: a step frees the old tile and takes the next one at its start.
- **Internal** `KM_UnitsCollection.pas:360`: units update in **reverse** list order (newest first).

Tick sequence (order executed in tick T, each member reached in its own update of T):

| Case | Row 0 (front) first step | Row r first step |
|---|---|---|
| Idle group on its slots | T | T + 5r |
| Member still mid-step (walk order not finished) | T + k0 (k0 = rest of its step, 0-14) | T + kr + 5r |

With an idle group on its slots, row 1 reaches the front's old tile at T+5+7 at the earliest. By then the front left it
at T and has started its second step at T+7, so nothing collides while every member runs at the same pace. The front
can be overrun only in these cases:

- **(a)** it takes the order late, because it is finishing a step (k0 > kr + 5);
- **(b)** its index row does not match its physical rank (members are off their slots after a walk given up on, a
  pushback limit, a formation change still in progress);
- **(c)** it faces another way than the row behind (the storm runs in each unit's own `Direction`);
- **(d)** it stops early: it meets an enemy (`:161-167`) or reaches its last tile, which it walks at the slower pace.

In each case the member behind finds the tile ahead held and its run ends on the spot. Each further row then ends at
the row it reaches, which is the cascade the owner sees.

**Walk order (and attack-unit, which is a walk to the target)**

- **Internal** `KM_UnitWarrior.pas:899-927`: a walking member changes its route without stopping (`ChangeWalkTo`) and
  takes the new goal on its next node. An idle member gets a new walk (`SetActionWalkToSpot`) in its own update of the
  order tick and steps in that same update (the action runs in `inherited UpdateState`, `:1120`).
- **Inference (not verified):** members are created front-first, and the update runs newest-first, so the rear updates
  before the front. A rear member whose next tile is held by a mate who has not moved yet waits one counted tick.
  Rank r from the front then starts at T+r. This is a 1-tick ripple per rank: the front still starts first, and the
  ripple does not stall the column.

## 2. Our code: same question

**Storm**

- The command is applied at the end of tick T (`src/sim/src/world.cpp:1003-1014`).
- `orderGroupStorm` sets `stormDelay = (i / unitsPerRow) * rowDelay` from the member index, as Remake does
  (`src/sim/src/group_order.cpp:409-430`; `rowDelay` 5 in `assets_src/units/combat.json:55`).
- In tick T+1, in the group phase before the units (`group_order.cpp:787-790`), `takeMemberOrder`:
  - a walking member gets `abandonWalk(id, true)` and the order waits until that step ends (`:666-668`);
  - the order also waits while `canInterruptAction` fails (`:669-671`);
  - then the member gets `StormAction{delayLeft = stormDelay}` (`:672-678`).
- `updateStorm` (`src/sim/src/storm.cpp:12-42`) counts the delay down (`:13-16`). It ends the run in a plain stay when
  `canStepTo` fails (`:35-38`); `canStepTo` is false for any held tile (`src/sim/src/animal_steer.cpp:54-61`).
- The enemy scan is skipped on the first node (`storm.cpp:22`), where Remake scans. This is a small difference from
  Remake, not the cause of CH1.

| Case | Row 0 first step | Row r first step |
|---|---|---|
| Idle group on its slots | T+1 | T+1+5r |
| Member mid-step | T+1+k0 | T+1+kr+5r |

**Cause, the same as in Remake (the port is faithful):**

1. The row delay counts from each member's own take tick, so a front member still finishing a step (up to 14 ticks)
   can start after the row behind, which waits only 5.
2. The row comes from the member index, not the physical rank or facing.
3. A storm step into a held tile ends the run for good instead of waiting.

The structural trigger is not pool-slot order: the storm takes the order in the group phase and needs no free tile
until its first step. The trigger is a storm ordered while the group is still walking, turning or off its slots. The
typical case is a player who walks toward the enemy and presses charge before the group settles.

**Walk / attack-unit**

- The group phase hands out the orders (`group_order.cpp:545-572`, `599-622`). Idle members get `walkUnitTo` in the
  group phase of T+1 (`:696-703`); walking members get `newTarget`, taken on their next node (`:705-716`).
- Units then update in pool-slot order (`src/sim/src/unit_walk.cpp:254-262`). A member updated before the mate
  holding its next tile reaches `interact`. With count 0, rows 0a-7 pass (thresholds not reached), and row 8,
  `markWaiting`, holds it for one counted tick (`src/sim/src/unit_interaction.cpp:624-638`). Next tick the mate has
  started; `startStep` freed the tile at once (`unit_walk.cpp:517-531`).
- So when pool slots run rear-to-front, rank r starts at T+1+r. This happens after a reversed facing, or with members
  who joined later, whose higher slots can sit in front. When slots run front-to-back, every rank starts at T+1.
- `stepTaken` resets the count (`src/sim/include/kr/sim/unit.hpp:186-190`), so the waits do not build up toward push
  or side-step thresholds. This gives a 1-tick ripple, not a jam.
- Attack-unit uses the same path (`group_order.cpp:271-325`, `exact = false`, so the target comes from `closestTile`)
  and behaves the same.

## 3. Fix recommendation (ADR-0040 point 2, rank-ordered start)

The rank must be the physical rank: the MV1 projection `p_i·v`, with `v` = the order's facing (for a storm, the
group's facing). It must not be the member index.

- **Walk / attack.** Give each member a start delay of rank × 1 tick from the take, front first. This removes the
  1-tick ripple whatever the pool order. A modulo-4 phase (`(tick+phase)%4`) wraps: rank 4 would start with rank 0,
  before rank 3, and wait again. A plain per-member delay avoids that. It needs a field: `MemberOrderTask` already
  saves `stormDelay`, which could be generalised to a start delay, but that is a save-format question for the ADR. The
  attack path gets the delay for free through `issueGroupWalk`/`orderMember`. The repeats in `followTarget`/`orderRepeat`
  must not delay members already walking; they already only redirect them (`newTarget`).
- **Storm.** A rank start alone fixes the cause only when it is measured from a **common start**. Three things are
  needed:
  1. **Rank by position.** Order rows by projection on each member's run direction, or on the group facing, instead
     of `i / unitsPerRow`.
  2. **Common start.** Count the delay from the order (e.g. a start tick of order tick + 1 + rank × rowDelay, or
     decrementing `stormDelay` while the order is still pending). A member that finishes its step late then starts no
     later than its rank requires, and the rows behind keep the 5-tick gap.
  3. **Optional, and a visible deviation that needs the owner's approval.** When the held tile belongs to a storming
     group mate still in its delay or still pending, wait instead of ending the run (Remake ends it,
     `KM_UnitActionStormAttack.pas:174`). Without it, case (c) and an early stop (d) still cascade.

  Points 1 and 2 keep Remake's look for an idle group, where the timing is identical. Point 3 changes visible
  behaviour.
- Also needed: a storm on a group that has not yet turned to face the group direction runs in mixed directions. A
  turn-before-run, or using the group facing, is a further owner decision.

## 4. Scenario vocabulary for M1b4

Present (`tests/data/scenarios/README.md`):

- `onSlots` (`:293`): every live member on its slot tile, not stepping, no task, facing the group direction.
- `orderDone` (`:292`), `movedSince` (`:297`), `inside` (`:294`) and `distance` (`:295`).
- Common checks `checks.maxStalls` / `stallTicks` (`:420-426`).
- Orders `walk`, `attackUnit` (a unit or group id; a group means its leader, `:193`) and `storm: true` (`:195`).
- `groups[].facing` (`:135`).

No scenario uses `storm` yet.

Missing:

- **Storm-run outcome.** The stall check covers only units with a walk action (`:445`). A storm run cut short becomes
  a plain stay and is invisible to it. A per-member condition is needed, e.g. "every member ran at least N tiles"
  (tiles since tick t, or straight distance from its own start). `inside` and `distance` measure from one common
  target, not from each member's start.
- **Start order.** Nothing expresses "rank r takes its first step no earlier than rank r-1", or a member's first-step
  tick. `movedSince` only says "everyone by t+N". Needed: a group condition such as `startsByRank: true`, or a
  per-member `firstStepTick` bound.
- **Arrival of a charge or attack.** There is no "member in fight / adjacent to an enemy" group condition (e.g.
  `fightingMin`). `attacking` (`:301`) checks the order target, not contact. `onSlots` does not apply to a storm (it has
  no order tile) or to an attack on a moving target.
- **Starting off slots / mid-walk.** A storm issued at tick t while a walk is still under way is already expressible:
  a `walk` order, then `storm` a few ticks later. This is the reproduction case for CH1 and needs no new vocabulary.

## CH1b: a settled group's column never starts (the bridge-wall case)

Owner's check: a settled 3-column group by a stone bridge wall, on road tiles with trees ahead (SE), is ordered to
storm. Only the right column runs. The case reproduces at that spot, and one tile further on it works.

**Why a column dies at step 0 (ours, verified in code).** The run is a fixed ray: every step goes in the unit's own
facing (`storm.cpp:32`, `:40`). There is no route, side step or wait. In the first update after its delay, the member
checks `canStepTo` on the next tile of the ray. If that fails, the run ends there as a plain stay (`storm.cpp:35-38`).
`canStepTo` (`animal_steer.cpp:54-61`) fails on:

1. a held tile;
2. a tile that is not `Walk`-passable: `computePassability` (`passability.cpp:167-183`) refuses a blocking object (a
   tree, a stone), a slope too steep (`heightAllowsWalking`, `:150-165`), a non-walkable base, or a locked tile;
3. for a diagonal facing, a step whose shared corner holds a diagonal-blocking object (`canStepDiagonal`,
   `walk_connect.hpp:25-31`: the object on the tile at (max x, max y) of the step);
4. a crossed vertex in use.

Road tiles add no check: soldiers need `Walk`, and a road keeps `Walk` (`passability.cpp:178-182`).

**Why the whole column dies.** The members behind lie on the same ray (row r is r steps back along the facing,
`placement.cpp:95`, `:60-61`). So:

- the front member stands at step 0;
- row 1, after its 5 ticks, finds the front's tile held (cause 1) and stands too;
- row 2 does the same.

One blocked first step therefore freezes the column. Moving the group one tile moves every ray off the tree, which
matches the 100% reproduction.

**Remake does the same.** The ray is `KMGetPointInDir(Position, Direction)` (`KM_UnitActionStormAttack.pas:171`), and
the run ends when `CanStepTo` fails (`:174`). `CanStepTo` checks `IsUnit`, passability (objects, slope), the vertex and
`CanWalkDiagonally` (`KM_Units.pas:2144-2151`). This is faithful, so it is Observable Remake behaviour; changing it
(e.g. a side step or a short re-route at the start) would be a deviation for the owner.

**Hypotheses, most likely first:**

1. **(a)** A tree (or stone) on the first tile of the left and middle front members' rays.
2. **(b)** For a SE facing, a diagonal-blocking object on the corner tile of the first step (the tile SE of the
   member, which is also the target tile, so (a) and (b) coincide for SE). The case to tell apart is a NE or SW facing,
   where the corner tile differs from the target.
3. **(c)** A slope too steep on the first tile.
4. **(d)** Unverified: a member not facing the group's direction. A storm uses each unit's own facing; members turn
   only at `checkOrderDone`.
5. **(e)** Unverified: the rounded diagonal offsets in `placement.cpp:56-69` put a rear member's ray through another
   column's member. That member has normally left after the 5-tick delay, so this is unlikely.

**What to check on the map.** For each front member, look at the tile one step in the facing direction:

| What it shows | Cause |
|---|---|
| A tree or other object on it | (a) |
| A diagonal facing with an object on the (max x, max y) tile of the step | (b) |
| A steep height difference between the corners | (c) |
| The member's facing differs from the group's (debug unit info) | (d) |

The front member standing on its own tile with no step progress after the order confirms a step-0 end. Rear members of
the same column, and only that column, standing as well confirms the cascade.

**One tile further after a good storm.** Stamina is 12 or 13 tiles, drawn per member (`group_order.cpp:675`,
`KM_UnitActionStormAttack.pas:49`). Expected.

Not done (out of budget): the actual `diagonal()` rounding in `placement.cpp`, and how a mission-placed group's
members get their facing.

## CH1c: a tree on a vertex and a diagonal storm (the owner's hint)

**The rule.** A diagonal step crosses the shared corner of four tiles. It is refused when the object on the tile whose
top-left vertex is that corner (the tile at max x, max y of the step) has DiagonalBlocked, as trees do. The tiles
themselves may be walkable.

- Ours: `canStepDiagonal` (`src/sim/include/kr/sim/walk_connect.hpp:21-31`), called from `canStepTo`
  (`src/sim/src/animal_steer.cpp:60-61`).
- Remake: `CanWalkDiagonally` inside `CanStepTo` (`KM_Units.pas:2151`). Its definition in `KM_Terrain.pas` was not
  opened.

**What happens to the run.**

- **The front member** whose first diagonal step crosses that corner ends its run on its own tile at step 0: a plain
  stay, no wait, no retry (ours `src/sim/src/storm.cpp:35-38`; Remake `KM_UnitActionStormAttack.pas:174`, `arActDone`).
  There is no side step and no re-route.
- **The members behind in that column** lie on the same diagonal ray. Row r is r diagonal steps back, since the SE
  formation offsets are rotated along the diagonal (`placement.cpp:60-61`, `:95`). Each one in turn, after its delay
  (5, 10, ... ticks), finds its next tile held by the stopped member ahead (`animal_steer.cpp:56`). It ends at step 0
  as well. The rows behind do not wait forever; each ends at once.
- **Result.** The whole column stands and never starts. The same holds in Remake (Observable). Only the rows whose own
  first step crosses the corner are hit directly; the rest of the column stops because of them. A column whose ray
  misses the tree runs normally. Moving the group one tile moves the rays off the corner, which matches the
  reproduction.

**Fixes that remove the cause.** Each one is a deviation from Remake r16397 and needs the owner's approval.

| Fix | What it does | Remake? | Notes |
|---|---|---|---|
| A. Straight sidestep | When the diagonal step is refused only by the corner rule (or the vertex), take one of the two straight neighbours of the step, the one keeping the facing's components (e.g. SE becomes E or S, the first free and walkable in a fixed order). The run goes on along the original diagonal from there. | Deviation | Smallest change. Local, deterministic, no route. Keeps the run's length count (a tile is a tile). Restores the column: the front leaves its tile, so the rows behind follow. |
| B. Rows behind wait instead of ending | When the next tile is held by a group mate that is not stepping (stopped, or still in its delay), wait up to rowDelay ticks before ending. | Deviation | Does not remove the cause (the front still stops). It only stops the cascade when the front is late. On its own it does not fix CH1c. |
| C. Plan the ray around blocked vertices | Precompute a stamina-length path that bends around refused corners. | Deviation | Larger. Needs a path search per member and changes the "straight run" look. Not recommended. |
| D. Keep as is | Faithful to Remake. | Matches Remake | The player avoids by moving the group. |

**Recommendation.** A, with B as an optional companion for the late-front case (CH1 section 3). A should be limited to
a refusal by the corner rule or the vertex. A real obstacle on the target tile (a tree on the tile, a steep slope, a
unit) still ends the run, as in Remake, so the storm keeps its meaning. What a scenario must express: a storm with a
diagonal facing past a corner-blocking tree, where every member leaves its start tile (`movedSince`). This needs a
tree object in the scenario terrain vocabulary, which was not checked.


Height does not affect speed, in either code base.

- **Remake.** Speed is per unit type only: `GetEffectiveSpeed` (`src/res/KM_ResUnits.pas:443-453`) and `StepsPerTile*`
  (`:604-605`, `STORM_SPEEDUP` 1.5 at `:212`). The walk uses it at `KM_UnitActionWalkTo.pas:1176,1318`, the storm at
  `KM_UnitActionStormAttack.pas:141-145,190-193`. No height term.
- **Ours.** `stepTicksOf(type)` (`src/sim/include/kr/sim/unit.hpp:82-85`), from speed and `movement.json` only
  (`src/data/src/movement_rules.cpp:213-224`), used at `unit_walk.cpp:497-498` and `storm.cpp:29-34`. No height
  term.
- Not checked: whether height enters route costs. It does not change speed either way.
