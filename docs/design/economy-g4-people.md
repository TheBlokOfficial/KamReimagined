# Design note: economy G4, people

Status: input to the G4 ADR; reviewed (review, approve with fixes), fixes applied.

Stage G4 of phase 3 ([status](../status.md)): the economy makes and keeps its people. This note is the behaviour spec
of the school, the barracks and recruits, condition and starvation, the inn, thoughts and their bubbles, and warrior
feeding, plus the UI and render pieces they need. It extends the G1 to G3 models
([ADR-0015](../decisions/0015-economy-g1.md), [ADR-0018](../decisions/0018-economy-g2.md),
[ADR-0019](../decisions/0019-economy-g3.md)).

**Sources.** Research in `docs/research/kam-remake/`: [school](../research/kam-remake/economy-g4-school.md) (SC),
[barracks](../research/kam-remake/economy-g4-barracks.md) (BR), [condition](../research/kam-remake/economy-g4-condition.md)
(CD), [inn](../research/kam-remake/economy-g4-inn.md) (IN), [warrior food](../research/kam-remake/economy-g4-warrior-food.md)
(WF), [people UI](../research/kam-remake/economy-g4-people-ui.md) (UI), [citizen home](../research/kam-remake/economy-citizen-home.md)
(CH), [unit panel](../research/kam-remake/gui-unit-panel.md), [house panel layout](../research/kam-remake/economy-house-panel-layout.md),
[delivery task](../research/kam-remake/economy-delivery-task.md); our code: code-map.md
(CM, pinned to `313b57b`). Tick = 100 ms. Type: Observable or Internal. Remake numbers are the spec even where a Remake
comment doubts them (school 164 ticks; the barracks comment "3/4" is stale, the value is 0.6).

**Hand-over rule.** Every change visible on two things happens on one tick, named the effect tick; the tables give
the other ticks relative to it. No step adds a stand tick, and a check that can start something (training, a meal) runs
in the same tick as the change that enables it, not in a later poll.

**No tick per task step.** Remake runs each task step on the tick after the previous step ends, so every step costs a
tick even when it does nothing. We run the next step on the tick the previous one ends, with no stand tick. This
removes ticks in three places: the inn visit (entry, slot, each skipped food check: up to ~5 ticks, I5), the
graduate's first idle step (§2) and the restart of the hungry walk-out loop (I8). Accepted as
[deviations.md](deviations.md) #38. Scenarios assert our ticks, with Remake's measured ticks in a comment.

## 1. Scope

| In G4 | Out of G4 |
|---|---|
| school: queue, training, graduate leaving the door | Remake-only dismiss and `thDismiss`: a [product direction](deviations.md#d47), not designed here |
| barracks: recruits entering, equipping, panel, rally point, group linking | peacetime blocking (no peacetime mode yet); AI equip and AI feeding (no AI yet) |
| condition decay, hunger, starvation death | mission unit locks: no lock state; the train buttons ignore locks until scripts (phase 4); mission barracks stock (B9) |
| inn eating, eaters drawn in the inn, the hungry walk-out | barracks ware and recruit accept flags, delivery and take-out modes: with G5 delivery modes |
| thoughts Eat and Death, bubbles for every thought | troop hunger message: [backlog](../backlog.md) until a message list exists (§7 F8) |
| warrior feeding: Feed button, order, delivery, refill | sounds (eat sound on Feed): the sim emits events only; the hungry-worker icon of the house panel (UI §2): backlog "House panel leftovers" |

## 2. School

| # | Element | Design | Type |
|---|---|---|---|
| S1 | Queue | 6 slots: slot 0 in training, 1..5 waiting; any mix of types (SC §1). Trainable list: 14 types in UI order, a data list on the school (§8 X3) | Observable |
| S2 | Add | `count` units of one type, one at a time, into the first free waiting slot (UI: 1, or 10 = fill); a unit put in slot 1 runs the start check (S4) at once, so with gold the fill takes the freed slot too and holds six, without gold five (`KM_HouseSchool.pas:116-133`); full queue ignores the rest. Optional move of the added unit to slot 0 (Shift) or 1 (Ctrl) as in S5, honoured only with `count` 1 (the UI sends it only so). Order inside one command, as Remake's add-then-move (UI §1): add, start check, then move the added entry from wherever it now is | Observable |
| S3 | Remove | Waiting slot: slots above shift down. Slot 0: training cancelled at any time, the reserved gold is free again, the next unit starts at once if gold is there. RMB removes the slot and every slot after it (SC §1, UI §1) | Observable |
| S4 | Start | Slot 0 empty, slot 1 filled and ≥ 1 gold in the school: slots shift up, 1 gold is reserved (stays in the input slot, the panel shows stock − 1), training starts. The check runs on enqueue, on remove or move, on the gold delivery tick and on graduation; no gold: the queue waits (SC §2). The gold demand and the scenario `inputMin/Max` read the physical stock, so the reserved gold counts | Observable |
| S5 | Move | A slot moves to a lower index only. Moving to 0 cancels the current training and starts the moved unit, unless it has the same type or slot 0 is empty, then it goes to 1 (SC §1). The displaced trainee goes back to slot 1 (the entries between shift down one) and its training restarts from zero when it starts again; its reserved gold is freed and the moved unit reserves 1 | Observable |
| S6 | Duration | 164 ticks from start S to the graduate tick E: 10 initial, phases 0..4 of 29 ticks (school animation Work1..Work5), phase 5 of 9 ticks with the school idle (SC §2) | Observable |
| S7 | Progress | Bar = (30·phase + ticks in phase) / 150 for phases 0..4, 0 with no training (UI §1); 0 in the initial 10 ticks and in phase 5, because the bar reads the school's work phases and the idle state clears them (`KM_HouseSchool.pas:293-305`, `KM_Houses.pas:2447-2454`; the initial 10 ticks are the new unit's opening stay, `KM_Units.pas:1275-1277`). The page refreshes every tick, as Remake's does | Observable |
| S8 | Trainee | No unit exists until E: the trainee is the queue entry plus `trainingStart`. At E the start condition is drawn (C2) minus the decay Remake's invisible trainee suffers in (S, E] (164 div 10 = 16), and `conditionPhase = S mod 10`, as if the unit were created at S: same numbers as Remake at no cost | Internal |
| S9 | Destroyed | Queue cleared, training cancelled, the gold is lost with the house. A unit already created at E survives and leaves by the existing rule for units inside a destroyed house (SC §3). In the school sim slice (§10) | Observable |
| S10 | No worker | The school has no worker; its animation is derived from the training phase (SC §2) | Observable |

