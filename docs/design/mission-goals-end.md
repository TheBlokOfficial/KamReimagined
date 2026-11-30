# Mission goals and mission end

Design note for phase 4: the goals a mission declares, how a match is decided as won or lost, and what the player sees from that moment until the menu. Behaviour comes from [mission-goals.md](../research/kam-remake/mission-goals.md) and [mission-end.md](../research/kam-remake/mission-end.md) (Observable rows are the spec, "Remake" below means r16397). Review: [reviews/mission-goals-end-review.md](reviews/mission-goals-end-review.md). The decision is [ADR-0025](../decisions/0025-mission-goals.md). The screen machine and `content::assembleMatch` are those of [ADR-0024](../decisions/0024-main-menu.md) and [main-menu.md](main-menu.md). Campaign buttons, the mission event format and the AI are later phases.

## What the player sees

**Goals in the file.** Two commands apply to the current hand: `ADD_GOAL condition status message player` (a victory goal) and `ADD_LOST_GOAL ...` (a survive goal). The status parameter is ignored. A message id drops an `ADD_GOAL` but keeps an `ADD_LOST_GOAL`, as in Remake. The target `player` must be an enabled hand. Conditions 3 (buildings), 4 (troops), 6 (military assets), 7 (serfs and schools) and 8 (economy buildings) are supported; 1, 2, 5 and anything outside 0..8 are dropped with a log line. A victory goal reads "target hand has none of this thing", a survive goal "the hand still has it". The tests are in the research table (any of Store, School, Barracks, TownHall for 3, and so on). "Has" counts completed houses and living warriors; the mapping slice pins whether a building site counts (our `HouseStats::quantity` is completed houses only).

