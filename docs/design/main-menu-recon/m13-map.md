pinned to commit 3f3de1a

# M13 code map: save container, rules fingerprint, command log, `makeRulesWorld`, autosave, Load page

Tags: **O** Observable, **I** Internal. Remake refs in `D:\Projekty\kam_remake_ref` (**R**), read only. Existing Remake
research: `docs/research/kam-remake/menu-load-save.md` (**N**), cross-checked where marked "verified".

## 1. Design findings

| # | Finding | Src |
|---|---|---|
| 1 | No rules fingerprint exists. `worldSchemaFingerprint` hashes the save layout (a `SchemaArchive` over `World::visit`, no values), so it changes with code, not with data files. Nothing hashes house types, unit definitions, passability, tree rules, economy, field stages, wares, ratios, distribution. It must be added | world_save.cpp:94-115; grep `rulesHash` etc. = 0 hits |
| 2 | `loadWorld` keeps the definitions of the world it is given and checks only counts (house types, unit types) and per-field `check`s; a save of other data can load into wrong rules silently, hence the fingerprint | world_save.cpp:39-41,158-164 |
| 3 | `makeRulesWorld` = `sim::World(Terrain(1,1), seed, data.houseTypes, data.unitDefinitions, PassabilityRules(terrainKinds, mapElements, deposits), treeRules, houseEconomy, fieldStages, wares, marketRatios, wareDistribution)` from `SimData`; the same eleven-argument call is already in `buildWorld`, and `loadWorld` builds exactly this world internally. Extract it from `buildWorld`, so both share one place | world_assembly.cpp:293-297; world_save.cpp:39-41 |
| 4 | The command log needs a tap in `sim`: `m_pending` has no public accessor, and commands reach `World::enqueue` by three routes (player via `GameSession::enqueue`, terrain edit via `queueEdit` in `phaseSimulation`, scenario driver). The one place all pass is `World::tick()`, which stable-sorts `m_pending` by hand and applies it. Proposal: a read-only `World::pendingCommands()` span, and the session logs it (per tick, before `tick()`) with `encodeCommands` | world.cpp:800-805,937-949; world.hpp:1335; game_session.cpp:49-54; match_screen.cpp:143-149 |
| 5 | Replaying the log from the tick-0 snapshot is exact if the log stores the insertion order per tick (stable_sort then reproduces the run) and ticks with no commands cost nothing (store `(tick, encoded)` only for non-empty ticks) | world.cpp:937 |
| 6 | The look, colours, map name and mode are not kept after the match is built: `GameSession` moves `look` into the terrain renderer; colours go to `setPlayerColors`; `mapName` and `mode` die with `MatchSetup`. A save needs the shell (or the session) to keep copies | game_session.cpp:17-23; shell.cpp:300-311; match_assembly.hpp:21-29 |
| 7 | An autosave trigger must sit in `GameSession::simulateTick` (or `advance`), not in `MatchScreen::frame`: one `advance` runs several ticks (catch-up, speed x3), so a per-frame `tick % 600 == 0` test can step over the multiple | game_session.cpp:38-47 |
| 8 | `Transition::Kind::LoadSave` with a `path` exists and the shell loop ignores it ("no saves yet"); `MenuRequest` has no load kind yet | transition.hpp:16-29; shell.cpp:186-187; main_page.hpp:15 |
| 9 | `savesDir` is set in `main` (`installDir/"Saves"`, "created on the first save"); `MenuMemory` has no last-save field; the single player page's "Load Saved Game" button is disabled until M13 | main.cpp:21; application.hpp:72-75; settings.hpp:40-45; single_player_page.cpp:16 |
| 10 | World save version 76 already carries the pending queue, so a save is valid at any frame and the tick-0 snapshot is plain `saveWorld` before the first tick | ADR-0024:75-78; world_save.hpp:22 |

Remake (verified in source unless noted):

