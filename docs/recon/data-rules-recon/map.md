# Slice maps: B-052 (roles) and B-069 (rule constants)

Pinned to commit `d03b9000`. Nothing was built or run. Line numbers are of that commit. Paths without a
prefix are under `src/`.

## Ground facts

- Definitions are neither saved nor hashed in `stateHash` (`sim/include/kr/sim/world.hpp:98`), so moving a
  constant to data with the same value must leave every state hash equal.
- `content::rulesFingerprint` hashes the raw bytes of the data files, `terrain_kinds.json`, `houses.json`,
  `units.json` and `wares.json` among them (`content/src/save_file.cpp:39-65, 471-497`). Any edit of them
  makes existing saves unreadable (`save_file.cpp:426`) and refuses network peers with other data
  (`host/src/lobby_room.cpp:319`). Expected before 1.0; no format or `kWorldSaveVersion` change.
- Every new field goes into an existing file and an existing table the `World` already receives. So: no
  new `World` constructor parameter (about 90 test call sites), no new `rulesInputs` entry, no change to
  `src/app/CMakeLists.txt:15`.
- Precedent for a key role: `rules.fishType` in `units.json`, resolved to an id at parse, error on an
  unknown key (`data/src/unit_types.cpp:375-388`).

## Inventory: hard-coded keys

| Where | Literal | Meaning |
|---|---|---|
| `sim/src/world.cpp:100-105` | `serf`, `builder` | carrier and construction worker: `m_serfType`, `m_builderType` |
| `sim/src/world.cpp:136-142` | `timber`, `stone` | the two build wares: `m_buildWares.wood/stone` |
| `data/src/goal_sets.cpp:139` | `serf` | `any_serf` in goal sets (outside sim) |
| `game/src/game_input.cpp:730` | `serf`, `builder` | rows that show an idle count (outside sim) |
| `content/src/mission_terrain.cpp:399` | `recruit` | mission script rule (outside sim) |

No other string key is compared in `src/sim` (the other literals are archive markers and schema names).
`data/src/market_look.cpp:109-111` names `timber`/`stone` as keys of its own file schema: leave it.

## Inventory: rule constants named by B-069 (move to data)

| Where | Constant = value | Meaning | Target |
|---|---|---|---|
| `sim/src/build_query.cpp:12` | `kHouseSlope` 18 | house slope limit | `terrain_kinds.json` `slopeLimits.house` |
| `:13` | `kFieldSlope` 25 | roads and fields | `slopeLimits.field` |
| `:14` | `kMineSlope` 25 | iron and gold mines | `slopeLimits.mine` |
| `sim/src/passability.cpp:15` | `kWalkStep` 25 | walking | `slopeLimits.walk` |
| `sim/src/house_work.cpp:35` (used :99, :541, :749, :825) | `kMaxWareOut` 5 | output full | `houses.json` `production.maxWareOut` |
| `house_work.cpp:42` (:49) and `sim/src/world.cpp:351` (bare `3`) | `kBeastReleaseAge` 3 | older beast is released | `production.beastReleaseAge` (1..3) |
| `sim/include/kr/sim/unit.hpp:620` | `kDigTicks` 44 | work per dug tile; flattens at /2, /4 (`build_dig.cpp:38`) | `houses.json` `construction.digTicks` (4..255) |
| `unit.hpp:624` | `kHitsPerSpot` 5 | hits from one spot | `construction.hitsPerSpot` (1..255) |
| `sim/src/build_hit.cpp:22` | `kHitStageTicks` {5,6} | wind-up, swing | `construction.hitStageTicks` [2] |
| `build_hit.cpp:24` | `kTurnTicks` 1 | turn to the site | `construction.turnTicks` |
| `build_hit.cpp:26, :28` | `kProgressPerHit` 5, `kRepairPerHit` 5 | build and repair per hit | `construction.progressPerHit`, `.repairPerHit` |
| `sim/src/build_progress.hpp:9` | `kProgressPerWare` 50 | progress one ware allows | `construction.progressPerWare` (1..1000) |
| `sim/src/build_field.cpp:16-18` | road 11, wait 30, last 5 | road work ticks | `construction.road {phaseTicks, waitTicks, lastTicks}` |
| `build_field.cpp:21, :23` | corn hit 11, last 5 | corn work ticks | `construction.corn {hitTicks, lastTicks}` |
| `build_field.cpp:28` | `kWineTicks` {48,24,24,30,30,88,5} | wine phase ticks | `construction.wineTicks` (exactly 7) |
| `sim/src/build_assign.cpp:45` | `kCostPerSiteBuilder` 500 | crowding cost (distance x100) | `construction.crowdCost` |
| `sim/src/logistics_cost.hpp:33` | `kStoreExtra` 100000 | store at either end | `houses.json` `delivery.storeExtra` |
| `:34` | `kWareInExtra` 2000 | per piece already in target | `delivery.wareInExtra` |
| `:35` | `kNoiseRange` 10 (tiles) | bid noise | `delivery.noiseRange` (>= 1) |
| `:37, :38` | `kBarracksFullExtra` 1000000, `kBarracksFull` 50 | store into a full barracks | `delivery.barracksFullExtra`, `.barracksFullStock` |