**Deciding.** Goals are evaluated every tick for every undecided hand, so the result appears on the tick the condition is met ([#58](deviations.md#d58), accepted; Remake checks every 27 ticks, staggered by hand). Defeat is tested first: any unsatisfied survive goal loses; otherwise a hand with at least one victory goal and all of them satisfied wins. A victory goal is also satisfied once its target hand has lost. A mission with no victory goal is never won by goals but can still be lost. A hand that won or lost is not checked again, and its units and houses stay where they are; the AI phase makes a decided AI hand stop acting. AI hands decide silently; only the local hand raises the end screen.

**Default goals.** A normal mission file gets none. A map flagged playable as single player and not special or coop gets them when played: a building mission one survive goal on the own hand with condition 3, a fighting mission with condition 4, plus one victory goal per enemy hand (alliance enemy, allies never listed). Maps outside this rule and without goals never end, as in Remake.

**Hold popup.** On the tick the result is decided the game pauses and a modal 200×200 panel appears over a full-screen blocker: sprite 556 (rxGui), a `fntOutline` label, two 200×30 buttons. Victory: "You've won!", buttons "Continue playing" and "Victory!". Defeat: "You've lost!", "Continue watching" and "Defeat". The first button closes the popup, unpauses and leaves full control; the popup does not return for that result. The second opens the results screen. The jingle waits for the sound slice; the popup is silent until then, and the sound slice reads the same local event.

**Results screen.** It covers the match, which stays alive beneath it and is not visible: `rxGuiMain` 7 stretched under a `$A0000000` shape. Header `<result> - <mission name>` in `fntMetal` (VICTORY!, DEFEAT!, Mission canceled; empty when opened mid-game), a left panel of ten rows for the local hand and a right panel of four chart tabs, buttons at x=30 (y 570, 620, 670). Rows: units lost, citizens dismissed, units defeated, buildings lost, destroyed, constructed, units trained, weapons produced, soldiers equipped, mission time ("Mission completed in", or "Mission time" mid-game). Citizens dismissed stays 0 until `sim` has dismissal. Charts: army, citizens, houses and resource production over time; the screen opens on Army; Citizens, Houses and Resources are disabled on fighting maps; AI lines are shown only after a win, also when the game continued after a win by the local hand. Buttons: Restart (after defeat or cancel), Back to Menu (TX 232), and mid-game Back to game. Quit from the pause menu opens the same screen with "Mission canceled" (hooked on the Quit page's Yes of [ingame-menu.md](ingame-menu.md); until this screen exists, Quit goes to the Single Player page; Esc with nothing to close does nothing); the in-game Statistics button opens it with no result. Back leads to the Single Player page ([main-menu.md](main-menu.md) Flow). Restart rebuilds the same map, location, colour and settings with a fresh seed; a match started by Load restarts as that save; a match started by `--map` or `--scenario` has no Restart button.

**Goals in game.** Showing the goals and their progress while playing ([#57](deviations.md#d57), accepted) is a later slice after the end screen, text only in existing widgets.

**Not kept for now.** The "More statistics" page, the victory and defeat videos, MP popups, the "To Campaign Map" button (phase 6), the difficulty in the header (phase 5 data), which goal was met.

## Condition language

One definition for goals, [house unlock](house-unlock.md) rules and the phase-5 declarative mission events (trigger → action); the other notes point here and add only their own actions. Goals are general conditions in mission data, not Remake's fixed numbers ([#57](deviations.md#d57)).

**Predicates.**
- `count(hand, set, op, n)`: the number of things of `set` owned by `hand` compared with `n`, `op` one of `==`, `>=`, `<=`. A set is a list of house types, plus optionally "any warrior" and "any serf". The count reads `HandStats` as `World` keeps it.
- `outcome(hand, won|lost)`: the hand has been decided.
- `time(op, ticks)`: match time in ticks (integers, never seconds in state), in practice `>=`.

**Combinators.** `all[...]` and `any[...]`, nestable. No negation: `==`, `>=`, `<=` and `won|lost` cover the cases, and a rule that needs more adds it here first.

**Goals.** A goal is `{kind, condition}`. A victory goal is a condition that must hold; a survive goal is a condition whose failure loses (it must hold at every tick). The decision rule of "Deciding" is the same for imported and hand-written goals.

**Remake conditions as instances.** On import, `ADD_GOAL` n with target hand t becomes a victory goal `any[count(t, set_n, ==, 0), outcome(t, lost)]` (the second part is Remake's "satisfied once its target lost"); `ADD_LOST_GOAL` n becomes a survive goal `count(t, set_n, >=, 1)`. Conditions 3, 4, 6, 7, 8 are the sets `set_3` to `set_8`, kept as data in a rule file in the `data` module, `assets_src/missions/goal_sets.json`, read by `data` like `combat_rules`, loaded by `content` and part of the rules fingerprint. Rows use house and unit keys, not ids. Condition 6 as the research table says (Tannery not counted); the row makes the Remake comment/code mismatch visible.

**Form in memory.** `sim::Goal{kind, root}` over a flat node array (index tree), saved and hashed with the world; `sim` never reads files and never knows condition numbers.

## Design

**Where goals live.** `content` parses the two commands into `sim::Goal` lists per hand and passes them to `World` through a setup call in `assembleMatch`, as it does for alliances. Default goals are added there too. `assembleMatch` needs inputs it lacks: the map's single-player flag, special and coop flags (coop is parsed nowhere yet) and build or fight mode (`MissionMode` has only `Single`). It reads them from the map's `.txt` and `SET_TACTIC` itself or receives them in `MatchRequest`; the mapping slice decides. Why: goals are properties of the map and of the save ([roadmap](../roadmap.md) "Skrypty"), so a save carries them and needs no map file. A goal naming a hand that our assembly does not play: the mapping slice confirms how Remake validates it (enabled hands at parse).

**Evaluation.** A `GoalSystem` step in the tick, after the hand statistics are final for the tick, evaluates every undecided hand's goals. The cost is O(goals × set size) from counters. Remake's gate "every hand has chosen its start location" is not needed: our match is assembled with all hands placed.

**State, save and hash.** Per hand: the goal list and an outcome `Playing | Won | Lost`, saved and hashed (a world save version bump, the next free version at merge). A loaded save stays decided. Result-row counters (slice G5) and chart history are saved too.

**Events.** `sim` emits `HandWon{hand}` and `HandLost{hand}` in the tick's event list (output, never saved). It does not pause, play sounds or know of screens.

**Stop after the deciding tick.** `GameSession::advance` runs a whole batch of ticks, and `MatchScreen` reads events only after it, so at high speed the world would run on past the decision. `advance` gets a stop predicate beside `AfterTick`: the batch ends after the tick whose events contain `HandWon` or `HandLost` of the local hand, then `MatchScreen` sets the hold. The frozen state is the state of the deciding tick, as in Remake.

**Pause and continue.** The hold reuses the pause mechanism of [ingame-menu.md](ingame-menu.md) and [ADR-0027](../decisions/0027-ingame-menu.md), which owns it: pause has separate sources (the P key, the in-game menu, the hold popup, the results screen), the match steps only when none is active, and frame events are cleared while paused, not re-delivered. That slice goes first. The popup and the results screen each hold their own source; Continue releases the popup's. The outcome stays `Won` or `Lost`, so nothing triggers twice.

**End flow.** `MatchResult` gains `Win` and `Defeat` beside `Quit` (`src/game/src/transition.hpp`). `MatchScreen` shows the hold popup, then the results panel (a `ui` tree owned by the match screen, like the house panels), and returns `Transition::endMatch(result)` on Back. The shell maps it to `menu.onMatchEnded()`, which shows the Single Player page. `menu` is untouched.

**Restart.** `Transition::startMission()` carries nothing today and `startMatch` resets the shell's `m_menuRequest`. Restart is a new `Transition::restart` carrying a `MatchRequest` with the seed reset to 0 so the shell draws a fresh one, or the save path for a match started by Load. `MatchScreen` keeps the request it was built from; for `--map` and `--scenario` it keeps none and the button is hidden.

**Statistics.** The ten rows need counters `sim` lacks (lost, killed, built, trained, weapons, equipped). They are plain `uint32` per hand in `HandStats`, bumped inside `sim` where each event is raised, not by consuming `lastEvents()`. Attribution exists (`UnitDied::killerHand`, `HouseDestroyed::byHand`). Mission time is the tick count. Charts are sampled series in `sim`, appended every 150 ticks (30 in fighting missions); the period is passed in the setup call and saved because `sim` does not know the mode. History is append-only, so the hash covers the sample count and the newest sample, not the whole history.

**Scenario tests.** Scenarios are JSON ([ADR-0017](../decisions/0017-scenario-expectations.md)): a per-player `goals` array (the condition language as data) and an `expect` row with `outcome` under the existing timing keys. Cases to pin from the research: a victory goal on a hand whose only Store, School, Barracks or TownHall is destroyed gives `Won` on that very tick; survive and victory met together gives `Lost`; a victory goal met by a target that lost while it still has assets; a hand with only survive goals never wins; condition 6 ignores the Tannery; `any` and `all` and `time` cases; the outcome survives save and load (common check). Parser cases in C++: ids 0/1/2/5/9 dropped, a message id drops `ADD_GOAL` but not `ADD_LOST_GOAL`, disabled target ignored.

## Open

**Deviations.** [#57](deviations.md#d57) and [#58](deviations.md#d58) are accepted and applied above. Not proposed: showing which goal was met on the results screen.

**Decided with the review.** Maps without goals and outside the single-player rule never end. A defeated human who continues is not rechecked (no reset). The autosave on finish comes with the autosave option, triggered when the results screen opens after a win or defeat. The popup is silent until the sound slice. The header omits the difficulty until it exists.

## Slices

Order: ingame-menu G2 (pause) before G2 here; the mapping slice (`sim` goal types, `HandStats` reads, whether a site counts, hand validation, flags for `assembleMatch`) before G1, G5 and G6.

| # | Goal | Modules and files | Lines | `sim` |
|---|---|---|---|---|
| G1 | Parse goals, condition language, `goal_sets.json`, `GoalSystem` per tick, outcome state, events, save bump; local result stops the batch and ends the match to the Single Player page | `data`, `content`, `sim`, a few lines in `game` | ~300 | yes |
| G1t | Scenario vocabulary (`goals`, `expect outcome`) and the scenarios above | `content` scenario, `tests/` | test slice | no |
| G2 | Hold popup with pause, Continue, results button (placeholder panel with header and Back) | `game` | ~200 | no |
| G3 | Default goals: map flags, mode and coop into assembly | `content` | ~120 | no |
| G4 | Results screen: header, mission time, buttons, Restart, Mission canceled from the Quit page | `game`, `transition`, shell | ~250 | no |
| G5 | Result-row counters and rows | `sim`, `game` | ~200 | yes |
| G6 | Charts: sampling, tabs, spoiler rule (split if over 300) | `sim`, `game` | ~300 | yes |
| G7 | Mid-game Statistics and Back to game; autosave on finish | `game` | ~100 | no |
| G8 | Goals and progress in game (#57) | `game`, `ui` | ~150 | no |

G1 is the first visible slice (a won or lost scenario map ends the match). Save bumps in G1, G5 and G6 are separate versions, each the next free one at merge.
