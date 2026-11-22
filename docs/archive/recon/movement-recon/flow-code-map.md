# Flow: mapa kodu dla F4-F7 (ADR-0013 pkt 8, 9, 10, 12)

Historyczne: tryb usunięty w sesji 52 (2026-10-29), kod w historii gita.

Robocza, tylko do czytania kodu. Ścieżki względem `src/sim/`. Numery linii z chwili pisania (stan z F1 już w drzewie:
`FlowRules`, pola stanu, `groupRules().flow`); przy edycji szukać symbolu. F2 (wejście rozkazu, pomiń `takeMemberOrder`)
i F3 (pole, mapy slotów) w kodzie jeszcze NIE ma: zob. Ryzyka.

## Wspólne (F4+)

- `src/world.cpp:343-363` — `World::tick` — `++m_tick`, `updateGroups()` (347), `updateUnits()` (348), potem komendy — faza kroków wpada na początek `updateGroups`.
- `src/group_order.cpp:154-164` — `groupRules()` — `flow` + `group.orderDoneEvery = flow.orderDoneEvery` — gotowe (F1).
- `include/kr/sim/group.hpp:88-90` — `Group::flowRoute/flowBestPotential/flowBestTick` — stan trasy i potencjału — F7 (potencjał), F3 (trasa).
- `include/kr/sim/unit.hpp:230-238` — `MemberOrderTask::progressTick/lastEnteredTile/lastEnteredTick/detourBlock/detourRoute/detourEndTick` — stan członka — F4 (progress, noReturn), F6 (detour*).
- `include/kr/sim/unit.hpp:100-153` — `WalkAction` (flagi 111-113: `kDestBlocked`=1, `kDoExchange`=2, `kKnownFlags`; `stepTaken` 147 czyści tylko `kDoExchange`) — dodać `kFlow = 1U<<2` i do `kKnownFlags` (walidacja ładowania unit.hpp:~175) — F4 (dodanie flagi) / F6.
- `include/kr/sim/unit.hpp:318-355` — `Unit` (`tile`, `next`, `step`, `stepTotal`, `exchanging`; `isStepping()` 339 = `next != tile`; `logicalTile()` 351) — węzeł = `!isStepping()` — F4 (zbiór N).
- `include/kr/sim/occupancy.hpp:56-86`, `src/occupancy.cpp:30-63` — `VertexOccupancy` (`rebuild` pomija `step==0`, `canCross`, `enter`, `leave`) — F4/F5 (faza i zamiana korzystają z `canCross`/`enter`).
- `src/world.cpp:84-97` — `isValidStep` — krok `step==0` dozwolony tylko po przekątnej (`reserved`), prosty musi mieć `step>=1` — F4 (krok prosty musi dostać `++step` w tym samym ticku).
- `src/world.cpp:117-124, 150` — `memberFlowOnMap`, `tilesOnMap(flowRoute)` — walidacja zapisu — gotowe.

## F4: faza kroków (pkt 8)

