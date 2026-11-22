# Mapa kodu: C3a (FightAction wręcz)

Stan: `main` po C1a, C1b, C2a, C2b (2026-10-25). Spec: ADR-0011 pkt 5, 2, 10; combat.md E1, E5, E6, E16; research `combat-fight.md` §3.1, §4-§6, §9.
Format: `plik:zakres — symbol — rola — co się zmienia`.

## Stan i zapis

- `src/sim/include/kr/sim/unit.hpp:83-101, 213` — `StayAction` (wzór `visit` z `ar.check`), `using UnitAction` — dopisać `struct FightAction {opponent (EntityId<Unit>), delay (i8), locked, vertex (TilePos), vertexKind (u8)}` z `operator==` i `visit` (`check delay w [-1,15]`, `vertexKind <= 2`) i `FightAction` na KONIEC wariantu (indeks wariantu jest w zapisie).
- `unit.hpp:297-309` — `animationOf` — przeciążenie `FightAction` -> `data::UnitAction::Work` (snapshot.cpp:48 i unit_sprites.cpp:55 biorą je przez `std::visit`).
- `unit.hpp:379-382` — `Unit::isBusy` — dziś tylko zablokowany `StayAction`; dodać `FightAction::locked`.
- `unit.hpp:416` — `isDeadOrDying` — gotowe (walidacja celu).
- `src/sim/include/kr/sim/world_save.hpp:20` — `kWorldSaveVersion = 6` -> 7; `tests/sim/world_save_test.cpp:166-175` — dopisać wiersz `{7, <odcisk>}` (odcisk z czerwonego testu :294-302; wiersze są append-only).
- `src/sim/src/world_save.cpp:63-79` — odcisk schematu przechodzi po wariantach akcji automatycznie; bez zmian.
- `src/sim/src/occupancy.cpp:30-48`, `include/kr/sim/occupancy.hpp:56-78` — `VertexOccupancy::rebuild/canCross/enter/leave` — rebuild liczy tylko kroki po przekątnej (`tile != next`); dodać gałąź dla `FightAction` z `vertexKind != 0` (nowe metody `enter/leave` po wierzchołku i rodzaju, bo walczący stoi i `tile == next`). Zgodność ze zwykłym `canCross` (przeciwna przekątna liczy się >0).
- `src/sim/src/world.cpp:197-216` — `rebuildCaches`, `occupancyMatchesUnits` — bez zmian w kodzie, ale test odtworzenia z zapisu sprawdza wierzchołki walczących.

## Hak ticku i nowa akcja