| Tag | Finding | Src |
|---|---|---|
| O | Autosave on by default; interval default 600 ticks, 300..6000; count default 5, 1..50; an autosave at tick 0 and at every multiple | R src/common/KM_Defaults.pas:322-327; KM_Game.pas:3060 |
| O | Naming: written as `autosave`, then the oldest `autosaveNN` is deleted, `autosave(k-1)` moves to `autosave(k)`, and the new one becomes `autosave01` (newest) | R KM_Game.pas:1375-1410; Defaults.pas:329 |
| I | The rename runs on a worker thread after the save | R KM_Game.pas:1405-1410 |
| O | Load page: title (TX 317) at x=500 y=50; column box 22,86,956,450 (Metal, menu style); Load 200,555,350,30; Delete 200,595,350,30; Back 200,700,350,30 (TX 232); minimap 630,555,191,191 | R KM_GUIMenuLoad.pas:94-122; N section 1 |
| O | Columns: mode icon, File name (318), Date (770), Map name (1382), Time (1383), Version (1384); header offsets 0,22,440,580,805,885; Time = ticks/10 s; white row valid, `$FF7070FF` red invalid | N section 1 (L:98-101,341-352) |
| O | Last loaded or saved name is remembered (`MenuSPSaveFileName`), autosaves too, and is selected on open | N section 1, 3 |
| O | Invalid saves in the list with error text in the Map name cell; Load disabled; Delete still enabled | N section 2 |

Our deviations by design (already decided): one file per save, not three; Delete and the minimap area are in the ADR/design
but the M13 roadmap row is "list, Load, Back" only (main-menu.md:218).

## 2. Our code (excerpts)

**Save and load.**

```
// src/sim/include/kr/sim/world_save.hpp:20-35
inline constexpr std::uint32_t kWorldSaveVersion = 76;
[[nodiscard]] std::vector<std::byte> saveWorld(const World& world);
[[nodiscard]] core::ReadError loadWorld(std::span<const std::byte> bytes, World& world);
[[nodiscard]] std::uint64_t worldSchemaFingerprint(const World& world);
```

`loadWorld`: header check, then builds a throwaway `World loaded(Terrain(1, 1), world.seed(), world.houseTypes(),
world.unitDefinitions(), world.passabilityRules(), world.treeRules(), world.houseEconomy(), world.fieldStages(),
world.wares(), world.marketRatios(), world.wareDistribution())` (world_save.cpp:39-41); trailing bytes are `InvalidValue`
(44-46); the target is replaced only on success (47-49). It reads terrain from the save. So the "template world" is any
world with the right definitions; its terrain, seed and entities are irrelevant. `world.seed()` of the template is replaced
by the saved seed (world_save.cpp:406-407, seed is `ar.value(self.m_seed)` at :120).

The accessors the fingerprint can hash through already exist on `World` (they are what `loadWorld` passes on). The rule
types are plain data structs in `data` and `sim` (`HouseTypeTable`, `UnitDefinitions`, `PassabilityRules`, `TreeRules`,
`HouseEconomy`, `FieldStages`, `WareTable`, `MarketRatios`, `WareDistribution`); none has a `visit` or a hash. Writing one
per struct is the large option; the cheap option is hashing the bytes of the files `loadSimData` reads (sim data JSONs and
`unit/houses/mapelem.dat`) in `content`, which is not verified as complete (code constants in sim are covered only by
`kWorldSaveVersion`).

**Binary helpers** (`src/core/include/kr/core/binary_stream.hpp:25-115`): `BinaryWriter` with `writeU8..U64`, `I8..I64`,
`writeBool`, `writeFixed`, `writeString`, `writeBytes`, `writeHeader(magic, version)`, `writeMarker(section)`, `takeBuffer`;
`BinaryReader` with the matching `read*`, `readHeader(expectedMagic, maxVersion)` (accepts versions up to the given one),
`readString`, `fail`, `ok`, `error`, `remaining`; `ReadError` enum incl. `UnsupportedVersion`, `InvalidValue`.
`core::SaveArchive/LoadArchive/HashArchive/SchemaArchive` (`core/archive.hpp`) give one `visit` for write, read, hash and
layout; `StateHasher` (`core/state_hasher.hpp:26-60`: `add` of integers, enums, bool, Fixed, `addBytes`, `value()`).
Sections are named by `marker("world")` etc. (world_save.cpp:118,180,209,343,387); a container section is a length-prefixed
`writeBytes` blob, which keeps the header readable without the rest.

