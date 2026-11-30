# ADR-0025: Mission goals and mission end

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** orchestrator (see [contract](../../.claude/heliotrop/contract.md), section User decisions)

## Context
Phase 4 needs matches that end: a mission declares goals, the game decides won or lost, shows the hold popup and the results screen, and returns to the menu. Behaviour is pinned by the Remake research and the design note [mission-goals-end.md](../design/mission-goals-end.md); its review is [reviews/mission-goals-end-review.md](../design/reviews/mission-goals-end-review.md). Two owner decisions changed observable behaviour: results appear on the tick the condition is met ([#58](../design/deviations.md#d58)) and goals are general conditions in mission data, visible in game later ([#57](../design/deviations.md#d57)). The house-unlock rules and the phase-5 mission events need the same kind of condition.

## Decision
**Condition language.** One small language, defined in the note's "Condition language" section, reused by goals, house-unlock rules and phase-5 events. Predicates: `count(hand, set, op, n)` over a set of house types plus optionally "any warrior" and "any serf" (`op` `==`, `>=`, `<=`); `outcome(hand, won|lost)`; `time(op, ticks)`. Combinators `all` and `any`. A victory goal is a condition that must hold, a survive goal a condition whose failure loses. Remake's goal conditions 3, 4, 6, 7, 8 are imported as instances; the set tables are data in `assets_src/missions/goal_sets.json`, parsed in `data`, loaded by `content` and part of the rules fingerprint.

**Where goals live.** `content` parses `ADD_GOAL` and `ADD_LOST_GOAL`, adds default goals for single-player maps and passes `sim::Goal{kind, root}` lists (flat node array) per hand to `World` through a setup call in `assembleMatch`, as for alliances. `assembleMatch` also gets the map flags, coop and build or fight mode it lacks today. `sim` reads no files and knows no condition numbers.

**Evaluation.** A `GoalSystem` step evaluates every undecided hand every tick, after the hand statistics are final. Defeat is tested before victory; a victory goal is satisfied by a lost target; no victory goal never wins. The per-hand outcome `Playing | Won | Lost` and the goals are saved and hashed.

**Events up to `game`.** `sim` emits `HandWon{hand}` and `HandLost{hand}`; it never pauses or plays sound. `GameSession::advance` stops its batch after the tick that carries such an event of the local hand, so the frozen state is the deciding tick's.

**Hold and results flow.** `MatchScreen` shows the hold popup by reusing the in-game menu's pause mechanism ([ingame-menu.md](../design/ingame-menu.md), ADR-0027), where the hold popup and the results screen are pause sources of their own; Continue releases the popup's source and the popup does not return. Quit from the in-game menu opens the results screen as "Mission canceled" (until it exists, Quit goes to the Single Player page). "Victory!" or "Defeat" opens the results screen, a `ui` tree in `game` over the live match. `MatchResult` gains `Win` and `Defeat`; Back ends the match through the existing `EndMatch` transition to the Single Player page. `menu` is untouched. Result-row counters are bumped in `sim` where events are raised, chart series are sampled in `sim` with the period given at setup, and the hash covers the newest sample and the count.

**Restart.** A new `Transition::restart` carries the `MatchRequest` with the seed reset (fresh seed drawn by the shell), or the save path for a match started by Load; matches started by `--map` or `--scenario` have no Restart.

**Save, hash and tests.** Each `sim` slice that adds state bumps the world save version (the next free one at merge). Scenario files get a per-player `goals` array and an `expect` row with `outcome` ([ADR-0017](0017-scenario-expectations.md)).

## Alternatives considered
- **Remake's fixed condition numbers in `sim`** → code tables for data, no reuse by unlock rules or events.
- **Check every 27 ticks, staggered** → observable lag with no gameplay value; dropped by #58.
- **Pause inside the tick, as Remake's `Hold`** → `sim` would know of screens; stopping the batch gives the same visible result.
- **Set tables read by `sim`** → `sim` reads no files; rule files belong to `data`.
- **Negation and arithmetic in conditions** → not needed by any known rule; added when a rule needs them.
- **Hashing the whole chart history every tick** → O(match length); history is append-only.
- **Own stop flag for the hold instead of the pause** → two pause mechanisms.

## Consequences
We gain matches that end, one condition language for goals, unlock rules and later events, and goals that a save carries. We take three or more `sim` save bumps (goals, counters, charts), a new data file in the rules fingerprint, a stop predicate in `advance` and a `Transition::restart`. The pause slice of the in-game menu must land first, and a mapping slice precedes the `sim` slices. The house-unlock note and the phase-5 events reuse the language and add only their own actions.

## Slices
Order: in-game menu G2 (pause), mapping slice, then G1.

| # | Goal | Modules and files | Lines | `sim` |
|---|---|---|---|---|
| G1 | Parse goals, condition language, `goal_sets.json`, `GoalSystem`, outcome, events, save bump, stop and end to the Single Player page | `data`, `content`, `sim`, `game` | ~300 | yes |
| G1t | Scenario vocabulary and goal scenarios | `content` scenario, `tests/` | test slice | no |
| G2 | Hold popup with pause, Continue, results button | `game` | ~200 | no |
| G3 | Default goals: map flags, mode, coop in assembly | `content` | ~120 | no |
| G4 | Results screen, Restart, Mission canceled from the Quit page | `game`, `transition`, shell | ~250 | no |
| G5 | Result-row counters and rows | `sim`, `game` | ~200 | yes |
| G6 | Charts: sampling, tabs, spoiler rule | `sim`, `game` | ~300 | yes |
| G7 | Mid-game Statistics, Back to game, autosave on finish | `game` | ~100 | no |
| G8 | Goals and progress in game (#57) | `game`, `ui` | ~150 | no |
