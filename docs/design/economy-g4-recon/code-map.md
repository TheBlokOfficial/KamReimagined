# G4 code map (our code)

pinned to 313b57b

Paths are relative to the repo root. "None" means a Grep over `src/` found nothing.

## 1. Condition, unit creation, death

- `Unit::condition` exists: `src/sim/include/kr/sim/unit.hpp:780` (`std::int32_t condition = 0; // ticks until hunger`), saved at `unit.hpp:836`, so it is in the state hash. It is only stored and shown.
- No decay, no hunger event, no eat logic, no death by hunger. The only writers are `World::createUnit` (`src/sim/src/world.cpp:468`, group members via `member.condition` at `world.cpp:545`) and the mission importer. No `condition--` or `-=` in `src/sim`.
- Max and start value: `data::UnitRules::maxCondition` from `assets_src/units/units.json` (`src/data/src/unit_types.cpp:295-296`, with `defaultFishCount`, `fishType`). Mission start value `Round(2700*(0.6+rnd(0.1)))` (1350..~1890): `src/game/src/mission_units.cpp:15-36`; `SET_UNIT_FOOD` at `mission_units.cpp:365-376`.
- UI reads it only for the group panel bar: `src/game/src/group_panel.cpp:94-97` (condition / maxCondition, member shown). Bar widget `src/ui/src/army_panel.cpp:15-22,86-88,126`, text TX 157.
- Creation API (the only entry points, `world.hpp:445-460`):
  `EntityId<Unit> insertUnit(UnitType type, std::uint8_t owner, TilePos tile, Direction direction, std::int32_t condition, std::uint8_t fishCount = 0);`
  `EntityId<Group> insertGroup(std::uint8_t owner, Direction, std::uint8_t unitsPerRow, std::span<const MemberPlacement>)`.
  They need a free tile and an owner < kMaxPlayers, and do not judge passability. Private `createUnit` at `world.hpp:583`, `world.cpp:453`.
- Callers of `insertUnit`: only `src/game/src/original_map.cpp:271` (map and mission import, via `MissionUnits::addUnit` `mission_units.cpp:196`, `addUnitByStock` `:237` which places at the first store entrance). Nothing in `sim` spawns a unit during play. There is no spawn-from-house door code and no `Command` that creates a unit.
- Death: `World::kill(EntityId<Unit>, hand)` (`world.hpp:469`, `src/sim/src/unit_death.cpp:28`). It releases the worker link (`unit_death.cpp:40`), sets `DieTask` (`unit.hpp:394`, phases PendingExchange/Animating), then `removeUnit` (`unit_death.cpp:87,109,122`; `unit_walk.cpp:359`). The corpse length comes from `UnitCombatTraits`. `World::hit` kills at 0 HP. A hunger death can call `kill` as is.
- Unit types: `assets_src/units/units.json` (`serf`, `woodcutter`, `baker`, `builder`, `recruit` ... with `kind` citizen/warrior, `datRecord`, `scriptUnitId`). Type id is `UnitType` (`unit.hpp:30`).
- Home and worker: `GoHomeTask` seek/walk/enter/rest, `seekHome` at `src/sim/src/citizen_home.cpp:105-131`; the match test is `economy.worker == unit.type` (`citizen_home.cpp:31`). `assignWorker`/`releaseWorker` at `world.hpp:283-288`, `world.cpp:1123,1137`. A recruit/serf has no home to find, so it idles.

## 2. Thoughts

- State exists: `enum class UnitThought { None, Quest, Home }` at `unit.hpp:696-701`, field `Unit::thought` `unit.hpp:801`, saved `unit.hpp:851-852` (the check `thought <= Home` must be raised when values are appended).
- Set in `src/sim/src/citizen_home.cpp`: Quest `:131` (homeless, W4), Home `:155`, None `:53,75,158`. The serf `?` during rethink is tested in `tests/sim/delivery_test.cpp:485-525`; `kRethinkTicks` at `unit.hpp:554`.
- Not drawn: no `thought` reference in `src/game`, `src/render` or `src/ui` (Grep for `[Tt]hought`; only `tests/sim/*` and `unit.hpp`/`citizen_home.cpp` match). No bubble sprite code exists. The sprite builder is `src/game/src/unit_sprites.cpp` (`addUnit` at `:167`, per owner `:366-435`). The renderer side is `src/render/include/kr/render/world_sprite_layer.hpp`.
- Missing for G4: the thought values Eat, Food, Hunger/Death etc., the draw of the bubble (sprite ids from the Remake bubble set in the unit RXX; not checked here), and a thought-setting logic for hunger.