**Command codec** (`src/sim/include/kr/sim/command_codec.hpp:17,22`):

```
[[nodiscard]] std::vector<std::byte> encodeCommands(std::span<const IssuedCommand> commands);
[[nodiscard]] std::optional<std::vector<IssuedCommand>> decodeCommands(std::span<const std::byte> bytes);
```

u32 count, then per command u8 hand, u8 alternative index and the fields; malformed input gives empty; bounded allocation.
`IssuedCommand{.hand, .command}`; `World::enqueue(command)` uses `kNoHand` (world.cpp:800-805).

**Where commands are issued** (game to sim):

```
// src/game/src/game_session.cpp:49-54
bool GameSession::simulateTick(const BeforeTick& beforeTick) {
    if (m_driver) { m_driver->beforeTick(m_world); }
    beforeTick(m_world);          // queueEdit: world.enqueue(*command) for the terrain editor
    m_world.tick();
// src/game/src/game_session.hpp:59
void enqueue(std::uint8_t hand, const sim::Command& command) { m_world.enqueue(hand, command); }
```

`GameInput` calls `session.enqueue(m_options.localHand, ...)` from game_input.cpp:276-960; the terrain editor from
match_screen.cpp:144-148. The log tap goes in `simulateTick` after `beforeTick(m_world)`, before `m_world.tick()`.

