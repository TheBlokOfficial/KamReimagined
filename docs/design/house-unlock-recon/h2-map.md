# House unlock, mapping slice H2

Pinned to commit d6a1547. For the implementers of H3 (scenario vocabulary) and H4 (`sim` rules). Excerpts are
verbatim or trimmed with `...`; line numbers are at d6a1547.

## 1. Lock fields in `sim` and the build menu

`src/sim/include/kr/sim/house.hpp:25-44`
```cpp
// House type ids a hand's lock state covers (economy-g2-construction.md K1): World keeps the unlocked
// flags as a u32 per hand. A type at or past it is never buildable.
inline constexpr std::size_t kMaxLockableHouseTypes = 32;
...
enum class HouseLock : std::uint8_t { Default, Blocked, Granted };
```

`src/sim/include/kr/sim/world.hpp:141-152` (public API) and `:772` (private), `:1324-1325` (state)
```cpp
void setHouseLock(std::uint8_t hand, std::uint8_t type, HouseLock mode) noexcept;
void releaseAllHouses(std::uint8_t hand) noexcept;
[[nodiscard]] bool houseUnlocked(std::uint8_t hand, std::uint8_t type) const noexcept;
...
void unlockReleasedHouses(std::uint8_t owner, std::uint8_t type) noexcept;
...
std::array<std::uint32_t, kMaxPlayers> m_houseUnlocked{};
std::array<std::array<HouseLock, kMaxLockableHouseTypes>, kMaxPlayers> m_houseLocks{};
```

`src/sim/src/world.cpp:837-864`
```cpp
void World::setHouseLock(std::uint8_t hand, std::uint8_t type, HouseLock mode) noexcept {
    if (hand < kMaxPlayers && type < m_houseTypes.types.size() && type < kMaxLockableHouseTypes &&
        mode <= HouseLock::Granted) {
        m_houseLocks[hand][type] = mode;
    }
}
void World::releaseAllHouses(std::uint8_t hand) noexcept {
    for (std::size_t type = 0; type < m_houseTypes.types.size() && type < kMaxLockableHouseTypes; ++type) {
        setHouseLock(hand, static_cast<std::uint8_t>(type), HouseLock::Granted);
    }
}
bool World::houseUnlocked(std::uint8_t hand, std::uint8_t type) const noexcept {
    if (hand >= kMaxPlayers || type >= m_houseTypes.types.size() || type >= kMaxLockableHouseTypes) {
        return false;
    }
    switch (m_houseLocks[hand][type]) {
    case HouseLock::Blocked: return false;
    case HouseLock::Granted: return true;
    case HouseLock::Default: break;
    }
    return ((m_houseUnlocked[hand] >> type) & 1U) != 0;
}
```

Store-type start bits: `world.cpp:59-97` (`startUnlocked`: every type without `releasedBy` gets its bit for every
hand; passed to the constructor at `:97`).

