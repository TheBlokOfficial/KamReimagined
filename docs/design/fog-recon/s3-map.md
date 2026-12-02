# Fog of war S3: mapping slice

Pinned to `main` HEAD `b633907` (taken from the session's git status; git was not runnable from the mapping agent).
Our code only; Remake not read. Facts carry `path:line`. Excerpts are condensed to the lines that matter.

## 1. Spec rows S3 must satisfy

- ADR-0029 slice table: "S3 | Data and scenario vocabulary: house sight import, `market.json`, `fog` header, `expect explored/visible`, `houses.dat` dump, mission alliance test | `content`, `data`, tests | ~200".
- ADR modes: "a scenario file without a `fog` header is `classic`."
- Note, Sources (`fog-of-war.md:34`): "Market sight is 10 as Remake's override, kept in `assets_src/houses/market.json`, not in code."
- Note, Tests (`fog-of-war.md:174-180`): "Scenario files (`expect explored/visible`, header `fog classic|dynamic`): a tile visible while a unit stands and explored-not-visible after it leaves ... Unit tests: ... a `[kam-remake]` dump of the 28 `houses.dat` sight values; save round-trip keeps the mode; a `[kam-remake]` test that our missions have no asymmetric or non-transitive alliance, after the mission's `fogShare` pairs are applied."
- ADR amendment (fog-share input): "Fog groups are formed from the relation 'mutual `Ally` and the pair not in the mission's `fogShare` list'; the `[kam-remake]` alliance test runs over that relation."
- Session note S1-S2: "S3 adds the `fog` scenario header, `expect explored/visible` and the market sight override; `houseSight` already exists. `FogState::start` takes `fogShare` but nothing fills it yet (ADR-0031)."

## 2. Excerpts

### 2.1 House sight today (`houseSight` exists; market gets 0)

`src/content/src/world_assembly.cpp:213-225` (inside the function that fills `UnitDefinitions units`):
```cpp
auto health = data::houseMaxHealthTable(data.houseTypes, data.houseDat, combat.rules.houseAttack.healthPerResource);
...
units.houseMaxHealth = std::move(health.maxHealth);
units.houseSight.reserve(data.houseTypes.types.size());
for (const data::HouseTypeDefinition& type : data.houseTypes.types) {
    const bool known =
        type.scriptId < data.houseDat.records.size() && data.houseDat.records[type.scriptId];
    units.houseSight.push_back(known ? data.houseDat.records[type.scriptId]->sight : std::int16_t{0});
}
```
The marketplace has no houses.dat record (`tests/data/houses_kam_remake_test.cpp:42-43`: `if (type.scriptId >= kr::data::kHouseDatRecordCount) { continue; // the marketplace has no record }`), so `known` is false and its sight is 0 today. `HouseTypeDefinition::market` (bool) is read at `src/data/src/house_types.cpp:190,408`. `UnitDefinitions::houseSight` is `std::vector<std::int16_t>` indexed by house type (`src/sim/include/kr/sim/unit.hpp:71`; default `{}` `unit.cpp:22`); consumed by `FogState::update` `src/sim/src/fog.cpp:238-241` (`radiusOf(houseSight[house.type])`, 0 when out of range).

`market.json` is already read (look only), at `src/content/src/world_assembly.cpp:279-280`, AFTER the sight loop (:220):
```cpp
const auto lookPath = dataDir / "houses" / "market.json";
auto look = data::readMarketLook(lookPath);
```
Parser: `src/data/src/market_look.cpp:100-116` rejects unknown keys through `checkKeys(root, {"comment","stonePic","woodPic","buildSupply","wareBase","wareOffsetX","wareOffsetY","wares"}, error)` and reads ints with `readIntegerMember(root, "stonePic", look.stonePic, error, std::int16_t{0})`. Struct `data::MarketLook` `src/data/include/kr/data/market_look.hpp:33-41` (`stonePic`, `woodPic`, `buildSupply`, `wareBase`, `wareOffsetX/Y`, `wares`); format comment `:18-25`. File `assets_src/houses/market.json:1-11` (`"comment"`, `"stonePic": 150`, ... no sight). It is copied to the build by `src/app/CMakeLists.txt:9` (already listed).

No `houses.dat` dump tool exists (no tools/*dump*). The nearest pattern is the opt-in test `tests/data/houses_kam_remake_test.cpp:19-64`:
```cpp
TEST_CASE("KaM Remake houses.dat parses and agrees with houses.json", "[data][houses][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) { SKIP("KR_KAM_REMAKE_DIR not set"); }
    const auto dat = kr::data::readHouseDat(fs::path(dir) / "data" / "defines" / "houses.dat");
    REQUIRE(dat.ok());
    const auto types = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    ...
    for (const auto& type : types.table.types) {
        if (type.scriptId >= kr::data::kHouseDatRecordCount) { continue; }
        const auto& record = dat.file.records[type.scriptId];   // record->sight is int16, house_dat.hpp:101
```
Fits "a `[kam-remake]` dump of the 28 `houses.dat` sight values" as a new TEST_CASE in this file (`compared == 28` precedent at :53).

### 2.2 Scenario header parse and world setup

`src/content/src/scenario_parse.cpp:145-198` (`Parser::run`): the root key whitelist is
```cpp
!keys(root, "", {"format","description","seed","localHand","defaultGoals","terrain","roads","fields",
                 "players","houses","units","groups","orders","expect","checks","slow","knownBug"}) ||
```
and an enum-valued string header (the model for `fog`), `:172-184`:
```cpp
if (const JsonValue goals = root.find("defaultGoals"); goals.valid()) {
    std::string_view text;
    if (!readString(goals, "defaultGoals", text, m_error)) { return false; }
    if (text == "build") { m_file.defaultGoals = DefaultGoals::Build; }
    else if (text == "fight") { m_file.defaultGoals = DefaultGoals::Fight; }
    else if (text != "none") { return fail(goals, "defaultGoals", "must be \"none\", \"build\" or \"fight\""); }
}
```
Header fields live in `struct ScenarioFile` `src/content/include/kr/content/scenario_file.hpp:519-536` (`description, seed, localHand, defaultGoals, terrain, ...`). `content` cannot see `game`; `scenario_file.hpp` already includes `original_map.hpp` (which includes sim types, e.g. `sim::Alliance` at `original_map.hpp:85`), so a `sim::FogMode fog = sim::FogMode::Classic;` member is possible without a new dependency.

World setup from the file, `src/content/src/scenario_build.cpp:391-394`:
```cpp
imported.map->defaultGoals = file.defaultGoals;
imported.map->fightMode = file.defaultGoals == DefaultGoals::Fight;
content::PopulatedIds placed;
sim::World world = buildWorld(*imported.map, sim, file.seed, &placed);   // fog defaults to Classic
```
`buildWorld` `src/content/src/world_assembly.cpp:456-465`: `sim::World buildWorld(OriginalMap& map, const SimData& data, std::uint64_t matchSeed, PopulatedIds* ids, sim::FogMode fog)` ... `world.startFog(fog);` (declared with default `= sim::FogMode::Classic`, `world_assembly.hpp:107-110`; skirmish passes `request.dynamicFog ? Dynamic : Classic`, `match_assembly.cpp:101`). So the header only needs `buildWorld(..., &placed, file.fog)` at scenario_build.cpp:394. Scenario fields placed after `buildWorld` (houses wares, fields, :402-409) happen after `startFog`; a field/ware does not move a source, and the first `tick()` runs slot 10a anyway.

Alliances reach the fog before `startFog`: scenario `players[].allyOf` becomes `SET_ALLIANCE` commands (`scenario_build.cpp:161-168`), applied by `world.setAlliance` in `original_map.cpp:301-302` during populate, so groups see them. Note `allyOf` is one-sided (`scenario_file.hpp:89`); a dynamic-fog scenario that wants a shared fog lists both directions.

### 2.3 One expectation end to end: tile `overlay`

Declaration, the table row, `src/content/src/scenario_expect_table.cpp:958-962`:
```cpp
{"overlay", kTile, parseName<t, &TE::overlay, kOverlayNames>,
 [](C& c) {
     tileName<&TE::overlay, kOverlayNames>(
         c, "overlay", static_cast<std::size_t>(c.world.terrain().overlayAt(c.tile.x, c.tile.y)));
 }},
```
Row struct: `{key, subjectMask, parse, evaluate, partner}`; table `kTable[]` starts `:775`, tile rows `:949-999`; `kTile = bit(ScenarioSubjectKind::Tile)` `:32`. Parse helpers `parseInt/parseBool/parseName` `:92-124` (`parseBool<t,&TE::x>` calls `p.optionalBool(object, row.key, path, slot<Sub,Field>(entry))`, so a `std::optional<bool>` member in `ScenarioTileExpect` is all a boolean row needs). Value struct: `ScenarioTileExpect` `scenario_file.hpp:401-418` (`tile`, `deposit`, `kind`, `overlay`, `lock`, `field`, ..., `plan`; `std::optional<...>` members, set only when given). Evaluation context for a tile entry, `src/content/src/scenario_expect.cpp:142-151`:
```cpp
case ScenarioSubjectKind::Tile: { // named by its position, not an id
    c.tile = {entry.tile.tile.x, entry.tile.tile.y};
    c.subject = "tile " + tileText(c.tile) + " ";
    if (!world.terrain().containsTile(c.tile.x, c.tile.y)) { return c.subject + "is not on the map"; }
    c.field = world.fieldAt(c.tile); c.houseId = world.houseAt(c.tile); c.house = world.houses().get(c.houseId);
    break; }
```
Row failures are appended with `c.add(c.subject + "...")`; helpers `flag(c, "name", optional<bool> want, bool held)` (used for `orderDone`, `:784`) and `flag(c, "house X unlocked", expected, held)` (`:736`). Timing (`at`/`by`/`during`) is generic over every row. Entry shape in a file: `{"at": 20, "tile": [x,y], "overlay": "road"}`-style (`tile` subject, ADR-0017); look at an existing file under `tests/data/scenarios/` for the exact keys before writing a new one.

`ExpectContext` has no hand and `World` has no fog accessor named in the table yet: `world.fog()` exists (`tests/sim/fog_test.cpp:146`: `loaded.fog().mode()`). The fog queries need a hand, which a tile entry lacks.

### 2.4 FogState query API

`src/sim/include/kr/sim/fog.hpp:49-55`:
```cpp
[[nodiscard]] FogMode mode() const noexcept { return m_mode; }
// The group of `hand`; groupCount() for a hand >= kMaxPlayers.
[[nodiscard]] std::uint8_t groupOf(std::uint8_t hand) const noexcept;
// Both true for a hand >= kMaxPlayers; false off the map. Classic: visible means explored.
[[nodiscard]] bool isExplored(std::uint8_t hand, TilePos tile) const noexcept;
[[nodiscard]] bool isVisible(std::uint8_t hand, TilePos tile) const noexcept;
```
`src/sim/src/fog.cpp:109-118`: `isVisible` returns `isExplored` in Classic or for hand >= kMaxPlayers, else `m_viewers[m_handGroup[hand]][tile] > 0`. Kept `m_unitSources/m_houseSources` in both modes (decision, session note).

### 2.5 Mission alliances and `fogShare`

Loaded as `MissionAlliance{hand, other, Alliance}` in command order, later wins (`original_map.hpp:81-88`, field `alliances` `:153`; filled `mission_terrain.cpp:511-520`, `SET_ALLIANCE` = Ally only for param 1; self and out-of-range skipped, per `tests/content/original_map_test.cpp:463-475`), applied with `world.setAlliance` at `original_map.cpp:301-302`. `World::startFog` already forms the relation and applies `fogShare` (`src/sim/src/world.cpp:849-867`):
```cpp
void World::startFog(FogMode mode, std::span<const std::pair<std::uint8_t, std::uint8_t>> fogShare) {
    std::array<std::uint32_t, kMaxPlayers> shares{};
    for hand, other: if (other != hand && alliance(hand, other) == Ally && alliance(other, hand) == Ally) shares[hand] |= 1U << other;
    for (const auto& [a, b] : fogShare) { shares[a] &= ~(1U << b); shares[b] &= ~(1U << a); }
    m_fog.start(mode, shares);
    updateFog();
}
```
Only `buildWorld` calls it, with no `fogShare`. **Nothing in our missions defines `fogShare`** (mission events, ADR-0031, are not implemented; `grep fogShare src` finds only the sim parameter and doc comments). So S3 cannot fill it from alliances: `fogShare` is the exclusion list from a script action and stays empty until the events slice; the alliance test therefore runs over the plain mutual-Ally relation now and gains the `fogShare` subtraction later.

Model for iterating every campaign mission in a test, `tests/content/mission_houses_test.cpp:440-461`:
```cpp
for (const auto& entry : fs::recursive_directory_iterator(fs::path(kamDir) / "Campaigns")) {
    if (!entry.is_regular_file() || entry.path().extension() != ".dat") { continue; }
    const auto mission = kr::data::readMission(entry.path());
    fs::path mapPath = entry.path();
    const auto map = kr::data::readMap(mapPath.replace_extension(".map"));
    if (map.file.vertexKinds.empty()) { continue; }
    const auto result = loadOriginalMap(map.file, transitions(), mission.script, rules);
```
(`result.map->alliances` is then the input; `rules` built `:429-438`.) That test is `[game][mission][house][kam][slow]` and uses `SKIP` when `KR_KAM_REMAKE_DIR` is unset. There is no `[kam-remake]`-tagged test in `tests/content`; the tag exists in `tests/data`. Use the tag the ADR names (`[kam-remake]`) plus `[slow]` if over 1 s.

Existing fog tests: `tests/sim/fog_test.cpp` (`:80,103,114` start dynamic/with `share`), `tests/game/fog_texture_test.cpp`. Scenario infrastructure: every `tests/data/scenarios/*.json` becomes a case (`tests/CMakeLists.txt:238-241`, `tests/content/scenario_files_test.cpp`), already doing replay hash, save/load and mid-tick save/load (hash covers the fog mode and planes), so a new scenario with `"fog": "dynamic"` brings the mode save round-trip.

## 3. Design findings

**Missing.**
1. Market sight: `houseSight[market]` is 0 (no houses.dat record). Needs `"sight": 10` in `assets_src/houses/market.json`, a `sight` member in `MarketLook` plus parse and range check (`market_look.cpp:100-116` whitelist), and `world_assembly.cpp` applying it for `type.market` (move the `readMarketLook` call at :279 before the sight loop at :220, or patch `units.houseSight` after reading it; the look is read inside the same function). `app/CMakeLists.txt:9` already ships the file. The file is not a houses.dat copy, so no licence issue; the value comes from the research.
2. `fog` header: whitelist entry (`scenario_parse.cpp:150`), `ScenarioFile::fog`, 10-line parse after `defaultGoals`, one argument in `scenario_build.cpp:394`. Default Classic matches the ADR.
3. `expect explored/visible`: two `std::optional<bool>` in `ScenarioTileExpect`, two rows in `expectTable()` calling `c.world.fog().isExplored/isVisible(hand, tile)`. Open choice for the implementer: the hand. Recommend an optional `"hand"` key in the tile entry (default: the scenario's `localHand`, which `ExpectContext` does not carry today; simplest is a `std::optional<std::uint8_t> hand` in `ScenarioTileExpect` that defaults to 0, documented in the file header comment). Group-of-hand resolution is already inside the query.
4. `houses.dat` dump: no tool; a `[kam-remake]` TEST_CASE in `tests/data/houses_kam_remake_test.cpp` listing the 28 `(key, sight)` pairs and also checking `UnitDefinitions::houseSight` is not needed (that is the content side).
5. Alliance test: new `[kam-remake]` case iterating all campaign missions over `result.map->alliances` (no `fogShare` yet); also build the effective matrix with later-wins semantics, assert every mutual-Ally component is a clique and report one-sided `Ally` entries.
6. `fogShare`: stays unfilled; nothing in the shipped data defines it (events slice).
7. Documents to touch: the scenario format description (`docs/design/scenario-tests.md` or ADR-0017 vocabulary table, whichever lists headers and `expect` keys: grep before editing), `fog-of-war.md` tests list unaffected.

**Files the implementer touches.** Data part: `assets_src/houses/market.json`, `src/data/include/kr/data/market_look.hpp`, `src/data/src/market_look.cpp`, `src/content/src/world_assembly.cpp`, `tests/data/houses_kam_remake_test.cpp` (dump), `tests/data/market_look_test.cpp` or equivalent (parse), a new `tests/content/` alliance test file plus `tests/CMakeLists.txt`. Scenario part: `src/content/include/kr/content/scenario_file.hpp`, `src/content/src/scenario_parse.cpp`, `src/content/src/scenario_build.cpp`, `src/content/src/scenario_expect_table.cpp`, 2-3 files in `tests/data/scenarios/` (e.g. a unit walks away: tile visible then explored-not-visible; a classic scenario: explored implies visible), the format doc.

**Split.** Yes, two slices, both well under 300 lines:
- S3a (data, `data` + `content` + tests, ~100 lines, 6-7 files but mostly small): market sight override, `houses.dat` sight dump, mission alliance test.
- S3b (scenario vocabulary, `content` + scenarios, ~100 lines, 5 files): `fog` header, `expect explored/visible` with hand, scenarios, format doc. S3b is independent of S3a and can go first; the scenarios there use unit/house sight from `units.dat` (a unit walking away), not the market.
- One item for the owner-visible record: none (no player-visible change).