- `src/group_order.cpp:463-~485` — `World::updateGroups` — pętla grup: `checkOrderDone` co `every`, potem `takeMemberOrder` dla członków — dodać fazę Flow (domknięcie, N, priorytet, PIBT, start kroków) przed pętlą `takeMemberOrder`; w Flow pominąć `takeMemberOrder` (F2).
- `src/group_order.cpp:428-~460` — `takeMemberOrder` — nie działa w `Flow` (guard na wywołaniu w `updateGroups` albo na wejściu) — F2/F4.
- `src/unit_walk.cpp:154-161` — `updateUnit` początek — `arrived = stepTotal>0 && step==stepTotal` -> `completeStep`; faza robi to wcześniej, więc tu już nie zadziała — bez zmian.
- `src/unit_walk.cpp:214-223` — `completeStep` — `vertex.leave` (po współrzędnych), `tile=next`, `step=stepTotal=0`, `exchanging=false` — faza woła je dla `stepTotal>0 && step==stepTotal` na początku — F4.
- `src/unit_walk.cpp:281-292` — `startStep` — ustawia `direction/next/step=0/stepTotal`, `occupancy.clear(tile)`, `place(target)`, ORAZ `vertex.enter` dla przekątnej (289-291) — Flow potrzebuje wariantu bez `enter` (parametr albo osobna funkcja) — F4.
- `src/unit_walk.cpp:163-174` — gałąź `step==0` w `updateUnit` — `isStepping && step==0 && !exchanging && przekątna` -> `advance=canCross`, jeśli tak `vertex.enter` — to jedyne miejsce wejścia na wierzchołek kroku Flow; gdy `canCross` fałsz: `advance=false`, krok stoi na 0 bez końca — F4 (wykorzystać, nie duplikować `enter`).
- `src/unit_walk.cpp:199-203` — `++step; ++animStep` po akcji — wspólne dla kroku Flow — bez zmian.
- `src/unit_walk.cpp:225-277` — `updateWalk` — (226) `isStepping` -> `return true`; (240) `routeIndex>=route.size()` -> `false` (-> Stay + `stand`); (274-275) `startStep` + `stepTaken` — dla `kFlow` na węźle NIE wolno wołać `startStep` (krok startuje faza) — F4/F6.
- `src/unit_walk.cpp:71-97` — `planRoute` (bez limitu węzłów) i `src/unit_walk.cpp:54-69` `walkUnitTo` — A*; Flow potrzebuje trasy po dowódcy (F3) i objazdu z `detourNodeLimit` (F6, wymaga parametru w `pathfinder.hpp`/`pathfinder.cpp`).
- `src/group_order.cpp:58-71, 74-78, 81-89` — `isIdle`, `isOrderDone`, `slotOf`, `reservedTile` (anonimowa przestrzeń nazw) — `slotOf` = `orderTile + groupOffset`; rezerwacje po slocie; Flow potrzebuje własnego predykatu "stoi na celu" — F4/F7.
- `src/group_order.cpp:398-425` — `orderMember` — buduje `MemberOrderTask{pending=Walk,...}` (418-421 inicjuje pola flow) — w Flow `pending` nie jest brany; F2 ustala, co zapisuje.
- `include/kr/sim/world.hpp:257-286, 302-337` — deklaracje (`updateGroups` 257, `completeStep` 283, `updateWalk` 285, `startStep` 286, `interact` 302, `tryExchange` 322, `updateExchange` 337) — nowe metody fazy dopisać tu.

## F5: zamiany (pkt 9)

- `src/unit_interaction.cpp:677-722` — `updateExchange` — część `begin` (704-712): `direction/next/step=0/stepTotal/exchanging=true`, `stepTaken`, `status=None`; potem `occupancy.place` zamienia kafle (715-716) i `vertex.enter(from,target)` + `enter(target,from)` (717-720); czeka, gdy `id.slot > partner.slot` albo `!canCross` (698-701) — wydzielić `begin` do współdzielonej funkcji dla fazy; zamiana po przekątnej: oba `enter` po tej samej przekątnej, więc `canCross` jej nie blokuje (ADR) — F5.
- `src/unit_walk.cpp:168` — warunek `!unit.exchanging` w gałęzi wierzchołka — dzięki niemu zamiana nie wchodzi na wierzchołek drugi raz — F5 (zachować).
- `src/unit_interaction.cpp:400-428` — `tryExchange` — wymiana obcych; "czołem" = `neighbour(opponent.tile, theirs->route[routeIndex]) == unit.tile`, wymaga `!opponent.isStepping()`, `!(theirs->flags&kDoExchange)` — F5/F6: członek Flow musi mieć `route` jednego kroku, a `routeIndex<size`.
- `src/unit_interaction.cpp:149-170` — `swapWithStanding` (tylko Alternative `swapStanding`) — nie dotyczy Flow.
- `include/kr/sim/group.hpp:62` — `members` (`members[0]` dowódca, indeks = slot) — zamiana celów = swap `members[i]<->[j]` (i,j>0) + przepisanie `MemberOrderTask::orderTile` obu (unit.hpp:223) — F5.
- `src/group_order.cpp:81-89` — `reservedTile` kluczowane `slot` — rezerwacje zostają na miejscu przy swapie `members` — F5.
- `src/unit_interaction.cpp:348-394, 732-764` — `tryPush`, `getOutOfTheWay` — "swoi się nie pchają" w Flow zapewnia brak `interact` dla par członków (F6); `pushbackCount` używany tylko w `group_order.cpp` (`issueGroupWalk` reset ~304, `checkOrderDone` ~522) — F5/F7: Flow go nie używa.

