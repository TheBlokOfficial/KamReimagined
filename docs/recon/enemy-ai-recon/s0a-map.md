# S0a code map

Pinned to main commit `73516201d9edf1f6114a9769c7333cf2029bc153` (7351620). Read-only mapping, no code written.

## GameSession loop

`src/game/src/game_session.cpp:42-76, 98-102` (`advance` calls `simulateTick` per fixed step; one tick shown):

```cpp
bool GameSession::advance(std::int64_t elapsedNs, int speed, const BeforeTick& beforeTick, const AfterTick& afterTick) {
    const FrameSteps steps = m_loop.advance(elapsedNs, speed);
    ...
    for (int i = 0; i < steps.ticks && !m_outcomeHeld; ++i) {
        heightChanged = simulateTick(beforeTick, afterTick) || heightChanged;
        ... // HandWon/HandLost scan of m_world.lastEvents()
bool GameSession::simulateTick(const BeforeTick& beforeTick, const AfterTick& afterTick) {
    if (m_driver) {
        m_driver->beforeTick(m_world);          // scenario orders (ScenarioRun::issueDue)
    }
    beforeTick(m_world);                        // player/editor: world.enqueue(*command)
    // Every route a command takes (player, terrain editor, scenario script) ends in the world's queue.
    content::appendCommandLog(m_world, m_commandLog);
    m_world.tick();
    if (m_driver) {
        m_driver->afterTick(m_world);           // evaluator observe
    }
    const std::span<const sim::WorldEvent> events = m_world.lastEvents();
    ... // frame events, fog/terrain renderer updates
    if (afterTick) { afterTick(m_world.tickCount()); }   // autosave hook
```

Constructor `game_session.cpp:27`: `m_startSnapshot = sim::saveWorld(m_world);`. Hooks: `game_session.hpp:43,46`
`using BeforeTick = std::function<void(sim::World&)>; using AfterTick = std::function<void(std::uint32_t tick)>;`
`setScenarioDriver` (`game_session.cpp:30-35`) calls `m_driver->start(m_world)` (tick-0 observe). Log getters/setters
`game_session.hpp:129-135`, `m_commandLog` at `:193`; saved at `shell.cpp:532` (`save.commandLog = session.commandLog()`),
restored at `shell.cpp:659`. Player input: `match_screen.cpp:319-332`:

```cpp
const auto queueEdit = [this](sim::World& world) {
    if (const auto command = m_input.commandForTick()) { world.enqueue(*command); }
};
... m_session.advance(frame.elapsedNs, m_speed, queueEdit, autosaveDue)
```

Driver, `src/game/src/content_scenario_driver.hpp:21-25`: `start` = observe; `beforeTick` = `m_run.issueDue(world)`;
`afterTick` = observe. Built at `shell.cpp:626-628`.

## ScenarioRun loop

`src/content/src/scenario_run.cpp:8-58`:

```cpp
void issueDueOrders(sim::World& world, std::span<const ScenarioOrder> orders, const ScenarioIds& ids, std::size_t& cursor) {
    for (; cursor < orders.size() && orders[cursor].tick <= world.tickCount(); ++cursor) {
        const ScenarioOrder& order = orders[cursor];
        if (order.tick < world.tickCount()) { continue; }
        if (order.hand) {
            for (const auto& command : commandsFor(world, order, {}, ids)) {
                if (command) { world.enqueue(*order.hand, *command); }
            }
            continue;
        }
        const auto group = idOf<sim::EntityId<sim::Group>>(ids, order.group);
        const sim::Group* state = group ? world.groups().get(*group) : nullptr;
        if (state == nullptr) { continue; }
        for (const auto& command : commandsFor(world, order, *group, ids)) {
            if (command) { world.enqueue(state->owner, *command); }
        }
    }
}
ScenarioRun::ScenarioRun(Scenario& scenario)
    : m_scenario(scenario), m_cursor(firstDueOrder(scenario.orders, scenario.world.tickCount())) {}
void ScenarioRun::advance(std::uint32_t ticks) {
    for (std::uint32_t i = 0; i < ticks; ++i) {
        issueDue(m_scenario.world);
        m_scenario.world.tick();
    }
}
void ScenarioRun::issueDue(sim::World& world) { issueDueOrders(world, m_scenario.orders, m_scenario.ids, m_cursor); }
```

