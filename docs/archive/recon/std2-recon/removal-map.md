# Mapa usunięcia trybów ruchu: zostaje tylko Standard2

Stan: `main` 7ec5db0. Zakres: usunąć `Standard`, `Alternative`, `Flow`, `Flow2`, flagę `--movement-mode`, `MovementMode`
jako stan świata. Zakresy linii pochodzą z odczytu (zweryfikowane), `~` oznacza szacunek z grepa. Mapa kodu
orientacyjnie: `movement-recon/code-map.md`, `flow-code-map.md`.

Fakt kluczowy: `World::groupRules()` (`src/sim/src/group_order.cpp:154-164`) w Standard2 zwraca `group` z movement.json
(`orderDoneEvery` 7) oraz `alternative = {}` i `flow = {}` (same zera). Wszystkie przełączniki `alternative.*`
(`swapStanding`, `shieldLeader`, `rowDepart`, `lanes`, `inexactTargets`, `leaderFinish`, `laneWidth`, `laneOffPenalty`)
i `flow.*` są w Standard2 martwe. Usunięcie ich gałęzi nie zmienia zachowania Standard2.

## 1. Lokalizacje (ścieżka:zakres — symbol — rola — zmiana)

### Do skasowania w całości
- `src/sim/src/flow_phase.cpp` (698 l.) — faza kroku Flow — usunąć; wpis w `src/sim/CMakeLists.txt:10`
- `src/sim/src/flow_field.cpp` (336 l.) i `include/kr/sim/flow_field.hpp` (94 l.) — pole/korytarz Flow — usunąć; `CMakeLists.txt:9`
- `src/sim/src/group_lanes.cpp` (161 l.) — `planGroupLanes`, `laneMaskFor`, tylko Alternative — usunąć; `CMakeLists.txt:14`
- tests: `flow_mode`, `flow_order`, `flow_field`, `flow_order_spec`, `flow_phase`, `flow_phase_spec`, `flow_field_spec`,
  `flow_swap`, `flow_done`, `flow_stranger`, `flow2_tswap` (`_test.cpp` w `tests/sim/`) — usunąć, wpisy
  `tests/CMakeLists.txt:80-90`. `flow2_tswap_test` jest wyłącznie Flow2 (linie 104-158), bez przypadku Standard2.
- `src/sim/include/kr/sim/movement_mode.hpp` (26 l.) — `MovementMode`, `isFlowMode` — usunąć na końcu

### Pliki współdzielone (usuń gałąź, zostaw ścieżkę Standard2)
- `src/sim/src/group_order.cpp`:
  - 86-94 `reservedTile`, 96-~130 `planRowDeparture` — pomocnicze Alternative — usunąć
  - 154-164 `groupRules()` — usunąć; `EffectiveGroupRules` zastąpić `m_unitDefinitions.group`
  - 237-241 `orderGroupFormation`: blok `rowDepart` — usunąć (zmienna `standing` też)
  - 327-331, 386-388, 525-529, 1159-1161 — `flowRoute/flowBest*` clear — usunąć
  - 344-354, 402-408, 735-741 — inicjalizatory `departTick/progressTick/lastEntered*/detour*` — usunąć pola
  - 542-552 — `lanes` i `planFlowRoute` w `issueGroupWalk` — usunąć
  - 555-592 `assignGroupSlots` — zostaje jako Standard (`logicalTile`, `exactAssignmentMax`); usunąć `flow`, `flowStart*`, `reserveSlotTiles`, `inexactTargets`
  - 594-625 `planFlowRoute` — usunąć
  - 627-659 `groupMembersChanged` — w Standard2 sam `clear()` i `return`; usunąć wraz z wywołaniem `unit_death.cpp:165`
  - 661-~715 `reserveSlotTiles` — usunąć; 730 `reservedTile(...).value_or(slot)` -> `slot`
  - 723, 759 `departTick` — usunąć; 853-857, 880-882, 894-904 `takeOrders` — zostaje gałąź `true`; usunąć `completeFlowSteps/updateFlowGroup/checkFlowOrderDone`
  - 981-985 `isFlowMode` return — usunąć
  - 1038-1080 `checkOrderDone`: `leaderFinish/leaderExtraCorrections` (1051-1058, 1077-1080) — usunąć
  - 1098-~1165 `checkFlowOrderDone` — usunąć
