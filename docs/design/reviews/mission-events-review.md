# Mission events: design review

Review of [mission-events.md](../mission-events.md) against the contract's design-review rules, the research
[campaign-scripts-difficulty.md](../../research/kam-remake/campaign-scripts-difficulty.md), the code map
[mission-events-recon/code-map.md](../../recon/mission-events-recon/code-map.md), [sim.md](../../architecture/sim.md),
[fog-of-war.md](../fog-of-war.md), ADR-0025 and ADR-0026. Remake's code was not read.

**Verdict: approve with fixes.** The model (one-shot `{when, on, do}`, the ADR-0025 tree, slot 15b, definitions saved
like goals, build-time import, Normal only) is sound and covers P1-P12 with P13-P14 dropped as the owner decided. Two
findings would produce wrong visible behaviour if implemented as written (the `on attacked` source and the fog-gated
validation of event orders); the fog start actions need their order and their fit with fog groups pinned; one
reference rule may make TSK02 fail to load; R0 and three slices are oversized.

## Verdict per element

| Element | Tag | Verdict | Note |
|---|---|---|---|
| Import of TSK/TPR only, build time, no PascalScript | Internal | keep | ADR-0003 point 8 |
| Normal branch only, must be empty; no difficulty | Observable (as shipped no choice) | keep | importer test: non-empty Normal fails |
| One-shot event, no repeat/counter/variable | Internal | keep | every trigger is fixed-tick or once-only (P6-P11) |
| `when` = ADR-0025 tree, same evaluator | Internal | keep, with F8 | evaluated every tick (ADR-0025), so no cadence lag |
| `on attacked` from `HandAttacked` | Internal leaking into Observable | replace (F1) | |
| Slot 15b, file order, events as of 15b start | Internal | keep | matches sim.md "Events and reads up" |
| Actions as `Command` through step-11 apply and validation | Internal leaking into Observable | replace validation path (F2) | timing kept |
| Start actions in `populateWorld` | Internal | keep for unit/economy actions; replace for `fogShare` (F3) | |
| `coverFog`, `reveal`, `revealAroundOwn` | Observable | open (F4): order with initial stamps and `!CLEAR_UP`, and the visible-implies-explored rule | |
| `fogShare` | Observable | replace (F3): input to fog-group formation | |
| Group refs by start tile, resolved once | Internal | keep | |
| House refs by start tile, resolved once | Internal leaking into Observable | open (F5): when does the script call `HouseAt`? | |
| `randomCondition`, `MissionStart` domain | Internal (distribution Observable) | keep, with F10 | |
| `unitBlock`, `wareDistribution`, `storeAccept` | Observable once AI acts | keep, with F9 names | |
| Separate `.events.json` vs unlock file | Internal | keep, with F6 (one script reader) and an ADR-0026 note | |
| `EventState` saved and hashed in full | Internal | keep, with F11 | |
| Message log in `sim`, text resolved at display | Observable | keep | |
| Message UI per R0 | Observable | keep; R0 split (F7) | |
| Slice list E1-E8 | process | replace in part (F7, F12) | |

## Findings, by impact

**F1 (major) `on attacked` reads the wrong event.** `HandAttacked` is the attack *alert*: `combat_fight.cpp:244-249`
emits one for the victim's hand and, when the victim is a warrior, a second one with `owner = unit.owner`, the
*attacker's* hand; `world_houses.cpp:362` emits one for house damage; `projectile.cpp:246` at launch. Adding `by` to it
would make `attacked{hand: 4, by: 0}` fire when a hand-4 warrior attacks a hand-0 warrior (the reciprocal alert), or
when hand 0 damages a hand-4 house, both of which P9 ("a P4 unit is attacked by P0") does not include. TSK01's enemy
would then halt and counter-attack early. Fix: a new output-only `UnitAttacked{victim, victimHand, attacker,
attackerHand}` emitted at the points Remake raises `OnUnitAttacked` (melee hit or step, ranged hit or launch: research
question in R0b, F7); `on attacked` matches only it; `HandAttacked` stays the alert. If several match in one tick, bind
the first in event-list order (state this). Cost ~40 lines in E5. Risk low.

