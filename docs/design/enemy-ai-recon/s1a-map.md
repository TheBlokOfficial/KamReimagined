# S1a map (ADR-0030, enemy AI first visible slice)

Pinned to main `f5756d5`. Read-only mapping, no Remake source read. Paths relative to the repo root.

## 1. Spec rows S1a implements

**ADR row** (`docs/decisions/0030-enemy-ai.md:141`): "S1a | Import and first visible slice: human-hand set in match
setup, controllers from `SET_AI_PLAYER`; `AiSetup` from `SET_AI_DEFENSE`, `TROUP_PARAM`, start position; 27-tick cycle;
campaign AI groups walk to their positions | `data` `AiSetup`, `content` import, `ai`, `game` shell | ~300". S1b
(`:142`): "Fill rule with re-sort, 1-man split-link and formation; distance function; scenario `players[].ai.defence` and group
expectations". `docs/design/enemy-ai.md:266`: "S1a and S1b merge back to back, so campaign AI groups walk to their
positions from the start".

**Which hands** (ADR `:63-65`): "The match setup carries the set of human-controlled hands; `WorldBuilder` sets
`HandController::Ai` on `SET_AI_PLAYER` hands outside it, and `chooseLocalHand` picks from it. The authority builds one
controller per AI hand."

**Mission data** (ADR `:67-69`): "`content` parses the `SET_AI_*` lines into a per-hand `AiSetup`, a plain struct in
`data`, and the authority hands it to the controller; no runtime mission object."

**Commands** (`docs/design/enemy-ai.md:153-158`):
- `SET_AI_PLAYER`: controller `Ai` unless the hand is in the match's human set.
- `SET_AI_START_POSITION`, `SET_AI_ARMY_TYPE`, ...: settings, out-of-range ignored as Remake. S1a needs only the start
  position (research `docs/research/kam-remake/ai-mission-settings.md:12`: 0-based tile, default (1,1), ignored if
  outside map).
- `SET_AI_CHARACTER TROUP_PARAM g n r`: g 0..3 (0 melee, 1 anti-horse, 2 ranged, 3 mounted), defence group size n, units
  per row r; default 9, 3 (research `:25`). 700 lines in campaigns, 175 x 4, almost all `9 3`.
- `SET_AI_DEFENSE x y dir g radius type`: dir 0..7 (N..NW, "parser adds 1"), g 0..3, type 0 front / 1 back; "appended
  position; group type outside 0..3 skipped (the TPR typo)"; list order = fill priority (research `:26`). 1020 lines in
  30 files; radius 1 in all but 15.
- Tile coordinates follow the same 0-based convention as `SET_GROUP` (enemy-ai.md `:149-151`).

**Position model in the note**: a position = tile, dir, group type, radius, front/back; list order is priority.

**Cycle** (enemy-ai.md `:21`): per hand, `(tick + hand) % 27 == 0`; ADR `:61` "staggered by hand". S1a runs only the
"filling" part of the cycle (no attacks, equipping, mayor).

**S1a level assignment** (from enemy-ai.md `:27-31` and the note's slice line): "an idle group takes the closest free
position of its group type, a newly equipped warrior the first free one by list order". Everything else is S1b (re-sort,
position restock to TROUP_PARAM, 1-man split-link, `OrderGroupFormation`, release of far fights).
Group type here = the warrior's group class 0..3 (melee, anti-horse, ranged, mounted); the script group ids
(`SET_GROUP`) map to unit types through `typeOfScriptGroupId` (`mission_units.cpp:259`). Which type is which class must
be taken from `units.json` / unit definitions (not verified).

**What the player must see** (ADR `:141`, enemy-ai.md `:266`): campaign AI groups walk to their defence positions. The
ADR row does not name a mission; the matrix says S3 makes the first 6 of 34 missions playable (ADR `:134-135`), so S1a
is verified on any TSK/TPR mission with AI hands and `SET_AI_DEFENSE` lines (30 files); mission choice is open
(see report).