## Stay in code (implementation limits or shape)

| Where | What | Reason |
|---|---|---|
| `unit.hpp:597-618` | work step counts, wait steps, locks | shape of the state machine; saved step bounds and `static_assert`s depend on them |
| `build_field.cpp:19, 22, 24, 29` | wait steps, `kCornHits`, plow step | same: the corn hit count defines `kCornWorkSteps` |
| `unit.hpp:621, 623` | `kMaxDigTiles`, `kMaxHitSpots` | the 4x4 plan format |
| `logistics_cost.hpp:31, 32, 36` | exact bids 5, below 4000, `kTile` 100 | search pruning and fixed-point unit; change only with the search |
| `build_assign.cpp:56`, `house_work.cpp:712` | 100 max + 41 min | integer distance metric |
| `sim/include/kr/sim/house.hpp:247` | beast age <= 3 | three beast sprite stages (`data/include/kr/data/house_dat.hpp:30, 118`); save validation |
| `world.hpp:77-89`, `house.hpp:18-21, 27, 31-44`, `goal.hpp:49-52`, `event_state.hpp:23-24`, `group.hpp:39-41`, `placement.hpp:16-24`, `unit.hpp:137-151, 248-249, 328-345`, `command.hpp:153, 300`, `walk_area.hpp:12-13` | capacities, save bounds, sentinels, encodings | limits of containers, formats and algorithms |
| `fog.cpp:17-18`, `jam_meter.cpp:11`, `deliver.cpp:20`, `world.cpp:23, 303-340`, `command_codec.cpp:22`, `world_save.cpp:101`, `terrain_flatten.cpp:16-17`, `pathfinder.cpp:15-17`, `group_order.cpp:31-33, 101`, `projectile.cpp` ratios, `placement.cpp:41-42` | parser limits, bit layouts, maths | not tunable rules |

## Rule constants not named by B-069 (leave; add one backlog line)

Real rules, the same mechanism would fit them: `world.cpp:46, 48` (input demand cap 5, town hall 30);
`house.hpp:24, 72` (unstaffed report 2400, delivery mode delay 10), `:29, :36, :38` (order 999, market 999,
in flight 10); `unit.hpp:555, 558` (delivery stay 5, rethink 5); `world.hpp:69`, `tree_growth.hpp:23`
(growth periods 200); `house_work.cpp:37, 75-76` (chop above 8, spot weights); `house_work.cpp:40` (chop
frame 5, that is B-029); `barracks.cpp:25, 27` (equip 100, join radius 5); `inn.cpp:26-28`;
`citizen_home.cpp:22-30`; `deliver.cpp:21-23`; `group_order.cpp:35`; `unit_interaction.cpp:746-748` (site
exit weights); `world_houses.cpp:25-26` (rubble objects); `logistics_cost.hpp:44` (food preference 5, 100,
155); `combat_policy.hpp:77`; `terrain_generator.cpp:19-72` (generator tuning); field ripe age 255
(`field_growth.cpp:9-68`, `house_work.cpp:293`; an encoding, not tuning).

