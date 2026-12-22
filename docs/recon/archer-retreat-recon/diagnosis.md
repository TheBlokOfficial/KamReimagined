# B-003: archers keep shooting after a march order to the rear

Read-only diagnosis pinned to `d03b9000`. Nothing was built or run. Item: `docs/backlog.md:12-17`.
Remake paths are under `D:\Projekty\kam_remake_ref\src` (`units/` unless said otherwise).

## Summary

- A player march order clears the group's offender list and replaces every shooter's fight in the next
  tick. From then on, only one path can turn a marching member back into a shooter: the group fight check
  (`checkForFight`), once **any** member has put an enemy back on the list.
- It catches exactly the members standing still on a tile while waiting for mates to move (front ranks, a
  bridge). Once fighting, nothing re-orders them while the enemy lives and stays in range.
- **Not verified:** that the owner's case has such a "seed" member. With a still enemy and a destination
  wholly out of range I found no seed. The offender clear (`group_order.cpp:478-485`) may postdate the
  report and have removed the worst variant. The failing scenario must settle this before the fix.
- Confidence: medium that this is the remaining mechanism; low-medium that it is the whole report.

## Tick order

`World::tick`: `updateGroups`, then `updateUnits`, then projectiles, commands applied last
(`world.cpp:993-1004`). A walk given in tick T is acted on in T+1.

At apply: offenders cleared for a Player hand (`group_order.cpp:497`, `478-485`), `issueGroupWalk` sets
`group.order = WalkTo` and a pending Walk with `forced = true` for every member (`558-635`). Without an
order direction the group keeps its old facing, towards the enemy (`561`); the game's plain march gives
none (`game/src/group_march.cpp:117`).

In `updateGroups` (`756-805`): fight check every 5 ticks of group age, order check every 7
(`assets_src/units/movement.json:17-18`), then each member takes its order. `updateUnits` looks for
enemies every 6 ticks and on arrival (`unit_walk.cpp:289-299`).

## Trace of one member, T+1 onwards

| Case | What happens | Another shot? |
|---|---|---|
| (a) aiming | Forced order interrupts a ranged fight (`combat_policy.cpp:77`); `walkUnitTo` replaces it (`group_order.cpp:711-714`). The arrow is not fired. | Only via P1/P2 later |
| (b) reloading | As (a). A later fight resumes the reload from `lastShotTick` (`combat_fight.cpp:116-123`). | As (a) |
| (c) idle, in range | As (a) if its slot is elsewhere. If the new slot is its own tile it gets no walk (`group_order.cpp:713`), stays facing the enemy and scans within 6 ticks. | Yes, P1 |
| (d) waiting behind mates | A `WalkAction` on a node: its own scan refuses walkers (`combat_detect.cpp:176-178`), but it can be given a Fight (`group_order.cpp:694-707`, `onNode`). | Yes, P2 |
| (e) blocked at a bridge | Same as (d), for longer, so more fight checks hit it. | Yes, P2 |

## Paths to a new shot after the order

- **P1, own scan** (seed). `checkForEnemy` (`unit_walk.cpp:439-453`): a ranged member in an unlocked stay
  that faces its `faceDir` (`combat_policy.cpp:80-87`). Reached by a member left on its own slot, one that
  arrived and was turned back to the old facing (`group_order.cpp:983-991`), or one whose walk ended short.
  It also adds the enemy to the offenders (`unit_walk.cpp:451`, `group_combat.cpp:106-115`).
- **P2, group help.** `group_combat.cpp:117-171`: every member not in a fight with an offender in range
  gets `pending = Fight`, walking ones included; range only, no facing test. `takeMemberOrder` accepts it
  for a walker that is between steps (`group_order.cpp:697-700`) and the walk is gone. A moving walker is
  stepping at this point of the tick, so only **waiting** members are taken.
- **P3, retarget inside a fight** (`combat_fight.cpp:193-214`): keeps a P2 victim shooting and refills the
  list.
- **Why it lasts.** The order check runs (not all members fight, `group_order.cpp:787-799`) but re-orders
  only idle members or pushed walkers (`992-1000`). A fighter is neither. It returns when the enemy dies or
  leaves range. A member death does not help: the repeat is skipped while the group fights
  (`unit_death.cpp:196-198`) and is unforced anyway.
- **P4, theoretical:** `walkUnitTo` fails after `pending` was cleared, so the Fight stays
  (`group_order.cpp:702`, `714`). Routes ignore units; unlikely.
- **Ruled out:** the victim's answer (`combat_fight.cpp:128-130`) and the push
  (`unit_interaction.cpp:708-710`) go through `findEnemy`, which refuses walking archers. A blocked walk is
  not ended by waiting; only a terrain obstacle with no route ends it (`unit_interaction.cpp:581-588`).
- Orders from AI, mission or barracks keep the offender list, so P2 can overwrite their walk at once.

## Comparison with the Remake