Build menu: `src/game/src/game_input.cpp:608` `.available = world.houseUnlocked(m_options.localHand, house.type),`.
Command gate: `src/sim/src/build_query.cpp:209` `check.valid = valid && world.houseUnlocked(hand, type);` (the UI
preview and the command share it). No `World::houseLock` getter exists yet (needed by H6, in H4's list).

## 2. Unlock file loader (H1)

`src/data/include/kr/data/mission_unlocks.hpp:24-63`: `kMissionUnlocksVersion = 1`; `enum class UnlockMode : uint8_t
{ Default, Blocked, Granted }`; `struct UnlockRule { uint8_t when; uint8_t type; UnlockMode mode; }` (ids are KaM
script ids, 0..kHouseScriptIdCount-1); `struct HandUnlocks { uint8_t hand; std::array<UnlockMode,
kHouseScriptIdCount> start; std::vector<UnlockRule> rules; }`; `struct MissionUnlocks { std::vector<HandUnlocks>
hands; }`; `parseMissionUnlocks`, `readMissionUnlocks`, `writeMissionUnlocks`. File:
`{"version":1,"hands":[{"hand":0,"blocked":[..],"default":[..],"granted":[..],"rules":[{"when":id,"type":id,"mode":"granted"|"default"}]}]}`.

`src/content/include/kr/content/original_map.hpp:124-129`
```cpp
std::vector<MissionHouseLock> houseLocks;         // in mission order; a later one wins
std::vector<MissionField> fields;                 // row-major by tile, one per tile
// The campaign missions' unlock file (loadMapFile): per hand the start locks and the rules
// "completing house `when` sets the lock of `type`" (ADR-0026). Its hands' houseLocks are replaced
// by the file's start state.
std::optional<data::MissionUnlocks> unlockRules = std::nullopt;
```
`MissionHouseLock` (`original_map.hpp:92-99`): `{uint8_t hand; uint8_t type; sim::HouseLock mode; bool all;}`.

`src/content/src/original_map.cpp:41-74` (`applyUnlockFile`; file path is
`rules.unlocksDir / <map folder's parent name> / <stem>.unlock.json`; a missing file is fine)
```cpp
for (const data::HandUnlocks& hand : unlocks.unlocks->hands) {
    std::erase_if(map.houseLocks, [&](const MissionHouseLock& lock) { return lock.hand == hand.hand; });
    for (std::uint8_t id = 0; id < hand.start.size(); ++id) {
        if (id == data::kHouseScriptIdUnused) { continue; }
        if (const auto type = rules.houses.typeOfScriptId(id)) {
            map.houseLocks.push_back({.hand = hand.hand, .type = static_cast<std::uint8_t>(*type),
                                      .mode = toHouseLock(hand.start[id])});
        }
    }
}
map.unlockRules = std::move(unlocks.unlocks);
```
Called only from `loadMapFile` (`original_map.cpp:279-285`), not from `loadOriginalMap(map, transitions, script,
rules)` (`:209`), which scenarios use. Nothing reads `OriginalMap::unlockRules` yet (grep: only these two lines).

`populateWorld` (`original_map.cpp:288-302`): alliances, then locks, then houses
```cpp
for (const MissionHouseLock& lock : map.houseLocks) {
    if (lock.all) { world.releaseAllHouses(lock.hand); } else { world.setHouseLock(lock.hand, lock.type, lock.mode); }
}
for (const MissionHouse& house : map.houses) {
    placed.houses.push_back(world.insertBuiltHouse(house.type, house.owner, house.x, house.y));
```
H4 inserts the rule loop (`world.setUnlockRule(...)` per `unlockRules` entry, script id to type via the house table)
between the locks loop and the houses loop. The `.dat` side that makes locks: `mission_terrain.cpp:493-512`
(`addHouseLock`: `BLOCK_HOUSE` gives Blocked, `RELEASE_HOUSE` Granted, `RELEASE_ALL_HOUSES` all, params are house script ids).

## 3. Save, hash, version

`src/sim/include/kr/sim/world_save.hpp:20` `inline constexpr std::uint32_t kWorldSaveVersion = 76;` (a version other
than this is `UnsupportedVersion`, `world_save.cpp:24,33`).

`src/sim/src/world_save.cpp:86-90` and `:133-142` (one visitor serves save, load, hash and the schema fingerprint)
```cpp
std::uint32_t houseTypeBits(const data::HouseTypeTable& types) noexcept {
    const std::size_t count = std::min(types.types.size(), kMaxLockableHouseTypes);
    return count == kMaxLockableHouseTypes ? ~0U : (1U << count) - 1U;
}
...
const std::uint32_t houseTypeMask = houseTypeBits(self.m_houseTypes);
for (std::uint32_t hand = 0; hand < kMaxPlayers; ++hand) {
    auto& unlocked = self.m_houseUnlocked[hand];
    ar.value(unlocked);
    ar.check((unlocked & ~houseTypeMask) == 0);
    for (auto& mode : self.m_houseLocks[hand]) {
        ar.value(mode);
        ar.check(mode <= HouseLock::Granted);
    }
}
```
Existing test pattern: `tests/sim/world_save_test.cpp:542-547` (blocks a type, saves, loads, checks `houseUnlocked`).

## 4. Completion hook

`src/sim/src/world_houses.cpp:48-70` (`insertBuiltHouse`, mission placement) calls `unlockReleasedHouses(owner, type);`
at `:64`, before `++stats.quantity`. `completeSite` (`:72-133`) calls `unlockReleasedHouses(site.owner, site.type);` at
`:96`, after the store/barracks flag inheritance, before the stats update. `:135-142`
```cpp
void World::unlockReleasedHouses(std::uint8_t owner, std::uint8_t type) noexcept {
    for (std::size_t other = 0; other < m_houseTypes.types.size() && other < kMaxLockableHouseTypes; ++other) {
        if (m_houseTypes.types[other].releasedBy == type) {
            m_houseUnlocked[owner] |= 1U << other;
        }
    }
}
```
These are the only two callers. H4 adds the rule application at the end of this function.

## 5. Scenario format and parser (ADR-0017)

Format: JSON, `kScenarioFormat = 1` (`scenario_file.hpp:26`), parsed in `src/content/src/scenario_parse*.cpp`, built in
`scenario_build.cpp`, documented in `tests/data/scenarios/README.md`. Top-level keys, `scenario_parse.cpp:149-151`:
```cpp
{"format", "description", "seed", "localHand", "terrain", "roads", "fields", "players",
 "houses", "units", "groups", "orders", "expect", "checks", "slow", "knownBug"}
```
`each(root, "players", readPlayer)` runs before houses (`scenario_parse.cpp:198`). `ScenarioPlayer`
(`scenario_file.hpp:57-60`): `{uint8_t hand; std::vector<uint8_t> allyOf;}`. Player parser
`scenario_parse_world.cpp:87-114` (pattern for a per-hand entry):
```cpp
bool Parser::readPlayer(const JsonValue& value, const std::string& path) {
    ScenarioPlayer player;
    if (!isObject(value, path) || !unsupported(value, path, {"controller"}) ||
        !keys(value, path, {"hand", "allyOf"}) || !integerMember(value, "hand", path, player.hand)) {
        return false;
    }
    ...duplicate-hand check, then each allyOf item through integer(...)...
    m_file.players.push_back(std::move(player));
```
Script synthesis, `scenario_build.cpp:159-170` (alliances become `SET_CURR_PLAYER` + `SET_ALLIANCE`), the model for a
lock line (`command(name, {params})`, house script id from `findHouse(sim, key)->scriptId` as at `:173-181`):
```cpp
script.commands.push_back(command("SET_CURR_PLAYER", {player.hand}));
script.commands.push_back(command("SET_ALLIANCE", {player.allyOf[j], 1}));
```
Build order, `scenario_build.cpp:307-342`: `buildMapFile`, `buildScript`, `resolveExpect`, `resolveOrders`, then
```cpp
content::OriginalMapResult imported = loadOriginalMap(mapFile, importData.transitions, script, rules);
... checkImport ... applyConditions(file, source, sim, *imported.map) ...
sim::World world = buildWorld(*imported.map, sim, file.seed, &placed);
```
A scenario therefore never goes through `loadMapFile` or `unlocksDir`; `unlockRule` must be written into
`imported.map->unlockRules` (a `data::MissionUnlocks` with script ids) before `buildWorld`, e.g. in
`applyConditions`' neighbourhood, because no `.dat` command can carry a rule.

Expect table pattern, `scenario_expect_table.cpp:34, 702-709, 971-972` (subject `hand`, one condition `statsHouses`):
```cpp
constexpr unsigned kHand = bit(ScenarioSubjectKind::Hand);
void handHouses(C& c) {
    for (const ScenarioStatCount& stat : c.entry.hand.houses) {
        const sim::HouseStats& held = c.world.handStats(c.entry.hand.hand).houses[stat.typeId];
        number(c, "house " + stat.type + " quantity", held.quantity, stat.quantity);
        ...
{"statsHouses", kHand, parseStats<true>, handHouses},
```
Row = `{key, subject-mask, parseFn(Parser&, object, row, path, entry), checkFn(C&), optionalPairedKey}`. Parse helper
`scenario_expect_table.cpp:165-170` (`parseStats` calls `p.statCounts`). Type keys are resolved in
`scenario_resolve.cpp:49-65` (loop over `entry.hand.houses`, `findHouse(sim, stat.type)`, `stat.typeId =
house - sim.houseTypes.types.data()`, error `indexed("expect", i, key) + "." + stat.type`). Hand subject is parsed at
`scenario_parse_expect.cpp:228-232`. Data holder: `ScenarioHandExpect` (`scenario_file.hpp:421-425`), `ScenarioExpect`
(`:430-443`, field `hand`).

## 6. Spec rows H3 and H4 implement (verbatim)

ADR-0026 slice rows (`docs/decisions/0026-house-unlock.md:43-44`):
```
| H3 | Scenario vocabulary `houseLock`, `unlockRule`, expect `houseUnlocked` | `content` scenario | ~130 | no |
| H4 | Rule masks, `setUnlockRule`, `houseLock`, application, `ar.check`, save bump, scenarios | `sim`, `content` | ~140 | yes |
```
Design note rows (`docs/design/house-unlock.md:200-201`):
```
| 3 | Scenario vocabulary: setup `houseLock` (to `BLOCK_HOUSE` and `RELEASE_HOUSE` lines) and `unlockRule` (to the `OriginalMap` rule field); expect `houseUnlocked` per hand and type at a tick | `content` scenario loader and runner | ~130 | no |
| 4 | Rule table: per-hand masks, `World::setUnlockRule`, `World::houseLock`, rules applied in `unlockReleasedHouses`, state archive with `ar.check`, version bump; `populateWorld` passes the rules before placing houses; scenarios | `sim`: `world.hpp`, `world.cpp`, `world_houses.cpp`, `world_save.cpp`; `content` | ~140 | yes |
```
ADR-0026 decision text for H4 (`:11`, `:19`, `:21`): rule model "per hand, a lock mode per type ... a rule table
'completing a house of type X sets the lock of type Y to Granted or Default', stored as a Granted and a Default mask per
X. `unlockReleasedHouses` applies the rules of the completed type after the `releasedBy` chain ... Nothing re-locks";
save "The masks are saved and hashed with the lock modes. Load checks `(granted | default) & ~houseTypeMask == 0` per
entry with `ar.check` and indexes only types below `kMaxLockableHouseTypes`. The world save version is bumped";
scenarios "Setup `houseLock` and `unlockRule` go through the in-memory `.dat` and `OriginalMap`
([scenario.hpp:20-22]), so `populateWorld` keeps its order: locks and rules, then houses."

Rule semantics (`docs/design/house-unlock.md:61-63`): "Granted sets Granted; Default turns a Blocked type into Default
and leaves Granted and Default alone (R §2, `HouseAllow(true)`). Several rows may name the same Y, so an OR needs no
extra mechanism." Scenario ideas, `house-unlock.md:206-213`:
- Slice 3: Store built at tick N, School placeable from N and not before; destroy the Store and School stays placeable;
  `BLOCK_HOUSE` for a type whose parent is built stays refused; `RELEASE_HOUSE` allows a Sawmill without a Woodcutters; a
  plan alone unlocks nothing.
- Slice 4: rule Inn to Woodcutters Granted and Quarry to Woodcutters Granted, either house unlocks it; a Default rule
  does not open a type whose default parent is missing; a rule fires for a house placed complete at setup, in either
  placement order; save mid-run and load give the same hash.
- Slice 4, TSK20 hand 0: Barracks, Watch tower and Woodcutters refused at tick 0; Inn allowed in the tick the School
  completes; Quarry never allowed; Sawmill only after Woodcutters.

## 7. Design findings

**Condition language (ADR-0025).** It does not exist in code (grep for goals/conditions: only pathfinder goals and
`sim` unrelated hits; ADR-0025 G1 is unbuilt). ADR-0026 already rejects it for rules (`0026:27`: goals tick every
27 ticks, an unlock fires in the completion call; and "ever built" counter arrives in G5/G4). The unlock file's `when`
is a single house type, not a condition. H4 must wait for nothing from G1. Only a later phase-5 event layer would
unify them.

**Decisions the implementers face.**
- H3: how a scenario names a rule and a lock. Suggested (not binding): `players[].houseLock` as a map of house key to
  `blocked|granted|releaseAll`, and `players[].unlockRule` as `[{when, type, mode}]` with house keys; this reuses
  `readPlayer`, whose `keys(...)` list must grow. H3 must translate keys to script ids (`scenarioId` of the house
  type, `findHouse(sim, key)->scriptId`) because `data::UnlockRule` holds script ids. Only hands in `players` get
  locks (the `hands` set in `buildScript`).
- H3 is independent of `sim` rules: `houseUnlocked` expect works today; `unlockRule` setup only fills
  `OriginalMap::unlockRules` and is inert until H4, so its scenarios must wait for H4 (or be tagged `knownBug`).
- H3: `houseUnlocked` expect: add subject `hand` condition (e.g. `"houseUnlocked": {"inn": true, "quarry": false}`)
  next to `statsHouses`, with a resolve step like `scenario_resolve.cpp:49-65`; a new `ScenarioHandExpect` member.
  Key list is the table, so `kKeys` in `readExpect` adapts automatically.
- H4: representation. Granted and Default masks per hand per X: `std::array<std::array<std::array<uint32_t,2>,
  kMaxLockableHouseTypes>, kMaxPlayers>` (~2 KB x 8 hands); needs `ar.value` per element with the `ar.check` above.
  Default rule: "turn Blocked into Default, leave Granted"; confirm in `world_houses.cpp` that it reads the stored
  mode, so `setHouseLock` is reused.
- H4: `World::houseLock(hand, type)` getter is H6's need; adding it in H4 is cheap (3 lines).
- H4: `populateWorld` must map script ids to `sim` type ids via `rules.houses.typeOfScriptId` as `applyUnlockFile`
  does, but `populateWorld` has no `rules` argument; resolve the ids in `content` before `OriginalMap`
  (convert `unlockRules` into type-id rules at load) or pass a resolver. Decide one; the first keeps `populateWorld`
  signature.
- H4: the design note and ADR cite stale lines (`original_map.cpp:237-245`, `:210-221`); real ones are `:294-301` and
  `:253-286`.

**Risks.**
- Rules are applied at `insertBuiltHouse` too, so the order in `populateWorld` (locks, rules, houses) is load-bearing; a
  test with houses before rules would pass today and fail later.
- Version bump 76 to 77 invalidates saves; `tests/sim/world_save_test.cpp` may pin the version. Any other open slice
  bumping it concurrently conflicts (G1 plans a bump).
- `m_houseUnlocked` is also set only by the `releasedBy` chain; rules never set it, so effective `Default` +
  missing parent stays closed by design (matches the note).
- Scenario import `checkImport` fails on any importer warning; a lock for a house key that has no script id must fail
  the load with the JSON path, not silently (the `.dat` path ignores it, `mission_terrain.cpp:491-492`).

**Shared files with G1** (ADR-0025 G1 touches `data`, `content`, `sim`, `game`; ADR-0025 G1t the scenario vocabulary):
- `src/sim/include/kr/sim/world.hpp`, `src/sim/src/world.cpp` (setup calls, state members)
- `src/sim/src/world_save.cpp`, `src/sim/include/kr/sim/world_save.hpp` (state archive, `kWorldSaveVersion`)
- `src/content/src/original_map.cpp`, `original_map.hpp` (`populateWorld` setup, `OriginalMap` fields) and
  `world_assembly.cpp` (G1 passes goals "through a setup call in `assembleMatch`")
- `src/content/include/kr/content/scenario_file.hpp`, `scenario_parse*.cpp`, `scenario_resolve.cpp`,
  `scenario_expect_table.cpp`, `scenario_build.cpp` (only G1t, not G1, but G1t follows G1)
- `tests/CMakeLists.txt`, `tests/sim/world_save_test.cpp`
- Not shared: `world_houses.cpp` (H4 only), `build_query.cpp`, `game_input.cpp`. G1 adds a per-tick evaluation in
  the `sim` tick (`world.cpp`), which H4 does not touch.
Sequencing suggestion: H3 (content scenario files only) can run any time; H4 and G1 both bump the save version and edit
`world.hpp`, `world_save.cpp`, so run them one after the other (H4 first is smaller), never in parallel.
