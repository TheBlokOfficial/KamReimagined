# Army sim vs Remake r16397: player-visible differences (pinned to commit 844ce41, not updated)

Scope: `sim` movement, groups, combat, as read from deviations.md, ADR-0009/0011, recon notes and code. Estimates: S = data flag or a few lines, M = one slice <= 300 lines, L = more. Not verified: `combat.json` and `movement.json` numbers against Remake (only `orderDoneEvery 7`, pushback 2.5/1.07, `turnStay 50` match the Remake lines read), the `game`/`ui` layer, anything added to Remake after r16397.

## Dormant alternative-mode code (nothing to revert in behaviour)

`assets_src/units/movement.json:24-30`: `lanes false`, `shieldLeader false`, `rowDepart false`. So `group_lanes.cpp`, the `shieldedLeader`/`swapWithLeader` branch (`unit_interaction.cpp:128-206, 418-436`), `planRowDeparture` (`group_order.cpp:98, 221-224`), the lane masks in `unit_walk.cpp:142-143` / `world.cpp:261` / `pathfinder.hpp:91-113`, and the `departTick` waits (`group_order.cpp:616, 952`) are compiled but inactive. `movement_rules.cpp:121-144` still requires the keys. Removal is cleanup, S-M, no visible change. No `standard2` identifier exists in `src` (grep); no `MovementMode` check made. `orderDoneEvery` is 7 as in Remake (`KM_UnitGroup.pas:1017-1021` per storm-collision.md). #25/#26 are withdrawn and have no active setting in the data file.

## Differences (behavioural or design changes)

| # | Name | Remake r16397 | Ours | Where | Revert |
|---|---|---|---|---|---|
| B1 | Slot trade between group mates | A member reaching a slot held by a standing mate of its group pushes it away | Trades order targets with the standing mate (only if the mate is nearer the walker's target; once per way, `traded`), no push | #28; `unit_interaction.cpp:176-206, 413`, `group_order.cpp:591, 621-626`, `unit.hpp:345` (saved field) | M: drop `tradeTargetsWithStanding` call and `traded`; save-format bump. Beware: backlog knownBugs (march_column_pass, march_mountain_detour) may change either way |
| B2 | Storm button lockout | Storm button stays active during the run | Greyed for the longest possible run | #27; `StormCooldowns`, `stormRunTicks()` in `game` | S-M, UI only, independent |
| B3 | Group order gate in sim | Gate checked by UI only; late MP order partly executed | Sim rejects whole order after fight began | #13, ADR-0009 pkt 7, `group_order_gate.cpp` | S-M; invisible in single player |
| B4 | Archers, house attack, too close | Within 4 tiles: Stay(20), task ends | Walks to nearest tile in 4..10.99 band and shoots | #19; `house_attack.cpp:153-162` | S (remove the `walkUnitToHouseBand` branch); `rangedTooCloseStay` already holds the Remake path |
| B5 | Archers, house attack, tasks renewed | Ended task never renewed; members stand idle | Every 7 ticks an idle member re-takes the attack | #18; `combat_policy.cpp:42`, `group_order.cpp:417` | S (return false) |
| B6 | Archers with no route | Order dropped silently | Same plus event and refusal sound | #17; `group_order.cpp:261`, `world_event.hpp:61`, `game` | S |
| B7 | Melee helpers, offender prune | Offenders list cleared at once when no member fights | One check of grace (`pruneGrace`) | #22; `group_combat.cpp:33-37`, `group.hpp:71` | S-M (saved field) |
| B8 | Projectile prediction diagonal | x0.70 of diagonal speed | x1.00 | #21; `combat.json:27` `predictDiagonal100` | S (set 70) |
| B9 | Landing shot hit-test | Animals and corpses absorb the shot | Skipped | #23; `combat_policy.cpp:30`, `projectile.cpp:324` | S (return false) |
| B10 | Slinger reload at house | Byte wrap when anim shorter than firing step | Floored at 0 | #24; `combat_policy.cpp:67-71`. Conditional on data (rogue `firingStep 15`); whether the condition holds was not checked | S |
| B11 | Melee vs civilian switch | No switch | Accepted but NOT implemented (`warrior_civilian_switch.json` knownBug; no `switchFromCivilian` in `src`) | #20 | none, already Remake-like |
| B12 | Slot assignment tie-breaks | Remake's solver for <= 25 members | Own exact solver, prefers member on own index; greedy part is Remake's | ADR-0009 pkt 6, `formation_assignment.cpp:71-130`, logic.md:50. Documented in ADR, not in deviations.md | M (port Remake solver, needs Remake read); tie cases only |
| B13 | Route shape and cache | Cache, heap artefacts, non-optimal routes sometimes | Always optimal A*, tie shape pinned, no cache | ADR-0009 pkt 2, 8; ADR-0014. Not in deviations.md | L, not advised |
| B14 | Update order / simultaneous blows | Hand order, end of list first | Slots ascending; lower slot strikes first, killed unit deals no blow; death anim up to 1 tick off | ADR-0009 pkt 4, ADR-0011 pkt 2. Not in deviations.md | L; matters for contested tiles and mutual kills |
| B15 | Pushed member in order check | Every check also re-sends a member whose walk `WasPushed` (`KM_UnitGroup.pas:1026-1028`) | Only idle members (`group_order.cpp:938-950`), so a pushed member returns after its walk ends | Undocumented (logic.md S12, call it Int; delay <= 1 step + 7 ticks) | S: add the `Pushed` walk status to the correction branch |
| B16 | Destroyed house | Ruin remains, damaged house burns | Vanishes, no ruin, no fire | ADR-0011 Konsekwencje line 246 ("gap, not a deviation"); status today not re-checked | M, belongs to the houses ADR |
| B17 | Passing-by attack (AI) | AI idle melee attack passers | `passingByRange100 = 0`, no AI yet | `combat.json:2`, S11 | Waits for the AI ADR |

## Remake bug fixes (kept apart, owner allows them)

B4 (unfinished code), B5 (dead retry), B6 (silent drop, UI hint), B7 (list cleared too early), B8 (wrong constant), B9 (hit-test side effect), B10 (byte type), B2 is design not bug. #14 (animal diagonal) is not army. Combat `knownBug` scenarios are our own open bugs, not fixes: `march_column_pass`, `march_mountain_detour` (march stalls), `archers_house_crowd`, `archers_house_blocked`; backlog also lists archers shooting on retreat (not reproduced). They are undocumented differences of behaviour, cause unknown; B1 is a suspect for the stalls (unverified).

## Dependencies and notes

- B4 and B5 share the house-attack path; reverting B4 first leaves archers standing under #18's retry, so revert B5 with it or test both.
- B1 and the dormant flags are one area (ADR-0012 leftovers); B1 is the only active one.
- Storm vs pushed member: `storm-collision.md:36` is outdated; `abandonWalk(id, true)` (`abandon_walk.cpp:10-22`, `group_order.cpp:663`) already lets a pushed member take a storm like Remake. The two storm proposals (leader direction, delay from order tick) are not in code.
- B3/B2 are invisible or UI only; the player-visible army core is B1, B4, B5, B12-B15.
