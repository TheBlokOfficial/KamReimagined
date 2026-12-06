# E2 mapping (ADR-0031 slice E2)

Pinned to `2367911` (feat/events-e2, includes E1). Excerpts are verbatim; paths relative to the repo root.

## ADR spec rows (docs/decisions/0031-mission-events.md)

- :25-28 "**Event model.** A one-shot rule `{when, on, do}`: `when` is an [ADR-0025] condition tree read by the goal evaluator (the lost-target rule stays in the goal step), `on` an optional filter over this tick's world events, `do` an ordered action list. Events run at slot 15b after goals, in file order, reading the event list as it stood when 15b began. No repeat, counter or variable."
- :44-47 "**Messages.** The `message` action appends `{tick, text}` to the hand's log in `sim` and emits `MissionMessage`; it has no Lost check, as Remake's script `ShowMsg`. Text is a mission `.libx` index resolved at display time. ..."
- :54-58 "**Save and hash.** `EventState` (definitions, `fired` flags, per-hand logs) is its own block appended to `World::visitFields`, saved and hashed in full with its layout fixed in E2; the world save version is bumped and load validates counts, trees, hands, kinds, indices and log lengths. `randomCondition` draws from the `MissionStart` domain with separate salts for units and groups."
- :65 "| E2 | `EventState` full layout, slot 15b, `message`, `MissionMessage`, log, save and bump, `content` load, scenario `events` and expect `message` | `sim`, `content` | ~270 |"
- design note docs/design/mission-events.md:212-226: `EventState` "own struct and files, not new flat `World` members": per event the `when` node array, optional `on` filter, actions (variant: command template with issuing hand and `targetFromOn`, house tile for `attackHouse`, message, or unit block), `fired` flag; per hand log `{tick, text}` in delivery order. "Load validation with `ar.check`: counts within the limits, condition trees through the goal validator, hands below `kMaxPlayers`, command kinds and message indices in range, and each hand's log no longer than the number of message actions addressed to it."
- mission-events.md:261-265 scenario vocabulary: "A top-level `events` key with the file's `events` objects and a `start` key ..., parsed by the same `data` reader ... An optional `id` string per event names it in expectations. New expect conditions: `{"by": t, "hand": h, "message": k}` (message `k` delivered to hand `h`), `"messageCount": n`, and `{"at": t, "event": "<id>", "fired": true|false}`."
- mission-events.md:267 test: "A timed message fires in tick N and not in N-1 (TSK04 in tick 10 and not 9, once R0b fixes the off-by-one)"; :275 "a save in the tick an event fires, then load, ends with the continuous run's hash".

## Tick schedule and slot 15b

docs/architecture/sim.md:31-32:
```
| 15a | *Objectives (future)* | Objectives | settled state of the tick | goal progress, goal and mission-end events |
| 15b | *Triggers (future)* | Triggers | settled state, goal progress | trigger state; actions through command internals |
```
sim.md:57-60: "Triggers (15b) run after objectives and see their result and the tick's events; their actions ... call the internals commands use, ... a goal they change is evaluated next tick."

src/sim/src/world.cpp:1030-1035 (15a is `updateGoals()`; 15b goes right after it, before `sampleCharts()` or between, ADR says "after goals"):
```
        // ADR-0025: after every change to the hand statistics, so a goal is decided in the tick it is met.
        updateGoals();
        // ADR-0025 G6: the charts read the tick's final statistics.
        sampleCharts();
        // Last of the tick's writes.
        rememberChangedTiles();
```
Tick start, world.cpp:965-968: `++m_tick; m_events.clear();`. Step 11 commands: world.cpp:994-1008 (`stable_sort` by hand, `apply(hand, c)` / `apply(c, dirty)`), step 13 passability at :1014-1021, assert at :1049 `assert(m_tickDirty.empty() && "World: terrain changed after the passability update")` (message action touches no terrain, so safe).

src/sim/src/goal.cpp:95-125 evaluator the events reuse (`conditionHolds` is a World member, private/public per world.hpp:1008 `void updateGoals();`):
```
    bool World::conditionHolds(std::span<const ConditionNode> nodes, std::size_t index) const noexcept {
        ...
        case ConditionKind::Time:
            return compare(node.op, m_tick, node.value);
```
Validator, goal.cpp:36-69: `isValidGoal(const Goal&, houseTypeCount, unitTypeCount)` takes a `Goal` (kind + nodes), so an event's `when` must be wrapped in a `Goal` (or the validator split) to be reused.

