# G1-10c code map: house work animations and ware piles (pinned to 414e12e)

Spec: `docs/research/kam-remake/house-render.md` §3, §8; `sprites-houses.md` §4.2, §5.1. Not updated after the pin.

## 1. Sim: house state and timing

- `src/sim/include/kr/sim/house.hpp:24` `enum class HouseWorkState : uint8_t { Empty, Idle, Work }`; field `House::workState` (`:51`), archived (`:78-79`). No anim counter and no step field in `House`.
- Step lives in the worker's task, not in the house: `src/sim/include/kr/sim/unit.hpp:448` `struct WorkTask { WorkPhase phase; uint8_t step; uint32_t ticksLeft; FieldAction field; ... }`. `WorkPhase { Rest, Work, Field }` (`:421`). In `Work`, `step` indexes `HouseEconomy::houseSteps`; `step == houseSteps.size()` is the 1-tick wait before the product (`:423-424`).
- Plan data: `src/data/include/kr/data/work_plans.hpp:45` `struct WorkHouseStep { HouseAction action; uint8_t repeat; }`; `HouseEconomy::houseSteps` (`:116`), `workFrames[5]` (`:113`).
- Timing: `src/sim/src/house_work.cpp:78` `stepTicks = workFrames[action]*repeat`; `:85` `stepWait` = T0-1 for step 0, Ti-2 after, min 1. `ticksLeft` counts down from stepWait (`:275`, `:302`, `:307`).
- Transitions (`House::workState`):
  - Empty to Idle: `src/sim/src/citizen_home.cpp:76` (worker has entered, `HomePhase::Enter`).
  - Idle to Work (indoor plan): `house_work.cpp:301` (`canStart` true, inputs consumed, `WorkTask{Work, step 0}`).
  - Work to Idle: `house_work.cpp:320` after the last step plus wait; then `WorkTask{ticksLeft = workerRest*10-1}` (Rest, `:321`). Failed start: Rest retry `workerRest*10` ticks, state unchanged (`:293`).
  - Woodcutter: Empty at `:375` (leaves), Work at `:470` (enters, `FieldStep::Enter`), Idle at `:483` (after `Store`, 2 ticks later).
  - Nothing sets Empty when the worker leaves for good (grep: only `:375`).
- Plans (`assets_src/houses/work_plans.json`): sawmill `houseSteps` work1 x1, work2 x25, work5 x1. Woodcutter has NO `houseSteps` (only `fieldWork` chop/plant), so he never plays WorkN in the house; his house is in Work only 2 ticks per cycle (`:470-483`). Only sawmill has WorkN today. A house with `fieldWork` plans through `planFieldWork` (`:285`), never `canStart`.
- Derivability of WorkAnimStep (the research: reset at each WorkN switch, +1 per tick of a finished house, never reset on entering Idle, §3.2):
  - Work: derivable. The step is `task.step` and the elapsed time is `stepWait(step) - ticksLeft` (+ the 1 or 2 ticks the wait cuts). It needs the task of the worker (`unit.task`, via `House::worker`), not House.
  - Idle: NOT derivable. Phase = ticks since the last reset, which is the start of the last Work step, or house creation if it never worked. `WorkTask` is replaced at `:321` (Rest) and `:293` (retry), `ticksLeft` of Rest does not hold the elapsed time since the last reset, and nothing stores the creation tick. A fresh house that never worked cannot be derived either.
  - Verdict: exact Idle phase needs a new field (e.g. `House::workAnimStep`, uint32, saved, +1 per tick, zeroed at each WorkN switch); then Work needs nothing more. Without it, Idle can only be approximated. A new saved field changes the save format and state hash. Not decided here.

## 2. Snapshot and render path

- No house type in `src/sim/include/kr/sim/snapshot.hpp` is used for drawing (not checked beyond grep: `HouseDrawItem` is the only house draw type). `game` reads `world.houses()` live.
- `src/render/include/kr/render/world_sprite_layer.hpp:24`:
  `struct HouseDrawItem { uint8_t type; uint8_t owner; int32_t x; int32_t y; }`. Aggregate-initialised positionally in tests: `tests/render/world_sprite_layer_test.cpp:166,285`, `tests/render/sprite_gpu_test.cpp:269` (`{{0, 1, 10, 10}}`), `tests/game/unit_sprites_test.cpp:151`. New fields must be appended with defaults.
