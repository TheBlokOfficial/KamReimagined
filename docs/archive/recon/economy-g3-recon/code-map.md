# Economy code map for G3 (pinned to commit a8a5254, not updated)

Scope: how the woodcutter and sawmill are expressed today and where the remaining production houses plug in. Facts are
read from code; "not found" means a grep of `src/` found nothing.

## 1. Work cycle, house state, logistics

| File:lines | Role |
|---|---|
| `assets_src/houses/work_plans.json:1-7` | Only 2 plans: `sawmill` (indoor) and `woodcutter` (field). One plan per house key. |
| `src/data/include/kr/data/work_plans.hpp:38-65` | Schema types: `FieldWorkKind{Chop,Plant}`, `WorkConsume`, `WorkHouseStep`, `FieldWorkPlan`, `HouseWorkPlan` |
| `work_plans.hpp:93-119` | `HouseEconomy`: the joined per-type record sim reads (cost, resProduction, workerRest, worker, inputs, outputs, workFrames[5], consumes, produces, houseSteps, fieldWork, fieldRange) |
| `src/data/src/work_plans.cpp:21` | `kFieldKindNames{"chop","plant"}`: the JSON kind strings; parser `:146`, reference check `:186`, `houseEconomyTable` `:202` |
| `src/game/src/world_assembly.cpp:136-154,230` | Loads plans, checks, builds `houseEconomy`, passes to `World` |
| `assets_src/houses/houses.json:3-31` | All 29 house types, plan grids, `inputs`/`outputs` ware keys, `worker`, `mine`, `overrides` |
| `src/sim/src/house_work.cpp:63-92` | `canStart`, `stepTicks`, `stepWait` (indoor cycle helpers) |
| `house_work.cpp:119-168` | `cuttingPoint`, `fellingStand`, `canWorkAt`: tree-specific target tests |
| `house_work.cpp:171-261` | `planFieldWork`: scans tiles in `fieldRange`, picks chop or plant, weighted draw, sets `house.exhausted` and emits `HouseExhausted` |
| `house_work.cpp:265-330` | `updateWork`: Rest, then indoor cycle (consume inputs, Work steps, product into `wareOut`) or `planFieldWork` |
| `house_work.cpp:333-496` | `updateFieldWork`: `FieldStep` switch (Leave..Store); the chop/plant effect at `BeforeEffect` |
| `src/sim/include/kr/sim/unit.hpp:424-494` | `WorkPhase`, `FieldAction`, `FieldStep`, `WorkTask` (saved, append-only enums) |
| `src/sim/include/kr/sim/house.hpp:51-121` | `House` state and save visit |
| `src/sim/src/ware_slot.hpp:17-45` | `slotOf`, `wareSlot`, `inputSlot`, `isStore` |
| `src/sim/src/world.cpp:626-643` | `updateInputDemand`; cap `kInputDemandCap = 5` at `:149` |
| `world.cpp:655-666` | Offer: `wareOut - reservedOut` of the output slot (store: `stock - reserved`) |
| `src/sim/src/citizen_home.cpp:86-102,105-` | `updateHouses` (unstaffed events), `seekHome` matches `economy.worker == unit.type` |
| `tests/data/scenarios/woodcutter_*.json`, `serf_sawmill_loop.json` | Existing scenario coverage to copy for new houses |

**Data-driven vs hard-coded.** Data: ware slots (houses.json `inputs`/`outputs`), `consumes`, `produces`, house step
animations and repeats, `resProduction` and `workerRest` (houses.dat plus `overrides`), field range and the three tick
numbers of a field work. Hard-coded in `house_work.cpp`:
- the output limit `kMaxWareOut = 5` (`:26`), one constant for every house and ware;
- the whole target search, chop/plant choice, T3 probabilities and `kChopAlwaysAbove = 8` (`planFieldWork`);
- `FieldWorkKind` has only `Chop` and `Plant`, mirrored by `FieldAction` in `unit.hpp:431`;
- `updateFieldWork` picks the plan entry by `task.field == Chop ? Chop : Plant` (`:347-350`);
- `kChopStillFrame` (`:31`), the felling and planting effects, the stored product `carryingTrunk()` (`unit.hpp:471`);
- `exhausted` is documented as "no trees" (H6) and only the chop path sets it.

