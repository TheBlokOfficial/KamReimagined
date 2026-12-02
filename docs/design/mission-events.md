# Mission events

Design note for phase 5, from the roadmap direction "Skrypty" ([roadmap.md](../roadmap.md)), the Remake research
[campaign-scripts-difficulty.md](../research/kam-remake/campaign-scripts-difficulty.md) (patterns P1-P14, cited as
P*n*), the message research [mission-messages.md](../research/kam-remake/mission-messages.md) (R0) and the code map
[mission-events-recon/code-map.md](mission-events-recon/code-map.md) (pinned to `24fb8e5`), with the fixes F1-F12 of
the review [reviews/mission-events-review.md](reviews/mission-events-review.md) applied. It reuses the condition language of [ADR-0025](../decisions/0025-mission-goals.md), the per-mission import path of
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
(ADR-0025). One script reader classifies every statement for both importers (see Importer).

## Event model

**An event is a one-shot rule.** `{when, on, do}`: `when` is a condition tree, `on` an optional filter over the tick's
world events, `do` an ordered list of actions. An event fires in the first tick in which `on` (if present) matched an
event of this tick and `when` holds; it then never fires again. Every scripted trigger in TSK and TPR is either a fixed
tick or explicitly once-only (P9, P10), so there is no repeat, counter or variable. (Internal)

**Conditions reuse the goal tree.** `when` is a `sim::ConditionNode` pre-order tree of ADR-0025 (`Count`, `Outcome`,
`Time`, `All`, `Any`) evaluated by the same function as goals. A fixed tick is `Time >= N`; P10 is
`All(Count(3, warriors) == 0, Count(4, warriors) == 0)`. No new condition kind is added, so goals do not grow event-only
leaves. A missing `when` means true. The goal-only rule of ADR-0025 "a victory goal is satisfied by a lost target"
must live in the goal step, not in the shared leaf evaluator, so P10's `Count(3, warriors) == 0` does not hold while
hand 3 is Lost with warriors alive; the mapping slice confirms where it lives, else the evaluator takes a mode.
(Internal)

**`on` covers the one edge trigger.** State conditions cannot express "the first time a unit of hand A is attacked by
hand B" (P9). `HandAttacked` is the attack alert and cannot serve: it is also raised for the attacker's hand when the
victim is a warrior, and for house damage. A new output-only world event `UnitAttacked{victim, victimHand, attacker,
attackerHand}` (not saved) is emitted where Remake raises `OnUnitAttacked` (melee hit or step, ranged hit or launch:
research R0b). `on: attacked{hand, by}` matches only `UnitAttacked` events of this tick with that victim hand and
attacker hand and binds the attacker; if several match in one tick, the first in event-list order is bound.
`HandAttacked` stays the alert. `attacked` is the only `on` kind until a mission needs another. (Internal; the attack
response is Observable)