## F6: obcy (pkt 10)

- `src/unit_walk.cpp:245-256` — `smoothDiagSideStep` + `checkForObstacle` (w bloku `kDoExchange==0`) — pominąć dla `kFlow` — F6.
- `src/unit_walk.cpp:269-273` — warunek `!isFree(target) || (przekątna && !canCross)` -> `interact` — dla `kFlow` wołać `interact` tylko gdy zajmujący `target` jest spoza grupy (`occupantAt` -> `m_units.idAt(occ-1)`, porównać `group`); w pozostałych przypadkach `return true` bez `startStep` — F6.
- `src/unit_interaction.cpp:234-273` — `interact` i tablica wierszy (0a `waitVertex` 277, 0b `waitReserved` 290, 0c `waitAnimal` 319, 1 `checkPushing` 332, 2 `tryPush` 348, 3 `tryExchange` 400, 4 `checkPushed` 433, 5 `tryDodge` 458, 6 `tryAvoid`, 7 `trySideStep`, 8 `markWaiting` 656) — ADR: wobec obcego wymiana, pchnięcie, czekanie; wiersze 5-7 (dodge/avoid/side step) nie są wymienione, do rozstrzygnięcia — F6.
- `src/unit_interaction.cpp:404` — `context.highest < interaction.exchange` — "`interaction.exchange` 0" z ADR: próg wymiany dla `kFlow` — F6.
- `src/unit_interaction.cpp:75-78` — `isPushable` — wymaga `StayAction` niezablokowanego i `!isStepping`: członek Flow w spoczynku z `WalkAction/kFlow` nie jest pchalny; po pchnięciu (`tryPush` 391 `walkAside`, bez `kFlow`) wypada z N — F6 (ustalić spoczynkową akcję członka).
- `src/unit_walk.cpp:27-33` — `canBeInterrupted` — tylko dla `checkForEnemy` (no-op) — bez zmian.
- `src/unit_walk.cpp:71-97` + `include/kr/sim/pathfinder.hpp` — `planRoute`/`findRoute` — objazd A* z `detourNodeLimit` do najbliższego kafla korytarza o mniejszej wartości — F6 (nowy parametr, Standard/Alternative bez limitu).
- `include/kr/sim/unit.hpp:233-238` — pola `detour*` zapisu; `src/world.cpp:118-124` waliduje kafle — gotowe.

## F7: zakończenie (pkt 12)

- `src/group_order.cpp:488-~548` — `checkOrderDone` — pętla po członkach (`isIdle`, `isOrderDone`, obrót `unit->direction=face` + `StayAction{ticksLeft=rules.turnStay}` + `stand` ~519-523, korekty `orderMember(...,true)` ~525-533) i finał (`direction`, `task=NoTask`, `order=None`) — dla Flow osobna ścieżka: wykonany gdy każdy stoi na swoim celu, potencjał `sum` wartości pola, `flowBestPotential/Tick` vs `stallTicks`, bez korekt i `pushbackCount`; finał też czyści `flowRoute/flowBestPotential/flowBestTick` — F7.
- `src/group_order.cpp:463-472` — kadencja `age % every == 0 && !groupInFight` — `every` z `flow.orderDoneEvery` (gotowe) — bez zmian.
- `include/kr/sim/group.hpp:25, 68` — `pushbackLimit`, `pushbackCount` — nie dla Flow — F7.

## Przypisy

**Kolejność ticku.** `tick`: `updateGroups` -> `updateUnits` (ludzie wg slotu, potem zwierzęta: `unit_walk.cpp:142-150`; w każdej `updateUnit`) -> komendy (rozkazy dopiero na końcu ticku) -> `sweepUnits`. Faza Flow w `updateGroups` startuje kroki PRZED `updateUnit`: ten sam tick `updateUnit` wchodzi na wierzchołek (gałąź step==0) i robi `++step`. Krok trwa `stepTotal` ticków: przybył po `++step` w ticku T+total-1, `completeStep` w fazie ticku T+total, nowy start w tym samym ticku.

