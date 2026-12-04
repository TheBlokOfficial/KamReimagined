# S0b code map

Pinned to main commit `bae6fc1` (docs(ai): S0a code map; S0a code at a7f7e50). Read-only mapping, no code written.

## ADR-0030 spec rows (verbatim)

S0b row, `docs/decisions/0030-enemy-ai.md:140`: "S0b | `ai` module skeleton (controller interface, hand-bound command sink); `PlayerView` with `knowsUnit`, known-enemy enumeration and alliance queries; assignment record and state parts in the save container, container version bump; save and load checks restore the controller parts; `tools/` include check | `src/ai`, `sim` `PlayerView`, `content` save container, harness, `tools/` | ~300"

`:31-34`: "**Outside the sim.** A new module `ai` (deps `core`, `data`, `sim`; `game` depends on it) holds the controllers. The game loop calls them synchronously for now; a separate thread comes with multiplayer. Every AI, the classic campaign AI included, runs only where the game authority is (the local host or a dedicated server); other peers and replay viewers only receive its commands. `sim` has no AI system, slot or state."

`:36-46`: "**Same interface as a human.** A controller reads only through a narrow const `PlayerView` for its hand, a `sim` public header: own groups, units, houses and hand stats; fog-bound queries on everything else (`isVisible`, `isExplored`, `knowsHouse`, the new `knowsUnit`, seen houses and seen terrain); fog-filtered enumeration `forEachKnownEnemyUnit` and `forEachKnownEnemyHouse`; the alliance relation `isEnemy(other)` and `isAlly(other)`; `canOrderWalk`, `canSetRallyPoint`; the hand's events of the last tick, filtered as under Cadence; the tick count. A const placement query for house plans is added with S10. The controller API takes a `PlayerView` and a command sink bound to the hand, never a `World`, and a check in `tools/` rejects `kr/sim/world.hpp` includes under `src/ai/`. A controller acts only through ordinary player commands: they enter the same queue, command log and (later) network as a human's, pass the same validation and apply with the same delay. ... `HandController::Ai` stays in world state for the `OrderSource::Ai` group-order gate and the AI passer-by attack (`passingByRange100`)."

`:71-77`: "**State.** Per AI hand the save container holds two parts: a stable assignment record `{hand, controller kind, AiSetup}`, versioned with the data struct like other container blocks, and an opaque state `{kind, version, bytes}` holding the rest (defence positions with assigned group and `Holding` / `Responding` state, attacks with `fired` flags, equip clocks, threats, cycle phase and its own RNG). Neither is in the world blob or hashed; the container version goes up, the world save version does not. A state of an unknown kind or version is skipped and the controller starts fresh from its assignment record and the current world; a fresh start after tick 0 marks once-attacks (`TYPE 1`) whose delay has passed as fired, so they do not fire again at once. Saves therefore do not depend on the AI version."

`:85-89` (Fog): "`PlayerView`'s `knowsHouse` and `knowsUnit` are the same queries the fog order rules use. Remake's `ignoreFog` becomes a per-hand knowledge flag in `FogState`: ... `knowsHouse`, `knowsUnit` and the visibility test of the attack-unit order honour it ... `isVisible` used by combat detection does not" (the flag is S1a/S7 work, not S0b).

`:112-114`: "The first run records the command log with the AI; the replay check replays the start snapshot plus the log with no controllers; the save and load checks save and restore the controller parts with the world."

Review `docs/design/reviews/0030-ai-as-player-review.md:84-94` (F9, F10): "add `forEachKnownEnemyUnit/House`, `isEnemy(other)`, `isAlly(other)` to the `PlayerView` sentence" and "keep the old ADR's `tools/` check, now rejecting `kr/sim/world.hpp` includes under `src/ai/`, in S0b."

## Module declaration

`cmake/KrModule.cmake:21-36` (function body; DEPS become PUBLIC links, so `kr/sim/` stays reachable through any dep):

```cmake
function(kr_add_module name)
    cmake_parse_arguments(ARG "" "" "DEPS;SOURCES" ${ARGN})
    set(target kr_${name})
    add_library(${target} STATIC ${ARG_SOURCES})
    add_library(kr::${name} ALIAS ${target})
    target_include_directories(${target}
        PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    foreach(dep IN LISTS ARG_DEPS)
        target_link_libraries(${target} PUBLIC kr::${dep})
    endforeach()
    kr_set_warnings(${target})
endfunction()
```