updateGoals appends events at goal.cpp:160-162: `m_events.emplace_back(HandWon{owner});` / `HandLost{owner}`.

## World events and the API the UI reads

src/sim/include/kr/sim/world.hpp:700 `[[nodiscard]] std::span<const WorldEvent> lastEvents() const noexcept { return m_events; }`; :1508 `std::vector<WorldEvent> m_events; // of the current or last tick(); output, never saved or hashed`.

src/sim/include/kr/sim/world_event.hpp:242-259 (add `MissionMessage` at the end of the variant):
```
    enum class AlertKind : std::uint8_t { Citizens, Town, Troops };
    struct HandAttacked {
        std::uint8_t owner = 0;
        AlertKind kind = AlertKind::Citizens;
        TilePos tile;
        friend bool operator==(const HandAttacked&, const HandAttacked&) = default;
    };
    using WorldEvent =
        std::variant<UnitDied, UnitRemoved, GroupDied, MeleeStrike, RangedAim, HouseDamaged, HouseDestroyed,
                     HouseStruck, TreeFelled, HouseUnstaffed, HouseExhausted, PlanPlaced, PlanRejected,
                     PlanRemoved, WareOrderCompleted, UnitTrained, MarketTraded, GroupSplit, HandWon,
                     HandLost, ProjectileFired, ProjectileNear, HouseWorkSound, WorkerStepSound, HandAttacked,
                     BeastNoise>;
```
Readers (all `std::get_if`, none visibly exhaustive `std::visit` over WorldEvent; the `std::visit`s in sound_director.cpp:284,444 are over `sim::Command`): src/game/src/game_session.cpp:51-60 (HandWon/HandLost), :92-96 copies `m_world.lastEvents()` into `m_frameEvents` + `m_frameEventTicks`; src/game/src/alert_tracker.cpp:62; game_input.cpp:217; sound_director.cpp:438.

## Existing saved + hashed state block: fog (template) and goals

World::visitFields, src/sim/src/world_save.cpp:157-159 head, and the fog block :443-451:
```
        // After the houses and units, whose slots its source table names; viewers are rebuilt by visit().
        if constexpr (Ar::kLoading) {
            self.m_fog = FogState(self.m_terrain.width(), self.m_terrain.height());
        }
        FogState::visit(ar, self.m_fog);
        ar.check(self.m_fog.houseTypesBelow(self.m_houseTypes.types.size()));
        if (!ar.ok()) {
            return;
        }
```
src/sim/src/fog.cpp:810-813, 841-844 (own `visit` template, explicit instantiation for the four archives):
```
    template <class Ar, class Self> void FogState::visit(Ar& ar, Self& self) {
        ar.marker("fog");
        ar.value(self.m_mode);
        ar.check(self.m_mode <= FogMode::Dynamic);
    ...
    template void FogState::visit<core::SaveArchive, const FogState>(core::SaveArchive&, const FogState&);
    template void FogState::visit<core::LoadArchive, FogState>(core::LoadArchive&, FogState&);
    template void FogState::visit<core::HashArchive, const FogState>(core::HashArchive&, const FogState&);
    template void FogState::visit<core::SchemaArchive, const FogState>(core::SchemaArchive&, const FogState&);
```
Member: world.hpp:1497 `FogState m_fog;  // per tile of m_terrain; its viewers are derived`. `World::visitFields` is declared private at world.hpp:716 `template <class Ar, class Self> static void visitFields(Ar& ar, Self& self);`.