## Common rules for all slices

- **Missing role or section fails loudly in the loader, not the parser.** The parser keeps the field
  optional (inline JSON in tests stays valid), validates it when present (unknown key, wrong kind, range,
  unknown member: `JsonError`), and `content::loadSimData` refuses to start when it is absent, next to
  `checkUnitReferences` (`content/src/world_assembly.cpp:309-318`). A renamed unit or ware then fails at
  parse: `'serfType': no citizen type 'serf'`.
- **No shipped values as C++ defaults.** New structs default to 0, as `UnitRules` and `MovementRules` do.
  Tests with hand-built tables set them: add `tests/support/shipped_rules.hpp` (first slice that needs it)
  returning the sections read from the real JSON files.
- **Proof of equal state hash.** Before the first slice, on `d03b9000`, run the hidden test `[.hash-dump]`
  of `kr_content_tests` with `KR_KAM_REMAKE_DIR` set and `KR_HASH_DUMP=base.txt`
  (`tests/content/state_hash_dump_test.cpp:1-8, 164-204`). After each slice write `cut.txt` and
  `fc base.txt cut.txt`: no difference allowed. It covers every scenario file plus one mission with a
  mid-game save and load. It skips without the Remake installation: that is not a pass. Keep `base.txt`
  outside the repository.
- The dump proves only what scenarios exercise; also run the area tests (`sim`, `data`, `content`).

## Slice 1: slope limits (read/write 600/110)

First, because the editor and the AI need it and it touches no `World` code.

Files: `data/include/kr/data/terrain_kinds.hpp`, `data/src/terrain_kinds.cpp`,
`assets_src/terrain/terrain_kinds.json`, `sim/include/kr/sim/passability.hpp`, `sim/src/passability.cpp`,
`sim/src/build_query.cpp`, `content/src/world_assembly.cpp` (presence check),
`tests/data/terrain_kinds_test.cpp`.

```cpp
// data: limits in Remake height units; a slope is allowed while each side differs by less than it.
struct SlopeLimits { std::uint8_t walk = 0, house = 0, field = 0, mine = 0; };
struct TerrainKindTable { /* ... */ std::optional<SlopeLimits> slopeLimits; };
// sim: PassabilityRules copies value_or({}) in its constructor (passability.hpp:76, passability.cpp:83)
[[nodiscard]] const data::SlopeLimits& PassabilityRules::slopeLimits() const noexcept;
[[nodiscard]] bool heightAllowsWalking(const std::array<std::int32_t, 4>&, HeightScale,
                                       std::int32_t limit) noexcept;
```

JSON root: `"slopeLimits": {"walk": 25, "house": 18, "field": 25, "mine": 25}`.
Call sites: `build_query.cpp:91, 104, 252` (all have the passability rules at hand);
`passability.cpp:173` (`computePassability` has `rules`); find the declaration of `heightAllowsWalking`
and every other caller by grep (`tests/sim/passability_test.cpp:182-193` calls it directly and needs the
extra argument). Editor and AI read `world.passabilityRules().slopeLimits()`.
Hand-built rules in tests read the real `terrain_kinds.json`
(for example `tests/sim/build_query_test.cpp:58-60`), so they pick the limits up.
Tests: parser reads the limits and rejects a missing member; loader refuses a file without the section.
Done: hash dump equal, `sim` and `data` tests green.

## Slice 2: unit and ware roles, B-052 (read/write 900/190)

