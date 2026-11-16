Commit c16c32d

# G5 slice 24 mapping: barracks ware accept flags and the recruit-accept toggle (D8, D7)

## Verdict

Slice 23's `House::notAccept` (`std::array<bool, kWareCount>`, `house.hpp:179`) can serve the barracks as is: the barracks
keeps its stock by ware id in the same arrays (`placed->stock[ware]`, `game/house_panel.cpp:284-294`), and `kWareCount` is
28 whereas Remake's barracks array covers only the 11 warfare wares. Needed: one new `House` bool (`notAcceptRecruit`),
the barracks branch of `openDemand` (`world.cpp:852-854`), the `refused` check in `deliver.cpp:177`, a type gate in
`apply` and the world validity check (`world.cpp:143`), inheritance at activation, and the page (cells already exist,
no click path yet). Save version is 64 now (`world_save.hpp:20`), so this slice is 65 with a new row in
`tests/sim/world_save_test.cpp` `kSaveVersions`. The recruit part is mostly new: today the sim has no en-route check for a
recruit walking to a barracks (see 3). I could not run git (no shell): the slice 23 diff was read as the current code,
not as `git show 91c4099`.

## 1. Observable Remake facts (reference r16397 behaviour; paths in `D:\Projekty\kam_remake_ref`)

Our research only has one-liners (`docs/research/kam-remake/economy-g5-house-panel.md:20,61`: recruits refused skip in
`FindEmptyHouse`; barracks accepts only warfare and not `NotAcceptFlag`). Rest from Remake:

- **Observable, ware cell** `src/gui/pages_game/KM_GUIGameHouse.pas:470-490`: cell i of 11 at dX = ((i-1) mod 6)*31,
  dY = 8 + ((i-1) div 6)*42, 28x38 flat button, hint `TX_HOUSE_STORE_BARRACKS_WARE_HINT` (1602, "%s|use LMB to block
  delivery / RMB to block take out ... Shift to apply it to all wares"). Red triangle: `TKMImage(.., dX+16, dY, 12, 12, 49)`,
  `Hitable := False`, hint `TX_HOUSE_DELIVERY_PROHIBITED_HINT` (1259). Orange take-out 676 at (dX, dY): out of scope.
  Our layout already matches the cells (`ui/house_panel.cpp:111-119`, step 31, 28x38).
- **Observable, recruit cell** `KM_GUIGameHouse.pas:492-503`: dX = (11 mod 6)*31 = 155, dY = 8 + (11 div 6)*42 = 50 (our
  `kBarracksRecruitBox{155, top+50, 28, 38}` equals it). Same flat button, icon = recruit unit's GUI icon, hint = unit name.
  Triangle: sprite 49 at (dX+16, dY), non-hitable, hint `TX_HOUSE_BARRACKS_NOT_ACCEPT_RECRUIT_HINT` (1261, "Recruit is
  not allowed to enter Barracks", `KM_TextIDs.inc:1471`). So the recruit toggle is the cell's own click plus the same
  red triangle sprite 49 (no separate button, no new icon). The recruit cell is always drawn pressed (`:1264`).
- **Observable, clicks** `KM_GUIGameHouse.pas:1496-1537` (`House_BarracksItemClickShift`): left on a ware: toggle its
  flag; Shift + left: `ToggleNotAcceptAllFlag` (all wares set to `not Flag[clicked]`, `KM_HouseBarracks.pas:259-271`);
  left on the recruit cell: toggle the recruit flag, Shift + left the same (Shift does nothing more); right (take-out,
  out of scope) ignored on the recruit cell. Flags are commands, synced (`KM_GameInputProcess.pas:1038-1042`).
- **Observable, ware refusal** `KM_HouseBarracks.pas:297-302`: `ShouldAbandonDeliveryTo = inherited or ware not warfare or
  NotAcceptFlag[ware]`, same hook as store and Closed mode; the store research 2.3, 2.4 behaviour applies (stock stays,
  carried piece redirected).
- **Observable, recruits refused** `src/houses/KM_HouseCollection.pas:255-258` (`FindEmptyHouse`): a barracks with
  `DeliveryMode <> dmDelivery` or `NotAcceptRecruitFlag` is skipped; applies to school graduates and any homeless recruit.
  `src/units/KM_Units.pas:542-598` (`TKMSettledUnit`, each update): a unit whose home is a barracks with the flag set and
  which is not dying or dismissed: if it is walking outside (not exchanging), the walk is abandoned and the home pointer
  cleaned (it becomes homeless and seeks anew); if outside with no task, home cleaned; if inside, nothing happens
  (`:588-589` "Recruits should not go out of Barracks"). So recruits already in the barracks stay and still count; those on
  the way turn back. The delivery mode does NOT cancel en-route recruits there (only the flag does).
- **Observable, save and inheritance** `KM_HouseBarracks.pas:97-99,432-434`: both the ware array and the recruit flag are
  saved. `:122-140` (`Activate`): a new barracks copies ware flags (and take-out flags) AND `NotAcceptRecruitFlag` from
  the hand's first barracks `FindHouse(htBarracks, 1)` that is not destroyed, once.
- **Internal**: Remake's flag is a toggle (`ToggleAcceptRecruits`); scripting can set it (`KM_ScriptingActions.pas:3688`).

Not found: whether Remake hides the triangle at count 0 (not tested in `:1257`: always shown with the flag), and whether a
non-owner sees the barracks page (our page is owner only anyway, `game/house_panel.cpp:262`).

## 2. What slice 23 left for the barracks to reuse

- Flag read in `openDemand` (`world.cpp:848-854`): store branch returns 0 for `notAccept[ware]`; the barracks branch is the
  next lines and gives `isArmsWare ? kUnlimitedDemand : 0`. Change to
  `isArmsWare(...) && !house->notAccept[ware] ? kUnlimitedDemand : 0`. That covers `logistics.cpp:135`, `findBetterTarget`
  (new target), `takeOrderFrom`, `openDelivery`, and `findNewTarget` round 0 (non-store targets call `openDemand`,
  `delivery_target.cpp:~66`). The old target in `findBetterTarget` skips `openDemand` (`:136`), as for the store (slice 23
  handled it however it did there; check the same line).
- Walk and door check, `deliver.cpp:177-181`: `refused` is store-only (`isStore(...) && found->notAccept[...]`). Generalise
  to `(isStore || isBarracks) && notAccept`. The comment there says the any-store fallback never picks a refusing store:
  the barracks is never a fallback target (barracks is not a store, `findNewTarget` rounds are by `isStore`), so no round
  change. Barracks stock arrives at the door through the same hand-over.
- `apply(SetStoreAccept)` `world.cpp:1133-1146`: gate `isStore(...)` only; sets `m_logisticsDirty`. With `all` it fills
  all 28 entries, harmless for the store; for the barracks `all` should touch only arms wares (or all, since non-arms never
  read; but the panel reads only arms, and the hash differs from Remake in no visible way). Recommend fill only arms
  wares for a barracks so state stays minimal.
- Inheritance `world.cpp:672-682`: store only, copies from any other alive store of the owner by slot order (also a
  site, a small flaw: `isStore` does not check `buildState`). Barracks: same pattern, first other barracks of the owner,
  copy `notAccept` and the recruit flag. `isBarracks` is `World::isBarracks` (`world.hpp:724`), free function `sim::isBarracks`
  used at `world.cpp:852`.
- Validity `world.cpp:143`: `isStore(types, house) || none(house.notAccept)` -> also `isBarracks`; add
  `notAcceptRecruit` only on a barracks.
- Panel: `ui::StoreCell` has `notAccept`; the barracks page uses `BarracksWare` (`ui/house_panel.hpp:88-93`: icon, counter,
  hint, pressed) with no flag and no ware id. Slice 23's `HouseAction::StoreWare` with slot = ware id is the shape; here
  `page.wares[i]` is the i-th Arms ware, so the slot is a cell index and the game must map it to a ware id (filter by
  `WareGroup::Arms` as `game/house_panel.cpp:287-301` does) or `BarracksWare` gets a `ware` field.
- Game input `game_input.cpp:288-299` (`StoreWare` branch): `.accept = house->notAccept[click.slot]` (absolute state),
  left only, `.all = click.shift`; copy for `BarracksWare` plus a recruit branch.

## 3. Barracks specifics in our code

- Barracks page cells: `ui/house_panel.cpp:201-220` (`addBarracksCell` makes panel, flat bevel, icon at (1,1), counter
  label; `m_barracksWares[11]`, `m_barracksRecruitCell`), applied `:436-465` (`recruit` icon from `page.recruitIcon`),
  `actionOf` `:628-635` has only previous/equip/next, so no click on a ware or recruit cell returns an action yet; the
  triangle goes where slice 23 put `cell.refused` (`:49`, `:601`), at (16, 0) of the cell, not (20, 0).
- Model `game/house_panel.cpp:278-323`: `page.wares` from Arms group in ware id order; `recruitHint` "N <unit name>".
  Add `notAccept` per ware, `recruitRefused`, and hints 1259 / 1261 / (1602 for the cell hint is for the button when
  count 0; our cell hint is "N Title", empty at 0). Not verified that `LocalizedTexts` carries ids 1259, 1261, 1602.
- Recruit pick of a barracks, `citizen_home.cpp:113-159` (`seekHome`): D7 skip at `:131-135`
  (`(barracks || !trains.empty()) && house.deliveryMode != Delivery`). Add the recruit flag here:
  `barracks && house.notAcceptRecruit`. `hostsRecruit(house, unit.type)` (`world.cpp:1420`) says the unit is the
  barracks' resident type, so only recruits are affected (spec ST/D7 "a school or barracks").
- En-route and inside: `walkHome` (`citizen_home.cpp:164-185`) and `updateGoHome` (`:30-89`) never re-check the home.
  Remake turns an outside recruit back when the flag is set (`KM_Units.pas:542-598`). Needed here: in `updateGoHome`, for a
  unit with `GoHomeTask` phase Walk, home a barracks with the flag: `abandonWalk(id)` when walking (as `:53`), then clear
  `unit.home` and set the task to Seek. A recruit already inside stays (`homeLinkHolds`, `world.cpp:1433-1442`, unchanged).
  The D7 delivery-mode case has no such en-route rule in Remake nor in our code; do not add it.
- School graduates: no separate path; they get a task like any homeless unit and use `seekHome` (`school.cpp:167-171`,
  not read), so the seek skip covers them. They keep seeking every `kSeekEvery` ticks (`:157`).

## 4. Recommendation

1. **Ware flag command**: generalise `SetStoreAccept` rather than a second command. It already carries `house, ware,
   accept, all`, the gate only needs `isStore || isBarracks`, and the codec entry (`command_codec.cpp:131`) is unchanged
   (no rename: a rename touches codec, `kNeedsHand`, `world.hpp`, game input and the slice 23 tests; the name
   `SetStoreAccept` can stay with a comment, or rename to `SetHouseAccept` in one mechanical commit if the implementer
   prefers: the command index is unchanged so no format risk). Gate `ware` for a barracks: arms wares only
   (`isArmsWare`), else ignore.
2. **Recruit command**: a separate `SetBarracksRecruitAccept{house, accept}` (absolute, like slice 23, not a toggle),
   appended to the variant (`command.hpp:216-222`), codec entry, `kNeedsHand` (`world.cpp:43`), `apply` overload in
   `world.hpp:625` region, gate owner and `isBarracks`, then `m_logisticsDirty = true` is not needed. Not folded into
   `SetStoreAccept` (no ware; a magic ware id would break the `ware < kWareCount` codec check).
3. **State**: `bool notAcceptRecruit` in `House` after `notAccept`, visited last in `house.hpp` (`:275` region), save 65.
4. **Hash/tests**: fingerprint row 65; critical tests: a scenario or world test for save round trip and same-hash with
   flags set (`tests/sim/world_save_test.cpp`), plus a scenario "refuse ware at barracks" and "refuse recruits" if
   scenario vocabulary allows (ADR-0017; missing vocabulary is added first).

## Findings for the implementer

1. **Hint ids** 1259, 1261, 1602 not confirmed in `data::LocalizedTexts` (slice 23 had the same open item for 1259).
2. **Triangle position** differs from the store: barracks (dX+16, dY), store (dX+20, dY); both 12x12, sprite 49.
3. **Spec row 24 lists** `house.hpp, command.hpp, command_codec.cpp, game/house_panel.cpp`; the work also touches
   `world.cpp` (`openDemand`, apply, inheritance, validity), `deliver.cpp`, `citizen_home.cpp`, `game_input.cpp`,
   `ui/house_panel.{hpp,cpp}`; 220 lines is low with the en-route rule and tests.
4. **En-route recruit turn-back** is new behaviour (not in D7 today); it is Observable in Remake (`KM_Units.pas:544`), so
   it belongs to this slice or must be recorded as pending.
5. **Ware flags on a non-arms ware** never matter for a barracks (`openDemand` is 0 already).
6. **Inheritance** in Remake copies from the first barracks; our store code picks any other store by slot order,
   including an unfinished one: check `buildState` for both.
7. **Remake `all`** sets all warfare wares only; our array is 28 wide, so fill arms wares only for a barracks.
8. A refusing barracks never being a retarget fallback needs no change (barracks is not a store target in
   `findNewTarget`), unlike the store (slice 23 finding 3).