## 3. School, inn, house panels

- `assets_src/houses/houses.json`:
  - school (id 13, `:16`): `"inputs": ["gold"], "outputs": []`, no `worker`, so no worker post. `releasedBy: store`.
  - inn (id 26, scriptId 27, `:29`): `"inputs": ["bread","sausage","wine","fish"], "outputs": []`, no `worker`. The ware group "food" is defined in `src/data/include/kr/data/ware_types.hpp:22`.
  - Fields the parser knows: `worker`, `workerPost`, `orders`, `outputSumLimit`, `accepts`, `maxBuilders`, `releasedBy` (`src/data/src/house_types.cpp:257-258`; `worker` `:163`, `workerPost` `:175`, `orders` `:180`). The only `workerPost: false` entry so far is the barracks (`:24`).
  - Table row type `data::HouseEconomy` (`src/data/include/kr/data/work_plans.hpp:179`, built by `houseEconomyTable` `:210`, data in `assets_src/houses/work_plans.json`). A house gets a worker only via its `worker` entry (`house_work.cpp:779`).
- Sim code specific to school/inn: none. School and inn are only generic input houses that receive wares through logistics. There is no queue of training units, no school worker, no inn food slot logic, no serf/recruit production. Grep for `[Ss]chool|[Ii]nn` in `src` finds only the build-menu comment (`build_menu.hpp:17`) and the ware group comment.
- Build menu data: `assets_src/houses/build_menu.json` (`src/data/include/kr/data/build_menu.hpp`).
- House panel pipeline:
  - Model: `game::housePanelModel(world, house, localHand, texts, teamColor, wares)` at `src/game/src/house_panel.cpp:80`. Branches: construction site `:99-120`, store (`accepts == Any`, grid) `:127-139`, then the ordinary page from `HouseEconomy` (worker icon `:145-148`, "Needs" lines for `inputs` `:149-152`, "Delivers" for `outputs` `:153+`, exhaustion label `:124`).
  - View: `src/ui/include/kr/ui/house_panel.hpp` (`HousePanelModel` `:68`, `HouseAction` `:93-99`, `HousePanelAction` `:102`, `class HousePanel` `:108`, impl `src/ui/src/house_panel.cpp`).
  - Click to command: `src/game/src/game_input.cpp:156-158` turns OrderMinus/Plus into `sim::SetWareOrder{house, slot, delta}`.
  - Per-type mechanism: there is no per-type panel registry. The G3 weapon-order panel is the flag `"orders": true` in houses.json (weapon_smithy `:5`, armor_smithy `:13`), read as `types[type].orders` (`house_panel.cpp:157`); it fills `model.orders[]` (`kHouseOrderRows = 4`, `house_panel.hpp:58`) and the UI draws the minus/plus rows from `model.orderLine`. The model has no school page, no inn page. A school queue or inn food table needs new `HousePanelModel` fields and widgets plus a new `HouseAction` and a new `sim::Command`.
- Commands today (`src/sim/include/kr/sim/command.hpp:22-124`): terrain edits, `OrderGroup{Walk,Halt,Formation,AttackUnit,AttackHouse,Storm}`, `PlaceHousePlan`, `RemoveHousePlan`, `AddFieldPlan`, `RemoveFieldPlan`, `SetRepair`, `DemolishHouse`, `SetWareOrder`. The wire format is in `src/sim/src/command_codec.cpp:83`. A new command needs the codec and the apply gate in `world.cpp:37,972`.

## 4. Deliveries to units, group panel