- `src/sim/src/unit_interaction.cpp`:
  - 139-173 `shieldedLeader`, `swapWithStanding` — usunąć; zostaje `groupOnSlot` (127-137) i `tradeTargetsWithStanding` (175-202)
  - 309-316 — pomijanie wierszy dla `kFlow` — usunąć
  - 407-409 `flowGroupmates` w `tryPush` — usunąć; 410-440: `if (Standard2 && trade)` -> bez warunku trybu; usunąć `alternative`, `swap`, `shieldLeader`, `swapStanding`
  - 475-481 `waitForGoal` w `tryExchange` — usunąć
  - 801-803 `flowGroupmates` — usunąć; 822, 838-839 `getOutOfTheWay`: `shield`, `flowGroupmates` — usunąć
- `src/sim/src/unit_walk.cpp:131-137` `laneMaskFor`/`offLane` -> `nullptr`/`0` (lub usunąć pola `RouteQuery`); 330-378 gałęzie `flow` (`kFlow`, `flowGroupmates`) — usunąć
- `src/sim/src/unit_death.cpp:161-170` — zostaje `assignGroupSlots(*group, rules)`; usunąć warunek i `reservations.clear()`
- `src/sim/src/group_combat.cpp:136` `|| isFlowMode` — usunąć; 177 `departTick = 0` — usunąć
- `src/sim/src/pathfinder.cpp:71` `departTick <= tick` -> `pending != None`; 186 oraz `pathfinder.hpp:91-115` `LaneMask`, `lane`, `offLane` — usunąć (tylko Alternative)
- `src/sim/src/world.cpp`: 119-126 `memberFlowOnMap`, 154-156 walidacja `reservations/lane/flowRoute/flowStart*` (+ `laneOnMap`) — usunąć; 195-198 konstruktor (parametr i `m_movementMode`); 205 `m_flowFields.clear()`; 311-315 inicjalizator Group; 563-564 bajt trybu w `visitFields`
- `src/sim/include/kr/sim/world.hpp`: 67-70 (parametr), 104 (`movementMode()`), 108 (`groupRules`), 240-245 (`flowField`), 351-353, 411-444 (flow/lane/reserve), 537-538, 593, 606-634 (`m_flowFields`, `m_laneMask`, `LaneCache`) — usunąć
- `src/sim/include/kr/sim/group.hpp`: 35-43 `EffectiveGroupRules`; 45-51 `SlotReservation`; 58-62 stałe; 80-104 pola `reservations`, `lane*`, `flow*`; 156-200 ich `visit`. Do sprawdzenia: `leaderCorrections` (Alternative; użyte w group_order.cpp 541, 649, 1079)
- `src/sim/include/kr/sim/unit.hpp`: 52-57 `alternative`, `flow` w `UnitDefinitions`; 130-131 `kFlow` (`kKnownFlags`); 312-323 + `visit` 363-372 pola `departTick` i flow
- `src/sim/src/world_save.cpp`, `command_codec.cpp`, `world_event.hpp` — trafienia to tylko słowo „Alternative" (warianty); bez zmian

### Dane i parsery
- `assets_src/units/movement.json:26-49` — sekcje `alternative`, `flow` — usunąć (zostaje `group`, 16-24)
- `src/data/include/kr/data/movement_rules.hpp:95-124, 135-136` — `AlternativeRules`, `FlowRules`, pola w `MovementRules`
- `src/data/src/movement_rules.cpp:156-~200` `readAlternative`, `readFlow`; 242-243 wywołania
- `tests/data/movement_rules_test.cpp` — nie czytane; przypadki o `alternative`/`flow` usunąć
- `tests/sim/combat_life_anchor_test.cpp:102`, `combat_fight_test.cpp:131` — `definitions.alternative = ...` — usunąć wiersz

### CLI i gra
- `src/game/include/kr/game/application.hpp:56-58` pole opcji, `:80` usage — usunąć
- `src/game/src/application.cpp`: 116-145 (nazwa trybu w HUD, pole), 369-370 (kopiowanie reguł), 582-589 (`buildWorld`), 677, 914-927 (parsowanie flagi), 990 — usunąć. Po zmianie `--movement-mode` jest nieznanym argumentem (błąd parsera)
- `tests/game/command_line_test.cpp:230-235` — usunąć asercje; dodać, że flaga jest odrzucana
- `README.md:66` — usunąć opis flagi
- `src/game/src/group_march.cpp`, `src/sim/src/formation_assignment.cpp` — brak trafień; niezależne od trybu (`assignMembersToSlots` używane przez Standard2), zostają