**Fog flag** is S3f, not S1a. `HandController::Ai` also enables `OrderSource::Ai` group-order gate
(`src/sim/include/kr/sim/group_order_gate.hpp:11-14`), a visible effect of just setting the hand to Ai.

## 2. Code excerpts

### 2.1 `ai` module (S0b state)

`src/ai/CMakeLists.txt:1-5`: `kr_add_module(ai DEPS core data sim SOURCES src/command_sink.cpp src/controller.cpp)`; a
new `classic_controller.cpp` goes in SOURCES. `src/game/CMakeLists.txt:2` already has `ai` in DEPS; `content` links `ai`
already (controller_set.hpp includes `kr/ai/controller.hpp`), though ADR `:50` said content does not link it (the
`Assignment` type forces it; note for the implementer, `data` does not need `ai`).

`src/ai/include/kr/ai/controller.hpp:17-54` (interface):
```cpp
class Controller {
public:
    virtual ~Controller() = default;
    // After every tick, and once before the first tick of a new match (content::startCommandLoop).
    virtual void update(const sim::PlayerView& view, CommandSink& sink) = 0;
    [[nodiscard]] virtual std::uint32_t kind() const noexcept = 0;
    [[nodiscard]] virtual std::uint32_t setupVersion() const noexcept = 0;
    [[nodiscard]] virtual std::vector<std::byte> saveSetup() const = 0;
    [[nodiscard]] virtual std::uint32_t stateVersion() const noexcept = 0;
    [[nodiscard]] virtual std::vector<std::byte> saveState() const = 0;
    // False when it cannot read them; the caller then discards it
    [[nodiscard]] virtual bool restoreState(std::uint32_t version, std::span<const std::byte> bytes) = 0;
};
using ControllerFactory = std::function<std::unique_ptr<Controller>(
    std::uint32_t kind, std::uint32_t setupVersion, std::span<const std::byte> setup)>;
struct Assignment { std::uint8_t hand = 0; std::unique_ptr<Controller> controller; };
```
`restoreController` (`controller.cpp:13-17`): factory makes from setup, then `restoreState` when state kind equals; a
refusal re-makes fresh.

`src/ai/include/kr/ai/command_sink.hpp:14-29`:
```cpp
class CommandSink {
public:
    using Enqueue = std::function<void(const sim::IssuedCommand&)>;
    CommandSink(std::uint8_t hand, Enqueue enqueue);
    [[nodiscard]] std::uint8_t hand() const noexcept;
    bool issue(const sim::Command& command);   // terrain edit refused
};
```

`src/sim/include/kr/sim/player_view.hpp:20-54` (members only):
```cpp
tickCount(); isExplored(TilePos); isVisible(TilePos); knowsUnit(EntityId<Unit>); knowsHouse(EntityId<House>);
isEnemy(hand); isAlly(hand);
forEachOwnUnit / forEachOwnGroup / forEachOwnHouse(const Visitor<T>&)   // Visitor = function<void(EntityId<T>, const T&)>
forEachKnownEnemyUnit / forEachKnownEnemyHouse
```
Gaps for S1a: no `canOrderWalk` / `canSetRallyPoint` yet (ADR `:40` lists them); no per-group query of "idle"
except `Group::order`/`orderKind` (`src/sim/include/kr/sim/group.hpp:50-54`, `members`, `orderTile`, `unitsPerRow`,
`direction`); no group-type class on the view (read `Unit::type` of `members[0]`, needs unit-type to class table, in
`data`/`units.json`). The group's position = leader unit tile (needs `forEachOwnUnit`, or an added accessor).

