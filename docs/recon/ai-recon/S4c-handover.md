# S4c handover (nothing implemented yet)

Branch `feat/ai-s4c-equip-feed` from `main` `f446246f`. The first agent spent its budget on reading; no code changed.
Read with this: `s4-mapping.md` sections 2-7 and the S4b addendum. Below are the findings that correct or complete
the mapping, then the remaining steps.

## Findings (correct the mapping)

1. **`OrderGroupFeed` already feeds the whole group.** `World::apply(OrderGroupFeed)` (`src/sim/src/group_order.cpp:516-532`)
   requests food for every member with `condition < rules.feedBelow` and no pending request. That is Remake's
   `OrderFood(aHungryOnly = False)` (`KM_UnitGroup.pas:1459-1469` loops all members; `KM_UnitWarrior.pas:290-297` keeps
   the `TROOPS_FEED_MAX` gate and the "already requested" gate). The mapping's "hungry members only" is wrong. The flag
   to add is therefore **`bool hungryOnly = false`**: with it, only members with `condition <= rules.hungryBelow`
   (`hungryBelow` = 360 = `UNIT_MIN_CONDITION`; Remake uses `<=` here) ask. The AI sends `hungryOnly = !setup.noBuild`.
2. **The AI's feed does not clear offenders** (`OrderFood(False, ...)`, comment `KM_AIGeneral.pas:326` "since we could
   follow attacker"). Today apply always clears `offenders` and `pushbackCount`. Proposal: clear them only when
   `m_handControllers[hand] != HandController::Ai` (`group_order_gate.hpp:11-15`), or add a second flag. Small decision,
   list it under Deviations.
3. **Wire format.** `visitCommand` (`src/sim/src/command_visit.hpp:109-110`) encodes `OrderGroupFeed`; it is shared
   by the replay codec and the world save, and `worldSchemaFingerprint` covers every alternative
   (`world_save.cpp:78-80`). Adding the field: encode `ar.value(command.hungryOnly)`, bump
   `kWorldSaveVersion` 90 -> 91 and append the fingerprint row in `tests/sim/world_save_test.cpp:275` (the failing
   test prints it). Update `tests/sim/command_codec_test.cpp:84,185`. Scenario order `feed` (`scenario_order_table.cpp:342`)
   and `group_panel.cpp:157` keep the default.
4. **Feed rule** (`KM_AIGeneral.pas:317-327`): per own group (slot order) not in fight (`view.groupInFight`) with the
   group condition (members' condition sum `div` count, Remake `TKMUnitGroup.Condition`) `< hungryBelow` -> feed.
   Runs every cycle, before `fillDefencePositions`, no peace-time gate. Member conditions come from `forEachOwnUnit`
   (`Unit::condition`, `unit.group`).
5. **In-flight warriors need no saved list.** Remake removes a warrior from `fUnitsEquipOrdered` when it walks out
   (`KM_AIGeneral.pas:753-768`). The sim marks exactly that with `Unit::joinsGroupOnExit` (set in
   `barracks.cpp:60`, cleared in `joinGroupOnExit` `:144-147`); `forEachOwnUnit` already skips dead/dying. So
   in-flight = own units with `joinsGroupOnExit`, read each cycle; demand of its group type minus 1, floored at 0.
   Commands issued this cycle are applied next tick, long before the next cycle (27 ticks), so nothing double-counts.
   State v5 then holds only `lastIron`, `lastLeather` (u32), v4 accepted with both 0.
6. **Equip loop** (`KM_AIGeneral.pas:195-301`, read in full): exits: `maxSoldiers != -1 && armyCount >= maxSoldiers`;
   neither clock open; total demand 0. Barracks list: `FindHouse(htBarracks, i)` = complete own barracks in hand
   order (use `forEachOwnHouse`, slot order, `buildState == Done`, barracks type). Per barracks: draw `random(4)` up to
   10 times until demand of that group type > 0, else **break** (no later barracks). For each unit of the type's
   train order: while (iron unit and CanEquipIron, or leather unit and CanEquipLeather) and demand > 0 and under the
   cap: equip one, or break to the next unit type when it would fail. After an equip: iron unit (or army type 0)
   sets `lastIron = tick`; leather unit (or type 0) sets `lastLeather = tick`. `CanEquipIron = armyType != Leather &&
   tick >= lastIron + rateIron` (likewise leather, `!= Iron`). Rate 0 lets the loop run until demand or stock runs
   out, so the controller must predict success locally: count recruits and stock per barracks and spend them as it
   issues `EquipWarriors{house, type, 1}`. Army count = own living warriors (units with a group type, inside or out;
   count +1 per issued equip).
7. **Unit keys** (`assets_src/units/units.json:17-25`): train order melee `sword_fighter, axe_fighter, militia`;
   anti-horse `pikeman, lance_carrier`; ranged `crossbowman, bowman`; mounted `knight, scout`. Iron:
   `sword_fighter, crossbowman, pikeman, knight`. Group type order for `random(4)` = `data::UnitGroupType` order
   (check it matches Remake melee, anti-horse, ranged, mounted).
8. **RNG:** the `ai` module has no RNG yet. Design `enemy-ai.md:145-148`: new append-only `RngDomain::Ai`, subject =
   barracks house slot, up to 10 sequential draws from that stream. Find the sim RNG API (`RngDomain`) and how a
   controller could draw through `PlayerView` (a `random(domain subject, n)` read keyed by tick would keep the
   controller stateless); if that needs saved RNG state in the controller, it goes into state v5 too.

## PlayerView additions (S4c-0, `src/sim`, first commit)

`forEachOwnHouse` and `forEachOwnUnit` already give `House::recruits`, `House::stock`, `buildState`,
`Unit::condition`, `joinsGroupOnExit`, `group`. Missing:
- `bool isBarracks(EntityId<House>)` (World has `isBarracks(const House&)`, `world.hpp:924`),
- `bool barracksEquips(EntityId<House>, std::uint8_t unitType)` (the barracks type's `equips` list),
- `std::span<const std::uint8_t> equipCost(std::uint8_t unitType)` (`World::m_equipCosts`, `world.hpp:1470`, needs an
  accessor),
- unit-type lookup by key and group type: expose `const data::UnitTypeTable&` (rules data, not state),
- the condition rules (`hungryBelow`) from the same table's `rules`,
- the RNG draw of point 8.

## Steps left

1. S4c-0 PlayerView reads above (+ `OrderGroupFeed::hungryOnly`, save version 91, codec tests).
2. Controller: `feedGroups` before fill, `equipWarriors` after `launchAttacks` (`classic_controller.cpp:161-164`),
   state v5 (`kStateVersion` 4 -> 5, `:20`, v4 and v3 still read), header comments.
3. Scenarios (ADR-0017) per mapping section 6, rows 1-6; check the README vocabulary for AI-hand barracks stock and
   recruits, and an expectation for unit counts by type over time; add vocabulary first if missing.
4. Controller state v5 round trip and v4 accepted (tests/ai).
5. `tools/check.ps1`.

Owner's in-game check after it lands: a TPR mission with a stocked AI barracks (TPR12/TPR14, 750 per ware): the AI
equips about one warrior per 500 ticks (iron) / 1000 (leather) and its hungry groups walk to be fed.
