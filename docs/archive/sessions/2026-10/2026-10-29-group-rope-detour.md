# 2026-10-29: sesja 53, sznurki, strzelcy i weryfikacja z Remake'iem

## Zakres

- Wynik testu w grze (lista „Otwarte” z [sesji 52](2026-10-29-std2-only-projectiles.md)): większość zmian działa.
  Zostały problemy:
  1. **sznurek**: członkowie idą gęsiego po tych samych kaflach;
  2. **rozłam przy dużej przeszkodzie**: część grupy omija górę z drugiej strony niż dowódca;
  3. po rozkazie marszu rusza pierwsza kolumna, reszta czeka, aż koledzy zejdą z jej trasy, zamiast ich obejść;
  4. strzelcy na rozkaz ataku na oddział podchodzą (część lub wszyscy) jak do walki wręcz;
  5. strzelcy przy odwrocie czekają za kolegami i strzelają; gdy droga się zwolni, stoją i strzelają dalej.
- W zakresie: rozpoznanie przyczyn i raport, bez zmian w kodzie (decyzja użytkownika: budżet sesji).
- Poza zakresem: M4 (odłożone przez użytkownika), sesja przeglądowa, porządki worktree, komentarze ADR-0012.

## Zrobione

- Rozpoznanie przyczyn w naszym kodzie i porównanie z kodem Remake'a (researcherzy, sonnet, bez uruchamiania).
  Wyniki w „Otwarte”. Kod bez zmian.

## Log decyzji