Template, `src/audio/CMakeLists.txt:1-5` (smallest; `src/content/CMakeLists.txt:1-3` has `DEPS core data sim` then the source list):

```cmake
kr_add_module(audio
        DEPS core
        SOURCES
        src/audio.cpp
        src/playlist.cpp)
```

`src/CMakeLists.txt:3-13` subdirectory order: core, audio, platform, data, sim, content, render, ui, menu, game, app. Add `add_subdirectory(ai)` after `sim` (or after `content`) and before `game`.
`src/game/CMakeLists.txt:1-2`: `kr_add_module(game DEPS core platform data sim content render ui menu audio` -> add `ai`.

Tests: `cmake/KrTests.cmake:9-22` `kr_add_tests(<module> SOURCES ... DEPS ...)` builds `kr_<module>_tests` linking `kr::<module>`; a new `ai` suite is `kr_add_tests(ai SOURCES ai/..._test.cpp)` in `tests/CMakeLists.txt` (existing blocks e.g. `:199-203` menu, `:210-231` content with `DEPS render`).

overview.md entry to add (table `docs/architecture/overview.md:42-56`, Polish, columns Moduł | Odpowiedzialność | Dozwolone DEPS). Existing rows for style:

```
| `sim` | Stan świata i tick: teren, gracze, jednostki, budynki, ekonomia, pathfinding, walka, AI, skrypty misji | core, data |
| `content` | Import misji i mapy oryginału, scenariusze testowe (parsowanie, nazwy, rozkazy, oczekiwania), [ADR-0022](../decisions/0022-content-module.md) | core, data, sim |
| `game` | Maszyna stanów aplikacji (`Shell`, ekrany menu i meczu), sesja gry, mapowanie wejścia na komendy, edytor map | wszystkie powyżej |
```

Needed: a row `ai` (controllers, `PlayerView` consumers, ADR-0030; deps core, data, sim) and `sim` row's "AI" word (`:47`) contradicts ADR-0030 ("`sim` has no AI system"): drop it. `game` says "wszystkie powyżej" (covers `ai` if placed above it). Diagram above `:35` (lines 1-38) shows the graph; `ai` box beside `content` needs adding. `:58`: "Krawędź spoza tabeli wymaga ADR-a" (ADR-0030 is it).

## Boundary check precedent (tools/ include check)

`tools/` holds no include check (files: `README.md`, `check.ps1`, subdirs). The precedent is `tests/ui/no_sim_include.cmake` (whole file, 26 lines; `-DMODULE_DIR=<dir> -P`):

```cmake
file(GLOB_RECURSE sources "${MODULE_DIR}/*.hpp" "${MODULE_DIR}/*.cpp" "${MODULE_DIR}/*.h" "${MODULE_DIR}/*.inl")
...
foreach(source IN LISTS sources)
    file(STRINGS "${source}" hits REGEX "^[ \t]*#[ \t]*include[ \t]*[<\"][ \t]*kr/sim/")
    ...
if(violations)
    message(FATAL_ERROR "${MODULE_DIR} must not include kr/sim/:${violations}")
```

registered at `tests/CMakeLists.txt:205-208`:

```cmake
add_test(NAME ui.boundary.no_sim_include
    COMMAND ${CMAKE_COMMAND} -DMODULE_DIR=${PROJECT_SOURCE_DIR}/src/ui -P ${CMAKE_CURRENT_SOURCE_DIR}/ui/no_sim_include.cmake)
```

The script fails vacuously-guarded if zero files. The ADR wants `tools/`: a `.cmake` (or script) under `tools/` rejecting regex `kr/sim/world.hpp` (not all `kr/sim/`) under `src/ai/` (including `src/ai/include` and `src/ai/src`), run as a ctest `ai.boundary.no_world_include`; `tools/README.md:19` says every tool gets an entry (Polish). Note `PlayerView` itself must be in a header that is not `world.hpp` (the guard greps the include line only; a transitive include via `kr/sim/player_view.hpp` -> `world.hpp` passes the grep, which is intended).

## Existing fog, knowledge, alliance and enumeration queries