**Tick sequence, training and graduation** (S = start tick, E = S + 164, the effect tick):

| Tick | School | Graduate |
|---|---|---|
| S | slot 1 → 0, gold reserved, progress 0 | none |
| S+10, +39, +68, +97, +126 | animation Work1..Work5 | |
| S+155 | animation idle | |
| E | slot 0 cleared, reserved gold leaves the input slot, start check (the next unit may start at E) | created inside the school (invisible), start condition set (C2, S8), event `UnitTrained` |
| E+1 | | exit step begins at the door: visible, walks to the street tile (left, centre or right; all blocked: waits inside, retries each tick) |
| arrival | | on the street tile; the same tick it runs the idle logic of a mission-placed unit of its type (citizen seeks a home per CH, serf joins logistics, builder the construction pool). Remake runs it one tick later (SC §3 "Out"; #38) |

**Spawn in a house.** A new `World` entry point creates a unit inside a house and starts the existing house exit step on
the next tick, whatever the order of house and unit updates within the tick, so a graduate exits at E+1. The barracks
(B5) uses it too: commands apply at the end of tick T ([ADR-0002](../decisions/0002-simulation-core.md) §3), so T+1 is
the earliest possible exit, the same latency as every command, and no deviation. Today only `insertUnit` exists, which
needs a free tile (CM §1).

## 3. Thoughts

| # | Element | Design | Type |
|---|---|---|---|
| T1 | Values | Tasks keep setting `Unit::thought` (None, Quest, Home today, CM §2). Eat and Death are not stored: the shown thought is a pure read `shownThought(unit)` = None while dying; Death if condition ≤ 120; Eat if condition < 360 and the task thought is None or Quest; else the task thought (CD §3). Remake's sticky Death and its "clear above 360" give the same result, because condition only rises by eating or feeding, which always jumps above 360 (minimum restore 810). Pins: Eat at 359, not at 360; Death at 120; Home beats Eat. Phase-4 scripts that set condition break this equivalence; the script slice then revisits T1 | Observable |
| T2 | Who | Every unit with condition, warriors included (WF §1); the serf `?` stays as now | Observable |
| T3 | Visibility | Drawn only for units drawn in the world: not inside houses, not while dying; selection does not change it (UI §3) | Observable |
| T4 | Sprites | Ranges of 8 in the unit sprite set: Eat 6250, Home 6258, Build 6266, Stone 6274, Wood 6282, Death 6290, Quest 6298 (UI §3); in a data file. Build, Stone and Wood show only once G2 build tasks set them (§12) | Observable |
| T5 | Frame | One global counter (the world tick), all bubbles of a type in phase: `step = tick mod 7 + 1`, sprite `last + 1 − step`, so it plays backwards and the first sprite never shows (UI §3) | Observable |
| T6 | Place and depth | Sprite bottom 1.5 tiles above the unit anchor (standing-frame bottom), x by the sprite pivot; it follows the interpolated unit position; depth = unit feet + 0.02, in front of its unit and the warrior flag, behind a house in front (UI §3) | Observable |

## 4. Barracks and recruits

| # | Element | Design | Type |
|---|---|---|---|
| B1 | Wares | The 11 warfare wares only, no stock cap (u16). Demand always open, 1 per ware; warfare goes to a store only when no barracks of the hand accepts it; a store→barracks offer gets +10000 cost while the barracks holds more than 50 of the ware (BR §1). Current barracks inputs and demand cap: open for mapping | Observable |
| B2 | Recruits enter | The barracks is a home for any number of recruits of its hand; a free watch tower wins (barracks distance ×1000) ([backlog](../backlog.md) "Recruits and the barracks"). A recruit joins the barracks' FIFO list on the tick it is inside, leaves it on the tick it steps out (to eat) or dies (BR §3) | Observable |
| B3 | Equip list | 9 warrior types in UI order: militia, axefighter, swordfighter, bowman, crossbowman, lance carrier, pikeman, scout, knight; costs 1 of each ware per BR §1 table; data (§8 X3) | Observable |
| B4 | Can equip | ≥ 1 recruit in the list and every cost ware ≥ 1 (BR §1) | Observable |
| B5 | Equip | On the command tick T, per unit up to `count` (capped 100), stopping at the first failure: cost wares −1, the first recruit is removed silently (no death, no event), a warrior is created inside with condition 1620 (fixed, 0.6 × 2700, no draw), `UnitTrained` (BR §1) | Observable |
| B6 | Step out | Exit from T+1 by the spawn rule (§2). On the tick he reaches the street tile: he joins the nearest warrior of the same group kind (melee, anti-horse, ranged, mounted) already in a group within radius 5 (tie: smaller distance², then lower group id); else a new 1-man group. Joining re-squares the formation to `ceil(sqrt(count))` per row unless the player set it, and repeats the group's last order. Only a new 1-man group walks to the rally point, when set and reachable (BR §1) | Observable |
| B7 | Rally point | Per barracks, default unset (tile below the entrance). Set by right-click on the map with the barracks selected; refused without a walk route from the entrance (BR §1). Minimap right-click comes with a minimap order input | Observable |
| B8 | Destroyed | Recruit list cleared, recruits leave as from a destroyed home (CH §3), stored wares vanish (BR §3) | Observable |
| B9 | Mission stock | `ADD_WEAPON`, `ADD_WARE_TO_LAST` into the first barracks and `UNIT_ADD_TO_LAST` recruits inside: not in G4, since the importer is another subsystem than the recruits slice; it stays in the [backlog](../backlog.md) item "G2 fix leftovers (session 78)". Scenarios place recruits with `houses[].recruits` | Observable |

**Tick sequence, equip** (T = command tick, the effect tick): T wares −1, recruit removed, warrior created inside,
recruit count and ware counts change on the panel; T+1 exit begins; arrival tick: group joined or created, rally walk
ordered. With `count` > 1 every warrior is created at T and they leave one per free street tile.

**Panel** (BR §2, positions there). Ware grid of 11 flat buttons with counts (`-` for 0, K-abbreviated from 1000),
the wares the chosen type needs shown pressed; recruit button with the recruit count; unit name; three scrolls; previous,
equip, next. Equip enabled only when B4 holds; LMB 1, RMB or Alt 10, Shift+LMB 100, Shift+RMB 1000, capped 100.
Arrows step one, RMB or Alt jumps to the end; the chosen type is shared by every barracks of the hand. Ware and recruit
clicks do nothing in G4 (flags are out, §1). The school chooser works the same way (UI §1). The chosen type survives save and load,
as in Remake: one school choice and one barracks choice per hand, in sim hand state, set by `SetUnitChoice` (X1) and
saved and hashed like other hand state. The save has no non-sim part (it is `World::visit` and nothing after it,
`world_save.hpp`), so a client section would be a new format for two values; a hand field set by a command also gives
each player of a multiplayer game his own choice. The panel shows the clicked value at once and the sim value applies
at the end of the tick.

## 5. Condition and starvation

| # | Element | Design | Type |
|---|---|---|---|
| C1 | Decay | −1 per 10 ticks for every unit with a hand, inside or outside houses, working or walking, warriors and recruits included; not while it holds an inn slot (I5). Stops at 0 (CD §1). Each unit decays on ticks where `(tick − creationTick) mod 10 = 0`; `creationTick mod 10` is a saved `u8` `conditionPhase` (Remake decays per unit, out of phase; graduates per S8). Animals have no hand and never decay. Pins: −1 per 10 ticks, paused with a slot | Observable |
| C2 | Start | Units created by the school or a mission: `Round(2700 · (0.6 + signedFixed(0.1)))` in `Fixed` (ADR-0002 §5 maps `KaMRandomS2` to `signedFixed`), domain `StartCondition`, subject unit, nonce the creation tick (CD §1); graduates then lose 16 (S8). Barracks warriors 1620 fixed, no draw. The function and its domain come with the school sim slice; the decay slice switches the mission importer (today's draw in `game`, CM §1) to it | Observable |
| C3 | Thresholds | Hungry < 360; Death thought ≤ 120; the inn serves while < 2430; death at ≤ 0 (CD §2). Data (§8 X3) | Observable |
| C4 | Death | On the tick of the last decrement: `World::kill` with no killer (CM §1). A unit inside a house walks out first (CD §2). Nothing is left behind; a carried ware is lost and its delivery released; an eater frees its slot; a recruit leaves the barracks list; a warrior with a food request closes it (F6). No message for one citizen | Observable |
| C5 | Condition bar | The unit panel shows condition / 2700 ([unit panel](../research/kam-remake/gui-unit-panel.md) rows `ConditionBar_Unit`). Missing today: condition is read only by the group panel (CM §1) and selection picks groups only (`unit_pick.cpp:57`), so a UI slice adds single-unit selection and a minimal unit panel with the bar before the inn lands | Observable |
| C6 | Rule | Decay is never merged before both the inn and warrior feeding work: mission units start at 1350..1890 and would all starve within ~25 min of testing, warriors included | Internal |

## 6. Inn and eating

| # | Element | Design | Type |
|---|---|---|---|
| I1 | Who | Citizens, recruits, serfs, builders; never warriors (IN §1) | Observable |
| I2 | When | Hungry, and only between tasks: a running task is never interrupted. A citizen in its home starts the search from the tile below the door. A hungry serf takes no follow-up delivery from a house; after handing food to a warrior a hungry serf goes to eat (IN §1) | Observable |
| I3 | Serf into an inn | A hungry serf delivering into an inn that has food and a free slot stays inside and starts eating on the delivery tick; the ware just delivered is already in stock when its meal check runs (IN §1) | Observable |
| I4 | Inn choice | Own inns with food > 0, a free slot and a walk route to the tile below the entrance; the smallest squared straight distance wins; on a tie the lower house id, matching Remake's first found (IN §1). Food and slots are checked only at the decision. The route test is the existing walk-connectivity query (`walk_connect.cpp`), not a path search, since the choice runs every tick for each idle hungry unit | Observable |
| I5 | Visit | Walk to the door, enter. On the tick it is inside: take a slot (free slots scanned cyclically from a random start `below(6)`, domain `InnSlot`, subject unit) and run the food checks in order bread, sausage, wine, fish (the inn's input order): eat a food when condition < 2430 and the ware is in stock; bread and sausage once each, wine and fish only while fewer than 2 foods were eaten. Each meal lasts 116 ticks; the next check runs on the tick the meal ends, skipped foods cost no tick (#38). After the last check on tick X: slot freed and the eater gone from the table at X, the unit visible at the door at X+1 (exit step by the spawn rule, §2), normal logic next (home, work, deliveries) (IN §2) | Observable |
| I6 | Restore | Bread +1080, sausage +1620, wine +810, fish +1350, capped at 2700 (IN §2); a per-ware value in data | Observable |
| I7 | Full inn | No free slot on arrival: the unit leaves at once without eating, as if the inn were unavailable, and looks for an inn again between tasks. Remake instead lets it eat fish without a slot, a bug: [deviations.md](deviations.md) #37, accepted | Observable |
| I8 | No inn | Serf and builder: Eat thought, normal idle logic, the search repeats between tasks. Citizen outside its home: goes home. Citizen or recruit inside its home: the hungry walk-out loop, repeated with no cooldown until fed or dead: stay 20, walk out, stand 4, walk in, stay 20 + `below(10)` (domain `HungryWalk`, subject unit); the loop restarts on the tick the last stay ends, Remake a tick later (IN §1; #38) | Observable |
| I9 | Interruptions | Inn destroyed: the visit ends, slot freed, eaten food stays eaten. Inn empties mid-visit: remaining checks fail, the unit leaves. Home destroyed while eating: it keeps eating. Unit dies: slot freed. No player command cancels a visit (IN §3) | Observable |
| I10 | Panel | No inn page: the generic "Needs" page with the four food rows already matches Remake (UI §2) | Observable |
| I11 | Eaters drawn | A slot is drawn once it has a food: x offset −0.5/0/+0.5 and y −0.05/0/+0.05 tiles by `slot mod 3`; direction `2k − 1 + slot div 3` with k = 1 wine, 2 bread, 3 sausage, 4 fish; the unit's eat animation from the meal start tick; owner colour (UI §2) | Observable |

**Tick sequence, meal** (T = meal start, the effect tick): T ware −1 in the inn, condition + restore, the slot shows the
food and its animation starts, decay paused since the slot was taken; T+116 next food check in the same tick, or slot
freed (the exit then shows at T+117). Remake spends a tick per task step between entering, taking the slot and each
food check (IN §2): its eater shows at the table 1 to 2 ticks later and leaves up to ~3 ticks later. We spend none
(#38); scenarios assert our ticks, with Remake's in a comment.

## 7. Warrior feeding

| # | Element | Design | Type |
|---|---|---|---|
| F1 | Button | The existing Feed button (CM §4) is enabled for an own group that can take orders, whatever its hunger (WF §1) | Observable |
| F2 | Order | `OrderGroupFeed{group}`: every living member with condition < 1485 (0.55 × 2700) and no pending request gets one food request; a second press adds nothing for pending members. The order first clears the group's offenders, as Remake's player order does (WF "Fighting"). No automatic request for a human hand (WF §1-2) | Observable |
| F3 | Demand | One demand per warrior, any of bread, sausage, wine, fish, priority above normal demands, from any food offer (store or producer output, not the inn). Route: walk passability to radius 1 of the warrior, no road, as builder demands (`targetUnit`, `RouteMode::Free`, CM §4). A plentiful ware wins more often: cost + `below(5 + 100 div offerCount)`, 155 for count 0 (WF §2); domain `FoodPreference`, salt = offer house or store id, subject = warrior, nonce = tick, so every recomputation in a tick yields the same cost (X6) | Observable |
| F4 | Refill | Condition set to 2700 whatever the ware (WF §2) | Observable |
| F5 | Moving target | The serf follows the warrior; the ware may be retargeted to another warrior's demand (WF §2) | Observable |
| F6 | Cancel | Warrior dies: demand closed, an en-route serf drops the trip and re-offers the ware. Already fed meanwhile: the delivery still refills (WF §2) | Observable |
| F7 | Groups | Request and condition are per warrior and travel with him on split or merge (WF §3) | Observable |
| F8 | Hunger message | Every 10 ticks per group; first message at once, then every 2400 ticks while a member is < 360 without a request; timer reset when none is (WF §1). In the [backlog](../backlog.md) until a message list exists; until then the Eat bubble is the only signal | Observable |

**Tick sequence, feeding** (T = hand-over, the effect tick): T is the tick the serf's walk ends within 1.5 tiles of
the warrior, measured diagonally between the two units' current tiles, not interpolated positions (WF §2 phase 6 runs in
the same tick, so no stand tick; a warrior who walked on restarts the walk on the same tick). At T the ware leaves the serf,
the warrior's condition becomes 2700, the request flag clears, the delivery closes; the serf stays 5 ticks; at T+5 he
goes to eat if hungry, else takes a new delivery, else walks back to the source (WF §2). Builder hand-overs free the
serf at once today ([backlog](../backlog.md) "Hand-over timing leftovers"); the 5-tick hold is built here for food.

## 8. Commands, state, events, data, save

| # | Element | Design | Type |
|---|---|---|---|
| X1 | Commands | Appended to the `Command` variant and codec (CM §3): `SchoolEnqueue{house, unitType, count, moveTo none/0/1}`, `SchoolRemove{house, slot, andAfter}`, `SchoolMove{house, slot, to 0/1}`, `EquipWarriors{house, unitType, count}`, `SetRallyPoint{house, tile}`, `OrderGroupFeed{group}`, `SetUnitChoice{school or barracks, unitType}`. Apply gate: own hand, complete house of the right kind (data list present), type in the house's list (for `SetUnitChoice`, in the school or barracks data list), slot in range and filled, count clamped (school ≤ free slots, barracks ≤ 100), `moveTo` only with count 1, tile on the map with a route; group feed uses the existing group order gate. No command draws from the RNG (B5 is fixed at 1620; enqueue, remove, move and choice draw nothing) | Internal |
| X2 | State | Unit: `conditionPhase` u8, `foodRequested` bool, tasks `EatTask{inn, phase, slot, mealsEaten}` (the meal end is derived from the slot's `mealStart` + `mealTicks`, so a loaded save cannot disagree) and `HungryWalkTask{phase, ticksLeft}`. School: `queue[6]` of unit type, `trainingStart` tick. Barracks: `recruits` vector of unit ids (FIFO), `rallyPoint` optional tile, warfare stock as u16 (widened if today's input slot is narrower, B1). Group: last order and a "formation set by the player" flag, if mapping finds them missing (B6). Hand: school choice and barracks choice (unit type, §4). Inn: `slots[6]{eater, food, mealStart}`. Logistics: the food-demand list by unit id, kept in id order and updated on request, refill, cancel and death, not by scanning all units for `foodRequested` each pairing pass. All int, no hashed-order iteration (inns and groups scanned in id order) | Internal |
| X3 | Data | `units.json` rules (beside `maxCondition`): hungry 360, death thought 120, inn serves below 2430, decay every 10, start 0.6 ± 0.1 of max (C2), trained 1620, feed below 1485; per warrior an `equip` ware list. `houses.json`: school `trains` (14 types, UI order) and its phase lengths (10, 29×5, 9); barracks `equips` (9 types, UI order) and its 11 warfare inputs; inn `eaterSlots` 6, `mealTicks` 116, `mealsPerVisit` 2, eating order = `inputs` order. `wares.json`: `foodRestore` per food ware. Thought sprite ranges (T4) in the unit sprite data, file open for mapping. Loader checks: listed types exist and have the right kind, restore only on food wares | Internal |
| X4 | Reads and events | Reads: school queue, progress and animation phase; barracks recruit count and ware counts; inn slots for drawing; `shownThought`; condition. Events: `UnitTrained{unit, house}`, starvation through the existing death path (a cause field if the event has one) | Internal |
| X5 | Save | `kWorldSaveVersion` bumps per slice without migration. In `visit` and `hashState`: everything in X2, including the barracks stock, the group flags, the hand choices and the food-demand list | Internal |
| X6 | RNG | `RngKey{seed, domain, salt, subject, nonce}` per ADR-0002 §5; new append-only `RngDomain` values, one stream per key per tick: `StartCondition` (subject unit, nonce creation tick, C2), `InnSlot` (subject unit, `below(6)`, I5), `HungryWalk` (subject unit, `below(10)`, I8), `FoodPreference` (salt offer id, subject warrior, F3). The pairing must evaluate each offer–warrior pair once per tick so the debug duplicate guard stays quiet | Internal |

## 9. Tests

Scenario files in `tests/data/scenarios/` ([ADR-0017](../decisions/0017-scenario-expectations.md)), which bring the
replay and save checks. Scenarios open in game, so a sim slice whose UI comes later is checked by running its scenario.

Vocabulary (parser, translation, evaluator, README row, CM §5). What exists today comes first; each feature's items
come with that feature, right after the sim slice that adds the command or read (§10):

| Slice | Item |
|---|---|
| 2 (today's state) | placement `units[].condition`, `groups[].condition` (all members) and `groups[].conditions` (per member, for "feed refills only members below 1485"); unit `condition`, `conditionMin/Max`; group `conditionMin/Max` over members; count of units and of groups by type and owner, optionally in an area, `min/max` (graduates, warriors out, joining versus a new group) |
| 6 (school) | orders `schoolEnqueue` (with `moveTo`), `schoolRemove`, `schoolMove`; house `schoolQueue` (types), `training` (type or none) |
| 15 (barracks) | placement `houses[].recruits` (count inside a barracks); order `equip`; house `recruits` (count) |
| 19 (rally) | order `rallyPoint` |
| 23 (inn) | house `eaters` (count); unit `thought` (the shown value) |
| 26 (feeding) | group order `feed`; unit `carrying` (the re-offered ware) |

House `inputMin/Max` reads the physical stock, so the school's reserved gold counts. A warrior dying en route needs no
new item: place him at condition 5, below 1485, and he starves at tick 50.

Scenarios for the review session: graduate at the door at S + 165 and gold −1 at E; queue waits without gold and
starts on the gold delivery tick; cancel of slot 0 keeps the gold and starts the next unit; full queue; equip of each
type spends its wares and one recruit, gives condition 1620, stops at the first failure of a count; join within radius 5
or a new group to the rally point; Eat thought from condition < 360, Death at ≤ 120, death at 0; a unit at 300 eats bread
then sausage and leaves at 2700 after 232 ticks without decay; wine then fish gives 2460; ≥ 2430 eats nothing; a 7th
eater leaves with the fish untouched (#37); no inn: the walk-out loop; feed refills to 2700 only members below 1485,
a second press adds nothing, a warrior dying en route re-offers the ware. They assert our ticks (#38), with Remake's
measured ticks in a comment.

Critical C++ tests with the slices: codec round trip of each new command; loader checks of X3; save and load only for
states the scenario runner's save point cannot reach (the runner already checks save, load and replay, CM §5).

## 10. Slices

Each ≤ ~300 new production lines and ≤ ~3–4 production files in one subsystem; scenario vocabulary and measured
scenarios are slices of their own. A `sim` slice is preceded by its mapping slice. Order: the school first, because it
unlocks checking G3's houses; every slice visible in game as early as possible (a sim slice in the same session as the
UI or vocabulary that shows it); feeding before decay, and decay only after the inn and feeding work (C6). "After"
names the slices that must be merged first; slices with the same predecessors can run in parallel.

| # | Goal | Files (main) | Lines | After | Owner checks in game |
|---|---|---|---|---|---|
| 1 | Data: all of X3 with its loader checks | `data`: unit, house and ware type loaders; `units.json`, `houses.json`, `wares.json` | 150 | | none |
| 2 | Vocabulary for today's state (§9) | `scenario_file.cpp`, `scenario.cpp`, `scenario_expect.cpp`, README | 150 | | none |
| 3 | School sim: `SchoolEnqueue` with codec and gate, queue, start check, 164-tick training, gold reserve and spend, spawn in house and exit, idle logic, start-condition function and `StartCondition` domain (C2, S8), destroyed school (S9) | new `school.cpp`, `command.hpp`, `command_codec.cpp`, `world.cpp` | 290 | 1 | with 4 |
| 4 | School page: chooser, scrolls, name, train button (1 / 10) issuing `SchoolEnqueue`; `SetUnitChoice` with its hand fields rides along (~40 sim lines) | `game/house_panel.cpp`, `ui/house_panel.hpp/.cpp`, `game_input.cpp`; `command.hpp`, `command_codec.cpp`, hand state | 290 | 3 | on any map: train a builder, he walks out and builds; the choice survives a save |
| 5 | School remove and move: `SchoolRemove`, `SchoolMove`, `moveTo` on enqueue (S2 order, S5) | `school.cpp`, `command.hpp`, `command_codec.cpp` | 140 | 3 | with 8 |
| 6 | School vocabulary (§9) | the scenario files | 100 | 5 | none |
| 7 | School page: WIP icon, progress bar, 5 queue icons, gold count − 1; school animation from the training phase | `game/house_panel.cpp`, `ui/house_panel.cpp`, house sprite builder | 200 | 4 | the queue and bar move; the school animates |
| 8 | School slot input: LMB, RMB, Shift, Ctrl on slots; Shift/Ctrl on train | `game_input.cpp`, `game/house_panel.cpp` | 80 | 5, 7 | cancel and reorder; gold stays |
| 9 | Thought bubbles: sprite data, frame and placement, `shownThought` read | `unit_sprites.cpp`, unit sprite data, `unit.hpp` | 150 | | `?` over homeless citizens, house over units walking home |
| 10 | Unit panel: single-unit selection, a minimal panel with name and condition bar (C5) | `unit_pick.cpp`, `game_input.cpp`, new `ui/unit_panel.hpp/.cpp` | 250 | | click a citizen: his bar shows the mission condition |
| 11 | Recruits enter the barracks: home search with tower priority, FIFO list, step out, death, destroyed barracks (B2, B8) | `citizen_home.cpp`, barracks state, `unit_death.cpp` | 200 | | recruits walk into the barracks instead of standing with `?` |
| 12 | Barracks wares (B1), if mapping shows it missing | `logistics.cpp`, `logistics_cost.hpp` | 120 | | weapons go to the barracks |
| 13 | Equip sim: `EquipWarriors` with codec and gate, spend wares and recruit, warrior inside at 1620, exit, new 1-man group | new `barracks.cpp`, `command.hpp`, `command_codec.cpp`, `world.cpp` | 220 | 11 | with 14 |
| 14 | Barracks page: ware grid with counts, recruit count, chooser (`SetUnitChoice`), equip button issuing `EquipWarriors` | `game/house_panel.cpp`, `ui/house_panel.hpp/.cpp`, `game_input.cpp` | 280 | 12, 13 | equip an axefighter, he walks out as a group |
| 15 | Barracks vocabulary (§9) | the scenario files | 80 | 13 | none |
| 16 | Group linking: join same kind within 5 (B6 tie rule), re-square, repeat last order | group code (mapping) | 200 | 13 | new warriors gather into one group |
| 17 | Rally point sim: state, `SetRallyPoint` with codec and gate, a new 1-man group walks there | `barracks.cpp`, `command.hpp`, `command_codec.cpp` | 130 | 16 | with 18 |
| 18 | Rally point input and flag: right-click with the barracks selected, flag drawn | `game_input.cpp`, render | 100 | 17 | set a flag, a new warrior walks to it |
| 19 | Rally vocabulary (§9) | the scenario files | 30 | 17 | none |
| 20 | Inn, citizens and recruits: `EatTask`, slots, inn choice, meals, restore, full inn (I7), interruptions (I9), exit X/X+1 | new `inn.cpp`, task code, `unit.hpp` | 280 | 10 | hungry units (placed below 360): they walk to the inn, stock drops, their bar fills |
| 21 | Inn, serfs and builders: idle hooks, serf into inn (I3), no follow-up delivery when hungry (I2) | serf and builder idle code, `deliver.cpp`, `logistics.cpp` | 150 | 20 | hungry serfs eat between deliveries |
| 22 | Eaters drawn in the inn (I11) | `unit_sprites.cpp` or house sprite builder | 150 | 20 | eaters sit at the tables with their food |
| 23 | Inn vocabulary (§9) | the scenario files | 60 | 20 | none |
| 24 | Feed order with a minimal delivery: `OrderGroupFeed` with codec and gate, offenders cleared, `foodRequested`, per-warrior demand on the builder `targetUnit` path, refill to 2700 on hand-over | `command.hpp`, `command_codec.cpp`, `world.cpp`, `logistics.cpp`, `deliver.cpp` | 220 | 21 | with 25 |
| 25 | Feed button enabled for an own group that can take orders, issuing `OrderGroupFeed` | `group_panel.cpp`, `game_input.cpp` | 40 | 24 | press Feed: a serf brings food, the group bar fills |
| 26 | Feeding vocabulary (§9) | the scenario files | 60 | 24 | none |
| 27 | Food delivery in full: priority, random preference (`FoodPreference`), follow, retarget, cancel and re-offer, 5-tick hold, hungry serf eats after the hand-over | `logistics.cpp`, `logistics_cost.hpp`, `deliver.cpp`, `delivery_target.cpp` | 250 | 24 | serfs follow a walking group; a warrior killed en route sends the ware back |
| 28 | Decay and starvation: decay with phase, pause with a slot, death at 0 (C4), the mission importer switched to the sim start-condition function (~10 lines in `game`); Eat and Death bubbles go live | unit update loop, `unit_death.cpp`, `mission_units.cpp` | 220 | 25, 27 | after ~20 min citizens walk to the inn; Eat and Death bubbles; unfed troops starve |
| 29 | Hungry walk-out loop (I8) | new task, home idle code | 150 | 28 | with no inn, citizens pop out of their homes and starve |
| 30 | Measured scenarios of §9 | scenario files | 0 | 29 | none |

## 11. Product direction

Remake's dismiss (a civilian walks to the nearest school and leaves, SC "Dismiss") with its `thDismiss` bubble is not
in KaM and not in G4; it is a candidate in [deviations.md #47](deviations.md#d47).

## 12. Open

Only lookups for the mapping slices remain; each names the slice whose mapping returns it.

1. **Remake lookups.** Hidden gold (S4): whether Remake's school demand counts the reserved gold (left to the review
   session). The progress bar (S7) and the displaced trainee (S5, confirmed by `KM_HouseSchool.pas:185-208`) are
   settled. Builder thoughts Build, Stone, Wood (T4): where Remake sets them and the matching G2 build-task phases; a few lines
   become a small sim slice after slice 9, more go to the backlog (slice 9).
2. **Our code.** School and barracks: units
   inside a destroyed house (S9, C4, slice 3); barracks inputs, demand cap and input slot width (B1, X2, slice 12);
   watch tower posts for recruits (B2, slice 11); a group join API, the last order and the "formation set by the player"
   flag (B6, X2, slice 16). Units: single-unit selection and unit names (C5, slice 10); where unit sprite data lives
   (T4, slice 9); how animals are marked so decay skips them (C1), a carried ware on death and a cause field on the
   death event (C4, X4, slice 28); the unit eat animation in `units.dat` (I11, slice 22). Logistics: that the pairing
   evaluates each offer–warrior pair once per tick (X6, slice 27). UI: scroll sprite ids (UI Open, slice 4).