**Slot and order.** Events run at slot 15b, after goals (15a), in file order. `on` filters read the event list as it
stood when 15b began, so events appended by actions in 15b are not seen by later events of the same tick (sim.md
"Events and reads up": nothing reads an earlier tick's events, so a load changes no decision). (Internal)

**Actions take effect like commands.** Group actions are stored as a command template plus the issuing hand (the
referenced group's owner) and applied at 15b through the same apply function as step 11, issued with
`OrderSource::Mission`, so units act from the next tick, as sim.md requires for trigger actions. The fog knowledge
gates of fog S7 (attack only known houses, plans refused on never-explored tiles) apply only to player and AI sources:
Remake's script orders are not fog-gated, and TSK02's and TSK08's scripted attacks must come even if the AI's fog group
has not seen the target. `attackUnit {target: "attacker"}` is stored as `{command template, targetFromOn}` and gets its
target from the `on` binding. A target that no longer exists skips the action, as a scenario order is skipped. Actions
applied at 15b miss steps 12-15 of that tick, so event actions are limited to kinds that need none of them (group
orders, message, unit block); a future kind must state why it is safe, and one that changes terrain must update
passability for its rect at once (sim.md "Terrain after step 13"). (Internal; the timing of the order is Observable,
see Tests)

**Start actions are not events.** P2, P3, P5 and the first half of P11 run once at mission start. They are a separate
`start` list applied by `content` at the end of `populateWorld` through `World` setup functions, before tick 1, like
`SEND_GROUP`. They leave no event state; their effect lives in the state of the system they change. P4 is not a start
action: fog groups are fixed when the world is built, so the file's `fogShare` pairs are an input to group formation
(see Vocabulary). (Internal)

**Start order.** Before tick 1, in this order: fog group formation (with `fogShare`), the initial stamps of
`WorldBuilder`, the `.dat` `!CLEAR_UP` discs (fog S4), then the `start` list in file order. A cover therefore is never
undone by a later stamp or `!CLEAR_UP`. (Observable: the start view)

## Vocabulary

**Triggers.**

| Element | Form | Patterns | Tag |
|---|---|---|---|
| Fixed tick | `when: {time: {op: ">=", ticks: N}}` | P6, P7, P8, P11 (tick 18000) | Observable: fires in tick N |
| State | `when` with `count`, `outcome`, `all`, `any` (ADR-0025) | P10 | Observable |
| First attack | `on: {attacked: {hand, by}}`, matched against `UnitAttacked` | P9 | Observable |
| Mission start | `start` list | P2, P3, P4, P5, P11 | Observable |

**Event actions.**

| Action | Effect | Patterns | Tag |
|---|---|---|---|
| `message {hand, text}` | Appends `{tick, text}` to the hand's message log and emits `MissionMessage{hand, text}`; `text` is the index `k` of `<$k>` in the mission's `.libx`. Delivered whatever the hand's outcome: Remake's script `ShowMsg` has no Lost check; the "no messages once Lost" rule belongs only to house and troop notices (R0) | P6, P10 | Observable |
| `walk {group, to, facing?}` | Group walk command | P7 | Observable |
| `halt {group}` | Group halt command | P9 | Observable |
| `attackHouse {group, house}` | Group attack-house command on the house whose footprint covers the `house` tile when the event fires; skipped if none | P8 | Observable |
| `attackUnit {group, target: "attacker"}` | Group attack-unit command on the unit bound by `on` | P9 | Observable |
| `unitBlock {hand, types, blocked}` | Sets the hand's unit-block mask (training and equipping of those types refused) | P11 (unblock at 18000) | Observable once AI trains |

**Start actions.**

| Action | Effect | Patterns | Tag |
|---|---|---|---|
| `coverFog {hand}` | Clears `explored` of the hand's fog group (fog API), the `!CLEAR_UP` tiles included; whether the recorded initial revealer discs (first-storehouse rule) are cleared too is TODO for fog S4's research; in dynamic mode then sets `explored = (viewers > 0)`, so visible always implies explored (a no-op in classic, where visible is explored). The importer requires the hand to be alone in its fog group after `fogShare` (true for TPR01-03 and TPR05) | P5 | Observable |
| `reveal {hand, at, radius}` | Explores a disc with the `!CLEAR_UP` stamp rule | P5 fixed circles | Observable |
| `revealAroundOwn {hand, units, houses}` | Explores a disc around each own unit and each own house; radii by kind from the file (units: citizen 4, warrior 9, scout 16; houses: default 10, store/barracks 13, tower 18), never from code | P5 | Observable |
| `randomCondition {hands, minPercent, maxPercent}` | Each unit without a group and each group of the hands gets a condition drawn uniformly in `[min, max]` percent of its type's maximum; a group's draw applies to all members | P3 | Observable |
| `unitBlock {hand, types, blocked}` | As the event action | P11 | Observable once AI trains |
| `setWareDistribution {hand, ware, house, value}` | Sets the hand's distribution table entry | P2 | Observable once AI builds |
| `setHouseAccept {hand, ware, accept}` | Sets the accept flag of the ware in every storehouse the hand owns at start | P2 | Observable once AI builds |

**Fog sharing (P4).** A top-level `fogShare` list of hand pairs `[a, b]` that do not share fog although allied. It is
an input to fog group formation at match start: groups are cliques of the relation "mutual `Ally` and the pair not in
`fogShare`" (fog-of-war.md "Fog groups"). The importer requires both `PlayerShareFog(a, b, false)` and
`PlayerShareFog(b, a, false)`; one direction alone fails the import, as a one-way split cannot be represented. Fog S3's
`[kam-remake]` alliance test runs over this effective relation, so the non-clique fallback is proven not to fire in the
11 P4 missions. (Observable)

**References.** Scripts name groups and houses by tile (`States.GroupAt`, `HouseAt`). The file keeps the tile. Groups
are taken at start (P7): `content` resolves the tile once after `populateWorld` to the group with a member on it, and
`World` stores the entity id (with generation, so a reused slot never matches); a group tile that resolves to nothing
is a load error, since the importer read the same `.dat`. Houses are looked up when the event fires, as the script
calls `HouseAt` in `OnTick` (P8): the event keeps the tile and resolves it to the house whose footprint covers it at
that moment, so a house replaced or rebuilt by the player is still attacked and a missing one skips the action.
Research R0b confirms the call site. Hands are explicit numbers; the importer resolves the script's `PlayerIsAI` loops
to the `.dat` AI hands. (Internal; the attacked house is Observable)

**Random draws.** `randomCondition` draws from the sim RNG with its own domain (`MissionStart`), subject = unit or group
id with separate salts for units and groups, so unit k and group k draw different values and the result is
deterministic and independent of other draws (sim.md "Determinism"). It does not reproduce
Remake's exact values, only their distribution. (Internal; the distribution is Observable)

## Pattern coverage

| Pattern | Covered by | Note |
|---|---|---|
| P1 unlock tree, P12 forced unlock | unlock file, ADR-0026 | skipped by this importer |
| P2 AI ware distribution and store blocks | start `setWareDistribution`, `setHouseAccept` | effect visible only with the AI |
| P3 random AI hunger | start `randomCondition` | owner question 1 |
| P4 fog sharing off | top-level `fogShare`, input to fog groups | needs fog groups (fog S1, S3) |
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

**To verify.** Research R0b (script runtime timing, before E2): whether Remake's `GameTime` at the first `OnTick` equals
our `tickCount()` after the first tick (fixes an off-by-one in every timed trigger), the points where `OnUnitAttacked`
is raised, the `HouseAt` call site and whether TSK02 (32,86) and TSK08 (104,102) are `.dat` start houses. Fog S4's
research: whether Remake re-reveals unit sight after `FogCoverAll` (in dynamic mode our `explored = viewers > 0` rule
already makes own sight explored at the start), and whether `FogRevealCircle` counts as an initial revealer for the first
storehouse plan. The mapping slice: where the lost-target goal rule lives (F8).

## File and import

**File.** `data/events/<campaign>/<mission>.events.json`, a sibling of the unlock file with the same conventions:
mission key = campaign folder and mission name (ADR-0026), strict parsing with unknown keys as errors, `data::JsonError`
with a JSON path, a writer that is the reader's inverse. Missing file = no events; unreadable = hard error. A separate
file rather than a section of `<m>.unlock.json` keeps the shipped unlock format untouched and lets each importer stage
fail on its own. (Internal)

```json
{
  "version": 1,
  "fogShare": [ [0, 1] ],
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
Action names match the scenario order kinds (`walk`, `halt`, `attackHouse`, `attackUnit`, `setWareDistribution`,
`setHouseAccept`) so their parse rows are shared. Limits: 255 events, 16 actions per event, `kMaxGoalNodes` per `when`. (Internal)

**Reader.** `kr::data::readMissionEvents` / `writeMissionEvents` in `data`, a neutral structure with keys and tiles.
`content` resolves keys (houses, units, wares from the rules), tiles to ids and condition trees to `ConditionNode`s,
puts the result in `OriginalMap`, passes `fogShare` to fog group formation, applies `start` at the end of
`populateWorld` and hands the events to `World` in `buildWorld`, after goals. (Internal)

**Importer.** `tools/asset_import` gets one `readCampaignScript` that classifies every statement of `<m>.script` once
and fails on any statement no output claims; it feeds both `importMissionUnlocks` and the new `importMissionEvents`, so
the two cannot drift. The separate events file supersedes ADR-0026's sentence that the unlock format is the one phase 5
extends; the unlock format stays as shipped. The reader takes the `.dat` of all 34 missions too and recognises only the
shared frame: the `OnMissionStart` prologue blocks (P2-P5, P11),
`OnTick` blocks of the form `if States.GameTime = N then <recognised actions>`, and TSK01's `OnUnitAttacked` and
`OnUnitAfterDied` with their once flags. `ShowMsg` text must be `<$k>`. The difficulty `case` is handled as in Scope.
Anything else fails the import with file and line. Driven from `src/app/CMakeLists.txt` like the unlock files (stamp,
skipped without `KR_KAM_REMAKE_DIR`). The game reads no Remake script at runtime ([ADR-0003](../decisions/0003-asset-pipeline.md)
point 8). (Internal)

## State, save and hash

**`EventState`, owned by the trigger system** (sim.md slot 15b, own struct and files, not new flat `World` members):

- the event definitions: per event the `when` node array, the optional `on` filter, the actions (a variant: command
  template with issuing hand and `targetFromOn`, house tile for `attackHouse`, message, or unit block) and a `fired`
  flag;
- per hand the message log: `{tick, text}` in delivery order.

E2 defines this full layout, so later slices only fill variants and filters and the save shape is settled once.

Definitions are saved in full, as goals are, so a save needs no data file and a mission whose events file changed
later still loads its own rules. The block is self-contained, appended to `World::visitFields`, saved and hashed; the
world save version is bumped and older saves are refused (ADR-0002). Load validation with `ar.check`: counts within
the limits, condition trees through the goal validator, hands below `kMaxPlayers`, command kinds and message indices in
range, and each hand's log no longer than the number of message actions addressed to it. Entity ids need no check: a stale id skips its action. `unitBlock` masks belong to `HandSettings` and are saved
in its block. The fog start actions change fog state, saved by the fog design. (Internal)

**Hash and replay.** A replay or a load reproduces every firing because definitions, `fired` flags, logs and all
inputs of `when` are hashed state and `on` reads only the current tick's events. Scenario common checks (replay hash
every 10 ticks, mid-run save and load) cover it with no extra test. (Internal)

## Player messages

**What is shown (Observable).** A delivered message goes into the local hand's message stack, as Remake's script
`ShowMsg`; the message-notice horn (`sfxMessageNotice`) plays at gain 4 with the existing 100 ms limiter, not in
replays. Today's sound director plays that horn only at gain 2 for house notices, so the UI slice adds a gain overload
in the audio path. The text comes from the mission's `<m>.<lang>.libx` along the language chain at display time,
through the runtime LIBX reader already used for map texts, so `sim` holds only indices and a language change applies
at once. The text keeps the font markup (`|` line break, colour tags, [gui-fonts.md](../research/kam-remake/gui-fonts.md)).

**How it looks** (R0, [mission-messages.md](../research/kam-remake/mission-messages.md) Q1-Q2; only existing GUI
sprites of `rxGui`):

- the stack: icon cells 30 × 48 at x = 224 (right of the side panel), growing upward from the bottom of the map view,
  oldest at the bottom; 33 icons drawn at most, the rest kept without an icon; insertion order, no merge; script icon
  sprite 491 (492 house and 493 troop for the later notices);
- arrival: the icon appears at once with the horn; the window does not open by itself and the game keeps running;
- the window: 600 × 190 at x = 224, background sprite 409, text label at (47,58) of 432 × 112 in `fntAntiqua`, left
  aligned with word wrap, close sprite 52 at (524,24), Delete button at (490,74) (Go to is never shown, script messages
  carry no location);
- input: left click on an icon opens it (sound `sfxMessageOpen`) and closes other panels, a click on the open icon or
  close or Esc closes it (`sfxMessageClose`, user-initiated only); Delete or a right click on an icon deletes it and the
  icons above shift down; there is no read state on the stack.

Open state and deletions are view state in `game`, not in `sim`; the `sim` log stays the record of what was delivered.
The same list later takes the house and troop notices of the backlog; those, unlike script messages, are dropped once
the hand is Lost and use the log panel and its read state. (Observable)

## Tests

**Scenario vocabulary** ([ADR-0017](../decisions/0017-scenario-expectations.md)). A top-level `events` key with the
file's `events` objects and a `start` key with its start actions, parsed by the same `data` reader; `group` and `house`
accept a scenario id as well as a tile. An optional `id` string per event names it in expectations. New expect
conditions: `{"by": t, "hand": h, "message": k}` (message `k` delivered to hand `h`), `"messageCount": n`, and
`{"at": t, "event": "<id>", "fired": true|false}`. Fog expectations come from the fog design.

**Cases.** A timed message fires in tick N and not in N-1 (TSK04 in tick 10 and not 9, once R0b fixes the off-by-one);
a timed walk moves the group from tick N+1 (TPR06 at 600 moves from 601); `attackHouse` on a house the AI group's fog
group has never seen fires and the group walks, under `fog dynamic` (TSK02 at 4500); an `attacked` event fires on the
victim side only, not on a reciprocal alert or house damage, and makes the group attack the attacker once and not again
on a second attack; `all(count == 0)` fires the tick the last warrior dies and not while a hand is Lost with warriors
alive; TSK01's `unitBlock` is lifted in tick 18000; a message to a lost hand is still logged; after `coverFog` and
`reveal` the tile sets of `reveal` and `revealAroundOwn` (radii 4/9/16 and 10/13/18) are explored through the fog stamp
test and a tile outside them is unexplored at tick 1; the P4 missions form the expected fog groups; `randomCondition`
gives values in [50, 100] % and the same conditions for the same seed; a save in the tick an event fires, then load,
ends with the continuous run's hash. Unit tests: reader and writer round trip and error paths; the importer on the TSK01, TSK02 and
TPR01 scripts (`[kam-remake]`) against expected event lists, and a script with a non-empty Normal branch, an unclaimed
statement or a one-way `PlayerShareFog` fails.

## Slices

R0a (message UI) is done: [mission-messages.md](../research/kam-remake/mission-messages.md). R0b (script runtime
timing: first `GameTime`, `OnUnitAttacked` emission points, the `HouseAt` call site and the TSK02/TSK08 start houses)
and the mapping slice run before E2, because R0b's off-by-one fixes E2's test. E1 to E3 go in one session, one after
the other, so the owner sees the first message (TSK04, tick 10) with the first merge of the session, as the fog slices
S1 and S2 do; E2 alone is not visible.

| # | Goal | Files (area) | Lines |
|---|---|---|---|
| E1 | Shared `readCampaignScript` with the unlock importer moved onto it; events file v1 (`time` condition, `message` action) reader and writer; importer P6 and the difficulty frame for all 34 missions; CMake stamp | `tools/asset_import`, `data`, `src/app/CMakeLists.txt` | ~280 |
| E2 | `EventState` in its full layout, slot 15b with the goal evaluator, `message` action, `MissionMessage` event, log, save block and bump; `content` loads the file into `World`; scenario `events` and expect `message` | `sim`, `content` | ~270 |
| E3 | Message stack and window per R0 (sprites 491, 409, 52), LIBX text, open, close and delete, notice horn at gain 4 through a new audio gain overload; visible: TSK04 tick 10 | `game`, `ui`, `audio` | ~250 |
| E4 | Group actions as commands with `OrderSource::Mission`, group references at start, house tile resolved at fire time, importer P7 and P8; visible: TPR06 waves, TSK02 attack at 4500 | `sim`, `content`, `tools/asset_import` | ~260 |
| E5a | JSON `count`/`all`/`any`/`outcome`, importer P10; visible: TSK01 armies-dead message | `data`, `content`, `tools/asset_import` | ~150 |
| E5b | `UnitAttacked` event, `on attacked` with attacker binding, importer P9; visible: TSK01 attack response | `sim`, `content`, `tools/asset_import` | ~150 |
| E6 | `fogShare` as fog-group input, start actions `coverFog` (with the explored rule), `reveal`, `revealAroundOwn` in the pinned start order; importer P4, P5; visible: TPR01 start view. After fog S1-S4 | `content`, `sim` fog, `tools/asset_import` | ~250 |
| E7 | Start `randomCondition` (P3); visible as AI troops getting hungry | `content`, `sim`, `tools/asset_import` | ~120 |
| E8 | `unitBlock` mask and actions (P11), `setWareDistribution` and `setHouseAccept` (P2). After the AI slices that train and build | `sim`, `content`, `tools/asset_import` | ~200 |

Until E8, the importer fails on no TSK/TPR script: the shared reader classifies the later patterns' statements and
drops them with a build log line listing what is pending, so every mission keeps loading; each later slice turns its
drop into output. The fog exemption of E4 is enforced where fog S7 adds the gates; the TSK02 dynamic-fog scenario goes
with whichever of E4 and S7 merges later.

## Open questions for the owner

1. **Random AI hunger (P3).** The scripts make AI troops start at 50-100 % food, so they ask for food sooner. A Remake
   script extra, not the 2000 game. Recommendation: import it, as r16397 is the reference.
2. **Script reveal radii (P5).** In TPR01-03 and TPR05 the start view uses the script's radii (scout 16 against the
   engine's 13; houses 10, 13 or 18 against `houses.dat`). Recommendation: keep the script radii for the start view
   only; normal sight applies from then on (in dynamic mode own sight is also explored at the start, see `coverFog`).
3. **Fog sharing off between allies (P4, 11 missions).** Allied AI sight is not shared with the player there.
   Recommendation: import it as shipped.
4. **Hand-written event files.** The format could also serve user maps. Recommendation: no, only generated files and
   test scenarios, per the roadmap; revisit with the map editor.