**F2 (major) event orders must bypass fog knowledge gates.** "Same apply function and validation as step 11" means fog
S7 ("attack only known houses", plans on never-explored tiles refused) would refuse TSK02's and TSK08's scripted
`attackHouse` whenever the AI group's fog group has not seen the target; the wave then never comes. Remake script
orders are not fog-gated. Fix: event actions are issued with `OrderSource::Mission` (code map section 2) and the S7
gates apply only to player and AI sources; add the TSK02-style scenario "attackHouse on an unexplored house fires and
the group walks" under `fog dynamic`. Note it in fog-of-war.md's S7 row too. Cost ~10 lines. Risk low.

**F3 (major) `fogShare` cannot be a start action after `populateWorld`.** Fog groups are fixed at match start from the
alliance matrix (fog-of-war.md "Fog groups") and the initial stamps are built by `WorldBuilder`; a later call cannot
split a group without the merge/split machinery the fog design defers. Fix: the events file's `fogShare` pairs are an
input to group formation: groups are cliques of the relation "mutual `Ally` and not listed in `fogShare`". Require the
importer to see both `PlayerShareFog(a,b,false)` and `(b,a,false)` (one direction alone fails the import, since a
one-way split is not representable), and extend fog S3's `[kam-remake]` alliance test to the effective relation after
P4, so the non-clique fallback (which would also cut a still-sharing pair) is proven not to fire in the 11 P4
missions. Cost ~30 lines, moves to a fog-side setup call in E6. Risk low.

**F4 (major) cover and reveal: order and invariant.** (a) Order: the note does not pin the order of initial stamps,
`!CLEAR_UP` (fog S4) and `coverFog`. If stamps or `!CLEAR_UP` are applied after the start list, the cover is undone. Pin:
initial stamps, `.dat` `!CLEAR_UP`, then the `start` list in file order, all before tick 1; scenario: after `coverFog` +
`reveal` a tile outside every script disc is unexplored at tick 1. (b) In dynamic mode `coverFog` clears `explored` but
leaves `viewers`, so tiles a house sees beyond its script radius (houses.dat sight vs script 10/13/18) are visible but
unexplored, a state the fog design never defines (render, `seenTiles` write rule). Open question: in Remake, after
`FogCoverAll`, does the start view show own sight radii or only script discs (already listed as "to verify")?
Recommendation if R0b cannot answer: `coverFog` sets `explored = (viewers > 0)` (a no-op on classic visible-equals-
explored), so visible implies explored always. (c) `coverFog {hand}` clears the whole fog group; state that the importer
requires the hand to be alone in its group after `fogShare` (true for TPR01-03, TPR05, all in P4). (d) State whether
`coverFog` clears the initial revealer discs. Cost ~20 lines plus a scenario. Risk medium (start view of 4 missions).

**F5 (major, uncertain) house references may need fire-time lookup.** Groups are taken by `GroupAt` at start (research
P7), but for P8 the research gives only `GroupOrderAttackHouse(g, States.HouseAt(x,y))` at tick N, which reads as a
lookup in `OnTick`. If the house at TSK02 (32,86) is not a `.dat` start house, "a tile that resolves to nothing is a
load error" makes TSK02 unloadable; if it is replaced or rebuilt by the player, the start id goes stale and the attack
is skipped while Remake attacks the new house. Fix: R0b or the mapping slice checks where `HouseAt` is called and
whether (32,86) and (104,102) are start houses in the `.dat`; if the call is in `OnTick`, store the tile and resolve to
"the house whose footprint covers it" at fire time, skip if none. Cost ~15 lines. Risk low.

**F6 (minor) two importers parse the same script.** `importMissionUnlocks` already fails on "anything else"
(`unlock_script.hpp:17`), and the events importer must skip what the unlock importer owns; two frame parsers each with
a skip list can drift, and neither proves every statement is claimed exactly once. Alternative (same output): one
`readCampaignScript` that classifies every statement once and fails on the unclaimed, feeding `importMissionUnlocks` and
`importMissionEvents`. The separate file is right (unlock format untouched), but ADR-0026 line 15 says "the format is the
one phase 5 extends with mission events"; the events ADR should say it supersedes that sentence. Cost ~60 lines of
refactor in E1. Risk low.