Goals block (the model for definitions saved in full with trees validated), world_save.cpp:94-113 `visitGoal`, 251-272:
```
        template <class Ar, class G> void visitGoal(Ar& ar, G& goal) {
            ar.value(goal.kind);
            auto nodeCount = static_cast<std::uint32_t>(goal.nodes.size());
            ar.count(nodeCount, kMaxGoalNodes);
            if constexpr (Ar::kLoading) { if (ar.ok()) { goal.nodes.resize(nodeCount); } }
            for (auto& node : goal.nodes) {
                ar.value(node.kind); ar.value(node.op); ar.value(node.hand); ar.value(node.outcome);
                ar.value(node.value); ar.value(node.houses); ar.value(node.units); ar.value(node.size);
            }
        }
    ...
        ar.marker("goals");
        for (std::uint32_t hand = 0; hand < kMaxPlayers && ar.ok(); ++hand) {
            auto& outcome = self.m_outcomes[hand];
            ar.value(outcome);
            ar.check(outcome <= HandOutcome::Lost);
            auto& goals = self.m_goals[hand];
            auto goalCount = static_cast<std::uint32_t>(goals.size());
            ar.count(goalCount, kMaxGoalsPerHand);
            if constexpr (Ar::kLoading) { if (ar.ok()) { goals.resize(goalCount); } }
            for (auto& goal : goals) {
                visitGoal(ar, goal);
                // Judged without further checks, so a load takes only trees setGoals would take.
                ar.check(isValidGoal(goal, houseTypeCount, unitTypeCount));
                if (!ar.ok()) { break; }
            }
        }
```
Members world.hpp:1493-1495: `std::array<std::vector<Goal>, kMaxPlayers> m_goals; std::array<HandOutcome, kMaxPlayers> m_outcomes{};`. The goals block sits BEFORE `Terrain::visit` (world_save.cpp:273), so it is checked only against type counts; the event block can append at the very end of visitFields (after "commands", world_save.cpp:498-512) or after fog.

Schema/hash: `World::visit` (world_save.cpp:515-536) loads into a fresh `World loaded(...)`, then `rebuildCaches()`; `hashState` (:543-546) = `visit(HashArchive)`. Adding a member needs no extra hash code if it goes through `visitFields`. Variant members in a saved struct need alternatives enumerated for `SchemaArchive` (see `visitAlternatives` / `kSchemaName`, world_save.cpp:54-80) so the layout fingerprint covers every variant alternative (EventAction is a variant of `MessageAction` now, more in E4/E8).

## Save version

src/sim/include/kr/sim/world_save.hpp:20 `inline constexpr std::uint32_t kWorldSaveVersion = 85;` (:27 comment: a version other than kWorldSaveVersion is UnsupportedVersion). world_save.cpp:25 writes header, :34 `reader.readHeader(kWorldSaveMagic, kWorldSaveVersion) != kWorldSaveVersion` refuses. Also feeds src/content/src/save_file.cpp:225,234 (header check and rules fingerprint `hasher.add(sim::kWorldSaveVersion)`) and content/include/kr/content/save_file.hpp:34. There is a schema fingerprint function ending world_save.cpp:154 `return archive.fingerprint();` (a test probably pins the layout fingerprint with the version: find `fingerprint` in tests/ before bumping).

## Load validation on load

`ar.check(cond)` fails the archive (ReadError::InvalidValue); `ar.count(n, max)` bounds counts; world.cpp loads into a scratch `World` so a failed load leaves `world` untouched (world_save.cpp:38-50). World's own cross-checks live in src/sim/src/world_check.cpp (declared world_internal.hpp:60). For logs: "each hand's log no longer than the number of message actions addressed to it" and `tick <= m_tick` per entry.

## World setup API for goals (placement model for `setEvents`)

goal.cpp:71-82:
```
    bool World::setGoals(std::uint8_t hand, std::vector<Goal> goals) {
        if (hand >= kMaxPlayers || goals.size() > kMaxGoalsPerHand) { return false; }
        for (const Goal& goal : goals) {
            if (!isValidGoal(goal, m_houseTypes.types.size(), m_unitDefinitions.types.types.size())) { return false; }
        }
        m_goals[hand] = std::move(goals);
        return true;
    }
```
Declared world.hpp:199. New `sim` source files go in src/sim/CMakeLists.txt `SOURCES` (sorted list, e.g. `src/goal.cpp`).

## content: where a per-mission data file reaches the World