- `FogState` (`src/sim/include/kr/sim/fog.hpp`): `isExplored(hand, tile)` `:141`; `isVisible(hand, tile)` `:148`; `isVertexLit` `:150`; `receivesFrom(hand, other)` `:156`; `seenHouses(hand)` `:161`; `knowsHouse(hand, id, house, houseTypes)` `:165-170`:

```cpp
        // ADR-0029 S7, the one knowledge gate of orders: `hand` knows the living `house` when it receives its
        // owner's reveals, has a lit vertex of its view extent (data::forEachViewVertex), or remembers it as
        // last seen. True for a hand >= kMaxPlayers.
        [[nodiscard]] bool knowsHouse(std::uint8_t hand, EntityId<House> id, const House& house,
                                      const data::HouseTypeTable& houseTypes) const noexcept;
```

  `seenHouseAt` `:173`, `seenTiles` `:181`, `seenVertices` `:192`, `exploredBits` `:144`. Implementation `src/sim/src/fog.cpp:156-173`.
- `knowsUnit` does NOT exist (Grep over `src`: no hit). The only unit knowledge today is the attack-unit gate `src/sim/src/group_order.cpp:254-259`:

```cpp
    bool World::orderGroupAttackUnit(EntityId<Group> id, EntityId<Unit> target, OrderSource source) {
        ...
            isDeadOrDying(*victim) || !isEnemy(*this, group->owner, victim->owner) ||
            (source != OrderSource::Mission && !m_fog.isVisible(group->owner, victim->next))) {
            return false;
```

  So `knowsUnit(hand, unit)` should be defined as exactly that predicate pair (alive, `isVisible(hand, unit.next)`) and the gate should call it (ADR `:85`: "the same queries the fog order rules use"). House counterpart: `group_order.cpp:346-348` `!m_fog.knowsHouse(group->owner, house, *target, m_houseTypes)`.
- Alliance: `World::setAlliance`/`alliance(hand, other)` `world.hpp:135-141` (one-sided, `enum class Alliance : uint8_t { Ally, Enemy }` at `combat_policy.hpp:17`; "Ally when either is not a hand below kMaxPlayers"); `isEnemy(const World&, owner, other)` `combat_policy.hpp:22-24` (animals `kNatureOwner`=255 never enemies, `unit.hpp:35`), impl `combat_policy.cpp:13`. No `isAlly` free function; `alliance(...) == Ally` is it. Fog sharing `receivesFrom` is the "feeders" mask (`world.hpp:1412` per-hand ally mask from `m_enemies`).
- Enumeration: `world.units()` `:483`, `world.groups()` `:484`, `world.houses()` `:305` are `Pool<T>` iterated by slot (`Pool::forEach`; comments `:304`, `:424`, `:482`). Owner fields: `Unit::owner` (`unit.hpp:829`, may be `kNatureOwner`), `Group::owner` (`group.hpp:43`), `House::owner` (`house.hpp:100`). `Unit` positions `tile` (node last processed) / `next` (`unit.hpp:830`, `:880`). There is no per-hand index; a per-hand unit enumeration is a filter over `units()` (check `unit.owner == hand`, `isDeadOrDying` `unit.hpp:943`). `kMaxPlayers = 27` (`house.hpp:18`).
- Other reads: `handStats(hand)` `world.hpp:211` (precondition hand < kMaxPlayers); `idleWorkers` `:217`; `handController(hand)` `:133`; `canOrderWalk(EntityId<Group>, TilePos)` `:580`; `canSetRallyPoint(EntityId<House>, TilePos)` `:311`; `houseTypes()` `:302`; `fog()` `:152`; `tickCount()` `:244`; `lastEvents()` `:700` (`span<const WorldEvent>`); `HouseStruck{attacker, house, tile}` `world_event.hpp:84-90`; `HandAttacked` `world_event.hpp:247` (no `UnitAttacked` yet; S2).
- `OrderSource { Player, Ai, Script, Mission }` `group.hpp:18`; `HandController { Human, Ai }` `group_order_gate.hpp:11`.

## Command enqueue API per hand

`src/sim/include/kr/sim/world.hpp:117-127`:

```cpp
        void enqueue(const Command& command);                       // kNoHand, terrain edits only
        void enqueue(std::uint8_t hand, const Command& command);    // as issued by `hand`
        [[nodiscard]] std::span<const IssuedCommand> pendingCommands() const noexcept { return m_pending; }
```

