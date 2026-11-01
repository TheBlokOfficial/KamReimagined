# Roadmapa

Plan pracy, aktualizowany na koniec każdej sesji. Historia: [raporty sesji](sessions/), [ADR-y](decisions/).

## Gdzie jesteśmy

Trwa faza 3 (gospodarka); [ADR-0015](decisions/0015-economy-g1.md) dla G1 jest Accepted (po [raporcie sesji 56](sessions/2026-10-30-economy-g1-design.md)). Następna sesja (57) to dwie mapy kodu i lista wycinków implementacji G1, potem implementacja według ADR-0015.

- Ostatni przegląd kodu: `c45fb84` (część poprawek otwarta: [raport sesji 45](sessions/2026-10-27-combat-review.md)).
- Zapis: wersja 18. Research: [kam-remake](research/kam-remake/README.md); przeglądy: [design/reviews](design/reviews/).
- Subsystemy i ADR-y: [rejestr decyzji](decisions/README.md). Kierunki produktu: [decyzje właściciela](design/product-directions.md).
- Stan faz zmienia tylko właściciel projektu.

## Czeka na Ciebie

- Ocena w grze scenariusza i prędkości: `kam_reimagined --scenario tests/data/scenarios/march_obstacle.json` (marsz przez przejście, tytuł okna), F5–F8 i wskaźnik prędkości (zegar, `xN`, czas `HH:mm:ss`). [Raport sesji](sessions/2026-11-01-scenario-tests-build.md).
- Ocena w grze `shieldLeader` i `rowDepart` (M4). [Raport sesji 54](sessions/2026-10-30-astar-shape-ranged-facing.md).
- Zlecenie sesji przeglądowej `c45fb84..main`: decyzja, kiedy ją uruchomić. [Raport sesji 45](sessions/2026-10-27-combat-review.md).
- Funkcje spoza oryginału z G1 (tryby drwala, „zabierz”, flagi magazynu itp.): decyzja później. [Kierunki produktu](design/product-directions.md).

## Bieżący etap

Faza 3, gospodarka: budowa, robotnicy, drogi, towary i produkcja, magazyn, głód, rynek (research E1–E25 w [remake-inventory](design/economy-recon/remake-inventory.md)).

- [ ] G1: mapy kodu i lista wycinków implementacji ([code-inventory](design/economy-recon/code-inventory.md)).
- [ ] G1: implementacja według [ADR-0015](decisions/0015-economy-g1.md): towary, dom z wejściami i wyjściami, pracownik, drwal i tartak, drzewa, tragarze, magazyn, drogi cywilów, minimalny panel domu (research E1–E11, E17, E18).
- [ ] G2: budowa (plan domu, robotnicy, plac budowy, drogi i pola, menu budowy), research E12–E15, gdy G1 jest w implementacji.
- [ ] G3: pozostałe łańcuchy produkcji (research E16, E23).
- [ ] G4: ludzie: szkoła, głód, karczma, myśli (research E19–E21).
- [ ] G5: rynek, dystrybucja, statystyki, pełny panel domu (research E22, E24, E25).

## Następne etapy