Walk command, `src/sim/include/kr/sim/command.hpp:46-50`:
```cpp
struct OrderGroupWalk {
    EntityId<Group> group;
    TilePos tile;                       // a vertex of the map
    std::optional<Direction> direction; // none: keep the group's direction
};
```
Sink call: `sink.issue(sim::OrderGroupWalk{groupId, tile, dir})` (the command variant, `command.hpp:263`). Issuing hand
comes from the sink; order source from `World::handController` (Ai -> `OrderSource::Ai`,
`group_order_gate.hpp:13-15`). `GroupOrderKind::Ai` exists (`group.hpp:28`).
Mission-start `SEND_GROUP` equivalent: `MissionGroupOrder` (`original_map.hpp:74-81`) given by `populateWorld()`.

### 2.2 `content::ControllerSet` and loop wiring

`src/content/include/kr/content/controller_set.hpp:15-28`:
```cpp
using ControllerSet = std::shared_ptr<std::vector<ai::Assignment>>;
[[nodiscard]] CommandSource controllerSource(ControllerSet controllers);
[[nodiscard]] std::vector<SavedController> saveControllers(const std::vector<ai::Assignment>& controllers);
[[nodiscard]] std::vector<ai::Assignment> restoreControllers(std::span<const SavedController> saved,
                                                             const ai::ControllerFactory& factory);
```
`src/content/src/controller_set.cpp:13-21` (run order = vector order, PlayerView + sink bound to hand):
```cpp
return [controllers = std::move(controllers)](sim::World& world) {
    for (ai::Assignment& assignment : *controllers) {
        const sim::PlayerView view(world, assignment.hand);
        ai::CommandSink sink(assignment.hand, [&world](const sim::IssuedCommand& issued) {
            world.enqueue(issued.hand, issued.command);
        });
        assignment.controller->update(view, sink);
    }
};
```

`src/game/src/game_session.cpp:67-72` (`setControllers`, `newMatch` runs `startCommandLoop` once):
```cpp
void GameSession::setControllers(std::vector<ai::Assignment> controllers, bool newMatch) {
    m_controllerSet = std::make_shared<std::vector<ai::Assignment>>(std::move(controllers));
    m_controllers = content::controllerSource(m_controllerSet);
    if (newMatch) { content::startCommandLoop(m_world, m_controllers); }
```
`game_session.cpp:76` `savedControllers()` -> `content::saveControllers`; `:97` passes `.controllers = m_controllers` into
the shared loop (`command_loop.hpp:17-38`).

`src/game/src/shell.cpp:759-764` (the one place controllers are built; empty for a new match):
```cpp
// A new match has no AI hand yet (ADR-0030 S1a assigns them), and no controller kind exists to make
// a saved one again, so the empty factory drops them; a loaded match must not rerun the start pass.
session.setControllers(
    restored ? content::restoreControllers(restored->controllers, ai::ControllerFactory{})
             : std::vector<ai::Assignment>{},
    !restored);
```
Scenario side: `src/content/include/kr/content/scenario.hpp:87-93` `ScenarioRun(Scenario&, CommandSource controllers = {}, ...)`;
tests build the set with `controllerSource`. `tests/content/controller_save_test.cpp` exists (uses the set).

### 2.3 MatchSetup, human hand, hand controllers

`src/content/include/kr/content/match_assembly.hpp:21-31` `MatchSetup { world, look, playerColors, localHand, mapName,
mapPath, mode, notes }`: no human set, no AiSetup yet. `:43-48` doc of `chooseLocalHand`: "Until the mission import gives
hands a controller every hand is Human".

`src/content/src/match_assembly.cpp:21-41` (`chooseLocalHand`, picks requested if `isHuman`, else the first human hand,
else 0) and `:100-102`:
```cpp
sim::World world = buildWorld(*map, sim, request.seed, nullptr, ...FogMode...);
const std::uint8_t localHand = chooseLocalHand(world, request.hand, notes);
```
`World::setHandController` has no caller in `src/` (`world.cpp:820`); `m_handControllers` default is Human
(`world.hpp:1476`), saved in the world blob (`world_save.cpp:165`). `buildWorld` is in `content/src/world_assembly.cpp`.
`MatchRequest` (`match_request.hpp:16-27`) has `std::optional<std::uint8_t> hand`.