Unlock template. src/content/src/original_map.cpp:37-83 `applyUnlockFile(mapPath, rules, map)`:
```
            if (rules.unlocksDir.empty()) { return {}; }
            const std::filesystem::path absolute = std::filesystem::absolute(mapPath);
            const std::filesystem::path file = rules.unlocksDir /
                                               absolute.parent_path().parent_path().filename() /
                                               (mapPath.stem().string() + ".unlock.json");
            std::error_code ignored;
            if (!std::filesystem::is_regular_file(file, ignored)) { return {}; }
            data::MissionUnlocksResult unlocks = data::readMissionUnlocks(file);
            if (!unlocks.ok()) { return unlocks.error; }
```
called from `loadMapFile` original_map.cpp:290-296:
```
        OriginalMapResult result = loadOriginalMap(file.file, transitions, mission.script, *rules);
        if (result.ok()) {
            if (std::string error = applyUnlockFile(mapPath, *rules, *result.map); !error.empty()) {
                return fail(std::move(error));
            }
        }
```
The directory: `MissionTerrainRules::unlocksDir` (original_map.hpp:224-226, "<dataDir>/unlocks: loadMapFile() looks for <campaign folder>/<map name>.unlock.json here; empty = no unlock files"), set at world_assembly.cpp:433 `data.unlocksDir = dataDir / "unlocks";` (in `ImportData`, world_assembly.hpp:83) and passed positionally at world_assembly.cpp:447-458 `makeMissionRules` (the aggregate init lists `importData.unlocksDir` last: an `eventsDir` is added after it). Result lives in `OriginalMap` (original_map.hpp:156-176; unlock rules at :167-169 `std::vector<MissionUnlockRule> unlockRules = {};`, goals at :170).

OriginalMap -> World: populateWorld (original_map.cpp:299-315, rules before houses) and `buildWorld` world_assembly.cpp:464-490, ordering:
```
        sim::World world = makeWorld(std::move(map.terrain), data, matchSeed);
        const PopulateFailures failures = populateWorld(world, map, ids);
        // After populating: which hands the mission gave anything decides which goals count.
        ...
        setMissionGoals(world, goals, data.goalSets);
        world.setChartPeriod(...);
        world.startFog(fog);
        ...clearUps...
        // The mission's start actions (ADR-0031 E6) go here.
```
Goals are `World::setGoals` in `setMissionGoals` (world_assembly.cpp:75-119); the ADR says events are handed to World "in `buildWorld`, after goals" (design note :195-197). E1 produced `data::MissionEvents` (below) from `data::readMissionEvents(path)`; app CMake already writes `data/events/<campaign>/<mission>.events.json` (src/app/CMakeLists.txt:43-64, stamp). No content code reads it yet (grep "events" in src/content finds only scenario stuff).

## Scenario file format

src/content/src/scenario_parse.cpp:145-152 root key whitelist (add `"events"` here):
```
            !keys(root, "",
                  {"format", "description", "seed", "localHand", "defaultGoals", "fog", "explored", "terrain",
                   "roads", "fields", "players", "houses", "units", "groups", "orders", "expect", "checks",
                   "slow", "knownBug"}) ||
```
Arrays are read with `each(root, "<key>", [&](const JsonValue& v, const std::string& p){...})` (:222-248; `events` read before `expect`). Struct: scenario_file.hpp:551-571 `struct ScenarioFile {... std::vector<ScenarioOrder> orders; std::vector<ScenarioExpect> expect; ScenarioChecks checks; ...}`. Build: scenario_build.cpp:356-415 `buildScenario(...)` builds the `OriginalMap` (`applyConditions`, `applyUnlockRules` at :385-386 write into `imported.map->...`) then `buildWorld(*imported.map, sim, file.seed, &placed, file.fog)` at :400; the scenario `events` therefore go into a new `OriginalMap::events` before `buildWorld`, like `unlockRules` (scenario_build.cpp:327-352). Scenario players' `unlockRule` parse: scenario_parse_world.cpp:175-198.