| Path | Remake | Tag |
|---|---|---|
| Player march clears offenders, keeps old facing | Same: `KM_UnitGroup.pas:1910-1919`, `game/gip/KM_GameInputProcess.pas:1012` | Observable |
| Forced march ends a ranged fight | Same: `actions/KM_UnitActionFight.pas:390` | Observable |
| P1: walking or turned-away archer does not scan | Same: `KM_UnitWarrior.pas:667` | Observable |
| Member on its own slot | Differs: a ranged member gets a walk action even to its own tile (`KM_UnitWarrior.pas:920-923`); it is idle again right after, so the effect is about a tick | Internal |
| P2: help for a member not in a fight | Code does the same: `KM_UnitGroup.pas:937-950`; a paused walk is interruptible (`actions/KM_UnitActionWalkTo.pas:1377-1380`) | Internal |
| Owner's observation: every archer stops at once | Not explained by the code alone; presumably no member seeds the list there (unverified) | Observable |

So guarding P2 is a choice in favour of the observed behaviour, not a port of the code.

## Causes, ranked

1. **P1 seed, then P2 drags the waiting front ranks.** Fits "a few front-row archers, long after the rest
   left" and the bridge. Needs one member standing in range: destination partly within 10.99, own-slot
   member, or enemy following.
2. **P1 alone:** members whose slot is still in range, or who stopped short, shoot by themselves. The
   Remake would do the same; does not fit "while the rest left" well.
3. **Already fixed in part** by the offender clear (`tests/data/scenarios/archers_retreat_past_house.json`
   describes that failure).
4. P4.

Why the tests miss it: `archer_retreat` and `archers_retreat_past_house` both pass `"facing": "E"`
(`archer_retreat.json:39`, `archers_retreat_past_house.json:39`), so arrived and idle members face away and
never scan. The real march keeps the facing towards the enemy. The first also has no blocking terrain.

## Fix (slice map)

Rule: **a marching shooter is not ordered to help.** It joins the fight only after its march is over.

Owner decision (how mechanics work): differs from the Remake's code, matches its observed play. Recommend
yes, with a line in `docs/design/deviations.md` (Polish).

### 1. Condition `noShotsSince` (content)

- `ScenarioGroupExpect`: `std::optional<std::uint32_t> noShotsSince;`
  (`content/include/kr/content/scenario_file.hpp:328`).
- Holds when no projectile in flight whose shooter is a member (ever seen) has `fireTick > noShotsSince`
  (`sim/include/kr/sim/projectile.hpp:29`).
- `scenario_expect.cpp:26-41`: track shooters for this key too.
- `scenario_expect_table.cpp:579-593` (check) and `:986` (row, `parseInt`).
- `tests/content/scenario_file_test.cpp` (parse), `tests/data/scenarios/README.md`.
- Use with `"during": [T, end]`; every tick is observed, so no shot slips between checks. Confirm the
  off-by-one of the order tick against `fireTick` on the first run.

### 2. Failing scenarios first

Common: water everywhere except a west bank x 0-9, a bridge 2 tiles wide, an east bank; about 48 x 12,
`"explored": "all"`, `localHand` 0. Bowmen (about 30, `columns` 2 or 3) on the bridge facing W; crossbowmen
(6-8) on the west bank facing E, 9 tiles from the front rank, sent at the archers with `attackUnit` at tick 0
so they fire back. March order at about tick 60 **without `facing`**.

- `archer_retreat_bridge_far`: destination with every slot over 11 tiles from the enemy's firing spot.
  Expect `noShotsSince` = order tick, and all members `inside` the destination by the deadline.
- `archer_retreat_bridge_short`: retreat of 4-6 tiles, or a following enemy, so the leading members end up
  in range and seed the list while the front ranks still wait. Expect all members `inside` the destination
  by the deadline (arrived ones may shoot). No `orderDone`: shooting arrivals are not idle.

At least one must fail before step 3. **If neither fails, stop and report**: B-003 then has no known
reproduction, and the condition and scenarios are still worth keeping. I have not computed the timings.

### 3. Guard (sim)

`src/sim/src/group_combat.cpp`, anonymous namespace:

```cpp
// A member still on its way to a place of the group's march: walking, not yet started, or stopped short.
bool onMarch(const Group& group, const Unit& unit) noexcept;
// group.order == GroupOrder::WalkTo && (WalkAction || (MemberOrderTask &&
//     (pending != PendingOrder::None || (exact && unit.tile != orderTile))))
```

In `World::checkForFight`, ranged branch (`:137-147`), after the empty-offender `continue`:

```cpp
ordered = true;          // stays before the skip
if (onMarch(group, *unit)) continue;
```

`ordered` must be set first: otherwise a check where only marching members are in range would clear the
list and repeat the walk every 5 ticks (`:168-171`). Melee is unchanged. No header change.

Effects to accept: a marching ranged group that is attacked helps only with members already arrived;
`Halt` and formation turns are walks too, so members move to their places before shooting. A member that
stopped short may still scan by itself (P1); the order check re-sends it only while idle. If a scenario shows
that, apply the same test in `checkForEnemy` (`unit_walk.cpp:442`), not otherwise.

Do not change P1 for arrived members: shooting from the destination is Remake behaviour. Do not require a
facing in the march: keeping it is Remake behaviour.

### Impact and size

- Save, state hash, network: **none** (no new state). Replays and recorded hashes of fights with a marching
  ranged group will differ. Scenario format gains one key.
- Check: content and sim tests, the scenarios `archer*`, `march_*`, and `mission_determinism`.
- Size: read about 900 lines, write about 160 (content 40, scenarios 100, sim 15, docs 5). One slice.
