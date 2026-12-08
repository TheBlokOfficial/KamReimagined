# Storm and abandoning a walk

Part of the [combat architecture](../README.md). Code: `storm.cpp` (`updateStorm`), `abandon_walk.cpp`
(`abandonWalk`), `World::orderGroupStorm` and the storm branch of `takeMemberOrder` in `group_order.cpp`,
`acceptsStorm` in `group_order_gate.cpp`, `StormAction`, `AbandonWalkAction` in `unit.hpp`. Design and ids:
[combat.md](../../../design/combat.md) E15 (`C69`-`C74`, `S9`, `S18`), [ADR-0011](../../../decisions/0011-combat.md)
pkt 13, 14. Numbers: `combat.json` `storm` (stamina, row delay, group types), `melee.stormSearchRange100`;
`movement.json` `speed.stormPercent`.

## What a storm is

A storm is a melee group's run: each member runs straight ahead in the direction he stands, one row after another,
fights the first enemy that comes within reach and otherwise runs until he is worn out. The group keeps the order
`Storm` afterwards; nothing ends it.

## Order (`orderGroupStorm`)

- **Gate.** `acceptsStorm`: the group type is in `storm.groupTypes` (data: `melee`; pikemen, cavalry and archers are
  refused) and the group is not in a fight. It does not look at the order's source, so a mission-source storm obeys
  the same rule. A refused command changes nothing and returns false. The general order gate is in
  [order-commands.md](../../movement/groups/order-commands.md).
- **Group state.** Offenders and pushback cleared; `order = Storm`; `orderKind` from the source; no order tile, no
  facing, no target unit, group or house.
- **Members.** Each member gets a forced `MemberOrderTask` with `pending = Storm` and
  `stormDelay = (index / unitsPerRow) * rowDelay`, capped at 255, so row `r` starts `r * rowDelay` ticks after the
  front row (5 ticks in the data). The delay counts from the tick the member takes the order.

## Taking the order (`takeMemberOrder`)

Shared member-order machinery is in [orders-and-member-task.md](../../movement/groups/orders-and-member-task.md);
the storm branch is:

- A member already in a `StormAction` drops the new storm and keeps running.
- A walking member gives the walk up with `abandonWalk(id, true)`: unlike the house attack, a pushed member gives it up
  too (as Remake's storm does). If that refuses (an exchange step), the order waits in `pending`.
- Then `canInterruptAction(unit, forced)` must pass; the order waits otherwise.
- Taken: `StormAction{delayLeft = stormDelay, stamina = staminaMin + below(staminaRandom), tilesRun = 0}`. The stamina
  is drawn once, here, from the member's combat stream, so it is 12 or 13 with the data.

## The run (`updateStorm`)

The action is locked for its whole length, the wait included, so other orders stay in `pending` until it ends. Each unit
update:

1. While `delayLeft > 0`, count it down and stand (drawn as the Walk animation).
2. A decision is taken only on a node, never mid-step.
3. From the second tile on (`tilesRun > 0`), look for an enemy in `findStormEnemy`, at `stormSearchRange100` (1.42
   tiles) in every direction, so a diagonal enemy is not run past. Found: note the fight and call `fightEnemy`; the run
   is over. The lock keeps the ordinary `checkForEnemy` from firing, hence this own scan; it is skipped on the first
   node (`tilesRun == 0`).
4. Step ticks: the tiles `0 .. stamina-2` use the storm pace (`stormStraight`, `stormDiagonal`, the walking pace
   divided by `stormPercent / 100`); the last tile `stamina-1` is walked at the normal pace, the unit worn out. The two
   tables come from `stepTicksOf` ([data-files.md](../../movement/data-files.md)).
5. The run ends in a plain stay when `tilesRun >= stamina`, the pace is 0, or the next tile cannot be entered (a unit,
   terrain, a vertex, a blocked diagonal).

The group's `OrderRepeat` and `checkOrderDone` do nothing for `Storm`, so after the run the members stand and
`order` stays `Storm`. A walk order given during a run waits in `pending` and is taken at its end.

## Abandoning a walk (`abandonWalk(id, evenIfPushed = false)`)

Turns a `WalkAction` into `AbandonWalkAction`: the unit finishes the step it is on (the step lives in `Unit`, so
`completeStep` releases the tile reservation and the vertex as after any step) and ends standing on its next tile.
Refused (false) when the unit is not walking, is in an exchange step (`kDoExchange`), or is pushed and the caller did
not allow it. Callers: the group's walk, house attack and storm, and many economy tasks (builders, carriers,
citizens at home, the inn, house work). A hunger death waits for an abandoning unit's step to end
(`unit_walk.cpp`).

## Invariants

- A storming member is locked from the order's start to the stop; no other order and no automatic fight starts in it.
- `stamina >= 1` (the load rejects 0) and `pending <= Storm`.
- The stamina draw happens at the take, one per member, in group order, so the same seed gives the same runs.
- Run length: a storm always ends, either by stamina (12 or 13 tiles, last one slow) or by contact.

## Deviations from Remake

None numbered for the simulation. [Deviation #27](../../../design/deviations.md) is on the interface side: the storm
button and key are greyed for the longest possible run (D7; `src/game/src/group_panel.cpp` computes it from
`staminaMin + staminaRandom - 1`).

## Gaps

- Proposed, not built: leaving a forced fight (the candidate of ADR-0011 pkt 16 that would change `mayAutoEngage`,
  which always returns true) and any way to stop a storm run.
- Which group types may storm is data (`storm.groupTypes`), not code.

## Tests

`storm_state_test`: save, load and hash of the storm action and the pending order; the animation per phase of a run;
the load rejecting zero stamina and a pending order past `Storm`; an archer's facing rule (`faceAny`).
`group_order_test`: the gate; refusal for pikemen, cavalry and archers (`C74`); equal delay and stamina for the same
seed (`C69`); a 12-tile run takes 87 ticks and 13 tiles 94, row by row, deterministic (`C70`, `C73`); a pushed member
gives up its walk for a storm. `world_save_test`: a unit abandoning its walk mid-step saves and loads. `movement_rules_test`
checks `stormPercent` and the storm step ticks. No test found by name for: a storm meeting an enemy on a diagonal
(`C71`), a walk order during a run (`C72`), the abandon refusal cases; check `group_order_test` before relying on it.
