# B-037 mapping: mission recipe-house wares and `ADD_UNIT_TO_LAST`

Slice size: **~400 read / ~140 write** (lines; ~12k tokens read). One slice, content (sonnet is enough: no sim change,
the sim API exists). Seam if needed: (1) wares, (2) recruits, both touch the same four files.

Name note: Remake's script command is `ADD_UNIT_TO_LAST` (`src/mission/KM_MissionScript.pas:123`, enum
`ctUnitAddToLast` at `:56`). The backlog and research notes call it `UNIT_ADD_TO_LAST`, the enum name. The importer must
match the script text `ADD_UNIT_TO_LAST`. Nothing in `src/` handles either spelling (Grep).

## 1. Remake semantics (Observable unless marked)

### ADD_WARE_TO_LAST (`KM_MissionScript_Standard.pas:532-547`)

```pascal
    ctAddWareToLast:    if fLastHand <> HAND_NONE then
                        begin //Ware Type, Count
                          qty := EnsureRange(P[1], -1, High(Word)); //Sometimes user can define it to be 999999
                          if qty = -1 then qty := High(Word); //-1 means maximum resources

                          if (fLastHouse <> nil) and (fLastHouse.WareCanAddToIn(WARE_ID_TO_TYPE[P[0]]) or fLastHouse.WareCanAddToOut(WARE_ID_TO_TYPE[P[0]])) then
                          begin
                            if not fLastHouse.IsDestroyed then //Could be destroyed already by damage
                            begin
                              fLastHouse.WareAddToEitherFromScript(WARE_ID_TO_TYPE[P[0]], qty);
                              gHands[fLastHand].Stats.WareInitial(WARE_ID_TO_TYPE[P[0]], qty);
                            end;
                          end
                          else
                            AddError('ct_AddWareToLast without prior declaration of House');
                        end;
```

`WareAddToEitherFromScript` (`src/houses/KM_Houses.pas:1777-1800`):

```pascal
  for I := 1 to 4 do
  begin
    if WareCanAddToIn(aWare) or (aWare = gRes.Houses[fType].WareInput[I]) then
    begin
      WareAddToIn(aWare, aCount, True);
      Exit;
    end;
    //Don't allow output to be overfilled from script. ...
    if (aWare = gRes.Houses[fType].WareOutput[I]) and (fWareOut[I] < 5) then
    begin
      aCount := Min(aCount, 5 - fWareOut[I]);
      WareAddToOut(aWare, aCount);
      Exit;
    end;
  end;
```

Rules read from it:
- A ware that is one of the house's inputs goes to the **input** slot, even when it is also an output; only otherwise to
  the output slot. A ware that is neither: the command does nothing visible (the `else` branch adds a script error
  "without prior declaration of House", mission error, not a crash).
- Input cap from script: `WareAddToIn(..., aFromStaticScript=True)` clamps `aCount` to `GetMaxInWare - wareIn[slot]`
  (`KM_Houses.pas:1720-1722`). `GetMaxInWare` is 65535 for store, barracks, market, town hall and
  `MAX_WARES_IN_HOUSE` = 5 for every other house (`KM_Houses.pas:1666-1673`, `src/common/KM_Defaults.pas:299`).
  Input demands are reduced by the added amount (`:1726-1731`; ours: `World::addInputWares` calls
  `updateInputDemand`).
- Output cap: only added while that slot has < 5, and the amount is clamped to `5 - wareOut[slot]`
  (`KM_Houses.pas:1792-1795`). Slot, not the workshop sum.
- Amount: `EnsureRange(n, -1, 65535)`, -1 = 65535 (already in `addStock`, `mission_terrain.cpp:367-373`).
- Output wares also create a delivery offer (`WareAddToOut`, `KM_Houses.pas:1769`; ours: `addOutputWares` ->
  `markLogisticsDirty`) and, for workshops, fill the output pool (Internal).
- `Stats.WareInitial` (counted as initial stock): not found in `src/sim` (Grep "initial" only unrelated hits), so ours has
  no such counter; out of scope, do not add.
- Barracks (store-like, arms only): `KM_HouseBarracks.pas:191-206`; already handled by ours (`addWareToLast`).

### ADD_UNIT_TO_LAST (`KM_MissionScript_Standard.pas:431-443`)

```pascal
    ctUnitAddToLast:    if fLastHand <> HAND_NONE then
                          if fLastHouse <> nil then
                          begin
                            if (fLastHouse is TKMHouseBarracks) and (P[0] = UNIT_TYPE_TO_OLD_ID[utRecruit]) then
                            begin
                              if not fLastHouse.IsDestroyed then //Could be destroyed already by damage
                                TKMHouseBarracks(fLastHouse).CreateRecruitInside(fParsingMode = mpmEditor);
                            end
                            else
                              AddError('ct_UnitAddToLast only supports barracks and recruits so far');
                          end
                          else
                            AddError('ct_UnitAddToLast without prior declaration of House');
```