- `src/sim/src/unit_walk.cpp:154-224` — `updateUnit` — łańcuch akcji `:188-205` (`Stay`/`Walk`/`Steer`) dopisać gałąź `FightAction` -> `updateFight(id, unit, fight, combat)`. Wejście w walkę w fazie (:164) albo na węźle (:172) zastępuje `unit.action` PRZED :188, więc akcja wykona się w tym samym ticku. `held` (:172) dotyczy tylko nadal-`Walk` (S10).
- `unit_walk.cpp:21-33` — `canBeInterrupted` — dla `FightAction` dziś zwraca `true` (gałąź `walk == nullptr`); MUSI zwracać `false` (`!unit.isBusy()`), inaczej `checkForEnemy` wielokrotnie nadpisuje walkę.
- `unit_walk.cpp:226-250` — `checkForEnemy`, `fightEnemy` (puste, flaga `answering`) — ciało `fightEnemy`: (1) walka tylko gdy akcja nie jest marszem nieprzerywalnym; (2) `direction` na przeciwnika z `positionF` obu stron; (3) `action = FightAction{opponent, delay -1, locked true}`, `animStep = 0`; (4) wierzchołek przy przekątnej; (5) dopisanie do `Group::offenders` — pola NIE ma (C4a), w C3a pominąć; (6) wezwanie ofiary `checkForEnemy(victim)` dopiero PO ustawieniu akcji napastnika. S10 (cel poza zasięgiem walki -> `true` bez walki) rozstrzygnąć w tym samym miejscu (`combat_policy` ma miejsce na regułę).
- Zdjęcie `answering`: parametr z `checkForEnemy` (`unit_walk.cpp:226, 235`), `fightEnemy` (`:242-249`), deklaracji `world.hpp:289-297`. Rekursję kończy teraz `canBeInterrupted == false` napastnika (ma `Fight` przed wezwaniem). Komentarz `unit_walk.cpp:239-241` do usunięcia.
- `src/sim/src/unit_walk.cpp:349-351` — `stand` — po końcu walki użyć: `Stay{ticksLeft = combat.fight.afterFightStay}` + `stand(unit)`; melee zostaje w `unit.direction`.
- `src/sim/src/unit_death.cpp:28-48, 66-82` — `kill`, `dieTicks`, `startDying` — wzór `workTicks(unit)` = `combatTraits[type].workCount[direction]` (jak `dieTicks` :66-70). Zabicie napastnika/ofiary zastępuje akcję (`StayAction` w `startDying`, :40, :75): tam zwolnić wierzchołek walczącego (`leave`). Inne nadpisania `unit.action`: `unit_walk.cpp:50, 64` (`walkUnit/walkUnitTo`), `group_order.cpp:619, 685` (obrót grupy), `flow_phase.cpp:617-632`, `unit_interaction.cpp:445` — każde, które trafia w `FightAction`, musi zwolnić wierzchołek (w C3a: walka jest nieprzerywalna, więc to głównie `kill` i koniec walki).
- `unit_death.cpp:13-26` — `hit(id, amount, hand)` — gotowe; cios: `hit(opponent, melee.damagePerHit, owner napastnika)`.
- Nowy plik `src/sim/src/combat_fight.cpp` (+ `include/kr/sim/combat_fight.hpp`, wpis w `src/sim/CMakeLists.txt:5` obok `combat_detect.cpp`): `updateFight` (kolejność: walidacja -> obrót na kroku 0 -> wierzchołek -> pauza/cios -> `++animStep`), czysta `meleeDamage(stats napastnika, typ celu, dirA, dirT, rules)`. Dane: `stats[type].attack/attackHorse/defence` (`data/unit_dat.hpp:60-65`), konny = `types[idx].groupType == UnitGroupType::Mounted`, `combat.melee.{strikeStep, pauseSteps, pauseRandom, hitRoll (101), damagePerHit, directionMultipliers}` (`combat_rules.hpp:28-40`). `cycle = max(workCount[direction], 1)`.
- `combat_detect.cpp:90-102` — `findEnemy` — odrzuca przy `!canInterruptAction`, a `Fight` jest zajęty: walidacja musi na czas wołania ustawić `locked = false` i przywrócić `true` po znalezieniu; brak celu -> `locked` zostaje `false`, koniec (F §2).
- `combat_policy.cpp:38-40` — `canInterruptAction` — melee: `!isBusy()`; już działa po zmianie `isBusy`. `rangedMaySearch` (:42-49) bez zmian.
- `src/sim/include/kr/sim/world_event.hpp:43` — `WorldEvent` — dopisać na końcu `MeleeStrike{attacker, hit, tile}` (combat.md:435); `UnitHit` poza zakresem.
- Hooki ruchu: `unit_interaction.cpp:789-791` `fightBlocksExchange` (stała `false`; woła `tryExchange` :463 PO `theirs == nullptr`, a walczący nie ma `WalkAction`, więc bramka jest martwa — zostawić `false` lub zrobić `Fight`-owy predykat na nowo); `:793-796` `enemyBlocksPush` bez zmian w sygnaturze.

## Przypisy

