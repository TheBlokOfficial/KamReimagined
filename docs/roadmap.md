# Roadmapa

Co trwa, co dalej i co czeka na decyzję właściciela projektu, według obszarów prac. Fazy 0 (pierwszy obraz), 1 (świat
z misji) i 2 (wojsko) są zamknięte, trwa faza 3, gospodarka. Rzeczy zauważone, ale jeszcze nie zaplanowane, są
w [backlogu](backlog.md), a decyzje w [rejestrze ADR-ów](decisions/README.md). Stan faz zmienia tylko właściciel
projektu.

## Gospodarka

Trwa implementacja etapu G1 według [ADR-0015](decisions/0015-economy-g1.md) i dwóch notatek projektowych
(produkcja, logistyka), w kolejce wycinków niżej. Miejsca w kodzie opisują mapy
[sim](design/economy-recon/g1-code-map-sim.md) i [danych, misji i UI](design/economy-recon/g1-code-map-data-ui.md).
Wycinki piszą tylko testy krytyczne (dane, zapis, determinizm); testy logiki z §10 i §11 notatek powstaną w sesji
przeglądowej, a pętlę drwal → tartak → magazyn właściciel sprawdza w grze po wycinku G1-10. Research etapu G2 rusza,
gdy G1 będzie w implementacji. Funkcje spoza oryginału, które wyszły przy G1 (tryby drwala, „zabierz”, flagi
magazynu), czekają na późniejszą decyzję właściciela i są opisane w [kierunkach produktu](design/product-directions.md).

| Wycinek | Cel | Główne pliki | Linie | |
|---|---|---|---|---|
| G1-1 | Dane: `wares.json`, wejścia, wyjścia i pracownik w `houses.json`, plik receptur, loadery, test zgodności z `houses.dat` | `data`, `game/world_assembly` | ~250 | · |
| G1-2 | Stan domu i jednostki: sloty towarów, pracownik, stan pracy, zapas magazynu, `home`/`insideHouse`, domeny RNG, `ADD_WARE` z misji, zapis | `sim/house`, `sim/unit`, `sim/world`, `game/mission_terrain` | ~250 | · |
| G1-3 | Drogi: `Passability::WalkRoad`, tryb trasy cywila (tylko droga, pieszo, dwa odcinki) | `sim/passability`, `sim/unit_walk`, `sim/pathfinder` | ~250 | · |
| G1-4 | Pracownik zajmuje dom: szukanie domu, wejście i wyjście, licznik „nieobsadzony”, sprzątanie przy zniszczeniu i śmierci | `sim/unit_walk`, `sim/world`, `sim/unit_death` | ~300 | · |
| G1-5 | Drzewa: wiek, koło wzrostu, wiek z mapy, ścięcie na pień i zdarzenie | `sim/terrain`, `sim/world` | ~250 | · |
| G1-6 | Cykl tartaku: zadanie pracy, bramka startu, podkroki, odpoczynek | `sim` (nowy plik zadania pracy) | ~200 | · |
| G1-7 | Cykl drwala: zasięg, ścinać czy sadzić, wybór drzewa i miejsca, utrata celu, flaga „wyczerpany” | `sim` (zadanie pracy) | ~300 | · |
| G1-8 | Logistyka: oferty i popyt z liczników, `Pool<Delivery>`, koszt pary, przebieg przydziału, faza w ticku | `sim` (nowy plik logistyki), `sim/world` | ~300 | · |
| G1-9 | Zadanie dostawy: fazy, lepszy cel, porzucenie, zlecenie z miejsca, zniszczenie domu, test determinizmu pętli | `sim` (zadanie dostawy) | ~300 | · |
| G1-10 | Panel domu i magazynu, render: jednostki w domu niewidoczne, dym, upadek drzewa | `ui/house_panel`, `game`, `render` | ~250 | · |

G1-1 i G1-3 mogą iść równolegle; reszta po kolei, bo dzieli `world.cpp` i `unit.hpp`.

| Etap | Zakres | Research | |
|---|---|---|---|
| G1 | Towary, dom z wejściami i wyjściami, pracownik, drwal i tartak, drzewa, tragarze, magazyn, drogi cywilów, minimalny panel domu | E1–E11, E17, E18 | ▶ |
| G2 | Budowa: plan domu, robotnicy, plac budowy, drogi i pola, menu budowy | E12–E15 | · |
| G3 | Pozostałe łańcuchy produkcji | E16, E23 | · |
| G4 | Ludzie: szkoła, głód, karczma, myśli | E19–E21 | · |
| G5 | Rynek, dystrybucja, statystyki, pełny panel domu | E22, E24, E25 | · |

Numery E odsyłają do [inwentarza researchu](design/economy-recon/remake-inventory.md).

## Wojsko

Faza zamknięta 2026-10-30. Zostały znane błędy ruchu i strzelców, opisane w backlogu. Najbardziej widoczny z nich to
łucznicy, którzy po rozkazie odwrotu dalej strzelają (kampania, mapa 20), podczas gdy w Remake'u przestają od razu.
Na właściciela czekają dwie sprawy: ocena w grze `shieldLeader` i `rowDepart` (M4) z
[sesji 54](sessions/2026-10-30-astar-shape-ranged-facing.md) oraz decyzja o
[odstępstwach szturmu](design/combat-recon/storm-collision.md).

## Testy scenariuszowe

Silnik scenariuszy, prędkość gry i oczekiwania są gotowe ([ADR-0017](decisions/0017-scenario-expectations.md)), tak
samo scenariusze #1–#10 i #12 z [listy](design/scenario-tests.md#lista-scenariuszy). Zostały #11 i #13–#20.
Właściciel ocenia w grze scenariusz marszu przez przejście z werdyktem w tytule okna oraz prędkość gry F5–F8 ze
wskaźnikiem (zegar, `xN`, czas gry). Uruchomienie: `kam_reimagined --scenario tests/data/scenarios/march_obstacle.json`.

## Przegląd kodu

Ostatni przegląd kodu: `c45fb84`. Część poprawek z niego jest wciąż otwarta
([sesja 45](sessions/2026-10-27-combat-review.md)), a termin następnej sesji przeglądowej, `c45fb84..main`, wybiera
właściciel.

## Dalej

Faza 4 to grywalna misja: warunki zwycięstwa, skrypty, AI i mgła wojny. Faza 5 to pełna gra z menu, zapisem z UI,
dźwiękiem i kampanią. Później edytor map i multiplayer. AI i edytor to odstępstwa #10 i #11 w
[deviations.md](design/deviations.md).