`CreateRecruitInside` (`src/houses/KM_HouseBarracks.pas:404-418`): in game a recruit unit is trained, hidden, with
`Home := barracks`, added to the barracks' recruit list, `Stats.UnitCreated(utRecruit, False)`; in the editor only a
counter. So: each `ADD_UNIT_TO_LAST <recruit id>` after a `SET_HOUSE` of a barracks puts one recruit inside it
(Observable: the recruit count the barracks panel shows and the first equip). Any other unit type or house type: error
only, nothing placed. `P[0]` is the old unit id of a recruit; our `assets_src/units/units.json:16` gives the recruit
`scriptUnitId` 13 (Remake's `UNIT_TYPE_TO_OLD_ID` table was not found by Grep in `src/common`, so the equality of 13 is
inferred from our own table; the implementer checks `typeOfScriptId` on the unit table as `addUnit` does).

Writer side (what Remake saves for a house, `KM_MissionScript_Standard.pas:1106-1123`): per recruit one
`ctUnitAddToLast [recruit]`; per ware one `ctAddWareToLast [ware, in]` and `[ware, out]` (the editor writes both when
> 0). So original and campaign maps use exactly these commands.

## 2. Our importer today

`src/content/src/mission_terrain.cpp` (936 lines), dispatch at `:169-254`:

```cpp
                if (name == "ADD_WARE_TO_LAST") {
                    addWareToLast(command);
                    return;
                }
                if (name == "ADD_WEAPON") {
                    addWeapon(command);
                    return;
                }
```

`:325-341` (the gap, verbatim):

```cpp
            // KaM Remake ADD_WARE_TO_LAST: wares into the last SET_HOUSE house, with the amount rule of
            // ADD_WARE. Remake puts them in a recipe house's input or output slot; here only a storehouse
            // (any ware) and a barracks (arms wares) hold mission wares (MissionHouse::stock), so others are
            // skipped.
            void addWareToLast(const data::MissionCommand& command) {
                const auto ware = command.param(0);
                if (!m_lastHouse || !ware || *ware < 0 ||
                    static_cast<std::size_t>(*ware) >= sim::kWareCount) {
                    return;
                }
                MissionHouse& house = m_result.houses[*m_lastHouse];
                const auto accepts = m_rules.houses.types[house.type].accepts;
                if (accepts == data::HouseAccepts::Any ||
                    (accepts == data::HouseAccepts::Arms && isArmsWare(*ware))) {
                    addStock(house, static_cast<std::size_t>(*ware), command.param(1).value_or(-1));
                }
            }
```

`m_lastHouse` is set at `:492` and reset at `:175` (`SET_CURR_PLAYER`) and `:412` (rejected `SET_HOUSE`). The
`MissionHouse` struct is `src/content/include/kr/content/original_map.hpp:44-54` (fields `type, owner, x, y, stock[],
repair`; no input/output/recruits). `populateWorld` hands the stock to the sim at `src/content/src/original_map.cpp:
529-550` (`world.addStoreWares(...)` per ware with stock; a house that fails to place is skipped at `:532-541`).

Data available to the importer: `data::HouseTypeDefinition::inputs` / `outputs` are ware **keys** in houses.dat slot
order (`src/data/include/kr/data/house_types.hpp:118-119`), `accepts` Any/Arms/None (`:87,134`); ware id from key via
`wares.idOfKey` (used at `scenario_setup.cpp:119`). The sim side already has everything:
- `World::addInputWares(house, ware, count)` (`world.hpp:383-386`, `world.cpp:305-322`): saturates at 65535, no 5-cap,
  runs `updateInputDemand` and `startTraining` (school gold). Needs `buildState == Done` (a mission house is).
- `World::addOutputWares(house, ware, count)` (`world.hpp:387-389`, `world.cpp:324-340`): saturates 65535, no 5-cap.
- `World::placeRecruit(house)` (`world.hpp:394-397`, `barracks.cpp:125-141`): spawns the recruit inside a finished
  barracks, home set, on the list, condition drawn by `startCondition`.
- The scenario setup already does the same three things: `scenario_setup.cpp:111-152` (`addHouseWares`: store or
  barracks -> `addStoreWares`, else `addInputWares || addOutputWares`; `recruits` -> `placeRecruit` loop).

So the missing parts are all content-side: the 5-caps (input 5 for non-store/barracks/market/town hall, output slot cap
5 minus current), the in-before-out priority, carrying the amounts from the parser to `populateWorld`, and the recruit
command. No sim change, no save, no format version (the mission result is not saved; `World` state holds the result).

## 3. Minimal change (recommendation)

1. `original_map.hpp` `MissionHouse`: add `std::array<std::uint16_t, sim::kWareCount> input{}, output{};` (by ware id,
   like `stock`) and `std::uint8_t recruits = 0;` (comment per CLAUDE.md: Remake-clamped values; `operator==` is
   defaulted, so tests comparing houses keep working).