Shell (`src/game/src/shell.cpp`): `:627-630` `assembleMatch` -> `setup`; `:677-686` takes `world`/`localHand` from setup
(or scenario via `chooseLocalHand` `:679`), then `enterMatch(world, look, playerColors, localHand, driver, desc, restored,
missionPath)` (`:731-735`). Match save template `:653-665`. Load path `:695-721`.

### 2.4 Mission script reading

Shared reader: `data::readMission(path)` -> `MissionScript{commands}` with `MissionCommand{name, params, param(i)}`
(`src/data/include/kr/data/mission_script.hpp:27-43,71`). Three consumers each walk the command list on their own:
- `content/src/map_locations.cpp:31-91` `readMapLocations(commands, locCount)`: tracks `SET_CURR_PLAYER`, handles
  `SET_HUMAN_PLAYER`, `SET_USER_PLAYER`, `SET_AI_PLAYER` (sets `canBeClassicAI`; `target()` honours -1 = current), but
  this is the lobby location info, not the match.
- `content/src/mission_terrain.cpp:169-250` `apply(command, number)`: `SET_CURR_PLAYER` (range-checked, ignored when out
  of range; `m_hand`), then hand-bound commands after `if (!m_hand) return;`. `SET_AI_*` and `TROUP_PARAM` are not
  handled today (fall to the `x`/`y` param block at `:232-249`, which silently ignores them; note `SET_AI_DEFENSE x y`
  would not match any of those names, `SET_AI_START_POSITION x y` neither).
- `content/src/match_assembly.cpp:88-92` re-reads the `.dat` with `data::readMission` just for `SET_TACTIC`.
Result containers: `OriginalMap` (`original_map.hpp:158-180`, vectors `groups`, `groupOrders`, `alliances`, `goals`,
`events`, ...), `MissionTerrainResult` in mission_terrain.cpp (`m_result`). `AiSetup` would be a new
`std::array<..., kMaxPlayers>` or vector in `OriginalMap`.

SEND_GROUP precedent for a hand-bound command in mission_units (`mission_units.cpp:248-295`, SET_GROUP parses `x y dir`
with `containsVertex` check). `SET_HUMAN_PLAYER` "taken literally" (`map_locations.cpp:54-60`): the match needs
`defaultHuman` plus a requested hand, not a list, so a "human set" must be derived (e.g. `{localHand}` plus
`SET_USER_PLAYER`/`canBeHuman` locations; decision open).

### 2.5 Save part (already present)

`src/content/include/kr/content/save_file.hpp:71-96`: `ControllerAssignment {hand, kind, setupVersion, setup bytes}`,
`ControllerState {kind, version, bytes}`, `SavedController`; `SaveFile::controllers` (`:105`); format version 4 (`:24`).
`AiSetup` must serialise to `saveSetup()` bytes, versioned, hand-rolled (writer in `save_file.cpp:225-232`
`encodeControllers`). The classic controller registers a kind id and a factory; `shell.cpp:762` passes an empty
`ControllerFactory{}` today and must pass the real one.

## 3. Design findings

**Where each piece goes**
- `data`: `AiSetup` plain struct in `src/data/include/kr/data/ai_setup.hpp` (start position, `troup[4] {size, perRow}`,
  `defence` vector `{x, y, dir, groupType, radius, backLine}`) plus byte (de)serialiser for the setup record (versioned).
- `content`: AiSetup parse in a new file (e.g. `mission_ai.cpp`) fed from `MissionTerrain::apply` by name, or a separate
  pass over `script.commands` (like `readMapLocations`): it needs only `SET_CURR_PLAYER` tracking, so a small standalone
  `readAiSetups(commands) -> {humanOrAi flags, array<AiSetup>}` avoids touching the 200-line terrain applier.
  `OriginalMap` gets `aiHands`/`aiSetups`; `buildWorld` sets `HandController::Ai`; `MatchSetup` gets the human set and
  the setups; `chooseLocalHand` unchanged (it already uses controllers).