API `src/content/include/kr/content/scenario.hpp:70-102` (`issueDueOrders`, `firstDueOrder`, `class ScenarioRun` with
`advance(ticks)`, `issueDue(world)`, `cursor()`; members `Scenario& m_scenario; size_t m_cursor`). Doc line 84-85:
"After a loadWorld into scenario.world, make a new ScenarioRun." ScenarioRun does NOT log commands.

## sim command API

- `src/sim/include/kr/sim/world.hpp:119,124`: `void enqueue(const Command&)` (hand = kNoHand, terrain edits) and
  `void enqueue(std::uint8_t hand, const Command&)`; `:127` `span<const IssuedCommand> pendingCommands()`; `:1504`
  `std::vector<IssuedCommand> m_pending; // in enqueue order; saved and hashed`. Commands apply at the end of the next
  tick (`world.hpp:69-70`).
- `command.hpp:275-278`: `struct IssuedCommand { std::uint8_t hand = kNoHand; Command command; };`
- `command_codec.hpp:17,22`: `encodeCommands(span<const IssuedCommand>)`, `decodeCommands(span<const byte>) -> optional<vector<IssuedCommand>>` (nullopt on malformed).
- `src/content/include/kr/content/save_file.hpp:54-66`: `CommandLogEntry {uint64 tick; vector<byte> commands;}` (one entry per tick with commands, only non-empty); `appendCommandLog(const World&, vector<CommandLogEntry>&)` (`save_file.cpp:246-251`, uses `world.tickCount()` and `encodeCommands(pending)`). Doc: "Replaying enqueues each entry's commands, hand included, into the world at that tickCount() before its tick." `SaveFile` `:68-74` has `startSnapshot`, `commandLog`, `world`.
- Nothing in the repo replays a log yet (Grep of `decodeCommands`/log use in src shows only save/load storage); verify before assuming.

## Harness checks

`tests/content/scenario_files_test.cpp` (`checkFile`, 67-195):
- `runObserved` (52-59): `ScenarioRun run(scenario); onTick(world); while (tick<end){ run.advance(1); onTick(world);}`.
- First run `:93-104`: evaluator/watch observe; `stateHash` every `kHashEvery` ticks into `first.sampled`; at `saveTick` (`lastOrderTick/2` or `end/2`) `saveToMemory` + `hashAtSave`.
- Replay `:120-138`: `Scenario again = loadScenarioFile(path); runObserved(again, end, ...)` compares hashes with `first.sampled`. It re-runs the scenario file (orders re-issued from the file), NOT start snapshot plus log.
- Save/load `:140-164`: `loadFromMemory(saved, resumed)`, check tick, hash, re-save bytes equal; then `ScenarioRun run(resumed); run.advance(end - saveTick)`; final hash == `first.last`.
- Mid-tick save/load `:166-193`: `run.advance(queueTick); run.issueDue(queued.world); saveToMemory`; load; `resumed.world.tick(); ScenarioRun rest(resumed); rest.advance(end-queueTick-1)`.
- Helpers `tests/content/scenario_support.hpp:62-86`: `loadTestScenario`, `runToTick`, `stateHash(world)` (`core::StateHasher`, `world.hashState`), `saveToMemory` = `sim::saveWorld`, `loadFromMemory` = `sim::loadWorld` into `scenario.world`. Other tests call `run.advance(1)` directly (`feed_hold_save_test.cpp`, `hungry_*_save_test.cpp`).

## ADR-0030 rows (verbatim)

`docs/decisions/0030-enemy-ai.md:48-52`:
"**Single command loop.** The "issue commands, then tick" loop, today copied in `GameSession::simulateTick` and `ScenarioRun::advance`, becomes one function in `content`: scripted orders, command log, `tick()`, then the injected controllers. Controllers come in as an injected source (a callback built by `game` or the test or tool), so `content` does not link `ai`, and headless scenario runs drive the AI the same way as the game. The unification lands before any controller is plugged in."