**Match assembly** (`MatchRequest`: match_request.hpp:16-29: `mapPath`, generated size/seed, `seed` ("required; the menu
leaves it 0"), `hand`, `color`):

```
// src/content/include/kr/content/match_assembly.hpp:21-29
struct MatchSetup { sim::World world; data::SavedTerrainLook look;
    std::array<data::Rgb8, kMaxPlayers> playerColors{}; std::uint8_t localHand = 0;
    std::string mapName; MissionMode mode = MissionMode::Single; std::vector<std::string> notes; };
// :18  enum class MissionMode : std::uint8_t { Single };
// match_assembly.cpp:82  sim::World world = buildWorld(*map, sim, request.seed);
```

Where each session datum lives today:

| Datum | Today | Src |
|---|---|---|
| Match seed | `request.seed` (menu leaves 0, `Shell::startMatch` draws it or `--seed`), then in the world: `world.seed()` | shell.cpp:257,261; world_save.cpp:120 |
| Player colours | `MatchSetup::playerColors`, then `GameSession::setPlayerColors`; `GameSession::m_playerColors` (no getter for the array, only `playerColor(hand)`) | shell.cpp:286-311; game_session.hpp:63-68,135 |
| `SavedTerrainLook` | `MatchSetup::look`, moved into `GameSession` ctor then the terrain renderer; not retained | shell.cpp:305-310; game_session.cpp:23 |
| Local hand | `MatchSetup::localHand`, then `GameInput::Options::localHand` | shell.cpp:301-318 |
| Mission mode | `MatchSetup::mode` (only `Single`); not retained | match_assembly.hpp:18,27 |
| Map name | `MatchSetup::mapName` (empty for a generated world); not retained | match_assembly.cpp:91 |
| Camera | `GameInput::camera()` returns `Camera{centreX, centreY, zoom, ...}`; `GameInput::Options` has no camera, so a load needs a setter | game_input.hpp:121,216; camera.hpp:28-31 |
| Game tick | `World::tickCount()` | match_screen.cpp:96 |
| Build id | not found (display only); the version label of the menu is a text, source not traced | unverified |
| Last save name | no field | settings.hpp:40-45 |

Scenario start (`--scenario`) has no `MatchSetup`; ADR says no autosave there (ADR-0024:72-73).

## 3. Shell and menu

**Match run and end.** `Shell::runLoop` calls `m_match->frame()` or `menuFrame()` and switches on `Transition`
(shell.cpp:145-194). `MatchScreen::frame` runs phases and returns `endMatch(Quit)` when Esc set `m_leave`
(match_screen.cpp:86-98,124-129). Match end: `Shell::endMatch` resets the screen and calls `m_menu->onMatchEnded()` which
shows the single player page (shell.cpp:229-238; menu.hpp:55). The save-at-game-end setting would hook `EndMatch` here
(`m_match` still alive before `reset`).

```
// shell.cpp:158-166, 186-187
case Transition::Kind::StartMission:
    if (m_menu && !m_pendingStart) { m_menu->showLoading(); m_pendingStart = true; }
    else if (std::string error; !startMatch(error)) { return 1; }
    break;
...
case Transition::Kind::LoadSave: // no saves yet
    break;
// shell.cpp:196-212 menuFrame: switch (request.kind) {StartMission: m_menuRequest = request.match; return Transition::startMission();
//   Quit; SettingsClosed: saveSettings(); None}
```

`startMatch` (shell.cpp:240-327): assembles from `m_menuRequest` or the command line, draws the seed, builds `GameSession`,
`setPlayerColors`, `MatchScreen`. A load path needs a second function building the same objects from a `SaveFile`
(world via `makeRulesWorld` + `loadWorld`, look, colours, local hand, camera) instead of `assembleMatch`; the part after the
`setup` is the common tail (shell.cpp:286-326), worth factoring.

**Paths and settings.** `installDir()` is `platform::installDir()` (install_dir.hpp:9); `main` derives
`options.savesDir = installDir / "Saves"` (main.cpp:17-21), default relative `Saves` (application.hpp:75).
`shouldPersistSettings(m_options)` guards settings writes under `--frames`/`--scenario` (shell.cpp:123); the same predicate
(or a sibling) is the autosave gate. `MenuMemory` (settings.hpp:40-45) needs a `lastSave` string; `Shell::saveSettings`
copies `m_menu->memory()` (shell.cpp:126-127) and the page returns it via `memory()` (single_map_page.hpp:31).

**Menu pattern.** `Menu` owns one framed page panel per `Page` enum value and one class per page; `show(page)` toggles
them, `update` dispatches by `m_current` (menu.hpp:58; menu.cpp:26-48,69-134).

```
// menu.cpp:100-119 (the pattern to copy)
case Page::SingleMap:
    if (input.wasPressed(platform::Key::Escape)) { show(Page::SinglePlayer); break; }
    switch (m_singleMap.update(m_tree, update)) {
    case SingleMapAction::Start: { MenuRequest request{.kind = MenuRequest::Kind::StartMission, .match = {}};
        request.match.mapPath = m_singleMap.selectedMapPath(); ...; return request; }
    case SingleMapAction::Back: show(Page::SinglePlayer); break;
```

`MenuRequest::Kind { None, StartMission, Quit, SettingsClosed }` (main_page.hpp:15): add `LoadSave` with a path.
`Menu::show` sets `setKeyList(m_singleMap.list())` for type-ahead (menu.cpp:44): the Load page needs the same case.
`SinglePlayerAction { None, PlaySingleMap, Back }` (single_player_page.hpp:10): add `LoadSave`; the button exists disabled.

Column list (minimum to copy; `single_map_page.cpp`):

```
:101  m_list = tree.addColumnList({kListX, kListTop, kListWidth, kPageHeight - 88 - kRadioHeight - 15}, page);
:140  ui::ColumnListState& list = tree.columnList(m_list);
:143  list.columns = {{0, "", tree.gui(kBuildIcon), ui::TextAlign::Left}, {50, ...}, {100, texts.text(kTitleText), render::kNoUiSprite, ui::TextAlign::Left}, ...};
:148  list.subTextColumn = 2;
:151  m_back  = tree.addMenuButton({kPadSide, kButtonY, kButtonWidth, kButtonHeight}, texts.text(232), page);
:152  m_start = tree.addMenuButton({...}, texts.text(231), page);
:170  list.setSelectedKey(m_selected);  list.topRow = 0;        // :363 list.scrollIntoView(...)
:367  void SingleMapPage::sortBy(ui::UiTree& tree, int column)   // :407-413 click.column sorts; activate (double click) starts
```

`ColumnListState` is declared in `kr/ui/widgets.hpp` (member functions used: `selectedRow`, `setSelectedKey`,
`scrollIntoView`; rows filled in `refill`, single_map_page.cpp:~350). Per-row colour (red) and the sprite column are not
confirmed to exist in `ColumnListState`: check `widgets.hpp` ColumnListState fields before promising red rows (unverified).

## 4. Open decisions (recommendation first)

| # | Question | Recommendation |
|---|---|---|
| D1 | Rules fingerprint: hash definition structs (visit per struct) or the source file bytes in `content` | File bytes plus `kWorldSaveVersion` and a hash of `SimData`-derived tables only if a data patch step is found; ~40 lines against ~250. State plainly that sim code constants rely on the world version bump |
| D2 | Command log layout | Per non-empty tick `(u64 tick, encodeCommands blob)`, tick from `tickCount()` before the tick, in insertion order; section length-prefixed; `World::pendingCommands()` span added |
| D3 | Where autosave runs | A per-tick hook in `GameSession` returning "tick reached" to `MatchScreen`, which calls a shell-provided save callback; the shell writes `autosave.krsave.tmp`, then rotates (delete NN, rename k-1 to k, tmp to 01). Synchronous first; measure, thread later only if a frame hitch shows |
| D4 | Settings for autosave (on, interval, count, at end) | Keep Remake defaults 600 / 5 / off; fields in `data::Settings` gameplay section now; no UI rows until the options page gets gameplay rows (main-menu.md:52) |
| D5 | Snapshot at tick 0 | Retained in memory by `MatchScreen` (one `saveWorld` call at start, ~save size of RAM); a load starting at tick N stores the snapshot it was itself loaded with (the container's snapshot section is copied forward) |
| D6 | What about `--scenario` or `--map` starts | No autosave and no log persisted, per ADR; the log may still be recorded in memory (cheap) |
| D7 | Red rows, Delete, minimap | Rows in red with the error text needs the header-only read (Slice 1) and per-row colour in the list widget (check); Delete and the minimap are outside the roadmap row, keep for a follow-up |
| D8 | Save name in the file | `Saves/<name>.krsave` per ADR; the Date column from header save time (UTC stored, local shown); sort: date newest first (main-menu.md:44) |

## 5. Proposed slices

| Slice | Goal | Files | Lines |
|---|---|---|---|
| S1 headless | `content/save_file` (header, session, snapshot, empty log, world blob; read header only), `rulesFingerprint`, `makeRulesWorld` extracted from `buildWorld`, writer/reader round trip; tests: header read without sections, mismatch of version/fingerprint rejected, save then load gives equal state hash | `content/save_file*`, `content/world_assembly*`, `tests/content/save_file_test.cpp` | ~120 |
| S2 visible | Autosave at tick 0 and every 600 with rotation to `Saves/autosave01..05.krsave`, retained look, colours, name, camera, mode; settings fields; the Saves dir created on first write; no write under `--frames`/`--scenario` | `game/shell*`, `game/match_screen*`, `game/game_session*`, `data/settings*` | ~100 |
| S3 visible | Load page (list by date, Load, Back, red rows for incompatible saves), `MenuRequest::LoadSave`, shell load path (`makeRulesWorld` + `loadWorld`, camera restore), last-save memory | `menu/load*`, `menu/menu*`, `menu/single_player_page*`, `game/shell*` | ~130 |
| S4 log | `World::pendingCommands()`, session records the log from tick 0, container writes it; test: snapshot + log replayed headless reaches the same hash (scenario-style) | `sim/world*`, `game/game_session*`, `content/save_file*`, tests | ~70 |

First visible in game: S2 (files appear in `Saves/` and the game keeps playing) then S3 (the list). If a single visible slice
is wanted first, merge S2 and S3 without the log (S4 follows), ~230 lines.
