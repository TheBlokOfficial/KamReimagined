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

## B1 follow-up

Owner's new observations (melee only, no archers, no enemy units near): (a) a one-knight group ordered to attack a
house ignored it at ~1-2 tiles and obeyed after moving away (or the reverse; unsure); (b) a pikemen group far from the
house: once all ignored the order, once only one member (top/front row) obeyed. Code read at branch
`feat/sim-mv2a-lanes` (working tree); nothing built or run. Runtime claims not read directly are marked **inference**.

### Path: attack-house command to a member hitting the house (verified reading)

1. UI: a right click on a visible enemy house gives `OrderGroupAttackHouse` (`src/game/src/group_attack.cpp:31-33`).
2. `orderGroupAttackHouse`: gate (`mayOrderGroup`, not re-read), alive/enemy/known checks, offenders cleared, then
   `issueGroupAttackHouse` (`src/sim/src/group_order.cpp:345-356`).
3. `issueGroupAttackHouse` gives **every member** a fresh `MemberOrderTask` with `pending = AttackHouse`,
   `targetHouse`, `current = Walk` (`group_order.cpp:368-391`). No slot or tile is computed from the leader: each member
   later measures from its own tile to the nearest house cell. So "only the leader gets the order" and "target from the
   leader's position" are ruled out.
4. `takeMemberOrder` (in `updateGroups`, before the units in the same tick, `group_order.cpp:741`, `786-790`): a walk is
   abandoned (`abandonWalk`, not while pushed/exchanging, `src/sim/src/abandon_walk.cpp:18-24`); then if
   `canInterruptAction` it sets `current = AttackHouse`, `houseAttackPhase = 0`, **`houseAttackTick = m_tick`**
   (`group_order.cpp:644-655`). The unit's action is **not** touched. `canInterruptAction` is true for any unlocked
   stay, whatever its remaining ticks (`src/sim/src/combat_policy.cpp:64-78`, `src/sim/include/kr/sim/unit.hpp:886-895`).
5. `updateHouseAttack` runs in `updateUnit` after the action (`src/sim/src/unit_walk.cpp:318-349`). A phase runs only
   on a `StayAction` with `ticksLeft == 0`, unlocked, not stepping (`src/sim/src/house_attack.cpp:70-74`).
6. Melee phase 0 (`house_attack.cpp:82-95`): out of `meleeReach100` (100, `assets_src/units/combat.json:49`) the march
   starts **only if `m_tick == houseAttackTick` or `m_tick - houseAttackTick >= attackHouseRetry`** (40,
   `assets_src/units/movement.json:15`). Otherwise, if out of `meleeCheck100` (142, `combat.json:50`),
   `endHouseAttack()` (`current = Walk`, `src/sim/include/kr/sim/unit.hpp:359-364`).
7. `checkHouseAttack` never re-gives an ended attack while the house stands (`group_order.cpp:434-441`); the member just
   stands. No fight state is involved (no enemies near).
8. Route to the house: `walkUnitTo(house, reach)` → `houseGoal` / `startWalkTo` / `planRoute` from `unit->next`
   (`unit_walk.cpp:90-133`). Already within reach → empty route, walk ends next tick; reach test is the same exact
   squared test everywhere (`src/sim/include/kr/sim/pathfinder.hpp:34-37`, `51-53`; `house_attack.cpp:32-34`), so no
   off-by-one between route goal, walk end and phase check. Orthogonal neighbour (d² = 1) is in reach; diagonal
   neighbour (d² = 2) is out of reach but within check 1.42, so it still attacks if no route.

### Causes that fit both (a) and (b), ranked

| # | Cause | Distance dependence | Slot dependence | Same in Remake? |
|---|---|---|---|---|
| 1 | First march gated on "the tick the order was taken"; a member in an unlocked timed stay takes the order but runs phase 0 later, so the march is not due and the attack ends | Fails only beyond 1.42 tiles; adjacent (d ≤ 1.42) always works | Only members standing in a 50-tick turn/after-fight stay drop it; members still walking or idle past the stay obey | **No: a defect** |
| 2 | (Candidate 2 above) march falls short in a crowd and ends the attack | More members fall short the larger the group / the more crowded the house | Part | Yes |

**Cause 1 in plain words.** When a member arrives on its slot and faces the wrong way, the group turns it and makes it
stand for 50 ticks (5 s) (`group_order.cpp:969-977`, `turnStay: 50`, `movement.json:22`); a fight's end does the same
(`src/sim/src/combat_fight.cpp:168`, `afterFightStay: 50`, `combat.json:43`). That stay is unlocked, so the attack
order is taken at once and stamps `houseAttackTick` with the current tick, but phase 0 waits for the stay to end. When
it ends 2..39 ticks later, the march is neither "in the order tick" nor "a retry", so it does not start; a member
farther than 1.42 tiles then ends its attack, and the group never repeats it. Window (verified arithmetic): stay with
`k` ticks left when the order is taken fails for `2 <= k <= 40`, i.e. roughly 1 to 5 s after the member turned.
Members still walking at the order obey (the abandoned walk becomes a plain stay in the tick it ends, then the order is
taken with a fresh tick, `unit_walk.cpp:339-344`, `group_order.cpp:644-655`), and so do members idle longer than the
stay. A walk without a facing keeps the old group direction (`group_order.cpp:548`), so almost every walk that does not
end heading the group's old way ends in this turn stay. The civilian-fight path already works around the same gate by
back-dating the tick (`combat_fight.cpp:104-106`), which shows the gate's intent ("march due") was not applied to the
order itself. Ranged phase 0 has the same `due` gate (`house_attack.cpp:151-166`), so archers would drop it too (their
phase 1 band check ends it).

