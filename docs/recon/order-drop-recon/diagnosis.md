# Order drop diagnosis (B1, B2)

Read-only diagnosis of two owner reports. Code at branch `feat/sim-mv1-slot-claim` (tip `1f865c42`); Remake at
`D:\Projekty\kam_remake_ref` checkout `c24539f` (r16397 behaviour). Nothing was built or run: every runtime claim below
is read from code and marked **inference** where it is not a direct reading.

## B2: blocked archers forget a walk-away order and resume shooting

### Cause (plain words)

A player's walk (and halt) order does not clear the group's offenders list, which Remake does. So every 5 ticks the
group's fight check keeps handing a pending `Fight` to every archer that is not shooting and has an offender in range,
overwriting the walk; an archer blocked by its mates stands on a node, so it takes that `Fight` at once and shoots
again. Its walk order is gone (not paused), and the group's order check skips it while it fights, so it only goes back
to its slot when the fight ends.

### Path in our code (verified)

1. `World::apply(OrderGroupWalk)` → `orderGroupWalk` → `issueGroupWalk`: no `offenders.clear()`
   (`src/sim/src/group_order.cpp:477-488`, `124-144`, `545-571`). Same for `apply(OrderGroupHalt)` / `orderGroupHalt`
   (`group_order.cpp:490-494`, `219-230`). Only attack unit (`:263`), attack house (`:352`), storm (`:399`) and a
   player's feed (`:530`) clear it. ADR-0011 pkt 12 states only "the attack command clears the offenders"
   (`docs/decisions/0011-combat.md:116`), and `order-commands.md:33-35` lists only feed; no deviation records it
   (`docs/design/deviations.md` has no offender entry). So it is an omission, not a decision.
2. Tick order in `updateGroups`: `checkForFight` every `fightCheckEvery` ticks, then `takeMemberOrder` for every member
   (`group_order.cpp:768-790`).
3. `checkForFight`, ranged branch: every member not `memberInFight` gets, for the last offender within
   `withinRangedRange`, `order.pending = PendingOrder::Fight` and `attackingUnit` (`src/sim/src/group_combat.cpp:130-161`).
   This overwrites the member's `pending` whatever it was (a pending `Walk` included).
4. `takeMemberOrder`: a pending `Fight` on a walking member waits until the walk is on a node, not stepping, not
   pushed, no exchange (`group_order.cpp:680-687`), then `fightEnemy` replaces the `WalkAction` by a `FightAction`
   (`:688-693`, `src/sim/src/combat_fight.cpp:89-131`). The walk to the slot is lost; `orderTile` stays, `pending` is
   `None`.
5. Why only the blocked ones: a freely walking unit arriving on a node starts its next step in the same unit update
   (`src/sim/src/unit_walk.cpp:290-293`, `326-330`, `464-515`), so at the group phase it is always mid-step and the
   `Fight` waits. A unit blocked by a mate waits on its node in the interaction ladder (`unit_walk.cpp:505-511`,
   `src/sim/src/unit_interaction.cpp:204-244`, row 8 `markWaiting` `:624-638`), status `Trying`/`Waiting`, not `Pushed`,
   so it qualifies at once. **Inference** from these readings: the members that stand still because of the house behind
   the formation are exactly the ones that resume shooting. A free walker's stale pending `Fight` is taken when its walk
   ends on its slot; the fight's own validation then ends it if the target is out of range.
6. Nothing puts the member back: `updateGroups` runs `checkOrderDone` only when not all members of a ranged group fight
   (`group_order.cpp:771-785`); there a fighting member is neither idle nor `Pushed`, so it is not re-sent
   (`group_order.cpp:978-987`). It returns to its slot only after `endFight` leaves it idle (`combat_fight.cpp:159-170`),
   within the pushback limit.
7. The offenders do not run out by themselves: the ranged prune keeps live enemy offenders (`group_combat.cpp:31-77`,
   `forgetMinors` is melee-only), and the "nobody ordered and nobody fights" clear (`group_combat.cpp:168-171`) never
   fires while a recaptured archer is shooting.

### Remake at the same point

- Observable: the player's walk and halt commands pass `aClearOffenders = True`
  (`src/game/gip/KM_GameInputProcess.pas:1010`, `:1012`); `OrderWalk` and `OrderHalt` then call `ClearOffenders` when
  `CanTakePlayerOrders` (`src/units/KM_UnitGroup.pas:1910-1911`, `:1496-1497`). Attack unit, attack house and storm
  pass `True` too (`KM_GameInputProcess.pas:1006-1009`).
- Observable: `CheckForFight` exits at once with an empty list (`KM_UnitGroup.pas:932-935`), so no member gets
  `OrderFight` during the retreat; the ranged help (`:937-958`) is the same rule as ours.