- `ai`: `ClassicController` (kind constant, `AiSetup`, 27-tick gate `(tick + hand) % 27 == 0`, `Position {group}` state),
  factory function `makeClassicFactory()`.
- `game`: shell builds `ai::Assignment`s from `MatchSetup` (new match) and passes the real factory for restore
  (`shell.cpp:759-764`); scenario path stays empty until S1b.

**Reuse**: command loop, `controllerSource`, `saveControllers`/`restoreControllers`, save container: all in place.
`OrderGroupWalk` with `OrderSource::Ai` gate; `readMission`; `MissionGroupOrder` / `containsVertex` check for coordinates.

**Risks**
- `HandController` is in the world blob: setting Ai changes the world hash vs old saves of the same map (not the save
  version: the data is already there); command-log replay with no controllers is fine (replay has the recorded orders).
- Controller `update` runs once before tick 0 and after every tick; the 27-tick gate must use `view.tickCount()`
  (determinism: no own clock, so a loaded save resumes in phase). State to save: which positions are taken by which group
  (EntityId) and the cycle needs no stored phase if derived from tickCount.
- No floats; ties by distance then position list order then slot (ADR `:83`); the S1b distance function is not there
  yet: S1a needs a closest-position test and should use the same integer `max*100+min*41` so S1b does not rewrite it
  (small helper in `ai` now, or `sim` per note `:144`; decision).
- Positions are tile coordinates read as "0-based like SET_GROUP"; the `dir` "parser adds 1" mapping must be confirmed
  against `sim::Direction` (not verified).
- Walks into positions blocked or unreachable: `canOrderWalk` is not on `PlayerView` yet; a rejected walk repeats every
  27 ticks (spam in the log); remember a failure or only re-issue when the group is idle and not at the position.
- A group walking in formation already assigned to a position must not be re-ordered each cycle; test `order == None`
  (or reached `orderTile`) before re-issuing.
- `Group` has no group-type class field: needs a unit-type to class 0..3 table (units.json) read through public data.
- Human scenarios and tests with every hand Human keep working; the `players[].ai` scenario vocabulary is S1b.
- Tool check rejecting `kr/sim/world.hpp` under `src/ai/` (S0b) applies: use only `PlayerView`.

**Proposed split** (save / harness / UI touching parts <= ~150, else <= ~300)
1. S1a-1 (~150, save-adjacent): `data::AiSetup` + serialiser + round-trip test (parsers/formats are a critical test),
   `ai::ClassicController` shell (kind, setup save/restore, state empty, 27-tick gate, no orders) + factory; files
   `data`, `ai`, `tests/data`, `tests/ai`. Visible: none (library only).
2. S1a-2 (~150): `content` import: `SET_AI_PLAYER` + `SET_AI_DEFENSE` + `TROUP_PARAM` + start position parse into
   `OriginalMap::aiSetups`, `World::setHandController(Ai)` in the build, human set in `MatchSetup`, and
   `chooseLocalHand` effective; mission parse test on a real map. Visible: with `--hand` on an AI hand the shell
   warns (note line); the AI hands become `OrderSource::Ai`.
3. S1a-3 (~150, shell + save): `game` shell builds the assignments from `MatchSetup`, real factory on load;
   controller walks idle groups to the closest free position of their type (and first-free for the rest), S0b save
   state for the position->group map. Visible: campaign AI groups walk to their defence positions in game.

**Open decisions**
- The match's human set: derive from `canBeHuman` locations plus the chosen hand, or only the local hand (all other
  `SET_AI_PLAYER`/non-human hands AI)? What about a hand with neither command (Remake: human by default)?
- `PlayerView` additions: `canOrderWalk`, group-type class, leader tile: add in S1a (touches `sim` header) or work
  from `Group`/`Unit` reads?
- Where the integer distance function lives (`sim`, as the note says, or `ai`) and whether S1a already needs it.
- First verification mission and whether the `ai` factory kind id registry is in `ai` or `content`.
