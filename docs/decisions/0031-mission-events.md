# ADR-0031: Mission events

- **Status:** Accepted
- **Date:** 2026-12-02
- **Decided by:** orchestrator (see [contract](../../.claude/heliotrop/contract.md), section User decisions), after the
  design review (session 141); no difficulty levels, no PascalScript port and the TSK/TPR-only scope are the owner's
  decisions

## Context
Phase 5 brings the scripted behaviour of the TSK and TPR missions: timed messages, timed walks and attacks, TSK01's
attack response and unit block, start-time fog cover, reveal and sharing, AI hunger and economy settings. Remake's
behaviour is in [campaign-scripts-difficulty.md](../research/kam-remake/campaign-scripts-difficulty.md) (patterns
P1-P14) and [mission-messages.md](../research/kam-remake/mission-messages.md), our code map in
[mission-events-recon/code-map.md](../design/mission-events-recon/code-map.md). The design note
[mission-events.md](../design/mission-events.md) holds the detail; its review is
[reviews/mission-events-review.md](../design/reviews/mission-events-review.md). This ADR fixes the technical decisions
and the slices. It does not repeat the note.

## Decision
**Scope.** PascalScript is not ported. At build time the asset importer turns the 34 TSK and TPR scripts into
declarative events files; the game reads no script ([ADR-0003](0003-asset-pipeline.md) point 8). Other campaigns, fan
maps and hand-written event files are not supported. There are no difficulty levels: only the Normal branch is read and
must be empty, so P13 and P14 are not imported.

**Event model.** A one-shot rule `{when, on, do}`: `when` is an [ADR-0025](0025-mission-goals.md) condition tree read
by the goal evaluator (the lost-target rule stays in the goal step), `on` an optional filter over this tick's world
events, `do` an ordered action list. Events run at slot 15b after goals, in file order, reading the event list as it
stood when 15b began. No repeat, counter or variable.

**Attack trigger.** A new output-only `UnitAttacked{victim, victimHand, attacker, attackerHand}` world event, emitted
where Remake raises `OnUnitAttacked`; `on attacked{hand, by}` matches only it and binds the first match in event-list
order. `HandAttacked` stays the alert.

**Actions.** Group actions are command templates applied at 15b through the step-11 apply function with
`OrderSource::Mission`, exempt from the fog S7 gates, so units act from the next tick. Groups are resolved by tile at
start; houses by tile when the event fires (skipped if none). Event actions are limited to kinds that need none of
steps 12-15 of the tick (group orders, message, unit block).

**Start.** Start actions (P2, P3, P5, P11) run at the end of `populateWorld`, before tick 1, and leave no event state.
`fogShare` (P4) is not an action but an input to fog group formation; the importer requires both directions. The start
order is fog groups, initial stamps, `!CLEAR_UP`, then the start list. In dynamic mode `coverFog` ends with
`explored = (viewers > 0)`. These three points amend [ADR-0029](0029-fog-of-war.md).

**Messages.** The `message` action appends `{tick, text}` to the hand's log in `sim` and emits `MissionMessage`; it
has no Lost check, as Remake's script `ShowMsg`. Text is a mission `.libx` index resolved at display time. The UI is
Remake's message stack and window with existing GUI sprites only (icons 491/492/493, window 409, close 52); open state
and deletions are view state in `game`. The notice horn plays at gain 4, which needs a gain overload in the audio path.

**File and import.** `data/events/<campaign>/<mission>.events.json`, a sibling of the unlock file with its conventions,
read and written by `kr::data`. One `readCampaignScript` in `tools/asset_import` classifies every script statement once
and feeds both the unlock and the events importer; an unclaimed statement fails the import. The separate file
supersedes [ADR-0026](0026-house-unlock.md)'s sentence that the unlock format is the one phase 5 extends.

**Save and hash.** `EventState` (definitions, `fired` flags, per-hand logs) is its own block appended to
`World::visitFields`, saved and hashed in full with its layout fixed in E2; the world save version is bumped and load
validates counts, trees, hands, kinds, indices and log lengths. `randomCondition` draws from the `MissionStart` domain
with separate salts for units and groups.

**Slices.** Each at most about 300 production lines. R0b (script runtime timing) and the mapping slice run before E2;
E1-E3 merge back to back so the first message is visible with the first merge.

| # | Goal | Files (area) | Lines |
|---|---|---|---|
| E1 | Shared script reader (unlock importer moved onto it), events file v1 with `time` and `message`, importer P6 and the difficulty frame for all 34 missions, CMake stamp | `tools/asset_import`, `data`, `src/app/CMakeLists.txt` | ~280 |
| E2 | `EventState` full layout, slot 15b, `message`, `MissionMessage`, log, save and bump, `content` load, scenario `events` and expect `message` | `sim`, `content` | ~270 |
| E3 | Message stack and window, LIBX text, open, close, delete, horn at gain 4 via an audio gain overload; first visible slice: TSK04 tick 10 | `game`, `ui`, `audio` | ~250 |
| E4 | Group actions with `OrderSource::Mission`, group and house references, importer P7, P8; visible: TPR06 waves, TSK02 attack | `sim`, `content`, `tools/asset_import` | ~260 |
| E5a | JSON `count`/`all`/`any`/`outcome`, importer P10; visible: TSK01 armies-dead message | `data`, `content`, `tools/asset_import` | ~150 |
| E5b | `on attacked` with attacker binding on the `UnitAttacked` event added by [ADR-0030](0030-enemy-ai.md) S2 (reused, not added again), importer P9; visible: TSK01 attack response | `sim`, `content`, `tools/asset_import` | ~150 |
| E6 | `fogShare` as fog-group input, `coverFog`, `reveal`, `revealAroundOwn`, start order; importer P4, P5; visible: TPR01 start view | `content`, `sim` fog, `tools/asset_import` | ~250 |
| E7 | Start `randomCondition` (P3); visible as AI troops getting hungry | `content`, `sim`, `tools/asset_import` | ~120 |
| E8 | `unitBlock` (P11), `setWareDistribution`, `setHouseAccept` (P2) | `sim`, `content`, `tools/asset_import` | ~200 |

**Dependencies on ADR-0029.** E6 needs S1 (fog groups), S3 (alliance test, `fog` header) and S4 (`!CLEAR_UP`). E4's
fog exemption is enforced where S7 adds the gates; the TSK02 dynamic-fog scenario lands with whichever of E4 and S7
merges later. E1-E3, E5a, E5b and E7 do not depend on fog. E8 waits for the AI slices that train and build.

## Alternatives considered
- **Port PascalScript or an interpreter of it** → a runtime script engine for 34 scripts that use a dozen statement
  shapes; the importer turns them into data.
- **Events inside the unlock file** → changes a shipped format and couples two importer stages.
- **Two script parsers, one per importer** → their skip lists drift and nothing proves each statement is claimed once.
- **`on attacked` from `HandAttacked`** → fires on the reciprocal alert and on house damage.
- **Event orders through the player gates** → fog S7 would refuse scripted attacks on unseen houses.
- **`fogShare` as a start action** → groups are fixed at match start; splitting later needs machinery the fog design
  defers.
- **House references resolved at load** → a rebuilt house goes stale and a non-start house makes the mission
  unloadable.

## Consequences
We gain the TSK and TPR scripted behaviour as deterministic, saved and hashed data with no script engine, and the
message stack that house and troop notices will reuse. We accept that Remake's exact random hunger values are not
reproduced, only their range, and that any script off the recognised frame fails the build import. Next: R0b and the
mapping slice, then E1-E3 in one session.