- Internal: the member level is the same as ours: `OrderFight` overwrites `fNextOrder` (`KM_UnitWarrior.pas:634-638`),
  `TakeNextOrder` starts the fight when `CanInterruptAction` (`:930-939`). Remake does not retry or protect the walk; it
  just never issues the fight, because the list is empty.
- Observable: a walking archer does not search (`KM_UnitWarrior.pas:666-667`, `:698-702`); ours matches
  (`src/sim/src/combat_policy.cpp:80-87`, `unit_walk.cpp:436-451`).

### Fix that removes the cause

Clear the offenders when a walk or halt **command** is applied, as for the attack commands: in
`World::apply(..., const OrderGroupWalk&)` and `World::apply(..., const OrderGroupHalt&)` (after `mayOrderGroup`, before
the order), `group.offenders.clear()` (the walk already resets `pushbackCount` in `issueGroupWalk`; halt goes through
the same). Not in `orderGroupWalk`/`issueGroupWalk` themselves, because `orderRepeat`, `followTarget` and the
post-prune repeat must keep the list (ADR-0011 pkt 12, Remake passes `False` there: `KM_UnitGroup.pas:1503-1509`).
Open point (answered): Remake's `OrderFormation` and `OrderLinkTo` take `aClearOffenders`
too (`KM_UnitGroup.pas:1518-1519`); the input handler passes `True` for both, and for feed, storm and every attack
(`KM_GameInputProcess.pas:1003-1012`). So formation and link clear as well (done in FX1). The split commands
(`OrderSplit`, `:1638-1639`) clear the list too whenever the group can take player orders, whoever issues them; ours
already clears in `orderGroupSplit`. B1 candidates 2 and 3 stay as stated: no retry, no change (owner's decision).

- Module: `sim` only. Files: `src/sim/src/group_order.cpp` (2 apply overloads, ~6 lines), comment in
  `src/sim/include/kr/sim/world.hpp` if the apply contract is documented there; docs `docs/decisions/0011-combat.md`
  pkt 12 bullet and `docs/architecture/movement/groups/order-commands.md` (Feed bullet generalised). Read ~150 lines,
  write ~10 code + ~6 doc lines, plus one scenario (~45 lines).
- No save or hash change (the field already exists and is saved).

### Scenario (ADR-0017)

`tests/data/scenarios/archers_retreat_past_house.json` (sketch):

- Terrain ~40x24 grass with a full-height mountain column at x = 12 (legend `"M": "mountain"`, as in
  `archers_house_blocked.json`), so the enemy cannot reach the archers.
- Enemy hand 1: a tough melee group (e.g. `sword_fighter`, count 9, columns 3) at x ≈ 8, standing (no order), within
  4..10.99 tiles of the archers' front row.
- Hand 0: `bowman` count 15, columns 5, facing W, at x ≈ 17; a hand-0 house (e.g. `store`) placed directly east of
  the formation's rear row so its members cannot all step straight back.
- Orders: tick ~60 (after the first volley) `walk` to a tile ~16 tiles east, past the house, facing E.
- Expect: `{ "at": 55, "group": "archers", "projectilesMin": 1 }` (the fight started); `{ "by": <order+~150>,
  "group": "archers", "inside": [<east rect>], "orderDone": true }`; `{ "at": <same>, "group": "enemies", "alive": 9 }`
  is optional. Deadlines are guesses to measure once (the store footprint and timings need tuning).
- Existing vocabulary suffices (`projectilesMin`, `inside`, `orderDone`; houses with `owner`). Useful but optional: a
  group key counting members in a `FightAction` (`fightingMax`) or `projectilesMax`, to assert "no shooting after the
  order" directly rather than through arrival. Existing `archer_retreat.json` does not catch the bug: its archers are
  not blocked and its enemy is melee that closes in.

## B1: a group order is ignored by the whole group or part of it

### Candidates, ranked

| # | Cause | Who ignores | Same in Remake? | Fit with report |
|---|---|---|---|---|
| 1 | Walk/halt keep the offenders (B2's cause); the fight check overwrites the members' new order every 5 ticks | Ranged: members standing on a node with an offender in range (part). Melee: every member not fighting, sent back to an offender (whole or part) | No: a defect | High for walk/halt orders, after any fight contact; not for attack orders (they clear) |
| 2 | A melee member's house-attack march falls short (blocked, no route): phase 0 ends the attack, and the group never gives it again | Part (those whose march failed) | Yes: Remake's task also ends on a failed walk and the group does not repeat it | High for the "attack a house" example; re-issuing gives a fresh march |
| 3 | The order gate: a melee group with any member fighting a warrior refuses every player order, silently | Whole group | Yes as a rule; Remake's UI also refuses | High for "whole group" with melee near enemies; re-issuing works once that fight ends |

**Candidate 1, melee variant (verified reading).** `pruneOffenders` forgets offenders for a melee group only when some
offender is melee (`group_combat.cpp:42-43`, `67-75`); a melee group whose only offenders are enemy shooters keeps them
until they die. Its `checkForFight` then gives every non-fighting member `pending = Walk` to an offender's tile, forced,
every 5 ticks (`group_combat.cpp:148-166`), replacing the player's walk to the slot. Remake: same help code
(`KM_UnitGroup.pas:960-986`), but the walk command cleared the list first. Fixed by the same change as B2.

**Candidate 2 (verified reading).** Melee phase 0: if out of reach and the march cannot start (`walkUnitTo` false), and
the unit is not within `meleeCheck100`, `endHouseAttack()` (`src/sim/src/house_attack.cpp:82-95`); ranged: phase 0/1
band checks end it (`house_attack.cpp:154-175`). `checkHouseAttack` deliberately never re-gives it
(`group_order.cpp:434-441`). A re-issued command turns `current` back to `AttackHouse` via a fresh pending order
(`group_order.cpp:359-391`, `639-655`), which explains "re-issuing makes them obey". Remake: `TKMTaskAttackHouse`
phase 0 walks once, phase 1 ends the task when the walk failed (`src/units/tasks/KM_UnitTaskAttackHouse.pas:98-118`;
Observable), and goAttackHouse's order check only tests the house (`KM_UnitGroup.pas:1036-1039`). So the rule matches;
what may differ is **how often** a march falls short in our walk ladder (e.g. a crowd of busy, locked attack stays
around the house turning the goal into `kDestBlocked`, `unit_interaction.cpp:464-503`). Not verified: needs a run.
Not a defect by the reference; a retry would be a visible improvement needing the owner's approval.

**Candidate 3 (verified reading).** `mayOrderGroup` → `acceptsGroupOrder(groupOrderContext)` with
`inFight = groupInFight` (any member in a fight with a living warrior) (`group_order.cpp:451-475`,
`src/sim/src/group_combat.cpp:81-94`); melee in a fight takes no player order (`order-commands.md:25-28`). The UI sends
the command anyway (`src/game/src/group_march.cpp:138-139`), so it is dropped without feedback. Remake:
`CanTakePlayerOrders` is the same gate (`docs/research/kam-remake/unit-group-orders.md:159`, citing
`KM_UnitGroup.pas:715-725`; not re-read here). A late order refused whole is deviation #13. Not a defect; a UI cue
(the group panel already greys its buttons, `src/game/src/group_panel.cpp:104`) is the only lever.

Lower, not ranked: `takeMemberOrder` ignores a walk to the walk's current goal even when a different goal is pending
(`group_order.cpp:704-710`), kept from Remake's `ChangeWalkTo` comparison; only an A-then-back-to-origin order within
one step could hit it.

### What the owner can check in game

- Which orders: if only **walk/halt** orders are ignored, and only **after the group exchanged blows or arrows**, it is
  candidate 1. If the ignored ones are **attack house** orders, candidates 2 or 3.
- Melee or archers: archers never hit candidate 3 (they pass the gate).
- Whole group vs part: whole group, and some member of a melee group was visibly fighting when the order was given →
  candidate 3. Part of the group that **did start towards the house and then stood still** near the others → candidate
  2. Part (or all) that turned **back towards an enemy** (melee runs at an archer, archers start shooting) within a
  second of obeying → candidate 1.
- After the B2 fix, any remaining walk-order drops are not candidate 1.

### Fix per candidate

- 1: the B2 fix (same change).
- 2: none by the reference. If the owner wants members to retry, the order check for `AttackHouse` would re-give the
  attack to idle members whose `current` fell back to `Walk` (in `checkHouseAttack`, `group_order.cpp:434-449`, ~15
  lines), a recorded deviation. Owner's decision.
- 3: none in `sim`; optionally UI feedback when the gate refuses (a `game`/`ui` change, owner's decision on the look).

### Scenarios

- Candidate 1, melee: a melee group whose member picks a fight with a lone enemy bowman (the bowman shot from range
  and then stands within reach, so only a ranged offender is on the list), then a `walk` order away; expect `by`
  order+~100 `inside` the destination rect and `orderDone`. Vocabulary exists.
- Candidate 2: a 3x5 melee group `attackHouse` on a small enemy house with a crowded approach; expectation "every living
  member is attacking the house" is **missing vocabulary** (`attacking` checks only the group order,
  `src/content/src/scenario_expect_table.cpp:651-684`); a group key such as `membersAttackingHouse` (count of members
  with `current == AttackHouse`, or `idleMax`) would have to be added first. Only useful if the owner asks for a retry.
- Candidate 3: covered by `group_order_test` gate cases (`order-commands.md:63-68`); no scenario needed.
