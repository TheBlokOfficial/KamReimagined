Pinned to commit 93e2124

# Session 45 and 44 open items: status on main

Sources: `docs/archive/sessions/2026-10/2026-10-27-combat-review.md` ("Odłożone", "Otwarte", brief "Poprawki po przeglądzie"),
`docs/archive/sessions/2026-10/2026-10-27-combat-impl-6.md` ("Otwarte"). Later notes read: combat-impl-7 to 11 (2026-10-28/29),
`2026-11-19-architecture.md` (revert list). Statuses: done, obsolete (by revert or process), open. "Unverified" means
the code was read but behaviour was not compared with Remake or run.

| # | Item | Status | Evidence | Fix |
|---|---|---|---|---|
| 1 | R2-2 ADR-0011 `fromRatio` wording | open | `docs/decisions/0011-combat.md:89` and `:233` still say "half-even"; `src/core/include/kr/core/fixed.hpp:15,36` rounds toward negative infinity | Replace "half-even" with "rounds down (floor)" at both lines |
| 2 | Projectile drawn one tick later than Remake (default mode) | open | `src/sim/src/snapshot.cpp:142` `elapsed = tick - min(tick, fireTick)`, no +1; `docs/research/kam-remake/combat-projectiles.md` has no note on it | Use `elapsed + 1` in the snapshot (or in `game`), and add the note to research §11 |
| 3 | R1 target change in `FightAction` without `attackingUnit`/victim call | done (kept by decision) | `2026-10-28-combat-impl-7.md:39`: stays, research describes only `OnPickedFight`; code `src/sim/src/combat_fight.cpp:202-205` unchanged | none |
| 4 | Missing `¬inFight` gate at the 6-tick check | done | `src/sim/src/unit_walk.cpp:283-285,421-422` (`memberInFight`, `canBeInterrupted`); closed by C6 per `combat-impl-7.md:62-63` | none |
| 5 | R3 `destroyHouse` aborting marches to a destroyed house | done | `src/sim/src/world.cpp:1994-2003` (stepping unit gets `AbandonWalkAction`, standing one stops); load check `world.cpp:2419-2421` | none |
| 6a | R4 `houseAttackPhase` invariant | done | `src/sim/include/kr/sim/unit.hpp:380-381`; `world.cpp:2423-2425` (house exists, tick not ahead) | none |
| 6b | R4 `RangedAttackNoRoute` event | obsolete by revert | It is deviation #17 itself (`docs/design/deviations.md:245-249`); implemented at `src/sim/src/group_order.cpp:261`, `src/sim/include/kr/sim/world_event.hpp:62`, goes with the #17 revert (session 112) | Remove with the army revert |
| 7 | C16 melee hit tick offset | done | `tests/sim/combat_melee_anchor_test.cpp:274-299` counts from step 0 (`tick - start - 1`), which is the spec's "first tick of the cycle" (`docs/design/combat.md:211`) | none |
| 8 | C17 untested (target killed before step 5, second enemy adjacent) | open | Only `tests/sim/combat_fight_test.cpp:283-306`: checks determinism and that the target switched, not the 5-7 tick delay nor the "after step 5 finish the cycle" rule | Scenario or test with a kill before and after step 5, expecting a strike 5-7 ticks later / next cycle |
| 9 | C20 untested (two pairs on opposite diagonals of one vertex) | open | No test names C20; `holdFightVertex` at `combat_fight.cpp:134-152`, only the save test `combat_fight_test.cpp:261` touches it | Test: second pair ends fight without a target search, nobody crosses the held vertex |
| 10 | C21 untested (melee in a fight ignores a march order) | open | No test; combat.md:216 is the only reference | Scenario: order a march during a fight, expect it to take effect only after the fight |
| 11 | C45a untested (slot swap keeps HP) | obsolete by revert | Tied to the slot trade #28 / B1 (`docs/decisions/0011-combat.md:191`, `deviations.md:300-305`) | Drop with the #28 revert |
| 12 | C51 untested (victim killed during a tile exchange) | open | No test mentions `PendingExchange` or exchange kills; code `src/sim/src/unit_death.cpp:57` | Test: kill in the exchange step, `isDeadOrDying` true at T, animation starts after the exchange ends |
| 13 | C55 / `pruneGrace` (#22) | obsolete by revert | `ADR-0011:193` ties C55 to #22; code `src/sim/src/group_combat.cpp:75-78`, `group.hpp:72,159`; save test `combat_fight_test.cpp:323` | Remove with the #22 revert; then C55 returns to Remake's rule (turn back at the first prune with nobody fighting) and may be tested then |
| 14 | C78 untested (`UnitDied`/`UnitRemoved` at T and T+Count, also under catch-up) | open (partly covered) | `tests/sim/combat_hp_test.cpp:192-223` covers the two events and their order; nothing for several ticks in one catch-up | Add a case ticking many times in one catch-up and reading events per tick |
| 15 | Brief change 1: `worldSchemaFingerprint` visits `Pool<Projectile>` and `Group` offenders | open | `src/sim/src/world_save.cpp:64-80` only adds action/task alternatives and a `Pool<Unit>` | Visit a `Pool<Projectile>` with one `Projectile{}` and a `Group` with one offender, no version bump, recompute the row in `tests/sim/world_save_test.cpp`. Note: the revert of the army deviations may bump the save version, so do this once with that bump |
| 16 | Brief change 2: reject `DieTask.startTick > tick` on load | open | `unit.hpp:399-403` checks only `phase`; the load loop `world.cpp:2379-2429` has `lastShotTick` and `houseAttackTick` checks but none for `DieTask`; `unit_death.cpp:115` subtracts `m_tick - startTick` | Add `ar.check(die == nullptr \|\| die->startTick <= self.m_tick)` beside `world.cpp:2426` |
| 17 | Brief change 3: `lastEvents()` comment | open | `src/sim/include/kr/sim/world.hpp:604-606` has no note that `hit`/`kill` called between ticks are lost | Add one sentence to the comment |
| 18 | Brief change 4: projectile anchor tests (branch `test/projectile-anchors`) | open | `tests/sim/projectile_anchor_test.cpp` on main is a one-line stub; branch `7c3327f` unmerged (`.git/packed-refs:169`); `tests/sim/projectile_test.cpp` covers other cases, not C33-C43 | Port the file from the branch, add `<string>`, `<tuple>`, `<utility>`, build, fix API guesses, keep a spec-correct red case as `[!mayfail]`. Drop cases tied to #21/#23 (reverted) |
| 19 | S44: implementers reach ~100k tokens on ~150-line slices | obsolete (process note) | Orchestration remark, no code | none |
| 20 | S44: C5b-1 screen clamp `[0, w-0.01]` may differ by a tile from Remake's 1-based clamp | open (unverified) | `src/sim/src/projectile.cpp:115-120` | Compare with Remake clamp at the map edge; add an edge-shot test |
| 21 | S44: `World::houseAt` scans all houses | open (minor) | `world.cpp:1416-1429`: a lock-bit prefilter (`:1418-1422`) skips non-footprint tiles, but a hit still iterates every house | Look up by tile (per-tile house id) if profiling shows cost; called from `projectile.cpp:373` |
| 22 | S44: an important unit that is neither enemy nor friendly-fire victim stops the projectile and the house is not hit (E9) | open (unverified) | Hit test in `projectile.cpp` (landing); no research comparison found | Check against research `combat-projectiles.md` P §6; decide or document |
| 23 | S44: aiming at a target in `AbandonWalkAction` has momentum 0 | done (kept by decision) | `combat-impl-7.md:40`: stays 0 (research covers only march and storm) | none |
| 24 | S44: standing enemy in `AbandonWalk` (`unit_interaction.cpp`, map C8a note 6) not checked deeply | open (unverified) | No later note closes it | Read `unit_interaction.cpp` handling of `AbandonWalkAction` opponents and cover with a test |
| 25 | S44: `houseGoalReached` overflows for a house without cells | open (latent) | `src/sim/include/kr/sim/pathfinder.hpp:35-38` computes `10000 * nearestCellDistance2`, which is `int64 max` for `count == 0` (`house_cells.hpp:40-49`) | Return false when `goal.house.count == 0` |
| 26 | S44: C12b projectile render not run in game (anchor `lround(x*40)+pivot`, draw order, frames) | open (user check) | Listed as player test in `combat-impl-11.md:62`; no later confirmation found | User plays and checks; defects go to a fix session |
| 27 | S44: full `check` with `[slow]` did not run | done (superseded) | The slow suite ran in later sessions (`2026-11-18-economy-g5-impl-7.md:27`); the audit plan also runs it | none |

Pointer only: session 44 also says the open points of the session 41 report (`2026-10-27-combat-impl-5.md`) are
unchanged; they were not audited here.

Counts: done 7 (3, 4, 5, 6a, 7, 23, 27), obsolete 4 (6b, 11, 13, 19), open 17 (1, 2, 8, 9, 10, 12, 14, 15, 16, 17,
18, 20, 21, 22, 24, 25, 26), 28 rows in total.