**F7 (minor) R0 is over its 3-question cap and mixes areas.** It carries the message stack (placement, sprites,
open/close, auto-open, order, limits, read state), the lost-hand drop, `GameTime` at the first `OnTick`, re-reveal after
cover, `FogRevealCircle` as initial revealer, plus F1's and F5's questions. Split: R0a message UI (one area, before E3);
R0b script runtime timing (first `GameTime`, `OnUnitAttacked` emission points, `HouseAt` call site, `ShowMsg` to a lost
hand), before E2 because the off-by-one fixes E2's test; the two fog questions go to fog S4's research. Cost: one more
research slice. Risk none.

**F8 (minor, uncertain) goal-only semantics in the shared evaluator.** ADR-0025: "a victory goal is satisfied by a lost
target". If that lives inside the condition evaluator, P10's `count(3, warriors) == 0` would hold once hand 3 is Lost
with warriors alive. Mapping slice: confirm the rule is in the goal step, not the leaf evaluator; else pass a mode.
Cost ~5 lines. Risk low.

**F9 (minor) action names contradict the sharing claim.** "Action names match the scenario order kinds (...
`setWareDistribution`)" but the table uses `wareDistribution` and `storeAccept` (scenario: `setWareDistribution`,
`setHouseAccept`). Use the scenario names, or drop the claim. `attackUnit {target: "attacker"}` is not a complete
`Command`: store the action as `{command template, targetFromOn}`. Cost none. Risk none.

**F10 (minor) `randomCondition` subjects collide.** Units and groups are keyed by "unit or group id" in one domain, so
unit k and group k draw the same value (same seed, domain, salt, subject, tick). Not wrong, but not "independent" as
claimed. Fix: separate salts for units and groups. Cost 2 lines.

**F11 (minor) save shape settled once.** E2 saves definitions; E5 adds `on` filters, E8 the `unitBlock` mask. Define
the full `EventState` layout (action variant, `on` filter, optional bound target) in E2 so later slices only fill it,
and validate the message log length against the number of message actions. Commands applied at 15b miss steps 12-15 of
that tick: restrict event actions to ones that need none (group orders, message, block) and say so for future
additions. Cost none. Risk low.

**F12 (minor) slice sizes and order.** E5 spans four modules (sim, data, content, tools) and two mechanisms; split into
E5a JSON `count`/`all`/`any`/`outcome` + importer P10 (visible: TSK01 armies-dead message) and E5b `UnitAttacked` (F1) +
`on` + importer P9. E4, E6-E8 each span three modules; acceptable at their size, but E6 depends on fog S4 (`!CLEAR_UP`,
F4), not only S1-S3. E1 must recognise every later pattern's statements to drop them, which pushes it past ~220 lines
unless F6's shared reader is used. E2 is not visible alone; keeping E1-E3 back to back in one session, as the fog S1-S2
precedent, is acceptable.

## What to pin with tests (Observable)

TSK04 message delivered in tick 10 and not 9 (after R0b fixes the off-by-one); TPR06 walk at 600 moves the group from
601; TSK02 `attackHouse` at 4500 under dynamic fog (F2); `on attacked` fires on the victim side only, not on a
reciprocal alert or house damage (F1); `all(count == 0)` in the tick the last warrior dies, and not when a hand is Lost
with warriors alive (F8); TSK01 `unitBlock` lifted in tick 18000; `coverFog` start view: tile sets of `reveal` and
`revealAroundOwn` with radii 4/9/16 and 10/13/18 through the fog stamp test, and a tile outside them unexplored at tick 1
(F4); P4 missions form the expected fog groups (F3); `randomCondition` in [50, 100] % and equal for equal seeds; save in
the firing tick then load equals the continuous hash.

## Deviation proposals

None needed. If R0a finds a message-stack element missing from the frozen sprites, it becomes a proposal, as the note
says. Exact Remake hunger values are not reproduced, only the range; not player-distinguishable, so not a deviation.