Files: `data/{include/kr/data,src}/unit_types`, `.../ware_types`, `data/src/goal_sets.cpp`,
`assets_src/units/units.json`, `assets_src/wares/wares.json`, `sim/src/world.cpp` (constructor only),
`content/src/world_assembly.cpp`, `content/src/mission_terrain.cpp`, `game/src/game_input.cpp`, tests.

```cpp
struct UnitRules { /* ... */ std::optional<std::uint8_t> serfType, builderType, recruitType; };
struct WareTable { /* ... */ std::optional<std::uint8_t> buildWood, buildStone; };
// Empty when every role is named; else "units.json: rules.serfType is missing" and the like.
[[nodiscard]] std::string checkUnitRoles(const UnitTypeTable& table);
[[nodiscard]] std::string checkWareRoles(const WareTable& table);
```

JSON: `units.json` `rules` gains `"serfType": "serf", "builderType": "builder", "recruitType": "recruit"`
(each must be a citizen, all different); add the three names to the `checkKeys` list at
`unit_types.cpp:343-347`. `wares.json` root gains `"buildWares": {"wood": "timber", "stone": "stone"}`
(add to `checkKeys` at `ware_types.cpp:153`; resolve after `orderById`; wood and stone must differ).

Call sites: `world.cpp:99-105` becomes two casts of `m_unitDefinitions.types.rules.*`; `:136-142` copies
`wares.buildWood/buildStone` into `m_buildWares` (`world.hpp:1511-1517`; other users read the members and
stay unchanged). `goal_sets.cpp:139` uses `units.rules.serfType`. `game_input.cpp:730` compares `type`
with `serfType`/`builderType` of the unit table. `mission_terrain.cpp:399` compares with `recruitType`
(when `m_rules.units` is set).

Test fixtures that build a table by key and then need the role set (else behaviour silently changes):
`tests/sim/{builder_delivery,combat_detect,delivery,field_task,fog,inn,interaction,plan,push,road_task,
school,site_dig,site_supply,world_save}_test.cpp`, `tests/game/{fog_texture,pending_view}_test.cpp`
(grep `"serf"|"builder"`); hand-built wares: `field_task_test.cpp:81`, `site_supply_test.cpp:125`,
`world_save_test.cpp:1933`.
Tests: unknown or renamed key, non-citizen role and missing role each give the named error; a table with
the units renamed and the roles updated still sets the serf and builder. The last one is what protects the
editor.

## Slice 3: production and delivery weights (read/write 1000/200)

Files: `data/{include/kr/data,src}/house_types`, `assets_src/houses/houses.json`,
`sim/src/house_work.cpp`, `sim/src/world.cpp` (:351), `sim/src/logistics_cost.hpp`,
`sim/src/logistics.cpp`, `sim/src/delivery_target.cpp`, `content/src/world_assembly.cpp`,
`tests/support/shipped_rules.hpp`, tests.

```cpp
struct ProductionRules { std::uint16_t maxWareOut = 0; std::uint8_t beastReleaseAge = 0; };
struct DeliveryWeights {
    std::int32_t storeExtra = 0, wareInExtra = 0, noiseRange = 0, barracksFullExtra = 0;
    std::uint16_t barracksFullStock = 0;
};
struct HouseTypeTable { /* ... */ std::optional<ProductionRules> production;
                        std::optional<DeliveryWeights> delivery; };
```

