# Inn and school footprint (pinned to d2f03ee)

Method: read `src/sim/src/inn.cpp` (373 lines) and `school.cpp` (227) fully; Grep of identifiers across `src`, `tests`, `assets_src`. Counts are Grep matches, so approximate.

## 1. Inn footprint (what inn.cpp touches)

All inn code is `World` members (`updateEat`, `serveEater`, `startEat`, `sendToEat`, `startHungryWalk`, `updateHungryWalk`, `innSeats`, `releaseInnSlot`, `eatTaskHolds`, `innSlotsHold`), so it sees all ~45 members and ~340 methods via `#include <kr/sim/world.hpp>` (`inn.cpp:5`). Actually used: **13 of ~45 data members**.

| Dependency | R/W | Where (inn.cpp) |
|---|---|---|
| `m_houses` (EntityId<House> store) | R, W via House fields | 60, 168, 178, 243, 310-313, 324 |
| `m_units` | R | 362-364 (load check only) |
| `m_houseTypes` (data) | R | 61, 132, 169, 182, 278, 297, 325, 340, 356 |
| `m_houseEconomy` (inputs list) | R | 131, 298-301, 325, 346 |
| `m_unitDefinitions` (rules: hungryBelow, innServesBelow, maxCondition) | R | 130, 161, 219 |
| `m_wares` (foodRestore) | R | 146 |
| `m_serfType`, `m_builderType` | R | 162, 220 |
| `m_terrain`, `m_passability` (`walkConnectAt`) | R | 172-189 |
| `m_seed`, `m_tick` (RNG key, meal timing) | R | 95-99, 115, 148, 262-267, 345 |
| `m_logisticsDirty` | W | 155, 315 |
| Other World methods | call | `leaveHouse` 66/122/201/246, `enterHouse` 74/281, `walkUnitTo` 80/282, `abandonWalk` 235, `passabilityOf` 171, `updateInputDemand` 144 |
| Free helpers | call | `isDeadOrDying` 37, `slotOf` (`ware_slot.hpp`) 135/346, `core::RandomStream` 95/262 |
| House fields | R/W | `eaters` (W 104, 148, 152, 314), `wareIn` (W 143; R 138, 302), `x`, `y`, `type`, `owner`, `buildState` (R) |
| Unit fields | R/W | `task` (W 81, 105, 198, 223), `action` (R, W 211-213), `condition` (W 145), `thought` (W 199), `insideHouse`, `insideOf`, `home`, `tile`, `owner`, `group`, `type` (R), `isStepping()` |
| Events | none | the inn emits no event |

## 2. State isolation and scatter

State is **not isolated**. It lives in fields of the shared types: `House::eaters` (`std::array<InnEater,6>`, `house.hpp:84-90,162`, saved by House::visit `house.hpp:263`) and the `EatTask`/`HungryWalkTask` alternatives of the `Unit::task` variant (`unit.hpp:710-749`). The inn's data struct is its own, but its home is the shared records and the World.

Outside inn.cpp, about 22 non-test files and ~80 matches of inn identifiers:

- **Sim callers (6 files):** `unit_walk.cpp:351-352,376-377,390,408` (call order of updateHungryWalk/updateEat in two loops), `deliver.cpp:45,372-377`, `logistics.cpp:95`, `build_assign.cpp:147`, `house_work.cpp:794`, `citizen_home.cpp:133`, `unit_death.cpp:51,135`.
- **world.cpp (8 sites):** load validation 455, 460, 2476, 2529; destroyHouse 1934, 2062; unit-loop check 2473-2478.
- **Headers:** `world.hpp` 16 lines (989-1011, 1134), `house.hpp`, `unit.hpp`, `rng_domain.hpp:29,35`, `data/house_types.hpp:52-95`.
- **Data/parse:** `data/house_types.cpp:338-393` (inn block), `scenario_file.cpp:1135,1192,1289,1521` (key `eaters`), `scenario_file.hpp:328`; asset JSON `houses.json`, `wares.json` (foodRestore), `units.json`.
- **Game:** render of eaters `unit_sprites.cpp:207-226,529-535`, UI `house_panel.cpp:280`, scenario expectations `scenario_expect.cpp:309,534-544`.
- **Tests:** `tests/sim/inn_test.cpp`, 2 game save tests, 4 scenario JSONs, data tests.