Expect entry. scenario_parse_expect.cpp:193-282 `readExpect`: subject keys `{"group","unit","house","area","tile","units","groups","hand"}` and time keys `at|by|during` (:157-191); the `hand` subject reads the hand number (`entry.subject == ScenarioSubjectKind::Hand` :228-232); condition keys are validated against `expectTable()` (every row key is also accepted by `keys`). Table row type, scenario_expect_table.hpp:57-66:
```
    struct ExpectCondition {
        std::string_view key;
        unsigned subjects; // bits of ScenarioSubjectKind
        bool (*parse)(scenario_parse::Parser& parser, const data::JsonValue& object, const ExpectCondition& row, const std::string& path, ScenarioExpect& entry);
        void (*check)(ExpectContext& context);
        std::string_view partner = {};
    };
```
Hand rows to copy, scenario_expect_table.cpp:1128-1166, with the check functions at :796-810:
```
            {"outcome", kHand, parseName<hd, &HandE::outcome, kOutcomeNames>, handOutcome},
            {"citizensLost", kHand, parseInt<hd, &HandE::citizensLost>,
             [](C& c) { handCounter<&HandE::citizensLost, &sim::HandStats::citizensLost>(c, "citizensLost"); }},
            {"chartSamples", kHand, parseInt<hd, &HandE::chartSamples>,
             [](C& c) { number(c, "chartSamples", c.world.handChart(c.entry.hand.hand).size(), c.entry.hand.chartSamples); }},
        ...
        void handUnlocked(C& c) {
            for (const ScenarioUnlockedExpect& expected : c.entry.hand.unlocked) {
                flag(c, "house " + expected.type + " unlocked", expected.unlocked, c.world.houseUnlocked(c.entry.hand.hand, expected.typeId));
            }
        }
```
Fields live in `ScenarioHandExpect` (scenario_file.hpp:498-516, `std::optional<std::uint32_t>` per counter), so `message` (index k) and `messageCount` are two new optional fields plus two rows. `by` semantics (scenario_expect.cpp:243-248): pass once the check is empty at any tick up to `by`, fail only at the deadline. Evaluator `observe(world)` runs after each tick (:206-259). The `{"at": t, "event": "<id>", "fired": ...}` condition needs a new subject (or a hand-less key); the E2 row names only `message` and (per the design note) `messageCount`, the `fired` expect may be left to E4+.

## E1 data types (src/data/include/kr/data/mission_events.hpp:21-69)

```
    inline constexpr int kMissionEventsVersion = 1;
    inline constexpr std::size_t kMaxMissionEvents = 255;
    inline constexpr std::size_t kMaxEventActions = 16;
    enum class TimeOp : std::uint8_t { Equal, AtLeast, AtMost };
    struct TimeCondition { TimeOp op = TimeOp::AtLeast; std::uint32_t ticks = 0; ... };
    struct MessageAction { std::uint8_t hand = 0; std::uint16_t text = 0; ... };
    using EventAction = std::variant<MessageAction>;
    struct MissionEvent { TimeCondition when; std::vector<EventAction> actions; ... };
    struct MissionEvents { std::vector<MissionEvent> events; ... };
    struct MissionEventsResult { std::optional<MissionEvents> events; std::string error; bool ok() const noexcept; };
    MissionEventsResult parseMissionEvents(std::string_view text);
    MissionEventsResult readMissionEvents(const std::filesystem::path& path);
    std::string writeMissionEvents(const MissionEvents& events);
```
File: `{"version": 1, "events": [{"when": {"time": {"op": ">=", "ticks": N}}, "do": [{"message": {"hand": H, "text": K}}]}]}`. Note `when` here is only a time condition; the ADR's E2 text wants `when` as a condition-node array (E5a adds JSON count/all/any/outcome), so `content` converts `TimeCondition` to one `ConditionNode{Time, op, value=ticks}` (compare ops map one to one: Equal/AtLeast/AtMost).

## Design findings

