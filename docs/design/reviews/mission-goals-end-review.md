# Review: mission goals and mission end

Review of [mission-goals-end.md](../mission-goals-end.md) (uncommitted, 2026-11-30) against
[mission-goals.md](../../research/kam-remake/mission-goals.md), [mission-end.md](../../research/kam-remake/mission-end.md),
[overview.md](../../architecture/overview.md), [ADR-0024](../../decisions/0024-main-menu.md),
[ADR-0017](../../decisions/0017-scenario-expectations.md), [ingame-menu.md](../ingame-menu.md) and the code on
`feat/menu-own-texts` (save version 76).

**Verdict: approve with fixes.** The behaviour is captured faithfully and the sim/game split is right. Four points need
a change before the note becomes an ADR: the hold must stop the tick batch on the deciding tick (F1), Restart has no
carrier today (F2), the rule file is placed in the wrong module (F3), and the default-goal rule needs map flags
`assembleMatch` does not have (F4). The slice list needs re-cutting (F5).

## Elements

| Element | Kind | Verdict | Note |
|---|---|---|---|
| `ADD_GOAL` / `ADD_LOST_GOAL` parsing, P1 ignored, P2 drops `ADD_GOAL` only, enabled target, current hand | O | keep | State explicitly that `ADD_LOST_GOAL` with a message id keeps the goal (research Q1 table, `:754-756`); the note only implies it (F9). |
| Supported conditions 3, 4, 6, 7, 8; others dropped | O | keep | Real maps use all five (A Farmers Wish has `ADD_LOST_GOAL 7`, Barbarians 3/4/6/7/8), so G1 with 3 and 4 only gives wrong outcomes on shipped maps (F5). |
| "Has" = completed houses (`HouseStats::quantity`) and alive warriors | O | open | The research says "counts from hand stats" but does not say whether a site counts. Mapping slice must pin it; our `quantity` is completed houses only (`hand_stats.hpp:11`). |
| 27-tick staggered check, `(tick + hand) mod 27` | O | keep | `kMaxPlayers = 27` (`house.hpp:18`), so at most one hand is checked per tick: no intra-tick ordering hazard. Pin which tick value is used (tick being run vs `tickCount()` after it): a one-tick phase shift is observable in scenario timing. |
| Defeat before victory; victory goal satisfied by lost target; no victory goal never wins | O | keep | |
| Default goals for SP-playable, non-special, non-coop maps | O | keep, fix | F4. |
| Lost hand stays in place, AI stops acting | O | keep | Add the "AI stops" half as a hook for the AI phase (one sentence). |
| Hold popup: layout, texts, pause, Continue, results button | O | keep | F1 for the pause moment. |
| Results screen layout, rows, buttons per result | O | keep | "Dimmed background" should read Remake's: `rxGuiMain` 7 stretched under a `$A0000000` shape, i.e. the match is not visible (research §2). Rows read the local hand. |
| Charts, sampling 150/30, spoiler rule | O | keep | Add: Citizens/Houses/Resources tabs disabled on fighting maps; spoiler also lifts when the game continues and the local hand has won; opens on Army. |
| Restart: same map, location, colour, fresh seed | O (seed I) | keep, fix | F2. Remake restarts a loaded save as that save; the note covers only new games. |
| Goals parsed by `content`, passed by a setup call, saved in the world | I | keep | Matches the alliance path (`mission_terrain.cpp:480`, `original_map.cpp:234`). |
| Condition table as data | I | keep, fix | F3. |
| `GoalSystem` step after stats are final | I | keep | O(goals) per tick from counters; negligible at 1024×1024. |
| Outcome `Playing/Won/Lost` + goal list saved and hashed | I | keep | Correct for saves, replays and MP. |
| `HandWon` / `HandLost` events, local hand reacts in `game` | I | keep | Same event serves MP chat and the audio slice later. |
| Pause between ticks instead of Remake's in-tick hold | I | keep, fix | F1: as written it leaks (extra ticks run). |
| `MatchResult` gains `Win`/`Defeat`; results panel a `ui` tree in `game` | I | keep | Correct that it stays out of `menu` (menu reads no sim state, overview). |
| Result-row counters in `HandStats` | I | keep, fix | F6. |
| Chart series in `sim`, saved and hashed | I | keep, open | F7 (hash cost, sampling period source). |
| Scenario vocabulary `goal` / `expect outcome` | I | keep, fix | Scenarios are JSON (ADR-0017, `tests/data/scenarios/README.md`), not "lines": use a per-player `goals` array and an `expect` row with `outcome` under the existing `at`/by/between timing. |

## Findings requiring a change to the note (ranked)

1. **[major] Hold leaks extra ticks.** `GameSession::advance` runs `steps.ticks` ticks in one call
   (`game_session.cpp:46-48`; up to `maxTicksPerFrame × speed`, `fixed_step_loop.cpp:37`) and `MatchScreen` reads
   events only after the batch (`match_screen.cpp:163, 182`). At high speed the world runs many ticks past the decision
   before the popup, so units move/die after "You've won!" and the frozen state differs from Remake's. Fix in the note:
   `advance` stops the batch after the tick whose events contain `HandWon`/`HandLost` of the local hand (a stop
   predicate beside `AfterTick`), then `MatchScreen` sets the hold. Also: no pause exists in code yet; "as the pause
   design already does" refers to [ingame-menu.md](../ingame-menu.md) G2 (`m_paused`), so the hold either reuses that
   flag (order ingame-menu G2 first) or brings its own stop flag.
