# C8b: mapa kodu (ADR-0011 pkt 13: atak domu wręcz, `destroyHouse`)

Stan: `main` @ 788a76b, zapis v14 (`world_save.hpp:20`). Już jest: `RouteGoal` dom (`houseGoal`, `walkUnitTo(id, house, d100)`,
`unit_walk.cpp:62-95`), `AbandonWalkAction` + `abandonWalk` (`abandon_walk.cpp:10`), `Group::orderTileSet` (`group.hpp:117`),
`attackHouseRetry` (`movement_rules.hpp:73`), `healthPerResource` (`combat_rules.hpp:114`), tabela `maxHealth` (`house_types.hpp:94`).
Brak: `GroupOrder::AttackHouse`, `Group::targetHouse`, `PendingOrder::AttackHouse`, pola fazy w `MemberOrderTask`, komenda,
zdarzenia domu (`world_event.hpp:58` zna tylko UnitDied, UnitRemoved, GroupDied, MeleeStrike, RangedAim). Ścieżki względem `src/sim/`.

## Miejsca zmian

- src/world.cpp:367-372 — `World::damageHouse` — dziś goła `damage += amount`, bez klamry, zdarzenia, zniszczenia — `min(damage+n, maxHealth)`, `HouseDamaged`, zdrowie 0 → `destroyHouse`
- src/world.cpp (nowa funkcja obok l. 350) — `destroyHouse(id, hand)` — usuwa dom — `m_houses.kill`, `setTileLock(None)` na kaflach planu (`forEachPlanTile`, l. 29, anonimowy ns), `m_passability.update(planRect)` + `++m_passabilityEpoch` jak l. 344-346, `HouseDestroyed`; sprzątanie jednostek: patrz przypis 1
- src/animal_steer.cpp:156-160 — `sweepUnits` — sweep pul — dopisać `m_houses.sweep()` (dziś brak: Dying dom nigdy nie zwolniony)
- include/kr/sim/world_event.hpp:58 — `WorldEvent` variant — dopisać na końcu `HouseDamaged`, `HouseDestroyed{house,type,owner,byHand,tiles}`, `HouseStruck`
- include/kr/sim/world.hpp:117,256 — `houseAt`, `damageHouse` — deklaracje; dodać `destroyHouse`, `orderGroupAttackHouse`, `issueGroupAttackHouse`, `apply(hand, OrderGroupAttackHouse)`, krok fazy domu
- include/kr/sim/command.hpp:59-67 — `Command` variant — dopisać `OrderGroupAttackHouse{group, house}` na końcu (indeks 7); forward `struct House;`
- src/command_codec.cpp:59-63 — `visitCommand` — nowa gałąź `if constexpr`, bez niej `static_assert` (l. 63) zatrzyma build; `kMinEncodedCommandBytes=10` bez zmiany; testy `tests/sim/command_codec_test.cpp`
- src/world.cpp:23-25 — `kIsGroupOrder` — dopisać `OrderGroupAttackHouse`, inaczej `apply(c, dirty)` (l. 429) się nie skompiluje
- include/kr/sim/group.hpp:19,21-23,143,216-220 — `GroupOrder`, `isMarchOrder`, `visit` — dopisać `AttackHouse`=3 (NIE do `isMarchOrder`: bez szyku, patrz przypis 4), `Group::targetHouse` (`EntityId<House>`), poluzować `check(order <= ...)`, `check(targetHouse niepusty ⇒ order==AttackHouse)`; pole dopisać na końcu `visit` po `orderTileSet` (l. 223)
- src/world.cpp:299-320 — konstrukcja `Group` (pola jawne) — dopisać `targetHouse`, inaczej `-Wmissing-field-initializers`
- src/world.cpp:156-158 — `unitsMatchGroups` — walidacja slotów celów — dopisać `targetHouse.slot < houses.slotCount()` (potrzebny parametr `Pool<House>`; wołane l. 543)
- src/group_order.cpp:245-261, 264-284 — `orderGroupAttackUnit`, `issueGroupAttack` — wzorzec — nowa `orderGroupAttackHouse` (żywy wrogi dom: `m_houses.isAlive`, `m_houses.get(id)->owner` przez `isEnemy`; odrzuca też grupę dystansową do C10?) i `issueGroupAttackHouse`: `order=AttackHouse`, `orderTileSet=false`, `targetHouse`, wszyscy członkowie od razu bez `issueGroupWalk`
- src/group_order.cpp:326-331 — `apply(hand, OrderGroupAttackUnit)` — wzorzec bramki `mayOrderGroup` — nowe `apply`
- src/group_order.cpp:535-562 — `orderMember` — buduje `MemberOrderTask` (pola jawne) — nowe pola zadania muszą tu mieć wartości; dla domu osobna ścieżka ustawiająca `pending=AttackHouse`
- include/kr/sim/unit.hpp:274,277-330 — `PendingOrder`, `MemberOrderTask`, `visit` — dopisać `AttackHouse` do `PendingOrder`; pola `current`, `targetHouse`, `houseAttackPhase` (u8, 0xFF=brak), `stayTicks`/pomocnicze; `check(houseAttackPhase != 0xFF ⇔ current==AttackHouse ∧ targetHouse niepusty)`; dopisać na końcu `visit`
- src/group_order.cpp:569-612 — `takeMemberOrder` — jedyny hak przejęcia rozkazu — gałąź `pending==AttackHouse`: ten sam dom w `current` → nic; inaczej `abandonWalk` (poza wymianą/popchnięciem), po `canInterruptAction` faza 0, `orderTile=tile`
- src/unit_walk.cpp:183-261 — `updateUnit` — kolejność: akcja → ruch → zadanie; brak kroku zadania `MemberOrderTask` — dodać krok fazy domu (nowy plik `src/house_attack.cpp`, jak combat.md C8) po bloku akcji (l. 241), przed `vanishing`
- src/combat_policy.cpp:42 — `canInterruptAction` — dla zablokowanych postojów faz 1-4 (`StayAction.locked=true`) bez zmiany; `StayAction{ticksLeft=max(N,1)}` (0 = bez końca, l. 85)
- src/group_order.cpp:615-664 — `updateGroups` — l. 656-664 wybór `followTarget`/`checkOrderDone` co `orderDoneEvery`; dla `AttackHouse` nowa gałąź `checkHouseAttack` (co 7: dom nieżywy/sojuszniczy → `order=None`, `NoTask`) + `houseAttackRetry` (#18)
- src/group_order.cpp:680-695 — `orderRepeat` — `switch (group.order)` bez `default` — dopisać `case AttackHouse` (ponowny atak, gdy dom żyje i wrogi, bez `offenders.clear()`)
- src/group_order.cpp:203-214 — `orderGroupHalt` — `here = order != None || !orderTileSet` — już pokrywa `AttackHouse`; bez zmiany
- src/group_order.cpp:781-783, 848 — `checkOrderDone`, drugi `!= WalkTo` — przepuszczają `AttackHouse` jak `None`; bez zmiany
- src/unit_interaction.cpp:132 — `!isMarchOrder` — wyjątek wymiany; `AttackHouse` przepuszczony jak `None`, świadomie
- include/kr/sim/world_save.hpp:20 + tests/sim/world_save_test.cpp (tabela `kSaveVersions`) — wersja — v15 + wiersz z odciskiem
- src/world.cpp:546-551 — odczyt: `walk->house` ma wskazywać `m_houses.get(...) != nullptr` — dopisać walidację `MemberOrderTask::targetHouse` i niezmiennika fazy

## Przypisy

1. **`destroyHouse` musi przerwać marsze z `WalkAction::house`** (`unit.hpp:178,189`; odczyt `world.cpp:548-549` odrzuca zapis, gdy
   `get(house)` daje nullptr, a po `sweep` generacja slotu rośnie). W samym `destroyHouse` iterować `m_units.forEach` i dla każdej
   jednostki: `WalkAction` z `house==id` → `house={}` i `distance100=kNoGoal`/marsz kończony (porzucenie przez `unit.action=StayAction`
   tylko gdy `!isStepping`, inaczej `AbandonWalkAction`; `walkGoal` `unit_interaction.cpp:561` robi fallback tylko dla nieistniejącego domu w trasie);
   `MemberOrderTask` z `targetHouse==id` → `houseAttackPhase=0xFF`, `current=Walk`, `pending=None`; `Group::targetHouse==id` → sprzątnie 7-tickowa kontrola (stąd zapis między tickami może mieć grupę z martwym `targetHouse`, więc walidacja tylko slotu, jak `targetUnit`). Dom `Dying` nadal się rozwiązuje przez `get()` do sweepu (`pool.hpp:58`), użyć `isAlive`.
2. **`houseAttackPhase`**: niezmiennik `!= 0xFF ⇔ current==AttackHouse ∧ targetHouse ważny` sprawdzany przy odczycie; "ważny" = `m_houses.get(..) != nullptr` w stanie zapisanym po sweepie (brak Dying). Każda ścieżka kończąca zadanie (cywil, zniszczenie, nowy rozkaz, śmierć) musi zerować fazę razem z `current`.
3. **`houseAt`** (`world.cpp:350`): wyszukiwanie po kaflu przez przegląd wszystkich domów, O(domy × 9×9). C8b go nie potrzebuje: komenda niesie `EntityId<House>`, odległość liczy `houseCells`/`nearestCellDistance2` (`pathfinder.hpp:35`). Przydatny tylko dla `game` (PPM na dom); nie dodawać indeksu w C8b.
4. **Bez szyku**: `AttackHouse` poza `isMarchOrder` (`group.hpp:21`) i poza `lanes/flow` (`flow_phase.cpp:660,681`, `group_lanes.cpp:96`, wszystkie przepuszczają inne rozkazy jak `None`); w trybie Flow `takeOrders=false` (`group_order.cpp:620`): atak domu w Flow wymaga decyzji (odrzucić komendę lub zignorować). Nieweryfikowane głębiej.
5. **`destroyHouse` woła się z `updateProjectiles`** (przed pętlą komend), więc `TerrainDirty dirty` (`world.cpp:422`) jest jeszcze lokalne: jak `insertBuiltHouse` aktualizować passability od razu; `m_lastTerrainDirty` ustawia dopiero koniec ticku (dom znika z renderu przez zdarzenie/`houses()`, nie przez dirty; do sprawdzenia).
6. **Nie sprawdzono**: skąd `World` bierze `maxHealth` (`house_types.hpp:94` ma tabelę, nie znaleziono pola w `World`); nazwę wartości `TileLock` "brak" (`setTileLock`); `fightEnemy`/`Fight` przerywające zadanie (E14 "Przerwanie").

## Wycinki (≤ ~120 linii prod.)

1. **C8b-1 (~100)**: `destroyHouse` + pełne `damageHouse` + `m_houses.sweep` + 3 zdarzenia + czyszczenie marszów/zadań (przyp. 1). Zapis: bez zmiany układu (zdarzenia nie są stanem), ale potrzebne `targetHouse` nie istnieje jeszcze.
2. **C8b-2 (~110)**: komenda + kodek + `kIsGroupOrder` + `apply` + `GroupOrder::AttackHouse` + `Group::targetHouse` + `PendingOrder::AttackHouse` + pola `MemberOrderTask` + `visit`/walidacja + **v15** + `orderRepeat` + kontrola co 7 (nieżywy → `None`) + `takeMemberOrder`.
3. **C8b-3 (~120)**: `house_attack.cpp`: fazy 0-4 melee (marsz do r=1 przez `walkUnitTo(id, house, d100)`, `Stay` zablokowane `max(N,1)`, `damageHouse(2)`, `HouseStruck`), przerwanie przez wroga-wojownika, odnowienie zadań #18 co 7.

Wspólne z C7b (atak łuczników na jednostkę): `group_order.cpp` (orderRepeat, takeMemberOrder, updateGroups), `world.hpp`, `command.hpp`, `command_codec.cpp`, `world.cpp` (`kIsGroupOrder`, konstrukcja `Group`, `unitsMatchGroups`), `group.hpp`, `unit.hpp` (`MemberOrderTask`), `world_save.hpp` + `world_save_test.cpp` (v15 jeden na gałąź), `combat_fight.cpp` (`fightEnemy` przerywa zadanie). Przydzielić C8b-2 i C7b jednemu wycinkowi naraz; C8b-1 (`world.cpp`, `animal_steer.cpp`, `world_event.hpp`) i C8b-3 (`house_attack.cpp`, `unit_walk.cpp`) są niezależne od C7b.
