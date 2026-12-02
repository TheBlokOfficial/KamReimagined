# Mission events

Design note for phase 5, from the roadmap direction "Skrypty" ([roadmap.md](../roadmap.md)), the Remake research
[campaign-scripts-difficulty.md](../research/kam-remake/campaign-scripts-difficulty.md) (patterns P1-P14, cited as
P*n*) and the code map [mission-events-recon/code-map.md](mission-events-recon/code-map.md) (pinned to `24fb8e5`). It
reuses the condition language of [ADR-0025](../decisions/0025-mission-goals.md), the per-mission import path of
[ADR-0026](../decisions/0026-house-unlock.md), the tick slot 15b reserved in [sim.md](../architecture/sim.md) and the
fog API of [fog-of-war.md](fog-of-war.md). Tags: **Observable** (the player sees it, pinned by a test or an in-game
check) or **Internal** (our choice).

## Scope

**What is imported.** Remake's PascalScript is not ported. The 34 TSK and TPR mission scripts are Remake-era additions
on top of the original `.dat` (research, key fact); their behaviour as shipped in r16397 is the reference. At build time
the asset importer turns each script into a small declarative file; the game never reads a script. Other Remake
campaigns, fan maps and hand-written event files are not supported. (Internal)

**No difficulty levels.** Difficulty is a Remake invention and is dropped. Every TSK and TPR `.txt` offers only
`mdNormal`, and at Normal every difficulty `case` branch and every `difficulty.script` modifier is a no-op (research
Q2). The importer reads only the Normal branch, requires it to be empty and ignores the Easy and Hard branches and
`difficulty.script`; P13 and P14 are therefore not imported. No difficulty selector, label or save field. (Observable:
as shipped, no choice is shown.)

**Already covered elsewhere.** Building locks and the script unlock tree (P1) and the forced Watchtower and Quarry unlock
(P12) are the unlock file of ADR-0026. The 34 scripts contain no win or lose overrides, so goals stay in the `.dat`
(ADR-0025). The events importer skips the statements the unlock importer owns.

## Event model

**An event is a one-shot rule.** `{when, on, do}`: `when` is a condition tree, `on` an optional filter over the tick's
world events, `do` an ordered list of actions. An event fires in the first tick in which `on` (if present) matched an
event of this tick and `when` holds; it then never fires again. Every scripted trigger in TSK and TPR is either a fixed
tick or explicitly once-only (P9, P10), so there is no repeat, counter or variable. (Internal)

**Conditions reuse the goal tree.** `when` is a `sim::ConditionNode` pre-order tree of ADR-0025 (`Count`, `Outcome`,
`Time`, `All`, `Any`) evaluated by the same function as goals. A fixed tick is `Time >= N`; P10 is
`All(Count(3, warriors) == 0, Count(4, warriors) == 0)`. No new condition kind is added, so goals do not grow event-only
leaves. A missing `when` means true. (Internal)

**`on` covers the one edge trigger.** State conditions cannot express "the first time a unit of hand A is attacked by
hand B" (P9). `on: attacked{hand, by}` matches a `HandAttacked` event of this tick with that owner and attacking hand
and binds the attacking unit, so an action can target it. This needs `HandAttacked` to carry the attacking hand and
unit (output only, not saved); the mapping slice checks the current fields and whether the event is throttled before
its first emission. `attacked` is the only `on` kind until a mission needs another. (Internal; the attack response is
Observable)