Call sites: `house_work.cpp`: `ageBeasts` (:46) takes the release age; `canMake` (:88) takes
`maxWareOut`; :541, :749, :825 read `m_houseTypes`. `logistics_cost.hpp:49-66` already takes `types`;
`noiseOrSiteExtra` (:74) and `:120` need it or the weights as a parameter; users of the constants:
`delivery_target.cpp:110`, `logistics.cpp:22-23, 225-226, 280`. `World` may hold copies
(`value_or({})`) set in the constructor.
Parser: `noiseRange >= 1` (it is the bound of a random draw); extras 0..10'000'000 so sums stay in int32.
Fixtures: any world that runs production or deliveries with a hand-built `HouseTypeTable`
(`house_work`, `delivery`, `builder_delivery`, `site_supply`, `inn`, `school`, `world_save` tests and
others): set both from the support header. A missed one shows as a red test (nothing is produced, or a
draw with bound 0; guard the draw).
Tests: parser ranges and unknown member; loader refuses a missing section.

## Slice 4: construction ticks and crowding cost (read/write 1300/260)

Files: `house_types.{hpp,cpp}`, `houses.json`, `sim/include/kr/sim/unit.hpp`, `sim/src/build_dig.cpp`,
`build_field.cpp`, `build_hit.cpp`, `build_assign.cpp`, `build_progress.hpp` (delete),
`logistics_cost.hpp:82`, `content/src/world_assembly.cpp`, tests.

```cpp
struct ConstructionRules {
    std::uint8_t digTicks = 0, hitsPerSpot = 0;
    std::array<std::uint16_t, 2> hitStageTicks{};
    std::uint16_t turnTicks = 0, roadPhaseTicks = 0, roadWaitTicks = 0, roadLastTicks = 0,
                  cornHitTicks = 0, cornLastTicks = 0;
    std::array<std::uint16_t, 7> wineTicks{};
    std::int32_t progressPerHit = 0, repairPerHit = 0, progressPerWare = 0, crowdCost = 0;
};
struct HouseTypeTable { /* ... */ std::optional<ConstructionRules> construction; };
```

Call sites: all constant uses are inside `World` members or file-local helpers of the files above
(`build_hit.cpp:104-192`, `build_assign.cpp:61, 206`, `build_dig.cpp:38, 69, 77`,
`build_field.cpp:84-261`); pass the struct to the free helpers (`jobCost` :59, the stay helpers).
`build_field.cpp:127` uses `kWineTicks.size()`: the array stays fixed at 7.

Save validation: `BuildTask::visit` (`unit.hpp:679, 682`) checks `ticksLeft <= kDigTicks` and
`hitsLeft <= kHitsPerSpot` and cannot see data. Replace with format bounds (`kMaxDigTicks = 255`,
`kMaxHitsPerSpot = 255`); the bytes written do not change. A corrupt save with 45..255 then loads; if
that matters, add the data-value check to `sim/src/world_check.cpp` (it has no such check today).
Fixtures: `field_task` and `road_task` tests pass `{}` as house types, so they must now pass a table with
`construction`; also `site_dig`, `site_supply`, `builder_delivery`, `plan`, `world_save` and the game
tests that run building.
Tests: parser ranges (`wineTicks` length, `digTicks` >= 4, `progressPerWare` >= 1, a divisor); one
scenario-independent check is not needed beyond the hash dump.

## Order, parallelism, risks

Order 1, 2, 3, 4, each merged green before the next. 1 and 2 share only `content/src/world_assembly.cpp`
(separate blocks) and could run in two slots with a trivial merge; 3 and 4 share `houses.json`,
`house_types` and `logistics_cost.hpp` and must be sequential.

| Risk | Handling |
|---|---|
| Hand-built fixtures silently get zero rules or no roles | grep list above; scenario hash dump plus area tests |
| Saves and network peers from before each merge are refused | expected; one note to the owner |
| Hash dump skips without the Remake install | run where `KR_KAM_REMAKE_DIR` is set |
| Scenarios may not reach a constant (barracks full, beast release) | the value is copied digit for digit; the parser test reads the shipped file |
| Looser save bound in slice 4 | listed above |

## Not verified

- Line-exact list of the fixtures each of slices 3 and 4 breaks (needs a build).
- Whether any test stores a literal `rulesFingerprint`.
- The exact command line for the hidden test (binary path, `tools/check.ps1` options).
