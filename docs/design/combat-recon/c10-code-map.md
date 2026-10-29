# C10: mapa kodu (ADR-0011 pkt 14: szturm; także `dirNA` w S9 i test C10a)

Stan: `main` @ 7352e88, zapis v16 (`world_save.hpp:20`). Już jest: `StormRules` + `allows(groupType)` (`combat_rules.hpp:117`), `StepTicks.stormStraight/stormDiagonal`
(`movement_rules.hpp:155`), `meleeRules.stormSearchRange100` (`combat_rules.hpp:39`), `AbandonWalkAction` + `abandonWalk`, `takeMemberOrder` z gałęzią `AttackHouse`,
wzorzec komendy `OrderGroupAttackHouse`. Brak: `GroupOrder::Storm`, `PendingOrder::Storm`, `StormAction`, komenda, rodzaj w bramce, `src/storm.cpp`, wartość NA dla `faceDir`.
Ścieżki względem `src/sim/`. Zachowanie: `docs/research/kam-remake/combat-group.md` §3, `combat.md` E15 (C69-C74).

## Miejsca zmian

- include/kr/sim/unit.hpp:261 — `UnitAction` — dopisać `StormAction{delayLeft u8, stamina u8, tilesRun u8}` na końcu wariantu (indeks 5); `visit` z `ar.check`; `animationOf` = Walk (l. 397)
- include/kr/sim/unit.hpp:474 — `Unit::isBusy` — dopisać `StormAction` jako zablokowany (cały bieg, także opóźnienie; to daje S18 przez `canInterruptAction`, bez nowego przypadku, `combat_policy.hpp:53`)
- include/kr/sim/unit.hpp:277,283-363 — `PendingOrder`, `MemberOrderTask` — `PendingOrder::Storm`=4 (+ `check` l. 332), pole `stormDelay` (u8, opóźnienie rzędu z komendy) i `faceAny` (bool, S9 dirNA) na końcu `visit`
- include/kr/sim/group.hpp:20,148 — `GroupOrder` — `Storm`=4 (NIE do `isMarchOrder` l. 23: bez szyku), poluzować `check(order <= ...)`
- src/group_order.cpp:343-359, 661-677 — dwa agregaty `MemberOrderTask{...}` (jedyne) — nowe pola jawnie (`-Wmissing-field-initializers`); `faceAny` = `!group.orderFacing` w `orderMember`
- src/group_order.cpp:287-295 — pętla członków w `issueGroupAttack` — ustawić `faceAny=true` obok `exact=false` (atak zeruje `orderFacing`, `group.hpp:114`); tak samo w `issueGroupAttackHouse` (l. 343, wspólne z C9)
- src/combat_policy.cpp:63-70 — `rangedMaySearch` — S9: `order == nullptr || order->faceAny || faceDir == unit.direction`
- src/combat_fight.cpp:185 — `endFight` dystansowego — `direction = faceDir` tylko gdy `!faceAny` (inaczej łucznik odwraca się do kierunku, którego nie ma)
- include/kr/sim/group_order_gate.hpp:18-27, src/group_order_gate.cpp:5 — `GroupOrderContext`, `acceptsGroupOrder` — dopisać `OrderKind` (domyślnie `Move`) lub nową funkcję `acceptsStorm`; reguła: `context.stormGroup` (z `storm.allows(groupType)`) ∧ `!inFight` (melee w walce odrzuca; `ranged` nie dotyczy, bo odrzuca typ)
- src/group_order.cpp:389-402 — `groupOrderContext` — wypełnić `stormGroup` (ta sama ścieżka co `ranged`, `m_unitDefinitions.combat.storm`)
- include/kr/sim/command.hpp:65-75 — `Command` — `OrderGroupStorm{group}` na końcu (indeks 8, po AttackHouse)
- src/command_codec.cpp:62-65 — `visitCommand` — gałąź `OrderGroupStorm` (tylko `group`); bez niej `static_assert` l. 66; testy `tests/sim/command_codec_test.cpp`
- src/world.cpp:25 — `kIsGroupOrder` — dopisać `OrderGroupStorm`
- src/group_order.cpp:299-361 (wzorzec), 436-441 (`apply`) — `orderGroupStorm(id, source)`, `issueGroupStorm`, `apply(hand, OrderGroupStorm)` przez `mayOrderGroup` + bramkę Storm; rozkaz: `order=Storm`, `orderTileSet=false`, `orderFacing=false`, cele/napastnicy czyszczone (`offenders.clear()`, jak l. 308-310), członek `i`: `pending=Storm`, `stormDelay=(i / unitsPerRow)*rowDelay`
- src/group_order.cpp:685-714 — `takeMemberOrder` — gałąź `pending==Storm`: `StormAction` w ruchu → `pending=None` (ignoruje drugi szturm); marsz → `abandonWalk` jak l. 702; `canInterruptAction`; `endHouseAttack()`; `action = StormAction{delayLeft=stormDelay, stamina=staminaMin+combat.below(staminaRandom)}` (strumień `combat` jest parametrem, domena GroupCombat)
- src/group_order.cpp:822-843 — `orderRepeat` — `switch` bez `default`: `case Storm: return` (E15 C73)
- src/group_order.cpp:937-939, 1004 — `checkOrderDone`, drugi `!= WalkTo` — `Storm` nigdy nie kończy rozkazu; bez zmiany
- src/group_order.cpp:564, 807 — Flow: `groupMembersChanged` (nadpisałby `Storm` na `WalkTo`, l. 573) i `updateGroups` (`!takeOrders` pomija `takeMemberOrder`) — dopisać `|| order == Storm` jak dla `AttackHouse`
- src/storm.cpp (nowy; dopisać do `CMakeLists.txt:16`) — `World::updateStorm(id, unit, StormAction&, combat)` — opóźnienie, bieg, koniec (niżej)
- src/unit_walk.cpp:235-241 — łańcuch akcji w `updateUnit` — dodać gałąź `StormAction` (jak `FightAction`, l. 235); przybycie (l. 197-200) już zrobione przed akcją
- src/unit_walk.cpp:327-354, 361 — `startStep` i dobór `ticks` — wzorzec kroku; bieg bierze `stormStraight/stormDiagonal` dla kafli `0..stamina-2`, ostatni zwykłe `straight/diagonal`
- src/combat_detect.cpp:90-163 — `findEnemy` — otwiera się na `canInterruptAction` (l. 95), więc dla zablokowanego szturmu zwraca nic; potrzebny wariant z zasięgiem `stormSearchRange100` dla każdego kierunku (l. 141-144) i bez tej bramki; deklaracja `combat_detect.hpp:35`
- src/projectile.cpp:76-85 — `movement()` — pęd V dla `StormAction` w kroku (notatka `c6-code-map.md:44`; dotyczy poprawności trafień)
- include/kr/sim/world_save.hpp:20 + tests/sim/world_save_test.cpp (`kSaveVersions`) — v17 + wiersz z odciskiem
- src/world.cpp:546-551 (odczyt) — walidacja `StormAction` (`stamina >= 1`), niezmiennik `pending==Storm ⇒ order Storm` nie w `visit` (grupa jest poza zadaniem)