**Indoor vs terrain-target worker.** The sawmill path never leaves the house: `updateWork` consumes `wareIn`, runs
`houseSteps` with `house.workState = Work` and `workAnimStart` (`house_work.cpp:295-329`), then adds
`resProduction` to each `produces` output and sets `m_logisticsDirty`. A woodcutter takes `economy.fieldWork`, which
bypasses `canStart` (`:288-294`), and `updateFieldWork` walks out, works, returns, and stores at `FieldStep::Store`
(`:482-494`). Indoor only needs a JSON plan; a field worker needs a new `FieldWorkKind`, `FieldAction`, a target scan
and an effect in C++.

**Where a new terrain-target kind plugs in.** Four places: (1) `FieldWorkKind` and `kFieldKindNames` (data); (2)
`FieldAction` (`unit.hpp:431`) plus the `ar.check(self.field <= FieldAction::Plant)` bound (`:485`); (3) a target scan
branch in `planFieldWork` and a `canWorkAt` branch (`:163-168`); (4) the effect in `FieldStep::BeforeEffect`
(`:441-451`) and the product rule in `Store`. Mines and quarry stand somewhere in-range or inside; fisher needs the
shoal unit; farm and vineyard need the crop registry (section 2). Not done by any code: `WorkTask` has a single
`target`/`stand` pair, `sapling` is a woodcutter-only field.

```json
{"house": "sawmill", "consumes": [{"ware": "trunk", "count": 1}], "produces": ["timber"],
 "houseSteps": [{"action": "work1", "repeat": 1}, {"action": "work2", "repeat": 25}, {"action": "work5", "repeat": 1}]},
{"house": "woodcutter", "fieldRange": 10,
 "fieldWork": [{"kind": "chop", "workCycle": 15, "beforeEffect": 10, "afterWorkDelay": 20, "product": "trunk"},
               {"kind": "plant", "workCycle": 12, "afterWorkDelay": 0}]}
```

```cpp
// unit.hpp:424-435, 451-462 (WorkTask)
enum class WorkPhase : std::uint8_t { Rest, Work, Field };
enum class FieldAction : std::uint8_t { None, Chop, Plant };
struct WorkTask { WorkPhase phase; std::uint8_t step; std::uint32_t ticksLeft; FieldAction field;
                  TilePos target; TilePos stand; std::uint8_t sapling; bool lostCycle; };
// house.hpp:58-76 (House, economy part)
std::array<std::uint16_t, data::kHouseWareSlots> wareIn{}, wareOut{}, reservedOut{}, openDemand{}, inTransitDemand{};
EntityId<Unit> worker{};  HouseWorkState workState = Empty;  std::uint32_t workAnimStart = 0;
bool exhausted = false;   // "no trees" reported once (H6)
// house_work.cpp:63-78 (indoor start gate)
bool canStart(const House& house, const data::HouseEconomy& economy) noexcept {
    if (economy.houseSteps.empty()) return false;
    for (input : economy.consumes) { slot = slotOf(economy.inputs, input.ware);
        if (slot == kHouseWareSlots || house.wareIn[slot] < input.count) return false; }
    return all_of(economy.produces, [&](ware){ slot = slotOf(economy.outputs, ware);
        return slot != kHouseWareSlots && house.wareOut[slot] < kMaxWareOut; });
}
```

**Not found.** No per-house or per-ware input limit beyond demand cap 5, no per-ware production gate (`kMaxWareOut`
is global), no recipe choice or order queue, no random-output rule (smithies with several outputs would need one), no
`produces` that consumes two inputs with a choice (`consumes` is a flat AND list, `canStart:68-73`). Outputs of
`weapon_smithy` and swine farm (`pig`, `skin`) both just list slots.

## 2. Terrain state the new workers touch