2. `mission_terrain.cpp`: in `addWareToLast`, after the store/barracks branch: if the house type's `inputs` hold the ware
   key -> `input[ware] = min(input + clamp, cap)` with `cap = 5` (65535 for `accepts != None` types, market, town hall:
   check the market/town hall flag as `acceptsWares` does) and the amount rule; else if `outputs` hold it and
   `output < 5` -> add `min(count, 5 - output)`. Add `ADD_UNIT_TO_LAST` to the dispatch: if `m_lastHouse` is a house
   with `accepts == Arms` (barracks) and param 0 equals the recruit's `scriptUnitId` -> `++recruits` (saturating at 255);
   else a `warn(...)` like `SET_HOUSE`. Remake's error branches are script errors only; ours may use `warn`.
3. `original_map.cpp populateWorld`: in the house loop after the stock loop, call `world.addInputWares` /
   `addOutputWares` for non-zero entries and `world.placeRecruit` `recruits` times (same order as Remake, command order
   within a house; recruits spawn units, so RNG order matters for determinism: keep a fixed order, house loop order).
   A failed `placeRecruit` (pool full) counts in `PopulateFailures`: add a field or fold into `units` (check
   `PopulateFailures` at `original_map.hpp`, ~330 lines file).
4. Header docs: update the `ADD_WARE_TO_LAST` comment at `mission_terrain.cpp:325-328`, `original_map.hpp:49`, and the
   `populateWorld` contract (`original_map.hpp:314-318`).

## 4. Scenario vocabulary (ADR-0017)

None is missing. Mission scripts are not scenario files: the importer is checked by C++ tests of script text
(`tests/content/mission_houses_test.cpp`, e.g. `:405-438`, the `ADD_WEAPON and ADD_WARE_TO_LAST` case), which fits
CLAUDE.md's "parsers and data formats" class. The sim behaviour (ware in slot, recruit inside) is already covered in
scenario vocabulary: `houses[].wares` and `houses[].recruits` (`README.md`, `scenario_setup.cpp:118-143`) and house
condition `recruits` (`scenario_expect_table.cpp:1033-1036`). Critical test to add (extend `mission_houses_test.cpp`,
pattern of lines 405-438): script `!SET_HOUSE <farm> ... !ADD_WARE_TO_LAST <corn> 99 ...`, a house with input and
output slots (cap 5, input wins over output, store/barracks 65535), `!SET_HOUSE <barracks> !ADD_UNIT_TO_LAST 13 x3`
-> `recruits == 3`, `populateWorld` puts them in, a non-barracks gets none. One TEST_CASE ~55 lines; a second
check that the same world saves and loads is already a common scenario check and unnecessary here.

Verified existing test excerpt (`tests/content/mission_houses_test.cpp:412-438`) shows the helper names to reuse:
`load(flatMap(), "<script>")`, `result.map->houses[i].stock`, `kr::sim::World world(result.map->terrain, kSeed,
houseTypes(), {}, {}, {}, {}, {}, wareTable())`, `kr::content::populateWorld(world, *result.map, &ids)`. Note that world
there is built without `houseEconomy`, so `addInputWares` returns false (`world.cpp:308`: `house->type >=
m_houseEconomy.size()`): the new test must pass a house economy, as `tests/sim` tests do (the implementer finds the
fixture; unverified which helper in `tests/content` builds it).

## 5. Determinism and hash

- The new `recruits` spawn units via `placeRecruit` -> `startCondition(recruit)` (a drawn value): they enter the
  RNG stream in house-loop order, which is the command order of the file. State hash of every campaign mission with a
  barracks and `ADD_UNIT_TO_LAST`, or a farm with `ADD_WARE_TO_LAST`, changes by design: expect golden-hash updates in
  `tests/content/mission_determinism_test.cpp` and `original_map_test.cpp:920-938` (TSK01 case asserts the barracks
  stays empty; it remains true only if TSK01 has no `ADD_UNIT_TO_LAST` for its barracks; check).
- The importer output is not saved. No save/format version change.

## 6. Measured reads and writes (lines)

| File | Read | Write |
|---|---|---|
| `src/content/src/mission_terrain.cpp` (936) | 140-260, 300-375, 480-495 (~240, partly excerpted) | ~50 |
| `src/content/include/kr/content/original_map.hpp` (330) | 40-55, 262-330 (~85) | ~12 |
| `src/content/src/original_map.cpp` (593) | 512-560 (~50) | ~20 |
| `src/sim/src/world.cpp` | 290-340 (excerpted in 2, ~50 if re-read) | 0 |
| `tests/content/mission_houses_test.cpp` | 1-60 (fixtures) + 373-438 (~125) | ~60 |
| **Total** | **~400-450** | **~140** |

Unverified: Remake's `UNIT_TYPE_TO_OLD_ID` value for the recruit (inferred 13); whether the market and town hall in
our `HouseTypeDefinition` are expressible as "cap 65535" (use `market` flag at `house_types.hpp:152-155` and `accepts`);
the `PopulateFailures` struct layout; the house-economy fixture for the C++ test.