**Kto ustawia.** `tile`: tylko `completeStep` (oraz wstawienie jednostki). `next`: `startStep` (284), `begin` zamiany (706), `animal_steer.cpp` (zwierzęta). `step`: reset w `completeStep`/`startStep`/`begin`, `++` w `updateUnit` (201). Zajętość kafla (`UnitOccupancy`, nie zapisywana): `startStep` czyści `tile`, stawia `target`; `begin`/`updateExchange` zamienia oba (715-716); `startStep` nie sprawdza, czy `target` wolny, a `place` nadpisuje cicho. Wierzchołek (nie zapisywany): `enter` w `startStep` (Standard) lub w gałęzi step==0 (Flow); `leave` zawsze w `completeStep`; `rebuild` po wczytaniu pomija `step==0`, więc krok Flow czekający na wierzchołek (`step==0`, nie wszedł) jest spójny.

**`exchanging`.** Ustawia wyłącznie `begin` (709), zdejmuje `completeStep` (222). Obie strony zamiany mają `step=0, exchanging=true` do końca ticku; wierzchołek wchodzi `updateExchange`, nie gałąź step==0 (`!exchanging`). `isValidStep` (world.cpp:90): nie-krocząca jednostka musi mieć `exchanging==false`. W Flow zamiana jest w fazie przed `updateUnit`, więc oboje dostają `++step` w tym samym ticku.

**Ryzyka.**
1. Dwa kroki przekątne po przeciwnych przekątnych tego samego wierzchołka planowane w jednej fazie: `VertexOccupancy` jeszcze nie ma `enter` (robi go dopiero `updateUnit`), więc faza musi sama śledzić wierzchołki zajęte w tym ticku. Inaczej jeden stoi z `step==0` z zajętym `next` i zwolnionym `tile` bez limitu czasu (gałąź 168-174).
2. `startStep` zwalnia `tile`/zajmuje `next` bez kontroli; kolejność post-order (liść pierwszy) musi to gwarantować; cykle >2 jako ciąg zamian (każda przez `begin`, `exchanging`).
3. Akcja członka w spoczynku (`WalkAction/kFlow` z niewykorzystaną trasą vs `StayAction`): `tryExchange` obcego wymaga trasy "czołem", ale `isPushable` wymaga `StayAction`, a `updateWalk` (240) zamienia wyczerpaną trasę w `StayAction`+`stand`. ADR nie rozstrzyga; zdecydować w F4/F6. Także `StayAction{turnStay}` po dojściu (checkOrderDone) wyłącza członka z N i robi z niego przeszkodę.
4. Pole/mapy slotów (F3) i wejście rozkazu (F2: przydział, `flowRoute`, pominięcie `takeMemberOrder`) w kodzie nie istnieją; F4 zakłada ich API.
5. Zmiana składu (pkt 11): w `src/sim` nie znalazłem kodu usuwania/dołączania członków (`.members` modyfikuje tylko `insertGroup`); sprawdzić przed F2.
6. `group_panel.cpp:41` (game) liczy "w ruchu" po `holds_alternative<WalkAction>`; członkowie Flow w spoczynku z `WalkAction` pokażą się jako ruchomi.

**Guardy `kFlow`/`MovementMode::Flow` (Standard/Alternative bez zmian bajtowych).** Nowe flagi tylko dla `kFlow`: `unit_walk.cpp:231-234` (`takeNewGoal` — Flow nie ma `newTarget`), `:245-256`, `:269-276`, `unit_interaction.cpp:404` (próg), rzędy 5-7 (`:458`+), `tryExchange` `:421-424` (członek vs obcy), `group_order.cpp:463-485` (faza + pominięcie `takeMemberOrder`), `checkOrderDone`, `issueGroupWalk` (~284-340), `kKnownFlags` + `ar.check` (unit.hpp:113, ~175). Poza nimi: `kFlow` musi być bitem 1<<2 (dziś flagi 1,2) i nie zmieniać `operator==`, zapisu ani hashu dla trybów zamrożonych (pola flow są zerowe i zapisane stałym kształtem w `visit`, już w F1). `planRoute`: nowy parametr limitu domyślnie bez limitu. `startStep`: nowy parametr domyślnie `enter` jak dziś.