### Zapis (`world_save.hpp:20`, `kWorldSaveVersion = 17`)
Zmiana układu `World::visit` (bajt trybu, `reservations`, `lane*`, `flow*`, `departTick`, pola flow w `MemberOrderTask`)
= podbicie do 18; historia wersji siedzi w `tests/sim/world_save_test.cpp` (nie czytane): dopisać wpis, odcisk
`worldSchemaFingerprint()` zmieni się. Testy zapisu: 77 (`definitions.alternative`), 115-147 (`makeWorld/fixtureWorld` z trybem),
254-277 (Alternative round-trip, `movementMode()`), 541-639 (Flow) — usunąć lub przerobić na zapis bez trybu.
Bez migracji (komentarz `world_save.hpp:25`).

### Harness
`docs/archive/recon/movement-recon/harness/` (harness.cpp, 11 trafień; skrypty py/sh/ps1) jest samodzielny, poza CMake: zostaje
jako historyczny, bez zmian.

## 2. Co Standard2 musi zachować
- Ścieżka `Standard` w `tryPush`/`getOutOfTheWay`/`checkOrderDone`/`assignGroupSlots`/`updateGroups` (pętla zamówień i `takeMemberOrder`)
- `groupOnSlot` + `tradeTargetsWithStanding` (unit_interaction.cpp:127-137, 175-202), `PendingOrder::Walk`, `orderMember`
- `assignMembersToSlots` (formation_assignment), `pushbackLimit`, `group.orderDoneEvery` = 7 z sekcji `group`
- Z `Alternative`/`Flow` nic: martwe dla Standard2, bo jej reguły to zera. Zachowanie obserwowalne się nie zmienia.
- Uwaga: `tradeTargetsWithStanding` nie ma dziś żadnego testu (jedyne testy trade są Flow2). Dodać 1-2 przypadki + hash determinizmu.

## 3. Rozmiar i podział na wycinki (łącznie ok. -3100 linii, +80)
Skasowane pliki: 1289 l. (src) + ok. 1100 l. testów flow*. Edycje: group_order.cpp ~-350, unit_interaction.cpp ~-90,
world.hpp/world.cpp ~-110, group.hpp/unit.hpp ~-90, application.cpp ~-35, reszta po <30. `group_order_test.cpp`:
17 przypadków z `MovementMode::Alternative` (linie 309-1732) do usunięcia, reszta używa domyślnego Standard i może zmienić wynik w Standard2.

| Wycinek | Zakres | Zależność |
|---|---|---|
| A | Flaga CLI, `World` bez `MovementMode` (zawsze Standard2), `buildWorld`, HUD, README, command_line_test; martwe gałęzie zostają za stałą | brak, buduje się |
| B | Kasacja Flow: flow_*.cpp/hpp, 11 testów, `kFlow`, `FlowRules`, flow w `Group`/`MemberOrderTask`, zapis v18 | po A |
| C | Kasacja Alternative: group_lanes.cpp, `LaneMask`, `AlternativeRules`, `departTick`, `leaderCorrections`, `swapWithStanding`, movement.json, testy Alternative | po A, niezależne od B (obie dotykają zapisu: podbić wersję raz, w późniejszym) |
| D | `EffectiveGroupRules` -> `GroupRules`, usunięcie `movement_mode.hpp`, test Standard2, naprawa `group_order_test` | po B i C |

Rekomendacja: A, potem B i C kolejno, D. Podbicie zapisu do 18 raz, w C lub D.

## 4. Dokumenty (tylko lista)
- ADR-0012 (Alternative) -> Superseded/Historical (notatka: tryb usunięty, historia gita); ADR-0013 (Flow) -> to samo
- `docs/design/deviations.md` #25, #26 -> wycofane (odstępstwo usunięte wraz z kodem); Standard2 nie jest odstępstwem, jeśli nie zmienia tego, co widzi gracz — decyzja użytkownika
- `alt-movement-mode.md`, `alt-movement-v2.md`, `reviews/alt-movement-*.md`, `movement-recon/` (w tym `code-map.md`, `flow-code-map.md`, `proving-ground.md`, harness) -> historyczne, bez edycji treści, nagłówek statusu
- `docs/roadmap.md` (2 trafienia) -> zaktualizować opis trybu; raporty sesji bez zmian