`command.hpp:272` `kNoHand = 255`; `command.hpp:262` `using Command = std::variant<SetVertexHeight, ..., OrderGroupWalk, OrderGroupHalt, ...>`; `command.hpp:275-278` `IssuedCommand{hand, command}`. Nothing checks who the caller is (commands-map.md:16); validation re-runs at step 11 (`owner == hand`). Hand-bound sink = a thin wrapper holding `World&` + hand (lives in `content`/`game` glue, since `ai` must not see `World`; the sink type itself can be a `std::function<void(const sim::Command&)>`-like or a class in `ai` taking `sim::Command` from `kr/sim/command.hpp`, which does not include `world.hpp` (verify)). Terrain-edit commands (`kNoHand`) must not be reachable through the sink: a sink calling `enqueue(hand, ...)` with a terrain command is "ignored for hand" per world.hpp:122-123, so the sink should reject terrain edit alternatives itself (commands-map.md:26 table).

## Save container

`src/content/include/kr/content/save_file.hpp` (read in full):

```cpp
    inline constexpr std::uint32_t kSaveContainerVersion = 1;            // :23
    struct SaveFile {                                                    // :68-74
        SaveHeader header;
        SaveSession session;
        std::vector<std::byte> startSnapshot; // sim::saveWorld() before the first tick
        std::vector<CommandLogEntry> commandLog;
        std::vector<std::byte> world; // sim::saveWorld() at the saved tick
    };
```

Statuses `:76-81` (`Incompatible`: "another container version, world version or rules fingerprint"). Layout, `src/content/src/save_file.cpp:253-265` `writeSave`:

```cpp
        writer.writeU32(kSaveMagic);                    // 0x5653524B "KRSV", :20
        writer.writeU32(kSaveContainerVersion);
        writer.writeBytes(encodeHeader(save.header));   // length-prefixed blocks
        writer.writeBytes(encodeSession(save.session));
        writer.writeBytes(save.startSnapshot);
        writer.writeBytes(encodeLog(save.commandLog));
        writer.writeBytes(save.world);
```

`readSave` `:291-313` reads them in the same order, then `if (!sessionOk || !logOk || !reader.ok() || reader.remaining() != 0) -> Corrupt`. `readPreamble` `:211-228`: `version != kSaveContainerVersion` -> `Incompatible` (an old container is rejected whole, no migration; header-only read `readSaveHeader` `:267-289` uses `kPreambleBytes = 12`: magic, version, header block length). Helpers to reuse: `readBounded` `:75`, `encodeLog`/`decodeLog` `:179-208` (u32 count, then u64 tick + length-prefixed bytes; `kMinLogEntryBytes` guard against giant counts `:24,193`). Writer/reader API: `core::BinaryWriter` (`writeU8/U32/U64/String/Bytes`, `takeBuffer`), `core::BinaryReader` (`readX`, `readBytes`, `ok()`, `remaining()`, `fail(ReadError::InvalidValue)`).

Implication for S0b: append two blocks after `world` (or before; keep order stable) as `std::vector<ControllerAssignment>` and `std::vector<ControllerState>` in `SaveFile`, bump `kSaveContainerVersion` to 2. `SaveFile` is built in `Shell::currentSave` `shell.cpp:523-535` (copies `*m_saveTemplate`, sets camera, `startSnapshot`, `commandLog`, `world`) and read in `Shell::loadMatch` `shell.cpp:648-671`. Tests: `tests/content/save_file_test.cpp` (not read; it covers the container round trip). `AiSetup` (a plain struct in `data`) does not exist yet (S1a); the S0b assignment record must hold `{hand, kind, bytes-or-empty setup}` with a version, ready for `AiSetup` later (decision for the implementer: record carries opaque setup bytes now, or a placeholder struct in `data`).

## Scenario harness save/load checks (current, after S0a)

`tests/content/scenario_files_test.cpp` (`checkFile`, `:75-213`):
- Recorded first run `:54-67` `runRecorded`: `ScenarioRun run(scenario, {}, &log); observe(world); run.start(); settled(world); while (tick<end) { run.advance(1, observe); settled(world); }`. The empty `{}` is the controllers slot: this is where a controller set is injected. The save is taken in `settled` (after the controllers) `:113-118`: `saved = saveToMemory(world); hashAtSave = stateHash(world);` at `tickCount()==saveTick`. A controller-part save must be captured at the same point (`settled`), next to `saved`.
- Replay `:134-156` `replayLog(again, startSnapshot, log, end, observe)` (`tests/content/scenario_support.hpp:89-109`): no controllers, no orders; unchanged by S0b.
- Save/load `:158-182`:

```cpp
            Scenario resumed = loadScenarioFile(path);
            loadFromMemory(saved, resumed);
            ...
                ScenarioRun run(resumed);        // :173: no controllers today
                run.advance(end - saveTick);
```

  For S0b this resumed run must get `ScenarioRun run(resumed, controllersRestoredFromSavedParts)` and NOT call `run.start()` (the loaded pending queue already holds what they queued; `command_loop.hpp:34-35`).
- Mid-tick save/load `:184-211`: `ScenarioRun run(queued); run.advance(queueTick); run.issueDue(queued.world); saveToMemory`; resumed: `resumed.world.tick(); ScenarioRun rest(resumed); rest.advance(end - queueTick - 1)`. With controllers, `run` (first half) needs the same controllers as the first run, and `rest` the restored ones; note that run.advance(queueTick) without `start()` differs from `runRecorded` (which calls `start()`); a controller-driven scenario would need `run.start()` here too.
- `ScenarioRun` API `src/content/include/kr/content/scenario.hpp:85-111`: ctor `(Scenario&, CommandSource controllers = {}, std::vector<CommandLogEntry>* log = nullptr)`, `start()`, `advance(ticks, observe = {})`, `issueDue(world)`, `cursor()`.
- Single loop `src/content/include/kr/content/command_loop.hpp:18-46` (verbatim essentials): `using CommandSource = std::function<void(sim::World&)>;` (controllers are given the `World&` here: the `ai`-facing adapter in `game`/test builds `PlayerView` + sink per hand from it); `struct CommandTick { preTick; log; observe; controllers; }`; `startCommandLoop(world, controllers)`; `runCommandTick(world, sources)`; `enqueueLoggedCommands(world, log, cursor)`. Impl `src/content/src/command_loop.cpp:6-26` (`runCommandTick`: preTick, `appendCommandLog`, `world.tick()`, observe, controllers).
- Helpers `tests/content/scenario_support.hpp:62-86`: `loadScenarioFile`, `stateHash`, `saveToMemory`, `loadFromMemory` (`sim::loadWorld` into `scenario.world`). The controller parts are NOT in the world blob or hashed (ADR `:74`), so `saved` bytes and `stateHash` do not cover them; the harness needs a separate `savedControllerParts` and a check that they round-trip (encode, decode, re-encode equal) plus that the resumed run's final world hash equals the continuous run's (the real proof that restored controllers behave identically). Scenario declaration of controllers (`players[].ai`) is S1a; in S0b the tests inject a test controller through the `CommandSource` argument.
- Other direct `ScenarioRun` users that keep working with default args: `tests/content/feed_hold_save_test.cpp`, `hungry_walk_save_test.cpp`, `hungry_idle_serf_save_test.cpp`, `scenario_run_test.cpp` (call `advance`, `issueDue`).

## GameSession::setControllers and Shell::enterMatch

`src/game/src/game_session.hpp:59-62`:

```cpp
        // The controllers that queue commands after every tick (ADR-0030); empty: none. With `newMatch` they
        // also run once now, before the first tick; a loaded match passes false, since its saved queue
        // already holds what they queued then. Call before the first advance().
        void setControllers(content::CommandSource controllers, bool newMatch);
```

`src/game/src/game_session.cpp:67-72`: stores `m_controllers`, and `if (newMatch) { content::startCommandLoop(m_world, m_controllers); }`; `simulateTick` `:74-91` passes `.controllers = m_controllers` to `runCommandTick`. Constructor `:27` `m_startSnapshot = sim::saveWorld(m_world);`. `setScenarioDriver` `:30-35`. Nothing calls `setControllers` yet (Grep: only its definition).

`Shell::enterMatch` `src/game/src/shell.cpp:673-720` (declaration `shell.hpp:75-78`; `RestoredStart{snapshot, log, camera}` `shell.hpp:69-73`):