`:54-56`: "**Cadence.** The loop runs the controllers once before the first tick and then right after every `tick()`: ... which wait in the pending queue (held by the world save) and apply at step 11 of the next tick, like a human's. Nothing is read from an earlier tick's events, so a save between ticks loses nothing."

`:79-80,112-114`: "a replay replays the AI's recorded commands from the command log and never re-runs the AI." / "The first run records the command log with the AI; the replay check replays the start snapshot plus the log with no controllers; the save and load checks save and restore the controller parts with the world."

`:139` S0a row: "Single command loop shared by `GameSession` and `ScenarioRun`, controllers after `tick()` and once before the first; harness: the first run records the command log, the replay check replays start snapshot plus log with no controllers; headless | `content` loop, `game` session, `tests/content/scenario_files_test.cpp` and testing helpers | ~250".

## Design findings

- Module DEPS (`docs/architecture/overview.md:52,54`): `content` = core, data, sim; `game` = all. Loop lives in `content` (next to `appendCommandLog`, `issueDueOrders`, `ScenarioRun`); `game` and tests reach it; controllers injected as `std::function`, no `ai` link.
- Ordering mismatch: GameSession order is scenario orders, then player/editor `beforeTick`, then `appendCommandLog`, then `tick()`. ScenarioRun order is orders then `tick()` with NO logging. Shared function needs a slot for the extra source (player/editor) between scripted orders and logging, and an optional log sink (`vector<CommandLogEntry>*`).
- Controller call points: once before the first tick, then after each `tick()`. The pre-first-tick run in GameSession must happen at session start (near `setScenarioDriver`/constructor, after `m_startSnapshot`, before `m_driver->start` or right after; decide) and ScenarioRun needs a matching "first" run. Resuming after load must NOT re-run the "once before first tick" (check `tickCount()==0` or a flag; the load path makes a new ScenarioRun, `scenario.hpp:84-85`). Mid-tick save test (`:166-193`) saves with orders pending; controllers' commands issued after tick N sit in `m_pending` (saved, hashed), consistent.
- Log hash point: log entry's tick = `tickCount()` before `tick()`; controllers' commands issued after tick N-1 are logged in entry N because `appendCommandLog` runs just before `tick()`. Commands enqueued by controllers are in `m_pending` before the next iteration's log call, so no double-logging as long as log is appended exactly once per tick right before `tick()`. Scripted orders for tick N are enqueued in that same iteration, after controller commands (enqueue order = AI first, then scripted; keep the same in both loops or replay hashes differ only if replay uses the log, which preserves order anyway).
- Replay check change: today it reloads the file and re-issues orders. New: load start snapshot (`saveWorld` before tick 0; ScenarioRun/Scenario world at construction) into a fresh world, for each tick enqueue decoded log entry for that `tickCount()` then `tick()`, no controllers, no scripted orders; compare `stateHash` samples. Needs a decode-and-enqueue replay helper (nothing exists yet): in `content` (beside `appendCommandLog`) or the testing helpers. `IssuedCommand.hand` is preserved so the hand/OrderSource gate applies identically.
- Scenario `world` is also loaded via `loadFromMemory`, which needs the Scenario's static data (palette, ids); a start snapshot is `saveToMemory(scenario.world)` before the first run, loaded into `loadScenarioFile(path)`.
- Risk: save/load checks and `feed_hold`/`hungry_*` tests construct `ScenarioRun` and call `advance(1)` / `issueDue` directly; keep these signatures working, with controllers optional (null = no-op).
- Risk: `ContentScenarioDriver::beforeTick` and the `BeforeTick` callback are two separate pre-tick sources in game; keep them folded into one "pre-tick sources" step so ordering stays unchanged for human play (zero behaviour change is the S0a acceptance).
- Risk: GameSession tick-0 `m_driver->start(world)` observes before the first controller run; controllers only enqueue, so observation order is not affected, but evaluator state at tick 0 is unchanged.
- Hashed state: `m_pending` is saved and hashed (`world.hpp:1504`), so the controller-run position (before vs after `tick()`) is visible in the hash at mid-run sample points; hash samples are taken after `tick()` and before the next controller run in the test, or after it; pick one and keep identical in first run and replay (replay has no controllers, so its pending queue is only filled at the start of each iteration: sample after `tick()` in both).