| File:lines | Role |
|---|---|
| `src/sim/include/kr/sim/terrain.hpp:59-64,162,180,214` | Ore bits `kTileOreIron/Gold` per tile (`m_ores`, `oreAt`, `setTileOre`); saved and checked in `terrain.cpp:111` |
| `src/sim/src/build_query.cpp:79,146` | Only reader of ore: mine placement (`mine` key in houses.json) |
| `src/game/src/mission_terrain.cpp:127-128`, `original_map.cpp:163` | Import computes ore bits from the original tile |
| `src/sim/include/kr/sim/unit.hpp:738,794` | `Unit::fishCount` (shoal size), saved; set by `mission_units.cpp:219-233`; no sim logic uses it |
| `src/sim/src/passability.cpp:156` | `Passability::Fish` bit (water) |
| `src/sim/include/kr/sim/world.hpp:46-56,167` | `FieldKind{Corn,Wine}`, `FieldEntry{tile,kind,stage}`, `fields()` |
| `src/sim/src/world.cpp:955-1006,1625-1638` | `fieldAllowed`, `fieldAt`, `setField`, save/load of `m_fields` (sorted, validated) |
| `src/sim/src/build_field.cpp:100-161,229-236` | Builder creates stage 0 of corn or wine; `m_fields.erase` on road |
| `src/data/include/kr/data/map_object_rules.hpp:43-57` | `FieldStage{tile, keepObject, object}`, `FieldStages{corn, wine}` |
| `assets_src/objects/map_objects.json:64-80` | Corn: 7 stages (tiles 59-63, objects 58, 59 on stage 4 and 5 only); wine: 4 stages (tile 55, objects 54-57) |
| `src/sim/include/kr/sim/tree_growth.hpp:21-41` | `kTreeGrowthPeriod = 200`, `TreeAge`, `FallingTree` |
| `src/sim/src/tree_growth.cpp:141-146,166-173,206` | Wheel build on load, `growTrees` per tick, wheel insert on plant |
| `src/sim/include/kr/sim/world.hpp:991,1015` | `m_trees` (sorted), `m_growthWheel` (200 buckets) |
| `src/sim/src/world.cpp:1451-1462` | Tick order: falling trees, `growTrees`, groups, units, houses, commands |

**Stone and ore.** No deposit state exists: a quarry has no stone amount, an iron or gold mine has only a placement
bit per tile (iron and gold; coal has no bit and `coal_mine` has no `mine` key in houses.json:6). The bits are
placement-only, never depleted. Whether Remake's stone is a tile kind or an object is not checked here (design
question for G3; ADR-0004 point numbers not re-read for this map). Ore bits are saved (`Terrain::visit`) and, through
the World visit, hashed.

**Fish.** Fish are nature-owned units with `fishCount`; the count is saved and hashed with the unit, nothing
decrements it. A fisher needs a target scan over units (not tiles) and a decrement, plus the drawn fish action by
count (`unit_sprites.cpp:441-444`).

**Fields.** The registry is the ADR-0018 point 10 source of truth for "is a field"; `stage` is the index into
`FieldStages`. Corn stages 0..6 exist as data, but nothing advances `stage` (no growth, no `harvest`): G3 adds both.
The load check requires a wine entry to carry a wine-stage object (`world.cpp:1638` area, `fieldAllowed`). Planting
places the crop object itself and a road or a house dig erases it. Registry is saved and hashed in the World visit
(`hashState`, `world.cpp:1781-1784`, same archive as save).

**Tree wheel as model.** A tile's phase is `tile % 200`, each bucket advances the tile in tick `m_tick % 200`; the
wheel is rebuilt from `m_trees` on load, so only `m_trees` is saved. A crop growth wheel can reuse this: age lives in
`FieldEntry.stage` or a new field, objects change through `setTreeObject`-like dirty reporting
(`tree_growth.cpp:160-164`).

```cpp
// tree_growth.cpp:166-173
void World::growTrees(TerrainDirty& dirty) {
    std::erase_if(m_growthWheel[m_tick % kTreeGrowthPeriod], [this, &dirty](std::uint32_t tile) {
        const auto tree = std::ranges::lower_bound(m_trees, tile, {}, &TreeAge::tile);
        ++tree->age;
        setTreeObject(tile, m_treeRules.grownObject(m_terrain.objects()[tile], tree->age), dirty);
        return tree->age >= m_treeRules.fullAge();
    });
}
// world.hpp:46-56
enum class FieldKind : std::uint8_t { Corn, Wine };
struct FieldEntry { std::uint32_t tile = 0; FieldKind kind = FieldKind::Corn; std::uint8_t stage = 0; };
```

ADR-0018 point 10: "`stage` is the index in the field stage table of `map_objects.json`; growth age replaces or
joins it in G3 ... The double source ends in G3." Also `TileSurroundings::cropField` is not fed from the registry
(backlog).

## 3. Render and UI

