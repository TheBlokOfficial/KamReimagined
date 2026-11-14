# ADR-0020: Economy G4: school, barracks, condition, inn, thoughts, warrior feeding

- **Status:** Accepted
- **Date:** 2026-11-14
- **Decided by:** orchestrator (see [contract](../../.claude/heliotrop/contract.md), section User decisions)

## Context
Stage G4 of phase 3 makes the economy produce and keep its people: the school trains workers, the barracks turns
recruits and warfare wares into warriors, condition decays and starves units, the inn feeds citizens, serfs and
builders, warriors are fed by serfs on the player's order, and thoughts show as bubbles over units. Behaviour the
player sees (numbers, timings, order of events) is specified by the note [economy-g4-people.md](../design/economy-g4-people.md),
as corrected by the review [reviews/economy-g4-people.md](../design/reviews/economy-g4-people.md) (fixes applied). The
note is the behaviour spec and holds the Remake numbers; this ADR binds the internal choices that span modules and the
save format, and extends the G1 to G3 models ([ADR-0015](0015-economy-g1.md), [ADR-0018](0018-economy-g2.md),
[ADR-0019](0019-economy-g3.md)). References such as `S4` or `X2` point to note elements.

## Decision

1. **Scope** (note §1): school, barracks with recruits, equip, rally point and group linking, condition decay and
   starvation, inn eating with eaters drawn, the hungry walk-out, thoughts Eat and Death with bubbles for every thought,
   warrior feeding, and the UI and render pieces these need (school and barracks pages, a minimal unit panel, thought
   bubbles, rally flag). Out: Remake's dismiss (a [product direction](../design/product-directions.md)), peacetime
   blocking, AI equip and AI feeding (no AI yet), mission unit locks and mission barracks stock (phase 4 and the
   backlog), barracks ware and recruit accept flags and delivery modes (G5), the troop hunger message (backlog until a
   message list exists), sounds (events only), the hungry-worker icon of the house panel (backlog).