```cpp
        GameSession session(m_terrainRenderer, ..., std::move(world), std::move(look), m_assets.sim.unitDat);
        session.setPlayerColors(playerColors);
        if (driver) { session.setScenarioDriver(std::move(driver)); }
        GameInput::Options inputOptions{...};
        if (restored) {
            session.restoreHistory(std::move(restored->snapshot), std::move(restored->log));
            inputOptions.startCamera = Camera{...};
        }
```

`session.setControllers(controllers, !restored)` goes after `setScenarioDriver` / `restoreHistory` and before `m_match.emplace(... std::move(session) ...)` `:707`. Callers: new match `startMatch` `shell.cpp:639-640` (`restored = std::nullopt`; scenario `driver` or mission `setup`), load `loadMatch` `:666-667` (`restored` set, `driver` nullptr; `save` fields are moved out at `:657-665`, so controller parts must be moved out into `RestoredStart` before `save.world.clear()`, and `m_saveTemplate = std::move(save)` keeps header and session only). Saving: `currentSave` `:523-535` must also fill the controller parts from the live controllers, so `GameSession`/`MatchScreen` needs a way to read them (a `std::function` returning the parts, or the controller set object owned by `Shell`/`GameSession`); autosave and save-as both go through `currentSave` (`:516`, `saveAs`). Human-hand set / `SET_AI_PLAYER` wiring is S1a, so S0b passes an empty controller set (or a test controller) through the real path only.

## Design findings

- `PlayerView` lives in `sim` as a public header `src/sim/include/kr/sim/player_view.hpp` (+ `src/player_view.cpp`), a small non-owning class `PlayerView(const World&, std::uint8_t hand)`; `ai` includes only that header, never `world.hpp` (the `tools/` check greps for `kr/sim/world.hpp`; the new header must not include `world.hpp` in its public part, so forward-declare `World` and keep the class opaque, with `src/` including `world.hpp`).
- Missing and to add: `knowsUnit` (new, and `orderGroupAttackUnit` `group_order.cpp:254-259` should call the same predicate), `forEachKnownEnemyUnit/House` (filter `units()`/`houses()` by slot order, `isEnemy`, alive, `knowsUnit`/`knowsHouse`), `isEnemy(other)` / `isAlly(other)` wrappers over `alliance`/`isEnemy`, per-hand own units/groups/houses enumeration (no per-hand index, a filter), event filter (S2, only plain `lastEvents()` pass-through now), placement query (S10).
- The command sink: `Command` variant includes terrain edits (`kNoHand`); the sink must refuse those, since `World::enqueue(hand, ...)` does not.
- The ADR assumption "tools/ check" has no existing script: only `tests/ui/no_sim_include.cmake` (ctest-registered `-P` script) as a pattern; a `tools/` location still needs a ctest registration so it runs in the quick suite.
- Layer problem: `CommandSource` is `function<void(sim::World&)>` in `content`, so the thing that builds `PlayerView` + sink per hand and calls controllers is an adapter in `game` (or a test helper); `content` never sees `ai`. The save container (in `content`) must then store controller parts as plain bytes plus a small record struct (`hand`, kind id, version, bytes) defined in `content`, not types from `ai`; `ai` serialises its own state into those bytes. The assignment record's `AiSetup` (in `data`, S1a) does not exist, so S0b stores `{hand, kind, setupVersion, setupBytes}`.
- Container version 1 -> 2 invalidates every old save (`readPreamble` returns `Incompatible`, no migration); `save_file_test.cpp` expectations and any test fixture with a literal version must follow. This is player-visible (old saves stop loading): it is what the ADR prescribes, but check `deviations.md` convention before merging.
- Risk: the harness's mid-tick check and `saveTick` path use `ScenarioRun` without `start()`; once controllers are injected they must mirror `runRecorded` (start only on the new run, never after load), else `m_pending` differs and the hash check fails.
- Risk: controller parts are outside the world hash, so a restore bug (e.g. cycle phase, RNG) shows only as a diverging hash later; the test controller should hold nontrivial state (a counter and its own RNG draw that changes commands) so the resumed run really depends on it.
- Risk: `Shell::currentSave` runs from autosave/save-as and needs the live controller state; with no controller set it must write empty parts (container still version 2).
- `overview.md` is Polish and its `sim` row mentions "AI" (`:47`); update it together with the new `ai` row.