**Slot and order.** Events run at slot 15b, after goals (15a), in file order. `on` filters read the event list as it
stood when 15b began, so events appended by actions in 15b are not seen by later events of the same tick (sim.md
"Events and reads up": nothing reads an earlier tick's events, so a load changes no decision). (Internal)

**Actions take effect like commands.** Group actions are stored as `sim::Command` values plus the issuing hand (the
referenced group's owner) and applied at 15b through the same apply function and validation as step 11, so units act
from the next tick, as sim.md requires for trigger actions. A target that no longer exists skips the action, as a
scenario order is skipped. A future action that changes terrain must update passability for its rect at once (sim.md
"Terrain after step 13"). (Internal; the timing of the order is Observable, see Tests)

**Start actions are not events.** P2-P5 and the first half of P11 run once at mission start. They are a separate
`start` list applied by `content` at the end of `populateWorld` through `World` setup functions, before tick 1, like
`SEND_GROUP`. They leave no event state; their effect lives in the state of the system they change. (Internal)

## Vocabulary

**Triggers.**

| Element | Form | Patterns | Tag |
|---|---|---|---|
| Fixed tick | `when: {time: {op: ">=", ticks: N}}` | P6, P7, P8, P11 (tick 18000) | Observable: fires in tick N |
| State | `when` with `count`, `outcome`, `all`, `any` (ADR-0025) | P10 | Observable |
| First attack | `on: {attacked: {hand, by}}` | P9 | Observable |
| Mission start | `start` list | P2, P3, P4, P5, P11 | Observable |

**Event actions.**

| Action | Effect | Patterns | Tag |
|---|---|---|---|
| `message {hand, text}` | Appends `{tick, text}` to the hand's message log and emits `MissionMessage{hand, text}`; `text` is the index `k` of `<$k>` in the mission's `.libx`. Not delivered to a hand whose outcome is Lost (Remake drops messages once lost, [sound-recon/a10-map.md](sound-recon/a10-map.md); recheck in research R0) | P6, P10 | Observable |
| `walk {group, to, facing?}` | Group walk command | P7 | Observable |
| `halt {group}` | Group halt command | P9 | Observable |
| `attackHouse {group, house}` | Group attack-house command | P8 | Observable |
| `attackUnit {group, target: "attacker"}` | Group attack-unit command on the unit bound by `on` | P9 | Observable |
| `unitBlock {hand, types, blocked}` | Sets the hand's unit-block mask (training and equipping of those types refused) | P11 (unblock at 18000) | Observable once AI trains |

**Start actions.**

| Action | Effect | Patterns | Tag |
|---|---|---|---|
| `coverFog {hand}` | Clears `explored` of the hand's fog group (fog API) | P5 | Observable |
| `reveal {hand, at, radius}` | Explores a disc with the `!CLEAR_UP` stamp rule | P5 fixed circles | Observable |
| `revealAroundOwn {hand, units, houses}` | Explores a disc around each own unit and each own house; radii by kind from the file (units: citizen 4, warrior 9, scout 16; houses: default 10, store/barracks 13, tower 18), never from code | P5 | Observable |
| `fogShare {a, b, share: false}` | Keeps allies `a` and `b` out of one fog group | P4 | Observable |
| `randomCondition {hands, minPercent, maxPercent}` | Each unit without a group and each group of the hands gets a condition drawn uniformly in `[min, max]` percent of its type's maximum; a group's draw applies to all members | P3 | Observable |
| `unitBlock {hand, types, blocked}` | As the event action | P11 | Observable once AI trains |
| `wareDistribution {hand, ware, house, value}` | Sets the hand's distribution table entry | P2 | Observable once AI builds |
| `storeAccept {hand, ware, accept}` | Sets the accept flag of the ware in every storehouse the hand owns at start | P2 | Observable once AI builds |

**References.** Scripts name groups and houses by start tile (`States.GroupAt`, `HouseAt`). The file keeps the tile;
`content` resolves it once after `populateWorld` to the group with a member on that tile and the house whose footprint
covers it, and `World` stores entity ids (with generation, so a reused slot never matches). A tile that resolves to
nothing is a load error: the importer read the same `.dat`. Hands are explicit numbers; the importer resolves the
script's `PlayerIsAI` loops to the `.dat` AI hands. (Internal)

**Random draws.** `randomCondition` draws from the sim RNG with its own domain (`MissionStart`), subject = unit or group
id, so the result is deterministic and independent of other draws (sim.md "Determinism"). It does not reproduce
Remake's exact values, only their distribution. (Internal; the distribution is Observable)

## Pattern coverage

| Pattern | Covered by | Note |
|---|---|---|
| P1 unlock tree, P12 forced unlock | unlock file, ADR-0026 | skipped by this importer |
| P2 AI ware distribution and store blocks | start `wareDistribution`, `storeAccept` | effect visible only with the AI |
| P3 random AI hunger | start `randomCondition` | owner question 1 |
| P4 fog sharing off | start `fogShare` | needs fog groups (fog S1) |
| P5 cover and reveal | start `coverFog`, `revealAroundOwn`, `reveal` | owner question 2 |
| P6 timed messages (~33) | `time` + `message` | |
| P7 timed walks | `time` + `walk` | |
| P8 timed house attacks | `time` + `attackHouse` | |
| P9 first attack response (TSK01) | `on attacked` + `halt`, `attackUnit` | |
| P10 armies dead message (TSK01) | `all(count == 0)` + `message` | |
| P11 unit block until tick (TSK01) | start `unitBlock` + `time` + `unitBlock` | |
| P13, P14 difficulty | not imported | owner decision: no difficulty |

**Not covered.** Easy and Hard branches and `difficulty.script` (dropped); scripts of other campaigns and fan maps;
`OnHouseBuilt` uses beyond the unlock tree (none found); Remake's exact random hunger values. Any statement the importer
does not recognise fails the import, as the unlock import does, so nothing is lost silently.

**To verify in research R0 or mapping.** Whether Remake units re-reveal their sight every tick after `FogCoverAll`, or
only when they move: with our fog a stationary source re-stamps only when its tile changes, so after `coverFog` the
script radii define the start view until units move (houses keep the script radius). Whether `FogRevealCircle` counts
as an initial revealer for the first storehouse plan. Whether Remake's `GameTime` at the first `OnTick` equals our
`tickCount()` after the first tick (fixes an off-by-one in every timed trigger).

## File and import

**File.** `data/events/<campaign>/<mission>.events.json`, a sibling of the unlock file with the same conventions:
mission key = campaign folder and mission name (ADR-0026), strict parsing with unknown keys as errors, `data::JsonError`
with a JSON path, a writer that is the reader's inverse. Missing file = no events; unreadable = hard error. A separate
file rather than a section of `<m>.unlock.json` keeps the shipped unlock format untouched and lets each importer stage
fail on its own. (Internal)

```json
{
  "version": 1,
  "start": [
    { "coverFog": { "hand": 0 } },
    { "reveal": { "hand": 0, "at": [40, 62], "radius": 12 } }
  ],
  "events": [
    { "when": { "time": { "op": ">=", "ticks": 1200 } }, "do": [ { "message": { "hand": 0, "text": 2 } } ] },
    { "when": { "time": { "op": ">=", "ticks": 4500 } },
      "do": [ { "attackHouse": { "group": [30, 70], "house": [32, 86] } } ] },
    { "on": { "attacked": { "hand": 4, "by": 0 } },
      "do": [ { "halt": { "group": [88, 20] } }, { "attackUnit": { "group": [88, 20], "target": "attacker" } } ] }
  ]
}
```

Condition JSON mirrors the tree: `{time: {op, ticks}}`, `{count: {hand, houses: [keys], units: [keys], op, n}}` where
the unit key `anyWarrior` expands to every warrior type (as ADR-0025's "any warrior"; the mapping slice aligns this
with `goal_sets.json`), `{outcome: {hand, is: "won"|"lost"}}`, `{all: [..]}`, `{any: [..]}`; `op` is `==`, `>=`, `<=`.
Action names match the scenario order kinds (`walk`, `halt`, `attackHouse`, `attackUnit`, `setWareDistribution` rows)
so their parse rows are shared. Limits: 255 events, 16 actions per event, `kMaxGoalNodes` per `when`. (Internal)

**Reader.** `kr::data::readMissionEvents` / `writeMissionEvents` in `data`, a neutral structure with keys and tiles.
`content` resolves keys (houses, units, wares from the rules), tiles to ids and condition trees to `ConditionNode`s,
puts the result in `OriginalMap`, applies `start` at the end of `populateWorld` and hands the events to `World` in
`buildWorld`, after goals. (Internal)

**Importer.** `tools/asset_import` gets `importMissionEvents` next to `importMissionUnlocks`, reading `<m>.script` and
the `.dat` of all 34 missions and recognising only the shared frame: the `OnMissionStart` prologue blocks (P2-P5, P11),
`OnTick` blocks of the form `if States.GameTime = N then <recognised actions>`, and TSK01's `OnUnitAttacked` and
`OnUnitAfterDied` with their once flags. `ShowMsg` text must be `<$k>`. The difficulty `case` is handled as in Scope.
Anything else fails the import with file and line. Driven from `src/app/CMakeLists.txt` like the unlock files (stamp,
skipped without `KR_KAM_REMAKE_DIR`). The game reads no Remake script at runtime ([ADR-0003](../decisions/0003-asset-pipeline.md)
point 8). (Internal)

## State, save and hash

**`EventState`, owned by the trigger system** (sim.md slot 15b, own struct and files, not new flat `World` members):

- the event definitions: per event the `when` node array, the optional `on` filter, the actions (a `Command` with
  issuing hand, or a message, or a unit block) and a `fired` flag;
- per hand the message log: `{tick, text}` in delivery order.

Definitions are saved in full, as goals are, so a save needs no data file and a mission whose events file changed
later still loads its own rules. The block is self-contained, appended to `World::visitFields`, saved and hashed; the
world save version is bumped and older saves are refused (ADR-0002). Load validation with `ar.check`: counts within
the limits, condition trees through the goal validator, hands below `kMaxPlayers`, command kinds and message indices in
range. Entity ids need no check: a stale id skips its action. `unitBlock` masks belong to `HandSettings` and are saved
in its block. The fog start actions change fog state, saved by the fog design. (Internal)

**Hash and replay.** A replay or a load reproduces every firing because definitions, `fired` flags, logs and all
inputs of `when` are hashed state and `on` reads only the current tick's events. Scenario common checks (replay hash
every 10 ticks, mid-run save and load) cover it with no extra test. (Internal)

## Player messages

**What is shown (Observable).** A delivered message goes into the local hand's message list, as Remake's script
`ShowMsg`; the message-notice sound plays at gain 4 (sound-recon, not in replays); the text comes from the mission's
`<m>.<lang>.libx` along the language chain at display time, through the runtime LIBX reader already used for map texts,
so `sim` holds only indices and a language change applies at once.

**How it looks.** Our UI has no message list yet ([backlog.md](../backlog.md), house and troop messages wait for it).
Research R0 pins Remake's message stack before the UI slice: placement, the GUI sprites of the icon and the text
window, open and close (sounds 31, 32), whether a script message opens by itself, ordering and limits, and whether
read state survives a save. The list uses only sprites in the frozen installation; if R0 finds a needed element that
is not there, it becomes a deviation proposal, never new graphics. Read and open state are view state in `game`, not
in `sim`. The same list later takes the house and troop messages of the backlog. (Observable)

## Tests

**Scenario vocabulary** ([ADR-0017](../decisions/0017-scenario-expectations.md)). A top-level `events` key with the
file's `events` objects and a `start` key with its start actions, parsed by the same `data` reader; `group` and `house`
accept a scenario id as well as a tile. An optional `id` string per event names it in expectations. New expect
conditions: `{"by": t, "hand": h, "message": k}` (message `k` delivered to hand `h`), `"messageCount": n`, and
`{"at": t, "event": "<id>", "fired": true|false}`. Fog expectations come from the fog design.

**Cases.** A timed message fires in tick N and not in N-1; a timed walk moves the group from tick N+1 (pins the
command timing); an `attacked` event makes the group attack the attacker once and not again on a second attack;
`all(count == 0)` fires the tick the last warrior dies; a message to a lost hand is not logged; `randomCondition` gives
the same conditions for the same seed and values in range; a save in the tick an event fires, then load, ends with the
continuous run's hash. Unit tests: reader and writer round trip and error paths; the importer on the TSK01, TSK02 and
TPR01 scripts (`[kam-remake]`) against expected event lists, and a script with a non-empty Normal branch or an unknown
statement fails.

## Slices

R0 (research: Remake message stack, ≤ 3 questions) and the mapping slice run before E2. E1 to E3 go in one session,
one after the other, so the owner sees the first message (TSK04, tick 10) with the first merge of the session, as the
fog slices S1 to S3 do.

| # | Goal | Files (area) | Lines |
|---|---|---|---|
| E1 | Events file v1 (`time` condition, `message` action) reader and writer; importer recognises P6 and the difficulty frame for all 34 missions; CMake stamp | `data`, `tools/asset_import`, `src/app/CMakeLists.txt` | ~220 |
| E2 | `EventState`, slot 15b with the goal evaluator, `message` action, `MissionMessage` event, log, save block and bump; `content` loads the file into `World`; scenario `events` and expect `message` | `sim`, `content` | ~250 |
| E3 | Message list in the HUD per R0, LIBX text, notice sound; visible: TSK04 tick 10 | `game`, `ui` | ~250 |
| E4 | Group actions as commands, tile references, importer P7 and P8; visible: TPR06 waves, TSK02 attack at 4500 | `sim`, `content`, `tools/asset_import` | ~250 |
| E5 | `on attacked` with attacker binding, `HandAttacked` fields, JSON `count`/`all`/`any`/`outcome`; importer P9, P10; visible: TSK01 | `sim`, `data`, `content`, `tools/asset_import` | ~220 |
| E6 | Start actions `coverFog`, `reveal`, `revealAroundOwn`, `fogShare`; importer P4, P5; visible: TPR01 start view. After fog S1-S3 | `content`, `sim` fog, `tools/asset_import` | ~200 |
| E7 | Start `randomCondition` (P3); visible as AI troops getting hungry | `content`, `sim`, `tools/asset_import` | ~120 |
| E8 | `unitBlock` mask and actions (P11), `wareDistribution` and `storeAccept` (P2). After the AI slices that train and build | `sim`, `content`, `tools/asset_import` | ~200 |

Until E8, the importer fails on no TSK/TPR script: E1 recognises the later patterns' statements and drops them with a
build log line listing what is pending, so every mission keeps loading; each later slice turns its drop into output.

## Open questions for the owner

1. **Random AI hunger (P3).** The scripts make AI troops start at 50-100 % food, so they ask for food sooner. A Remake
   script extra, not the 2000 game. Recommendation: import it, as r16397 is the reference.
2. **Script reveal radii (P5).** In TPR01-03 and TPR05 the start view uses the script's radii (scout 16 against the
   engine's 13; houses 10, 13 or 18 against `houses.dat`). Recommendation: keep the script radii for the start view
   only; normal sight applies from then on.
3. **Fog sharing off between allies (P4, 11 missions).** Allied AI sight is not shared with the player there.
   Recommendation: import it as shipped.
4. **Hand-written event files.** The format could also serve user maps. Recommendation: no, only generated files and
   test scenarios, per the roadmap; revisit with the map editor.