- Faza 4, grywalna misja: warunki zwycięstwa, skrypty, AI ([#10](design/deviations.md)), mgła wojny.
- Faza 5, pełna gra: menu, zapis z UI, dźwięk, kampania.
- Później: edytor map ([#11](design/deviations.md)), multiplayer.
- Testy scenariuszowe ([ADR-0016](decisions/0016-scenario-tests-game-speed.md), [ADR-0017](decisions/0017-scenario-expectations.md)): wycinki 1–7c zrobione, scenariusze z [listy](design/scenario-tests.md#lista-scenariuszy) #1–#10 i #12 są; zostały #11, #13–#20. [Notatka przekazania](sessions/2026-11-01-scenario-expectations-build.md).

## Odłożone

**Wojsko** ([raport sesji 54](sessions/2026-10-30-astar-shape-ranged-facing.md), „Otwarte”):

- Postój w marszu: wojsko czeka za kolegami i stoi przed ruszeniem przy obchodzeniu góry. Odtwarzają: `march_column_pass`, `march_mountain_detour` (`knownBug`).
- Strzelcy: strzelanie przy odwrocie. W otwartym polu `archer_retreat` błędu nie odtwarza. Obserwacja z gry (kampania, mapa 20): łucznicy na moście (wąskie przejście nad rzeką) w wymianie ognia z wrogimi kusznikami ok. 8–10 kafli dalej; po rozkazie marszu w tył większość zawraca, ale część członków (tu 3, dwóch zginęło) zostaje na moście i dalej strzela. Według researchu wymuszony marsz kończy walkę strzelca (AF:390), a idący strzelec nie szuka celów (M9). Drugie nagranie (cały oddział ok. 30 łuczników, ten sam most): tylne rzędy, które nie strzelały (poza zasięgiem), ruszają od razu; strzelający rusza większość z opóźnieniem, a kilku z przednich rzędów strzela jeszcze długo po tym, gdy reszta odeszła. Opóźnienie o jeden strzał tego nie tłumaczy; najbardziej prawdopodobne jest ponowne wciągnięcie do walki (skan bezczynnego albo ponawianie walki co 5 ticków przy wrogu w zasięgu 4–10,99) albo rozkaz marszu, który nie zastępuje zadania strzału u części członków. Wzorzec z Remake'a (ta sama sytuacja, nagranie użytkownika): zaraz po rozkazie odwrotu każdy łucznik przestaje strzelać, odwraca się i idzie, także gdy nie może przejść albo czeka na kolegę. Oczekiwanie scenariusza: od ticka działania rozkazu żaden członek nie strzela (`projectilesMin` nie rośnie; potrzebny warunek „brak nowych strzałów oddziału”). Scenariusz: wariant `archer_retreat` z mostem i wrogimi strzelcami odpowiadającymi ogniem, warunek `inside` dla wszystkich członków w terminie. `followTarget` po śmierci celu działa (`archers_stationary_target`).
- Strzelcy przy domu w tłoku: przy 6 łucznikach lider utyka 3 kafle od domu, choć pas 4–10,99 jest wolny (`archers_house_crowd`, `knownBug`).
- Strzelcy zamknięci bez kafla w zasięgu domu: oddział nie kończy rozkazu (członkowie ponawiają atak co 7 ticków); research mówi o 20 tickach postoju i końcu zadania, ale nie ustala, co odtwarza zadanie. Pytanie otwarte (`archers_house_blocked`).
- Przełączenie wojownika z cywila na wojownika ([#20](design/deviations.md), przyjęte) niezaimplementowane (`warrior_civilian_switch`, `knownBug`).
- Odstępstwa szturmu: wymagają decyzji. [storm-collision](design/combat-recon/storm-collision.md).
- Porządki: odsyłacze do [ADR-0012](decisions/0012-alternative-movement-mode.md) ([raport sesji 52](sessions/2026-10-29-std2-only-projectiles.md)) i scalone gałęzie.

**Rozgrywka**:

- Pozycje odłożone w Konsekwencjach ADR-ów: [0007](decisions/0007-houses.md), [0008](decisions/0008-units.md), [0009](decisions/0009-movement.md), [0011](decisions/0011-combat.md); bit nakładki w `TerrainDirtyMask`.
- Remisy puli i liczby z `unit.dat` do sprawdzenia (z G1). [Raport sesji 56](sessions/2026-10-30-economy-g1-design.md).

**Wygląd**:

- Płoty pól: ogrodzenia pól do zrobienia. [fences.md](design/fences.md).
- Wygładzanie animacji: płynniejsze klatki ruchu. [propozycja](research/kam-remake/animation-interpolation.md).
- Skala UI: skalowanie interfejsu, odchylenie [#16](design/deviations.md).
- Pełny ekran i okno bez ramki: tryby okna do dodania.

**UI i kamera**:

- Drobiazgi UI: pozycje „Otwarte” z [raportu sesji 26](sessions/2026-10-23-ui-u6b.md).
- AltGr w skrótach: obsługa AltGr w skrótach klawiszowych.
- Ikony towarów 351–378: do dopięcia.
- Szerokość paska w widoku kamery: do poprawy.
- Blokada przewijania w pauzie: do wprowadzenia.

**Infrastruktura**:

- Importer i `assets_src/`: pełny zakres, hash hierarchiczny, `GenerateAddnData`.
- Znaczniki i linie wzorca: ujednolicenie w [research/kam-remake](research/kam-remake/README.md).

## Zrobione

- Faza 0, pierwszy obraz: teren z oryginalnej mapy. [ADR-0004](decisions/0004-terrain.md)
- Faza 1, świat z misji: teren, obiekty, domy, jednostki, zwierzęta, kamera. [ADR-0007](decisions/0007-houses.md), [ADR-0008](decisions/0008-units.md)
- 2026-10-30 Faza 2, wojsko: ruch oddziałów, UI w grze, walka; otwarte sprawy w Odłożone → Wojsko. [Zamknięcie fazy 2](sessions/2026-10-30-economy-phase-open.md)