- Pierwsza ocena (bez Remake'a): propozycja użytkownika (koszt kafli zajętych i planowanych przez kolegów) pogarsza
  rozłam, bo późniejsi planujący przeskakują na drugą stronę góry; moja kontrpropozycja (pasy F6 od slotu) i proste
  reguły R1/R2 (obejście kolegi, koledzy liczeni w A* jak stojący) odrzucone przez użytkownika jako zbyt złożone lub
  zbędne po weryfikacji: Remake nie ma tych problemów, więc szukamy błędu portu lub researchu.
- Weryfikacja wykazała, że interakcje zablokowanego członka (progi, `isBusy`, wiersze) są zgodne z Remake'iem;
  R1/R2 byłyby odstępstwem.

## Decyzje użytkownika

- Ruch ma się zachowywać jak w Remake'u; żadnych nowych mechanik (pasy, mapy kosztów, ukryte reguły). Najpierw
  szukać błędu portu lub researchu.
- M4 (harness) odłożone; nie w tej sesji.
- Sesja bez zmian w kodzie, tylko weryfikacja i raport.

## Otwarte

1. **Sznurek, czekanie za kolegami, rozłam: błąd researchu w kształcie trasy A*** (pewność średnia, wniosek z kodu):
   - [ADR-0009](../../../decisions/0009-movement.md) pkt 8 i [pathfinding.md](../../../research/kam-remake/pathfinding.md)
     L1 (~228-254) uogólniły dwa ręczne ślady (cele w prawo w dół) na regułę „najpierw prosto, ukosy na końcu”; L1
     sam pisze, że dla celów w górę kształt nie jest ustalony;
   - nasz A* (`src/sim/src/pathfinder.cpp`) szuka od celu (~114-116, 153-166) i rozstrzyga remisy (f, h, seq)
     (~78-88), więc każdy członek dostaje ten sam kształt i staje za kolegą;
   - Remake (`KM_PathFindingAStarNew.pas:77-80, 107-157`, `BinaryHeap.pas:55-61, 123-144`) szuka od jednostki;
     kopiec binarny z porównaniem ścisłym `<` na żywym f, przesiewanie przy wstawieniu, przy zdejmowaniu prawe dziecko
     wygrywa remis, poprawa kosztu węzła otwartego bez ponownego przesiewania. Stąd różne trasy tej samej długości;
   - zgodne: heurystyka oktylowa 10/4, koszt ukosu 14, kolejność sąsiadów, kara 15 za jednostkę niechodzącą;
   - poprawka: replika zachowania kopca Remake'a (własny kod, nie kopia), ~80-120 linii w `pathfinder.cpp`; nowy ADR
     zastępujący ADR-0009 pkt 8. Najpierw sprawdzić kształty tras repliki w kilku kierunkach, także w górę.
   - Nieprzeczytane: start rozkazu i przydział slotów (`formation_assignment.cpp`) wobec `HungarianReorderMembers`.
2. **Strzelcy podchodzą do wroga: błąd portu** (pewność średnio-wysoka):
   - Remake `OrderAttackUnit` (`KM_UnitGroup.pas:1361-1436`): kierunek szyku = od stanowiska do celu
     (1375, 1392); członek już w zasięgu [min, max] nie idzie, tylko obraca się do celu i szuka wroga (1403-1434);
     `CheckOrderDone` powtarza tę regułę co 7 ticków (1041-1073);
   - nasz `issueGroupAttack` (`src/sim/src/group_order.cpp:237-274`): kierunek z poprzedniego rozkazu albo
     dowódcy (254-255), więc tylne rzędy wypadają po stronie wroga; wszyscy idą na sloty bez testu zasięgu; do tego
     `exact=false` (267) i `faceAny`/`attackingUnit` dla strzelców (Remake tylko dla walki wręcz, 1444);
   - poprawka ~20-30 linii.
3. **Strzelanie przy odwrocie: wierny port** (`CheckForFight`, `KM_UnitGroup.pas:937-957`; nasz
   `group_combat.cpp:150-185`). W Remake'u rzadkie, bo członkowie rzadko stoją zablokowani. Wrócić po poprawce
   pkt 1; odstępstwo tylko, jeśli problem zostanie. Niesprawdzone: czy nasz `onNode` (`group_order.cpp:632`) równa
   się `StepDone` Remake'a.
4. Z sesji 52 bez zmian: dwie propozycje odstępstw szturmu, luki testów M3, harness z `MovementMode`, komentarze
   ADR-0012.

## Następne sesje

1. **Kształt trasy A* jak w Remake'u**: specyfikacja zachowania kopca (korekta L1), szybka replika i porównanie
   kształtów, potem poprawka `pathfinder.cpp` i nowy ADR; test w grze sznurków, czekania i rozłamu. Czytać: „Otwarte”
   pkt 1.
2. **Kierunek szyku i zasięg strzelców przy ataku** („Otwarte” pkt 2); niezależne od pkt 1, może iść równolegle.
3. Po teście w grze: strzelanie przy odwrocie („Otwarte” pkt 3).
4. M4, pomiar w harnessie (odłożone): ożywienie builda harnessu (~60 linii, łamie go tylko usunięty
   `MovementMode`, `harness.cpp:69-72, 1175`), przełączniki `--group`, metryka sznurka, scenariusz z rozsianymi
   przeszkodami; 4 wycinki, ~280-330 linii, 1-2 sesje.
5. Sesja przeglądowa `c45fb84..main`; porządki worktree.

## Następne briefy

### Specyfikacja A* Remake'a (korekta L1)

```
Agent: stack:researcher, model sonnet
Goal: opisać obserwowalne zachowanie wyboru trasy w Remake r16397 tak, żeby dało się je odtworzyć bez kopiowania
  kodu: kierunek przeszukiwania, struktura i operacje kopca, rozstrzyganie remisów, poprawa kosztu węzła otwartego,
  odtworzenie trasy, cel i kafle celu. Korekta sekcji L1 w pathfinding.md, która uogólniła dwa ręczne ślady.
Read: D:\Projekty\kam_remake_ref\src\pathfinding\KM_PathFindingAStarNew.pas (całość, ~200 linii),
  BinaryHeap.pas:40-150, KM_PathFinding.pas:150-330; docs/research/kam-remake/pathfinding.md:200-260;
  docs/decisions/0009-movement.md:70-85
Size: 1 obszar, reading ≈ 20k, expected peak ≈ 50k
Constraints: tylko odczyt Remake'a; zapis: nowa sekcja w docs/research/kam-remake/pathfinding.md (L1 oznaczyć jako
  zastąpione); ręcznie prześledzić kształt trasy dla celów (5,2), (5,-2), (-5,2), (-5,-2), (0,6), (6,0) z wolnej
  mapy i z przeszkodą; tagi Observable/Internal
Done when: algorytm opisany krokami na poziomie wystarczającym do repliki; ślady dla 6 kierunków w tabeli
```

### Kierunek szyku strzelców przy ataku

```
Agent: stack:implementer, model opus (sim)
Goal: rozkaz ataku grupy strzelców jak w Remake'u: szyk skierowany od stanowiska do celu; członek już w zasięgu
  [min, max] nie idzie na slot, tylko obraca się do celu i szuka wroga; ta sama reguła przy korekcie co 7 ticków.
Read: docs/archive/sessions/2026-10/2026-10-29-group-rope-detour.md („Otwarte” pkt 2);
  src/sim/src/group_order.cpp:237-274, 469-502, 750-870; src/sim/src/group_ranged.cpp:1-60;
  D:\Projekty\kam_remake_ref\src\units\KM_UnitGroup.pas:1361-1436, 1024-1073 (tylko zachowanie)
Size: 1 zmiana, reading ≈ 25k, expected peak ≈ 70k
Constraints: gałąź fix/combat-ranged-facing; bez zmian dla grup walczących wręcz; ~20-30 linii; test krytyczny:
  determinizm, jeśli dotyka hasha; szybki zestaw raz po buildzie
Done when: build bez ostrzeżeń, szybki zestaw zielony, test: grupa strzelców zwrócona tyłem do celu po rozkazie
  ataku staje przodem do celu, a członkowie w zasięgu nie zmieniają kafla
```

## Stan

- gałąź: `main` = `8ddcab1` + ten raport i roadmapa; brak zmian w kodzie.
- testy: bez zmian od sesji 52 (792/792).
- bez przeglądu: `c45fb84..main`, bez zmian od sesji 52 (103 pliki, +4747/−5923 linii).