1. Placement: new `src/sim/include/kr/sim/event_state.hpp` + `src/sim/src/event_state.cpp` (struct, validity predicate, `visit` with four explicit instantiations like FogState::visit, fog.cpp:841-844) and the slot code `World::updateEvents()` in its own file, called in `World::tick()` right after `updateGoals()` (world.cpp:1031); hold one `EventState m_events2` (name must differ from the existing `m_events` output vector, world.hpp:1508) and visit it as a new block in `visitFields`.
2. Definitions: `when` = `std::vector<ConditionNode>` evaluated with `conditionHolds(nodes, 0)` (goal.cpp:95); validate it via `isValidGoal` by wrapping into a `Goal` or splitting the validator (it takes `Goal`, goal.cpp:36). Add a `World` setter (like `setGoals`, :71) that validates and returns bool; `content` calls it in `buildWorld` after `setMissionGoals` (world_assembly.cpp:471).
3. Order inside 15b: iterate events in file order; skip `fired`; `conditionHolds`; set `fired = true` BEFORE actions; for `message`: append `{tick = m_tick, text}` to the hand's log, then `m_events.emplace_back(MissionMessage{...})`. "Reading the event list as it stood when 15b began" is required only once `on` exists (E5b): record `m_events.size()` at the start of 15b then and filter over `[0, n)`; E2 has no `on` but the field and the saved `on` slot are fixed in E2's layout.
4. Save layout to fix now: per event `when` nodes (count bounded by kMaxGoalNodes), `on` filter (absent flag plus fields, ADR says E5b adds `attacked{hand, by}`; reserve an optional/kind byte now), actions variant with index byte then payload (message: hand, text; reserved alternatives for command template, house tile, unit block named in the design note), `fired`; per hand the log `{tick, text}`. Every alternative needs a `kSchemaName` marker or enumeration so the schema fingerprint covers later variants (world_save.cpp:54-80 pattern).
5. Bump `kWorldSaveVersion` 85 -> 86 (world_save.hpp:20); it also changes the rules fingerprint (save_file.cpp:234). Grep tests for a pinned schema fingerprint / version constant before the bump (not verified here).
6. Load checks to write as `ar.check`: event count <= kMaxMissionEvents, actions <= kMaxEventActions, `isValidGoal` on each `when`, action index in range, hand < kMaxPlayers, per-hand log length <= number of message actions addressed to that hand, log tick <= m_tick, a log entry implies `fired` of some event addressed to it (optional). Ordering: events block can sit right after the goals block (world_save.cpp:251-272) since it needs only type counts; no entity checks (ADR: stale ids skip).
7. Determinism: nothing random in E2; no floats; the log is plain ints appended in tick order. `MissionMessage` is output-only (never saved; `m_events` is cleared at tick start, world.cpp:967), the log is the saved record, so a load mid-run reproduces both. A message to a Lost hand must still be logged (no outcome check).
8. Assumption the code lacks: ADR says "step-11 apply function" for E4 and `UnitAttacked` is added by ADR-0030 S2 (ADR :69); neither exists in E2, so leave only reserved alternatives. Another: `WorldEvent` has no `MissionMessage`; adding an alternative to the variant needs no exhaustive-visit fixes in current readers (all `get_if`), but check tests that `static_assert` on variant size (not verified).
9. Scenario: add `"events"` to the root key whitelist (scenario_parse.cpp:149-152), a `ScenarioFile::events` (reuse `data::MissionEvents` parsed by `data::parseMissionEvents` on the sub-object, or a new element reader) and feed `OriginalMap::events` in `buildScenario` before `buildWorld` (scenario_build.cpp:385-400). Expect: two rows in the table (`message`, `messageCount`, subject kHand) with fields in `ScenarioHandExpect`; the check reads a new `World::messageLog(hand)` accessor (span of `{tick, text}`); `{"by":t,"hand":h,"message":k}` works with the existing `By` semantics. The E2 row says only `message` is required; `messageCount` is cheap, `event/fired` needs an id-to-index mapping and probably belongs to E4.
10. `content` load: new `eventsDir` next to `unlocksDir` in `MissionTerrainRules` (positional aggregate, original_map.hpp:212-227, world_assembly.cpp:447-458) and `ImportData` (world_assembly.hpp:83, set at :433 as `dataDir / "events"`); read `<eventsDir>/<campaign folder>/<map>.events.json` in `loadMapFile` right after `applyUnlockFile` (original_map.cpp:292), missing file = none, unreadable = load error (same policy as unlock). Resolution needs only the map's campaign folder and stem, as the unlock file does; any save-file/config path that builds `MissionTerrainRules` elsewhere must also fill it (grep `unlocksDir` showed only the two places).
11. Risk: "mission that loads a save" goes through `loadWorld`, which constructs `World loaded(...)` from the existing world's definitions (world_save.cpp:40-42): `EventState` is saved in full, so nothing else needs passing. Risk: ~270-line budget is tight (sim event_state + world glue ~150, content load ~40, scenario ~80); `HandSettings`/unit block is not in E2.
12. Timing check: ADR :267 expects TSK04 message at tick 10 and not 9 "once R0b fixes the off-by-one". `Time` compares `m_tick` after `++m_tick` at tick start (world.cpp:966), so at 15b of the tick that has `m_tick == N` the `>= N` rule fires in tick N; whether Remake's `GameTime = N` means this tick or the previous one is R0b's result, not read here.