1. RNG: jedna `RandomStream` z `combatRandom(id)` (`unit_walk.cpp:163`) idzie do `updateFight`; losowania w kolejności: `below(pauseRandom)` przy wejściu na krok z `pauseSteps` (raz na wizytę), `below(hitRoll)` w ciosie, plus `findEnemy` `below(n)` z walidacji.
2. Automat pauzy (stan `delay` wręcz = -1/0/1): -1 = jeszcze nie losowano na tej wizycie; na kroku z `pauseSteps` losuj `below(pauseRandom)`; 1 -> `delay = 0`, tick bez `++animStep`; 0 -> dalej i `delay = -1` przy `++animStep`. Dwa osobne -1 po obu gałęziach — spec tego nie rozpisuje (niejasność a).
3. Cios w tym samym ticku, w którym krok 5 (bez pauzy na 5), po obrocie i walidacji; zawsze animacja, trafienie `D >= below(101)`. Atak od tyłu = `m = 4` w `m = |a - ((t+4) mod 8)|` odbite do 0..4 (kierunki Remake'a 1..8; w `sim` 0..7 daje ten sam kołowy dystans). Kierunki: `a` = napastnik, `t` = bieżący `direction` celu (marsz, walka lub stanie).
4. Obrót: wektor `PositionF` (`combat_detect.hpp:15-25`) -> 8 kierunków `Round(kąt + 22,5) mod 360 div 45`, północ (0,-1), wschód (1,0); w liczbach całkowitych/`Fixed` (próg tg 22,5° ≈ 0,4142), bez `float`. Walidacja zasięgu: kafle całkowite, `1 <= d^2 <= 2` od `next` napastnika do `logicalTile()` celu (`unit.hpp:386`).
5. Ryzyko UB: `enemyBlocksPush` (`unit_interaction.cpp:793-796`) woła `checkForEnemy(opponent)` WEWNĄTRZ `updateWalk -> interact` marszu popychającego. Gdy wróg odpowiada na tego chodzącego, jego `action` zostanie zastąpione `FightAction` w trakcie, a `context.walk`/`WalkAction& walk` (`unit_walk.cpp:263, 320`) wiszą. Rekomendacja: `World` pamięta jednostkę w aktualizacji i `fightEnemy` pomija wezwanie ofiary, gdy ofiara jest tą jednostką (reakcja przy jej następnej kontroli, <= 5 ticków).
6. Kolejność slotów: bije niższy slot, zabity nie zadaje ciosu (ADR pkt 2); `kill` (unit_death.cpp:28) usuwa z grupy natychmiast, a `DieTask` blokuje akcję w tej jednostce przed jej aktualizacją (`updateUnit` :155). Test determinizmu: dwie pary, ten sam seed.
7. `memberInFight`/`groupInFight` (`group_order.cpp:124-127` stała `false`) — C4a; w C3a wystarczy `canBeInterrupted == false`.
8. Testy (tests/sim, rejestracja jak `tests/CMakeLists.txt:181`; wzór budowy `combatTraits` w `tests/sim/combat_hp_test.cpp:72-76`): zapis -> odczyt -> hash w walce, odrzucenie `delay` poza [-1,15] i `vertexKind > 2`, determinizm pary, C16-C22 z combat.md:205-226.

## Pomiar Count(Work) (Q5)

Nie wykonano ponownie (brak shella). Wynik jest w `docs/archive/sessions/2026-10/2026-10-24-combat-impl-1.md:27` (C0a, prawdziwe dane): `Count(Work)` jest STAŁE we wszystkich 8 kierunkach: wręcz i konni 12, łucznik 18, kusznik 28, procarz 30; `Count(Die)` zależy od kierunku. Wniosek: 12 > `strikeStep` 5, pauzy 0/3/6 istnieją, cykl 12..15 ticków, skok fazy przy obrocie nie występuje dla wręcz. Liczby per typ i kierunek (w raporcie tylko zgrupowane): `data::unitCombatTraitsTable(units.table, dat.file)` (`src/data/src/unit_types.cpp:469`), pole `UnitCombatTraits::workCount[kierunek]` (`unit_types.hpp:141-144`), plik `<KR_KAM_REMAKE_DIR>/data/defines/unit.dat` (po `applyStatPatches`); wzór ładowania: `tests/data/combat_kam_remake_test.cpp:23-33`, test tylko sprawdza, nie wypisuje.

## Niejasności specyfikacji

a) Reset `delay` na -1 po minięciu kroku pauzy (przyp. 2) i brak wartości dla pauzy w E1 poza "0/1".
b) `Stay(afterFightStay)` po walce: zablokowany czy nie, `stand()` czy zachowanie `animStep`; "członek bez akcji" dla jednostki bez grupy.
c) `fightBlocksExchange` martwy po wprowadzeniu `Fight` (przyp. hooki).
d) Ryzyko z przyp. 5 nie ma rozstrzygnięcia w ADR.