2. **Deviations** (accepted by the owner in session 91): [#37](../design/deviations.md), a unit that finds the inn
   full leaves without eating, where Remake lets it eat fish without a slot (a bug); [#38](../design/deviations.md),
   no stand tick between task steps, so the inn visit, the graduate's first idle step and the hungry walk-out loop run
   a few ticks sooner than in Remake. Scenarios assert our ticks, with Remake's measured ticks in a comment.
3. **Hand-over rule** (note, top): every change visible on two things happens on one tick, and a check that can start
   something (a training, a meal) runs on the tick of the change that enables it, not in a later poll.
4. **School** (S1-S10): the trainee is no unit. The state is `queue[6]` of unit type and `trainingStart`; at the end
   tick the unit is created inside the school with the start condition of a unit created at the start tick, so the
   numbers equal Remake's at no cost. The school has no worker; its animation and progress are derived from the
   training phase. Gold is reserved by staying in the input slot while the panel shows stock − 1.
5. **Spawn in a house** (note §2): a new `World` entry point creates a unit inside a house and starts the existing house
   exit step on the next tick, whatever the update order. The graduate and the equipped warrior use it.
6. **Thoughts** (T1-T6): tasks keep setting `Unit::thought`; Eat and Death are not stored. `shownThought(unit)` is a
   pure read over condition and the task thought. Bubble sprites and frame rule are data and render; the bubble
   draws only for units drawn in the world.
7. **Barracks** (B1-B9): the barracks is a home for any number of recruits of its hand, kept in a FIFO list of unit
   ids; a free watch tower wins. Equip is one command applied at the end of tick T: wares and one recruit are spent, the
   warrior is created inside at fixed condition 1620 with no draw, and leaves by the spawn rule. Group linking and the
   rally point are sim state and commands, not UI logic.
8. **Condition** (C1-C6): decay is per unit, −1 per 10 ticks at the phase `conditionPhase` (a saved `u8`, the creation
   tick mod 10), paused while a unit holds an inn slot; animals never decay. Death on the last decrement goes through
   `World::kill` with no killer. The start condition is one sim function (domain `StartCondition`) used by the school
   and, from slice 28, by the mission importer. Decay merges last: not before both the inn and warrior feeding work.
9. **Inn** (I1-I11): one `EatTask{inn, phase, slot, mealsEaten}`; the meal end is derived from the slot's `mealStart`
   and the data `mealTicks`, so a loaded save cannot disagree. Inn choice is the smallest squared distance among own
   inns with food, a free slot and a walk route, using the existing walk-connectivity query, not a path search. The
   hungry walk-out is its own task, `HungryWalkTask`.
10. **Warrior feeding** (F1-F8): `OrderGroupFeed{group}` marks members below the threshold with `foodRequested`; each
    gets one demand on the builder `targetUnit` path (`RouteMode::Free`), priority above normal demands. The demand
    list lives in logistics, in unit id order, updated on request, refill, cancel and death. The delivery tick refills
    to 2700, the serf stays 5 ticks, then goes to eat if hungry. The pairing evaluates each offer-warrior pair once
    per tick so the duplicate guard in debug stays quiet.
11. **Commands** (X1): appended to the `Command` variant and codec: `SchoolEnqueue`, `SchoolRemove`, `SchoolMove`,
    `EquipWarriors`, `SetRallyPoint`, `OrderGroupFeed`, `SetUnitChoice`. The apply gate checks hand, complete house of
    the right kind, type in the house's data list, slot range, clamped count and, for the rally point, a walk route. No
    command draws from the RNG.
12. **Per-hand unit choice**: the school's and the barracks' chosen type is one value per hand, kept in sim hand state,
    set by `SetUnitChoice`, saved and hashed like other hand state. The save has no non-sim part (`World::visit`
    and nothing after it), so a client section would be a new format for two values; a hand field also gives each
    player of a multiplayer game his own choice. The panel shows the clicked value at once; the sim value applies at the
    end of the tick.
13. **RNG** (X6): new append-only `RngDomain` values on the existing `RngKey` scheme of ADR-0002 §5, one stream per
    key per tick: `StartCondition`, `InnSlot`, `HungryWalk`, `FoodPreference`. Nothing else draws.
14. **Data** (X3): no balance number in code. `units.json` rules (thresholds, decay period, start fraction, trained
    condition, feed threshold, per-warrior `equip` wares), `houses.json` (school `trains` and phase lengths, barracks
    `equips` and warfare inputs, inn slots, meal ticks, meals per visit), `wares.json` (`foodRestore`), thought sprite
    ranges in the unit sprite data. The loader checks that listed types exist, have the right kind and that restore sits
    only on food wares.
15. **Save and hash** (X5): `kWorldSaveVersion` bumps per slice without migration. Everything new in X2 goes in `visit`
    and `hashState`: unit condition phase, request flag and the two new tasks, school queue and start tick, barracks
    recruit list, rally point and stock, group flags, hand choices, inn slots, the food-demand list. No hashed-container
    iteration: inns and groups are scanned in id order.
16. **Tick order**: unchanged from ADR-0015 §10 and ADR-0018 §15. New code runs in its existing phase: tasks in the
    units phase, school, barracks and inn state in the houses phase.
17. **Testing**: behaviour a scenario can express is tested as a scenario file
    ([ADR-0017](0017-scenario-expectations.md)); each feature's vocabulary comes with its sim slice (note §9). The
    implementation slices add only the critical C++ tests: codec round trip of each new command, loader checks of the
    new data, and save and load for states the runner's save point cannot reach. The measured scenarios and the
    scenario pins of the note go to slice 30 and the review session.

## Alternatives considered

| Option | Why not |
|---|---|
| A unit object for the trainee, invisible for 164 ticks | A unit the sim must skip everywhere; the queue entry and a start tick carry the same state |
| Remake's one tick per task step | Costs ticks that show nothing; accepted as deviation #38 |
| Eat and Death stored as thoughts, set and cleared by tasks | Two sources of truth; the pure read gives the same result while condition only rises by eating or feeding |
| Unit choice as a client-side value outside the save | A new save section for two values, and one shared choice in multiplayer |
| Decay merged first, feeding later | Mission units start at 1350..1890 and would all starve in testing before anything can feed them |
| Path search for the inn choice | Runs every tick for each idle hungry unit; the connectivity query answers the same question |
| Polling for the training start | A tick of delay after the gold arrives; the check runs on the enabling tick |
| Scanning all units for `foodRequested` in each pairing pass | Cost grows with the unit count; the demand list is updated on events |

## Consequences
- **Gains:** the school, equip, inn and feeding with Remake's numbers and ticks except where #37 and #38 apply, all
  deterministic and covered by the replay and save checks of the scenario runner. A new house-spawn entry point serves
  school and barracks alike.
- **Losses:** old saves stop loading (version bump). Ticks of the inn visit, graduate and walk-out loop differ from
  Remake by design. Until the troop hunger message exists, the Eat bubble is the only signal for hungry troops.
- **Next:** 30 slices, ordered so the owner can check each in game early; slice 4 (school page) is the first point
  where workers can be trained and G3's houses checked. The queue (goal, module, line estimate, status) is in the
  [roadmap](../roadmap.md); the files and predecessors of each are in note §10. Each `sim` slice is preceded by a
  mapping slice. Implementation follows in the next session.
- **Open (TODO):** the lookups of note §12 are returned by the mapping slices: hidden gold in Remake's school demand
  (slice 3), progress bar in the first 10 ticks and in phase 5 (slice 7), the displaced trainee (slice 5), where
  Remake sets the builder thoughts (slice 9), barracks inputs and demand cap (slice 12), the group join API (slice 16),
  animal marking for decay (slice 28). The barracks ware grid (slice 14), unwanted in session 78, was accepted by the
  owner in session 91, since the equip costs need it.