## Przypisy

1. **Zapis**: zmienia się (nowa alternatywa `UnitAction`, `PendingOrder::Storm`, `GroupOrder::Storm`, dwa pola zadania): jedno v17 w pierwszym wycinku; C9 ma v18.
2. **Przegląd miejsc wywołań** (sprawdzone): `switch (GroupOrder)` jest jeden, `orderRepeat` (l. 823, bez `default`, `-Wswitch` złapie brak). `isMarchOrder` (`unit_interaction.cpp:132`, `group_lanes.cpp:96`, `flow_phase.cpp:660,681`): `Storm` przepuszczony jak `None`. `orderGroupHalt` (l. 210) już traktuje `order != None` jako „tu”: Halt przerywa rozkaz szturmu dopiero po biegu (pending). `orderGroupFormation` na grupie w `Storm` wyda marsz (`kind=orderKind`, l. 233): do rozstrzygnięcia przez orkiestratora, nieweryfikowane w Remake'u. `visit` komend: jedyne `visitCommand`. Bramka Flow `takeOrders` (l. 759): patrz wyżej.
3. **S9 dirNA**: `Direction` nie ma wartości NA (`direction.hpp:10`), dodanie 9. wartości łamie `check(faceDir < kDirectionCount)` (`unit.hpp:339`) i wszystkie tablice po kierunku; zalecane osobne pole `faceAny`. Test C10a: łucznik z `faceAny` i `direction != group.direction` strzela; bez `faceAny` nie.
4. **Jednostka bez `MemberOrderTask`** ma już dziś wyjątek (`order == nullptr`, `combat_policy.cpp:69`); `faceAny` obejmuje członka z zadaniem po rozkazie ataku/szturmu.
5. **Wspólne z równoległym C9**: `group_order.cpp` (`issueGroupAttackHouse`, `takeMemberOrder`, `orderRepeat`, `updateGroups`), `world.hpp`, `command.hpp`/`command_codec.cpp` (C9 raczej nie dodaje komendy; zdejmie `isRangedGroup` z `orderGroupAttackHouse`, l. 304), `unit.hpp` (`MemberOrderTask::visit` ma koniec wspólny, `PendingOrder`), `world.cpp` (`kIsGroupOrder`, odczyt), `world_save.hpp` + `world_save_test.cpp` (C10 v17 przed C9 v18), `combat_policy.cpp`, `combat_fight.cpp`, `unit_walk.cpp`. Scalać C10 pierwszy.
6. **Ryzyka**: `StormAction` z `locked` blokuje też `checkForEnemy` l. 267 (`canBeInterrupted`), więc szukanie wroga na kaflu musi iść z `updateStorm`, nie z fazy co 6 ticków. Test 87/94 ticków (C70) zależy od `v` jednostki; w teście użyć jednostki z danych o znanej prędkości. Nie sprawdzono: `canStepDiagonal`/`VertexOccupancy` w `updateWalk` (wzorzec kroku do przejrzenia przy C10-3), `world.cpp:419`.

## Wycinki (≤ ~100 linii prod.)

1. **C10-1 stan i S9 (~90, zapis v17)**: `StormAction`, `isBusy`, `GroupOrder::Storm`, `PendingOrder::Storm`, `stormDelay`, `faceAny` + dwa agregaty + `issueGroupAttack` + `rangedMaySearch` + `endFight`; v17 z odciskiem; test C10a, test zapisu.
2. **C10-2 komenda i rozkaz (~100, bez zmiany zapisu)**: `Command` + kodek + `kIsGroupOrder` + bramka (`GroupOrderContext`, `groupOrderContext`) + `orderGroupStorm`/`issueGroupStorm`/`apply` + `takeMemberOrder` + `orderRepeat` + guardy Flow; test kodeka, odrzucenia piki/konnych/łuczników (C74).
3. **C10-3 bieg (~100, bez zmiany zapisu)**: `storm.cpp` (opóźnienie, kroki szturmowe i ostatni chodem, koniec: wytrzymałość/zajęty kafel/walka), wariant `findEnemy` 1,42, `unit_walk.cpp` dispatch, `CMakeLists.txt`, `movement()`; test determinizmu biegu.
