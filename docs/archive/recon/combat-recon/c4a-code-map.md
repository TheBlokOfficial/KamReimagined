# Mapa kodu: C4a (oddział w walce: napastnicy, czyszczenie, bramka, CheckOrderDone) i zapowiedź C4b

Stan: `main` po C3a, C3b, C12a (2026-10-25), `kWorldSaveVersion = 7` (`world_save.hpp:20`). Spec: ADR-0011 pkt 11, 1, 16 (tabela odstępstw, wiersz #22); combat.md E12 (`:343-361`), tabela faz `:95`, C4 `:580`; deviations.md #22.
Format: `plik:zakres — symbol — rola — co się zmienia`.

## C4a: stan i zapis

- `src/sim/include/kr/sim/group.hpp:47-96` — `struct Group` — dziś bez `offenders`/`pruneGrace` — dopisać na KOŃCU pól: `std::vector<EntityId<Unit>> offenders` (bez duplikatów, `kMaxOffenders = 65535`) i `bool pruneGrace`. `operator==` jest `= default`.
- `group.hpp:104-172` — `Group::visit` — koniec rekordu (`flowStartMax` + `ar.check` `:170-171`) — dopisać po nim: `ar.count(offenders)`, pętla `EntityId<Unit>::visit`, `ar.check` braku duplikatów (ADR pkt 1: duplikat odrzucany), `ar.value(pruneGrace)`.
- `src/sim/src/world.cpp:143-165` — walidacja grup w `occupancyMatchesUnits`/odtwarzaniu (lambda `groups.forEach`) — opcjonalnie: napastnicy muszą wskazywać istniejące sloty jednostek (`units.get`), tylko jeśli ADR tego wymaga; ADR wymaga wyłącznie braku duplikatów.
- `src/sim/include/kr/sim/world_save.hpp:20` — `kWorldSaveVersion` 7 -> 8 [WSPÓLNE z C5a, patrz uwaga 1]; `tests/sim/world_save_test.cpp:174-175` — dopisać `SaveVersion{8, <odcisk>}` (odcisk z czerwonego testu `:296`; wiersze append-only). Odcisk liczy `world_save.cpp` po `visit`, bez zmian w kodzie.
- `src/sim/src/unit_death.cpp:115-143` — `World::leaveGroup` — usuwa członka z `members`; NIE usuwa go z `offenders` innych grup. Czyszczenie (umierający) go załatwia po fakcie; nic nie zmieniać, ale test zapisu/odczytu musi znosić `offenders` z martwym `EntityId`.

## C4a: wpisy do `offenders`

- `src/sim/src/unit_walk.cpp:237-248` — `World::checkForEnemy` — znaleziony wróg -> `fightEnemy`; dopisać tu (lub w `fightEnemy`) dopisanie do `offenders` grupy ofiary, tylko gdy napastnik jest wojownikiem (`combat.md:161`, ADR pkt 5). Jedno miejsce wywołania `findEnemy` w ścieżce wykrycia.
- `src/sim/src/combat_fight.cpp:86-103` — `World::fightEnemy` — ustawia `FightAction`, potem ofiara odpowiada `checkForEnemy` (`:100`, pomijane dla `m_updating`) — preferowane miejsce wpisu `offenders` (jedna ścieżka dla wykrycia). Kto dopisuje do czyjej grupy: patrz uwaga 3.
- `combat_fight.cpp:153-170` — `updateFight`, gałąź `!engaged` -> `findEnemy` (`:157`) — ADR pkt 5 `:66`: nowy cel z walidacji idzie tą samą ścieżką (dopisanie do `offenders`), więc tu też wywołać wspólną funkcję dopisującą.
- `combat_fight.cpp:131-136` — `World::endFight` — tylko `Stay(afterFightStay)`; tu bez zmian (wyjście z walki nie czyści listy, robi to okresowe czyszczenie).

## C4a: faza grupy (czyszczenie, bramka, CheckOrderDone)

- `src/sim/src/group_order.cpp:545-581` — `World::updateGroups` — pętla grup; `:557-559` wywołuje `checkForFight(group)` co `fightCheckEvery` (z `age = m_tick - bornTick`, 5 od `movement.json`); `:565` już pomija `checkOrderDone`/`checkFlowOrderDone` przy `!groupInFight(group)`. Zmienić warunek pomijania na: melee przy `groupInFight`, łucznicy przy `allMembersInFight` (combat.md `:354`). Kolejność: `checkForFight` PRZED `updateFlowGroup` i przed testem `CheckOrderDone` (zostaje).
- `group_order.cpp:583-585` — `World::checkForFight(Group&)` — pusty hak (`world.hpp:286-288` mówi „empty before C4a”) — implementacja C4a: wywołać czyszczenie napastników (`pruneOffenders`, wg S12 + #22). Pomoc (melee/łucznicy) to C4b: zostawić miejsce wywołania PO czyszczeniu. Nowy plik z ADR/combat.md C4: `src/sim/src/group_combat.cpp` (dodać do `src/sim/CMakeLists.txt`).
- `group_order.cpp:124-127` — `groupInFight` (anonimowa przestrzeń nazw, stub `false`) — zastąpić: `memberInFight(unit)` = `FightAction` + `opponent` żywy wojownik (jednostka w grupie, bez `DieTask`/`VanishTask`, `isDeadOrDying`), `groupInFight` = któryś, `allMembersInFight` = wszyscy; bez pola w zapisie (ADR pkt 1). Predykaty muszą być widoczne dla `group_order.cpp` i `group_combat.cpp` (funkcje `World` lub wolne w nagłówku `group_combat.hpp`).
- `group_order.cpp:245-258` — `World::groupOrderContext` — `.inFight = groupInFight(*group)` (`:257`) — po podmianie predykatu działa bez zmian; `blockPlayerOrders` zostaje `false`.
- `src/sim/src/group_order_gate.cpp:5-17` — `acceptsGroupOrder` — `mayLeaveFight = ranged || !inFight` już zaimplementowane; bez zmian (ADR: walka z cywilem nie blokuje, bo `memberInFight` wymaga wojownika). `group_order_gate.hpp:20` — komentarz „always false before the fight ADR” do poprawy.
- `src/sim/src/group_order.cpp:587-` — `World::checkOrderDone` — bez zmian (pominięcie robi wywołujący).

## C4a: testy (krytyczne wg kontraktu)

- `tests/sim/world_save_test.cpp` — wiersz wersji 8 + okrążenie zapisu z niepustymi `offenders` i `pruneGrace = true`; test determinizmu hasha z walką oddziału.
- Plik testu bramki: `tests/sim/` (C54: melee w walce z wojownikiem odrzuca rozkaz gracza, łucznik przyjmuje, cywil nie blokuje); C57: pierwszy `checkForFight` w ticku `bornTick + 5`.

## C4b (krótko): co dotknie

- `unit.hpp:258-310` — `PendingOrder` (`:259`, dziś `None, Walk`; `visit` `:289` `ar.check(pending <= Walk)`) i `MemberOrderTask` (`:262-310`) — dopisać `Fight`, `forced`, `attackingUnit` (ADR pkt 11 + `:207`; `lastShotTick` dopiero przy pociskach); koniec `visit` po `detourEndTick`. Drugi bump wersji zapisu, jeśli C4b nie scalono z C4a.
- `group_order.cpp:480-505` (`orderMember`, inicjalizator wyznaczony `MemberOrderTask{...}` — dopisać pola) i `:510-542` (`takeMemberOrder`: dziś tylko `Walk`, bramka `Stay` niezablokowany; zamienić na `canInterruptAction(world, unit, forced)` z `combat_policy.cpp:38`, rozkaz `Fight` dla łucznika bez sprawdzenia zasięgu).
- `group_order.cpp:57-72` (`isIdle`, `isOrderDone` czytają `MemberOrderTask`) i inne `get_if<MemberOrderTask>`: `flow_phase.cpp:98,171,534,544,672`, `flow_field.cpp:317`, `pathfinder.cpp:65`, `unit_interaction.cpp:130,183,196,429`, `world.cpp:120,173` — sprawdzić, czy nowy `pending` nie zmienia ich semantyki.
- `combat_policy.cpp:38-49` — `canInterruptAction`, `rangedMaySearch` (czyta `order->faceDir`) — `forced` z zadania zamiast `false` w wywołaniach: `combat_detect.cpp:95` (przekazuje `false`) i `unit_walk.cpp:21-33` (`canBeInterrupted`).
- `OrderRepeat` (nowa funkcja `World`, `world.hpp:~282`, obok `checkOrderDone`): `WalkTo` -> `issueGroupWalk(group, orderTile, …)` (`world.hpp:309`); `AttackUnit/House/Storm` to C5a (dziś `GroupOrder` ma tylko `None, WalkTo`: `group.hpp:18`).

## Uwagi

1. Wersja zapisu i nagłówki wspólne z C5a: `Group` dostaje tam `targetUnit/Group/House`, `followTicker`, `orderTileSet`, `orderFacing` i nowe wartości `GroupOrder` (`group.hpp:18`, `ar.check` `:120`). Wspólne pliki: `group.hpp`, `world.hpp`, `world_save.hpp` + `world_save_test.cpp`, `world.cpp` (walidacja), `group_order.cpp`, `world_event.hpp`/komendy. `snapshot.hpp/.cpp` nie wspominają `Group` (grep puste), więc snapshot nie jest wspólny dla grup. Jeden implementer na `Group::visit` albo sekwencyjnie z rebase; bump wersji tylko raz na scalenie (każda gałąź po `main`: 8, potem 9).
2. #22 w kodzie: `pruneOffender()` (S12): w grupie melee z napastnikiem melee, gdy nikt z członków nie walczy: kontrola 1 ustawia `pruneGrace = true` i zostawia listę; kontrola 2 z rzędu czyści (jak r16397); walczący członek zeruje flagę. Ostatni usunięty -> `OrderRepeat(forced)` (to C4b/hak: w C4a zostawić wywołanie jako stub lub zrobić `WalkTo`).
3. Niejednoznaczność: kto dopisuje do czyjej `offenders` (napastnik do grupy ofiary, wg combat.md `:43` „napastnik dopisany do grupy”); ADR pkt 5 mówi „dopisanie do `offenders`” bez adresata. Przyjąć: grupa ofiary dostaje napastnika, gdy napastnik jest wojownikiem i wrogiem. Zweryfikować w G §4 przed kodem.
4. Niejednoznaczność: ADR pkt 11 mówi „czyszczenie: zawsze umierający, sojusznik; łucznik zostaje tylko gdy członek teraz z nim walczy…” (combat.md `:352`); „tryb zapomnij drobnych” z #22 = ścieżka melee z napastnikiem melee (S12). Dokładny podział sprawdzić w `combat-group.md` §4.4.
5. Czyszczenie przechodzi po `offenders` (wektor, kolejność wstawiania) — deterministyczne; usuwać stabilnie (`erase` zachowujące kolejność), bo „wygrywa ostatni” łuczników (C4b) zależy od kolejności.
6. Ryzyko: `checkForFight` biegnie PRZED `takeMemberOrder` (pętla `:575-579`), więc pomoc z C4b w tym samym ticku nadaje rozkaz, który członek przejmie w tym ticku.
7. Tryb Flow: `:565` pomija też `checkFlowOrderDone` przy walce; wspólna zmiana warunku obejmuje oba tryby. `updateFlowGroup` biegnie mimo walki: nie ruszać w C4a.
