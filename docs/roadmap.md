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
Stan po [sesji 63](sessions/2026-11-05-economy-g1-impl-7.md): kolejka G1 jest pusta. Dom pokazuje teraz pracę jak
w Remake'u: w tartaku widać cieślę przy pile (animacje Work1–5 z `houses.dat`), w spoczynku animację Idle, przy pracy
dym, a w domu stosy towarów na wejściu i wyjściu (do 5 sztuk). Najechanie na własny dom daje kursor-lupę. Panel domu ma
poprawiony układ: siatka magazynu nie zasłania już nazwy, flagi i paska życia, tytuł stoi niżej, a logo domu to jego
własna ikona. Sieci dróg liczą się teraz po 4 sąsiadach, jak w Remake'u: drogi stykające się tylko rogiem nie są
połączone. Wcześniej (sesja 62) skończyli się tragarze z niesionym towarem i pętlą magazyn → tartak → magazyn
(pierwszy pień w ticku 134, pierwsze deski w 594). Na właściciela czeka ocena w grze całej pętli drwal → magazyn →
tartak → magazyn razem z animacjami domów, kursorem i panelem oraz rzeczami z sesji 60–61 (drzwi, ręce, upadek
drzewa), a po niej decyzja o zamknięciu G1. Brakujące przyciski panelu (tryb dostaw, naprawa) i myśli `?` nad
jednostkami należą do G2, G4 i G5.

| Wycinek | Cel | Główne pliki | Linie | |
|---|---|---|---|---|
| G1-1 | Dane: `wares.json`, wejścia, wyjścia i pracownik w `houses.json`, `work_plans.json`, tabela ekonomii domu w `SimData`, test zgodności z `houses.dat` | `data`, `game/world_assembly` | — | ✓ |
| G1-3 | Drogi: `Passability::WalkRoad`, `RouteMode` (droga, pieszo, droga z dojściem), `roadConnected` | `sim/passability`, `sim/unit_walk`, `sim/pathfinder` | — | ✓ |
| G1-5a | Drzewa: wiek, koło wzrostu, wiek z mapy, progi 12/25/40 w danych, zapis | `sim/tree_growth`, `sim/world` | — | ✓ |
| G1-5b | Drzewa: `fellTree`/`plantTree`, zdarzenie upadku, znikanie pnia pod wejściem | `sim/tree_growth`, `sim/world` | — | ✓ |
| G1-2a | Tabela ekonomii domu w `World`; pola `House`: sloty towarów, pracownik, stan pracy, licznik, flaga, zapas magazynu | `sim/house`, `sim/world` | — | ✓ |
| G1-2b | `Unit::home`/`insideHouse` z inwariantem, zajętość, niewidoczność w walce i renderze, domeny RNG | `sim/unit`, `sim/occupancy`, `sim/world` | — | ✓ |
| G1-2c | `ADD_WARE` i `ADD_WARE_TO_SECOND` z misji do magazynu | `game/mission_terrain`, `game/original_map` | — | ✓ |
| G1-4a | Pracownik szuka domu, idzie do niego i wchodzi; koszary bez etatu (`workerPost` w danych) | `sim/citizen_home` | — | ✓ |
| G1-4b | Licznik „nieobsadzony”, wyjście pracownika ze zniszczonego domu | `sim/world`, `sim/citizen_home` | — | ✓ |
| G1-6 | Cykl pracy w domu (tartak): bramka startu, podkroki, odpoczynek | `sim/house_work` | — | ✓ |
| G1-7a | Drwal: zasięg, ścinać czy sadzić, wybór drzewa i miejsca, gatunek sadzonki z danych (odstępstwo #33) | `sim/house_work`, `sim/tree_growth` | — | ✓ |
| G1-7b | Drwal: automat pracy w terenie, utrata celu, blokady kafli, flaga „wyczerpany”; scenariusze | `sim/house_work`, `tests/data/scenarios` | — | ✓ |
| G1-4c | Krok przez drzwi: widoczne wejście na kafel wejścia i wyjście z niego, zajętość kafla wejścia, krok w bok przy zajętym kaflu | `sim/citizen_home`, `sim/house_work`, `sim/world`, `game` | — | ✓ |
| G1-8a | Logistyka: oferty i popyt z liczników, `Pool<Delivery>`, kontrola zgodności | `sim/world`, `sim/delivery` | — | ✓ |
| G1-8b | Logistyka: koszt pary, przebieg przydziału, faza w ticku, `DeliverTask`, sprzątanie przed odbiorem | `sim/logistics`, `sim/world` | — | ✓ |
| G1-9a | Dostawa: wejście do dowolnego domu (`insideOf`), fazy dom → dom, odbiór i oddanie towaru | `sim/deliver`, `sim/world` | — | ✓ |
| G1-9c | Scenariusz: pień z magazynu do tartaku (pierwszy w ticku 134), słówko `roads` | `tests/data/scenarios`, `game/scenario` | — | ✓ |
| G1-9d | Render: niesiony towar tragarza (`serfCarry` z `unit.dat`, warstwa zamiast ręki) | `sim/snapshot`, `game` | — | ✓ |
| G1-9b | Dostawa: lepszy cel, porzucenie, zlecenie z miejsca, nowy cel przy zniszczeniu, `Stay(60)` i myśl `?`, scenariusz pętli | `sim/deliver`, `sim/delivery_target` | — | ✓ |
| G1-10a | Panel domu (ikona pracownika, wiersze towarów) i panel magazynu (siatka 28) | `ui/house_panel`, `game` | — | ✓ |
| G1-10b | Render: warstwa ręki cywili według fazy, pełna praca drwala przy drzewie, upadek drzewa | `game`, `render`, `sim/snapshot` | — | ✓ |
| G1-10c | Animacje domu: Work1–5, Idle i dym według stanu pracy, licznik animacji w zapisie (v31), stosy towarów | `sim/house_work`, `render`, `game` | — | ✓ |
| G1-10d | Kursor-lupa nad własnym domem | `game` | — | ✓ |
| G1-10e | Układ panelu domu: siatka magazynu, tytuł, logo z `guiIcon` w `houses.json` | `ui/house_panel`, `data` | — | ✓ |
| G1-3b | Sieci dróg po 4 sąsiadach (`wcRoad`) | `sim/walk_connect` | — | ✓ |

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
Od sesji 59 scenariusze opisują też gospodarkę (towary w domu, drzewa i sadzonki w obszarze, jednostka w domu, flaga
„wyczerpany”) i są domyślnym miejscem testów zachowania `sim`.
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