- Fill: `src/game/src/unit_sprites.cpp:389-398` lambda `addHouses`: `out.houses.push_back({house.type, house.owner, house.x, house.y});` after `isVisible(filter, context.view, {house.x, house.y})`. `house` is `const sim::House&`, so `workState`, `wareIn/wareOut`, `stock` and `worker` are readable there. List type `std::vector<render::HouseDrawItem> houses` at `src/game/include/kr/game/unit_sprites.hpp:74`; batches `:121`.
- Entry: `WorldSpriteLayer::addHouses` (`world_sprite_layer.cpp:204`) calls `collectHouses(view, houses, m_houseDat, m_houseTypes, geometry(Houses), archiveBase(Houses), clip, m_frame.tick, m_instances)`; `tick` is the global tick.
- `collectHouses`, `src/render/src/world_sprite_layer.cpp:110-142`:
  - `:129` body: `addLayer(place, *body, record->stonePic, 0, 0, 0, out)`.
  - `:130` `team = owner < 255 ? owner+1 : 0`.
  - `:131-140` loop over `kIdleHouseActions` (`:20-22`: Flagpole, Flag1, Flag2, Flag3): skips `anim.count == 0 || type.hides(action)` (`HouseTypeDefinition::hiddenActions`, bit `1<<HouseAction`, `house_types.hpp:77`); frame `anim.steps[tick % anim.count]`; `addLayer(place, *sprite, step, anim.moveX, anim.moveY, team, out)`.
  - `houseSpriteReach` (`world_sprite_layer.cpp:~80-98`, loops `kIdleHouseActions` at `:88`) must also cover Work/Idle/Smoke and piles, or `houseClip` culls too early.
  - Spec order (house-render.md §8): body, supplyIn, supplyOut, then Work1..5, Smoke, Flagpole, Idle, Flag1..3 (Fire excluded). Equals `HouseAction` enum order. Work/Idle use WorkAnimStep with the 1-tick delay `(step-1) mod count` (`:55`), Smoke/Flags the global tick.
- Header doc comment `world_sprite_layer.hpp:41-49` describes the current layers and must be updated.

## 3. Data

- `src/data/include/kr/data/house_dat.hpp:74` `using HouseWareSprites = std::array<std::array<int16_t, 5>, 4>` (`kHouseWareSlots=4`, `kHouseWareStackSprites=5`, `:37-38`); `HouseDatRecord::supplyIn/supplyOut` (`:81-82`) are `[slot][amount-1]`, 0-based Houses.rxx index (sprite number = value+1 per `:20-22`; `-1` = none; compare `stonePic` use at `collectHouses:129` with `geometryOf` slot check).
- Sim slots: `House::wareIn/wareOut[slot]` (`house.hpp:39-40`), slot k = `HouseEconomy::inputs/outputs[k]` (`work_plans.hpp:111-112`), the houses.dat order. The Remake armor smithy/workshop input swap is already in `assets_src/houses/houses.json` (armor_smithy `["iron","coal"]` `:13`, armor_workshop `["timber","leather"]` `:23`), so sim slot = dat slot, no render swap (sprites-houses.md §4.2, §5.1).
- Pile rules (sprites-houses.md §4.2): in and out piles = `Supply[slot][min(n,5)-1]`, n=0 draws nothing. Workshops (weapon_smithy, armor_smithy, weapon_workshop, armor_workshop) output differs: 5 shelf places per output, each occupied one a separate sprite `SupplyOut[I][K mod 5 + 1]`, 20-item pool (`KM_Houses.pas:1760-1762,1998-2000`); the K assignment is only summarised in the research (open, see below). Piles drawn after body, before animations (`sprites-houses.md:133`). House-render.md §8 line 95-96 matches.
- Store and barracks: `houses.json` `accepts: "any"` / `"arms"`, no `inputs`/`outputs`; their wares are in `House::stock`. Research: SupplyIn/Out of store "all (no sprites, unverified)", barracks "warfare (unverified)" (`sprites-houses.md:229,239`), and Remake draws slots from the type's input/output table only, so no piles. Market: no piles (dead data, `:155`).
- `HouseEconomy` has `inputs` empty for them, so a pile loop over `inputs.size()`/`outputs.size()` already yields nothing; the render side needs `wareIn/wareOut` counts per slot in `HouseDrawItem` (4 + 4 x uint16 or uint8 clamped to 5).

## 4. Tests to extend (`tests/render/world_sprite_layer_test.cpp`)

- `:112` "a house draws its body, flagpole and flags at its position, lifted and in enum order"
- `:126` "a house is lifted by the one vertex below the left of its position tile"
- `:142` "house flags step with the tick and every layer keeps the body's sort key"
- `:153` "houses sort among map objects by the body's key, objects first on a tie"
- `:256` "houses without a record, of unknown types or outside the clip are skipped"
- `:264` "the house clip widens the object clip by the sprites' reach"
- `:279` "a house type's hidden animations are not drawn"
- `:291` "Bakery flag pixels under the team mask are the KaM grey or white" ([kam])
- Also `tests/game/unit_sprites_test.cpp:151-160` (house list in the world draw list) and a scenario/`sim` test if a field is added to `House` (save/load, hash).

## 5. Spec rows: `docs/design/economy-g1-production.md`

- Only H4 (line 53): "Stan pracy | `Empty` / `Idle` / `Work` (Remake `hstEmpty/Idle/Work`); dym tylko w `Work` (render) | Observable". No row on Work1-5, WorkAnimStep or piles. house-render.md §3.1: Work N + Smoke only in `hstWork`, Idle only in `hstIdle`, Empty draws only flagpole and flags (`H:2451-2467`); smoke only from production houses with TaskMining, not school/tower (`:45`).

## Open questions

1. Idle phase needs a new saved `House` field (Section 1), or accept an approximation. User/orchestrator decides.
2. Workshop shelf-position assignment K (which of the 20 pool places an item takes) is not specified in the research; read `sprites-houses.md:153` and `KM_Houses.pas:1760-1762` summary only.
3. Which houses.json types are "production houses with smoke" is not in data; sawmill is the only one with `houseSteps` today.