Sim-only scatter is ~10 files, whole mechanic ~22. The mechanic's rules are in one file, but its integration contract (who calls what, in which order) is spread out.

## 3. Minimal interface needed vs available

Genuinely needed (about 14 operations):

- Inn query: `innSeats(house)`, seat/food stock, door tile, owner, built state.
- Houses of owner iterated with position; walkable-connected test (area).
- Unit: hunger (condition, thresholds), eligibility (type, group, owner), idle test, task set, inside/home state.
- Actions: walk to door, enter, leave house, abandon walk.
- Consume ware and refresh demand; food restore value; random draw (seed, tick, subject); `logisticsDirty`; tick.

Needed state reads/writes: about 8 members' worth (houses, units, terrain+passability as one "reachability" query, wares/rules as one config, seed+tick as one "time/rng" handle).
Surface available: 13 members directly used out of ~45 (29%), but through ~340 methods and 1300 header lines. Used World methods are ~8 of ~340 (2.4%). Header-level ratio: needed ~14 calls vs 340+ visible = ~4%.

What an agent reads to change the inn today: inn.cpp (373), world.hpp (1300, mostly irrelevant), unit.hpp task section, house.hpp, the callers in `unit_walk.cpp` and `deliver.cpp` for ordering, world.cpp load checks and destroyHouse, plus ~28 transitive headers. Realistically ~2500 lines to be safe. What it would need: inn.cpp plus a ~60-line context interface (`InnContext`: houses, reachability, walk/enter/leave, rng, dirty flag) and the load-check/destroy hooks, ~500 lines.

Cross-cutting facts that are non-local: seat release must be called from death (`unit_death.cpp`) and walk-abort (`unit_walk.cpp:408`); load validation pairs `House::eaters` and `EatTask` in two files; the order of updateHungryWalk before updateEat is pinned in unit_walk.

## 4. School

- **Footprint:** 9 members (`m_houses`, `m_houseTypes`, `m_unitDefinitions`, `m_handStats`, `m_tick`, `m_seed`, `m_units`, `m_logisticsDirty`, `m_events`). World methods used: `spawnInHouse` (defined in school.cpp, 216), `createUnit`, `updateInputDemand`, `startCondition`. House fields: `schoolQueue`, `trainingStart`, `wareIn[0]`, `buildState`. Writes the `UnitTrained` event (178) and hand stats (50, 140, 173).
- **State:** `House::schoolQueue` and `trainingStart` in House; trainee is a queue entry, not a unit, so the **Unit type is untouched** (no task variant, no Unit field). No terrain, passability, walk or route dependencies.
- **Scatter:** ~117 matches in 20 files, bigger than the inn's because it has player commands (`command.hpp`, `command_codec.cpp`, `game_input.cpp`, `house_panel.cpp`, `scenario.cpp`) and a UI queue; sim-side outside school.cpp only ~9 files (world.cpp 10 sites, house_work 3, deliver, citizen_home, barracks 1 each).
- **Cleaner:** yes for coupling to other systems: it is driven by a pull from the tick loop plus commands, touches no unit/walk state, and the commands arrive as typed structs. Its leak is `spawnInHouse`/`startCondition` helpers living in school.cpp and shared by others, and `wareIn[0]` coupling with logistics (gold stays in slot 0). The inn is entangled with the unit task state machine, walking and the logistic pass (L14), which is the real source of its breadth.

## Verdict

The inn does not reference the whole world: it uses ~13 of 45 members and ~8 methods. But nothing enforces that. The tool is the include of `world.hpp` and the `World::` member form, so the boundary is invisible to a reader and a reviewer, and the effective contract is spread over ~10 sim files. The school is narrower in sim coupling (9 members, no unit/walk dependencies), the inn is broader because it is a unit-side behaviour.