- Logistics already has a unit-target path, but only for builders: `Delivery::targetUnit` (`src/sim/include/kr/sim/delivery.hpp:24`, "a builder's demand"; `target` and `targetUnit` never both set, `:38`). Pairing in `src/sim/src/logistics.cpp:49-59` (`builderDemandOpen`, `BuilderDemand` `:73-80`, loop `:169-185`, `openBuilderDelivery` `:207`), cost in `src/sim/src/logistics_cost.hpp:42`, carrier handling `deliver.cpp:105`, retarget `delivery_target.cpp:84,228`. Legs to a unit walk `RouteMode::Free` (`logistics.cpp:54`).
- Not there: a demand for a warrior or any non-builder (no `wareDemand`-like state on warriors or groups, no demand record for food), a source rule "inn only" for food, and the hand-over to a unit (`condition` +=). A feeding demand would reuse `targetUnit` plus a new demand-open predicate, as builder demand does (`BuildTask::wareDemand`, `unit.hpp:643-647`).
- Group panel: `ui::ArmyButton { Stop, RotateLeft, Storm, RotateRight, FewerRows, MoreRows, Split, Join, Feed }` at `src/ui/include/kr/ui/army_panel.hpp:21-32`. The Feed button already exists: position `{124, kArmyPanelY+138, 56, 34}`, sprite 29, hint text 162, key F (`army_panel.hpp:83`); it is shown disabled ("Split, join and feed are shown disabled until the simulation has those orders", `:113`). `armyCommand` returns nullopt for Feed (`src/game/src/group_panel.cpp:133-137`), so G4 only has to add a `sim::Command` (e.g. `OrderGroupFeed`), return it there, and enable the button. The model is `GroupPanelModel` (`army_panel.hpp:43`) built by `groupPanelModel` (`group_panel.hpp:67`); the condition bar is the percent of `maxCondition` (`group_panel.cpp:94-97`).

## 5. Scenario vocabulary (spec: `tests/data/scenarios/README.md`, Polish)

- Loader: parser `src/data/src/scenario_file.cpp` + `src/data/include/kr/data/scenario_file.hpp`; translation to a world `src/game/src/scenario.cpp` (`scenario.hpp`); evaluator `src/game/src/scenario_expect.cpp`; generic test `tests/game/scenario_files_test.cpp` (runs each `*.json`, with replay-hash, save/load and terrain/stall checks). New scenario = a JSON file only; new vocabulary = parser + translation + evaluator + README row.
- Can be placed today: terrain (legend/rows/palette `assets_src/scenarios/palette.json`), `roads`, `fields`, `players[{hand, allyOf}]`, `houses[{id,type,owner,at,wares,beastAges}]` (`wares` go into store stock, input slot or output slot; `construction` unsupported), `units[{id,type,owner,at,fishCount}]` (any non-warrior type, e.g. `serf`, `recruit`, `baker`), `groups[{id,type,owner,at,count,columns,facing}]` (warriors only), `seed`, `checks`, `slow`, `knownBug`.
- Orders: group `walk/halt/formation/attackUnit/attackHouse/storm`; hand orders `housePlan/fieldPlan/removeHousePlan/removeFieldPlan/repair/demolish`.
- Expectations: group (`alive`, `aliveMin/Max`, `orderDone`, `onSlots`, `inside`, `distance`, `movedSince`, `projectilesMin`); unit (`alive`, `onTile`, `inside`, `insideHouse`, `fishCount`); house (`destroyed`, `exhausted`, `damageAtLeast/Most`, `outputMin/Max`, `inputMin/Max`, `beastAges`); area (`treesMin/Max`, `saplingsMin/Max`); tile (`deposit`, `kind`, `overlay`, `lock`, `field`, `fieldStage`, `fieldAge`, `object`, `houseState`, `progress*`, `health*`, `plan`). Times: `at`, `by`, `during`.
- Missing for G4 scenarios:
  - Unit `condition` (placement value and expectation), plus `thought`.
  - Unit count by type in an area, or a unit appearing (school output).
  - A house worker/post expectation and a school queue state.
  - Group member condition, and group feed order.
  - A hand order for school training/queue and inn actions.
  - A way to place a citizen with a set `condition` (`units[]` has no such field; `World::insertUnit` has the parameter, the translation in `scenario.cpp` would have to pass it).
  - Existing economy scenarios to copy: `serf_store_to_sawmill.json`, `serf_sawmill_loop.json`, `woodcutter_chop.json`, `swine_farm_*.json`.