2. **[major] Restart has no carrier.** `Transition::startMission()` carries nothing (`transition.hpp:24`); the shell
   builds from `m_menuRequest`, which `startMatch` resets (`shell.cpp:346-347`), and "the MatchRequest the match screen
   keeps" does not exist. Specify: `Transition::restart` with a `MatchRequest` (seed reset to 0 so the shell draws a
   fresh one) or a save path for a match started by Load (Remake restarts the save), and what Restart does for
   `--map`/`--scenario` matches (hide it).
3. **[major] Rule file in the wrong module.** G2 says "`sim` rule file reader" while the note says `sim` never reads
   files. Rule JSON is parsed in `data` (`data/combat_rules.hpp` etc.), loaded by `content/world_assembly`, and must be
   listed in the rules fingerprint (`save_file.cpp:30-43`) and in overview's "present but broken file fails start"
   list. `assets_src/rules/` does not exist; put it beside the others (e.g. `assets_src/units/` or a new
   `assets_src/missions/`, named in the note). Rows use house and unit keys, not ids.
4. **[major] Default goals need inputs `assembleMatch` lacks.** `playableAsSp` and `special` live only in the menu's
   `MapCatalog` (`map_catalog.hpp:18-19`); coop is not parsed anywhere; build vs fight mode is `MapEntry::fightMode`
   while `MissionMode` has only `Single` (`match_assembly.hpp:18`). The note must say how `assembleMatch` gets them
   (read the map's `.txt` and `SET_TACTIC` itself, or carry them in `MatchRequest`) and add coop parsing.
5. **[major] Slice list re-cut.** G1 spans four subsystems (content parser, sim system + save, scenario vocabulary,
   game popup) and supports only conditions 3/4 although shipped maps use all five; with data rows the other three
   are free. Proposed list in the next section.
6. **[minor] Counters: where they are bumped.** "Bumped at the events that already exist" must mean inside `sim` at the
   point the event is raised, not by consuming `lastEvents()`. Attribution exists (`UnitDied::killerHand`,
   `HouseDestroyed::byHand`, `world_event.hpp:25, 77`). "Citizens dismissed" has no source (no dismiss in `sim`):
   say it stays 0 until dismiss exists, and row 1 then is `lost`.
7. **[minor] Charts: period and hash.** The 150/30 period depends on build/fight mode, which `sim` does not know:
   pass the period in the setup call (state, saved). A 2-hour match is ~480 samples × ~31 series × hands; hashing the
   whole history every hashed tick is O(match length). Prefer hashing the sample count plus the newest sample
   (history is append-only and was hashed when written).
8. **[minor] Quit path conflicts with ingame-menu.md.** G3 says "Quit from Esc opens Mission canceled"; ingame-menu
   recommends Esc does nothing and Quit goes through Menu > Quit Mission (its Q1, G1). Hook "Mission canceled" on the
   Quit page's Yes and order G3 after ingame-menu G1.
9. **[minor] Parser detail.** State the `ADD_LOST_GOAL` message-id rule, and that a goal naming a location which is
   not played in SP must be resolved the way Remake does (validation against enabled hands happens at parse; if our
   assembly later disables unplayed locations, a victory goal on such a hand reads "has none" at once). Mapping slice
   to confirm; uncertain.
10. **[minor] Save versions.** Write "next version at merge" instead of 77/78/79; ingame-menu.md bumps nothing, but any
    other phase-4 sim slice merged first takes 77.

## Proposed slices

| # | Goal | Modules | Lines | `sim` |
|---|---|---|---|---|
| G1 | Parse goals, `goal_conditions` data (all five), `GoalSystem`, outcome state, events, save bump; minimal visibility: local `HandWon`/`HandLost` stops the batch and ends the match to the Single Player page | `data`, `content`, `sim`, a few lines in `game` | ~300 | yes |
| G1t | Scenario vocabulary (`goals`, `expect outcome`) and the scenarios below | `content` scenario, tests | test slice | — |
| G2 | Hold popup with pause, Continue, results button (placeholder panel with header and Back) | `game` | ~200 | no |
| G3 | Default goals (map flags, mode, coop into assembly) | `content` | ~120 | no |
| G4 | Results screen: header, mission time, buttons, Restart, Mission canceled from Quit page | `game`, `transition`, shell | ~250 | no |
| G5 | Result-row counters + rows | `sim`, `game` | ~200 | yes |
| G6 | Charts: sampling + tabs + spoiler | `sim`, `game` (split if > 300) | ~300 | yes |
| G7 | Mid-game Statistics, Back to game | `game` | ~100 | no |

**Scenario tests to pin** (research numbers): victory goal on a hand whose only Store/School/Barracks/TownHall is
destroyed, outcome at the first tick `t` with `(t + hand) mod 27 = 0` after the destruction; same setup for hand 1
lands on a different tick (stagger); survive and victory both decided in one check gives Lost; victory goal satisfied
by a target that lost while it still has assets; a hand with only survive goals never wins; condition 6 ignores
Tannery; outcome survives save/load (common check). Parser cases (C++): ids 0/1/2/5/9 dropped, P2≠0 drops
`ADD_GOAL` but not `ADD_LOST_GOAL`, disabled target ignored.

## Open questions and proposals

| Item | Answer |
|---|---|
| Q1 | Agree: Remake's rule; maps outside it never end. |
| Q2 | Agree: no reset. |
| Q3 | Agree: with the autosave option; place it in G7 or the pause work, triggered when the results screen opens (Remake's moment), win/defeat only. |
| Q4 | Agree: silent; the audio slice consumes the same local `HandWon`/`HandLost` event. |
| Q5 | Agree: omit until difficulty data exists. |
| D-a | Agree: later; enter it in deviations.md as a proposal only. |
| D-b | Agree: no. |
| D-c | Agree: no. |