| File:lines | Role |
|---|---|
| `src/sim/include/kr/sim/house_animation.hpp:15-27`, `house_work.cpp:498-512` | `houseAnimation(world, house)`: state, current `HouseAction` Work1..5 from the worker's `WorkTask::step`, step counter from `workAnimStart` |
| `src/game/src/unit_sprites.cpp:395-424` | Builds `HouseDrawItem` (animation, `wareIn`, `wareOut`); sites get build steps instead |
| `src/render/include/kr/render/world_sprite_layer.hpp:26-35` | `HouseDrawItem` (`work`, `wareOut` piles) |
| `src/render/src/world_sprite_layer.cpp:20-42,178-227` | `drawsAction` (Work1..5 only for the current step; Smoke in Work; Idle in Idle), output ware piles `addPiles(record->supplyOut, wareOut)` |
| `house_work.cpp:411-437` | Unit work animation: `StayAction{.anim = UnitAction::Work, .animate = true}`; `workCount[direction]` frames from `m_unitDefinitions.combatTraits` |
| `src/sim/src/build_field.cpp:103` | Builder's field work uses `fieldStay(..., UnitAction::Work1)` for corn hits: precedent for other work animation slots |
| `src/ui/include/kr/ui/house_panel.hpp:23-64` | `HouseLine`, `HousePanelModel`, `HouseAction{ToggleRepair, ConfirmDemolish, CancelDemolish}` |
| `src/ui/include/kr/ui/house_panel.hpp:70-124` | `HousePanel` control ids; fixed `kHouseLineSlots = 10`, `kStoreCellCount = 28` |
| `src/game/src/house_panel.cpp:15-16,56-133` | `housePanelModel`: "Needs:" rows from `inputs`/`wareIn`, "Delivers(xN):" rows from `outputs`/`wareOut`, worker icon, store grid |
| `src/ui/include/kr/ui/panel_kit.hpp:15-79` | `addPage`, `placePage`, `showPage`, `GridSpec`/`gridBox`, `addIcon`, `hintWithKey` |
| `src/game/src/panel_ui.cpp`, `panel_layout.cpp` | Wiring pages into the side panel (not read in detail) |

**House work animation.** One `HouseAction` per sim step: the sim writes `workAnimStart` at each step start and the
render shows the Work frame for `tick - workAnimStart`. A house with a new work step table only needs JSON; the
renderer maps `data::HouseAction` generally. For the woodcutter the house shows Work only during the 2-tick `Store`
step. `hiddenActions` in houses.json (tannery `flag3`) is the existing per-house render exception.

**Unit work actions.** The sim sets a `StayAction` with `anim = UnitAction::Work` and the frame loop is
`workCycle * frames-of-that-direction`; other actions would use other `UnitAction` values (`Work1`, `Work2`...), which
corn building already uses. Per-unit-type counts come from the unit tables, not per house.

**House panel and order buttons.** Model-driven: `game` fills `HousePanelModel`, `ui` draws it, clicks come back
through `HousePanel::actionOf` as `HouseAction`. Today there are only repair/demolish buttons, no per-house controls
and no ware-order widgets. Workshop order rows (weapon/armor, with `-`/`+` counts and a number display) would need:
new fields in `HousePanelModel` (`orders` rows), controls added in `HousePanel`'s constructor and `apply`, new
`HouseAction` values, and a sim `Command` plus a per-house order counter in `House` (saved, hashed). The line slots
(`kHouseLineSlots = 10`) already cap two captions plus 2x`kHouseWareSlots` rows.

**Types already in houses.json (inputs -> outputs, worker).** sawmill trunk -> timber (carpenter, plan); iron_smithy
iron_ore+coal -> iron (metallurgist); weapon_smithy coal+iron -> sword,pike,crossbow (smith); coal_mine -> coal
(miner); iron_mine -> iron_ore (miner, `mine: iron`); gold_mine -> gold_ore (miner, `mine: gold`); fisherman -> fish
(fisher, overrides resProduction 1, workerRest 5); bakery flour -> bread (baker); farm -> corn (farmer); woodcutter
-> trunk (plan); armor_smithy iron+coal -> iron_armor,iron_shield (smith); stables corn -> horse (animal_breeder);
quarry -> stone (stonemason); metallurgist gold_ore+coal -> gold; swine_farm corn -> pig,skin (animal_breeder);
weapon_workshop timber -> axe,lance,bow (carpenter); armor_workshop timber+leather -> wooden_shield,leather_armor
(carpenter); mill corn -> flour (baker); siege_workshop timber+iron -> (no outputs; carpenter); butchers pig ->
sausage (butcher); tannery skin -> leather (butcher); vineyard -> wine (farmer); inn, school, town_hall, barracks,
store, marketplace, watch_tower are non-producers. Only sawmill and woodcutter have a work plan today, so every other
producer is built, staffed and idle (`updateWork` finds no steps: `canStart` returns false for empty `houseSteps`).
Siege workshop has no output ware (siege machines are units, not wares).