Fit, **inference**: (a) the knight at ~2 tiles (beyond 1.42) right after a short repositioning walk sat in his turn
stay and dropped the order; next to the house (≤ 1.42) it would have worked anyway; after "moving further" the order
probably came either more than ~5 s after he stopped, within the first second, or after a walk that needed no turn.
Distance is the visible variable, timing the real one. (b) a group ordered within ~5 s of stopping: every member that
had turned drops it ("whole group"); a member still walking to its slot, or one that needed no turn, obeys ("only one").
Which row that is depends on the walk, not on a rule that favours the front row.

**Remake at the same points.**
- Internal: `TakeNextOrder` for `woAttackHouse` abandons a walk and, when `CanInterruptAction`, creates
  `TKMTaskAttackHouse` without touching the action (`src/units/KM_UnitWarrior.pas:940-962`); the task runs only after
  the current action finishes (`src/units/KM_Units.pas:2652-2657`). Same as ours up to here.
- Observable: phase 0 for melee is an unconditional `SetActionWalkToHouse(fHouse, 1)`; phase 1 ends the task only if
  the walk ended beyond `GetFightMaxRange` (`src/units/tasks/KM_UnitTaskAttackHouse.pas:98-108`, `143-149`). There is
  no tick gate, so a late phase 0 still marches.
- Observable: the 50-tick turn stay exists in Remake too (`src/units/KM_UnitGroup.pas:1014-1022`), and an idle warrior
  is put in `SetActionStay(50)` whenever it has no action (`KM_UnitWarrior.pas:1126`), so in Remake the march may start
  up to ~5 s after the order, but it always starts. Not checked whether ours copies the idle 50-tick stay.

**Fix that removes the cause (`sim` only).** Make the first march due whenever phase 0 first runs, not only in the order
tick: in `takeMemberOrder` (`group_order.cpp:653`) set the tick so the march is due (as `combat_fight.cpp:105-106`
does) and drop the `m_tick == houseAttackTick` alternative in favour of that in both gates (`house_attack.cpp:86`,
`151-152`). Constraint: the save check requires `houseAttackTick <= m_tick` (`src/sim/src/world_save.cpp:412`), so no
sentinel above the tick; back-dating `m_tick - min(m_tick, retry)` leaves an edge for `m_tick < retry` (first 4 s),
which also hits the civilian path today; covering it cleanly needs either the gate to accept `houseAttackTick == 0` in
phase 0 or a saved "march due" flag (save format change: orchestrator's call; the back-dating variant changes no
format). No hash change in meaning beyond values. Doc: `docs/architecture/combat/groups/house-attack.md:36-44`
(state that the first march starts when phase 0 first runs). About 10 code lines, ~120 lines to read.

**Scenarios (ADR-0017), vocabulary exists.** Trick to put members into the turn stay: at tick 0 order `walk` to the
group's own tile with a new `facing` (not "positioned" since the direction differs, `group_order.cpp:556-564`; the
member's walk target is its own tile, so it does not move, and `checkOrderDone` turns it with a 50-tick stay).
- `house_attack_after_turn_knight_d{1,2,5}.json`: grass ~30x20; enemy house (owner 1, any small type) ; `knight`
  count 1 columns 1 facing S, placed directly south of the house's bottom cell at nearest-cell distance 1, 2, 5.
  Orders: tick 0 `walk` to own tile `facing: "N"`; tick 20 `attackHouse`. Expect d=2,5:
  `{ "by": 60, "group": "k", "movedSince": 20 }` and `{ "by": 400, "house": "target", "damageAtLeast": 1 }`; d=1
  (control, passes today): `damageAtLeast` only. Today d=2 and d=5 should fail (**inference**).
- `house_attack_after_turn_pikes.json`: `pikeman` count 9 columns 3 at ~15 tiles from the house, same tick-0 turn,
  `attackHouse` at tick 20; expect `{ "by": 80, "group": "p", "movedSince": 20 }` (every member starts) and
  `{ "by": 600, "house": "target", "damageAtLeast": 1 }`. Do not assert all 9 within 1.42 (a small house has too few
  cells around it; that is candidate 2's territory).
- Tune: whether the scenario spawn has an initial locked stay (`src/sim/src/world.cpp:211`) and whether orders apply
  before `updateGroups` in their tick decide if tick 20 is inside the window; measure once. Optional vocabulary: a
  group key counting members with `current == AttackHouse` (`membersAttackingHouse`), which would assert the drop
  directly rather than through movement.

### Ruled out (verified reading)

- Only the leader ordered / targets from leader position: every member gets its own task (`group_order.cpp:368-391`).
- Target tile = own tile or a mate's: no tile is chosen; the route goal is "within reach of any house cell"
  (`unit_walk.cpp:104-113`).
- Off-by-one in reach: route, walk end and phase check use the same exact test (step 8 above).
- Fight left over / group-in-fight gate: no enemies in the owner's cases; `groupInFight` needs a living enemy warrior
  (candidate 3 above).
- UI: the house click order (`group_attack.cpp:28-34`) checks an enemy unit first, then the house; with no enemy units
  near, a click on the house gives the attack. A click hitting the own knight's sprite was not checked (UI picking not
  read).
