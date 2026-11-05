# Roadmapa

Co trwa, co dalej i co czeka na decyzję właściciela projektu, według obszarów prac. Fazy 0 (pierwszy obraz), 1 (świat
z misji) i 2 (wojsko) są zamknięte, trwa faza 3, gospodarka. Rzeczy zauważone, ale jeszcze nie zaplanowane, są
w [backlogu](backlog.md), a decyzje w [rejestrze ADR-ów](decisions/README.md). Stan faz zmienia tylko właściciel
projektu.

## Gospodarka

Etap G1 jest zamknięty (sesja 63). Działa pętla drwal → magazyn → tartak → magazyn: drzewa rosną i są ścinane,
pracownicy mieszkają w swoich domach i pracują w nich z animacjami, tragarze noszą towar po drogach, a dom i magazyn
mają minimalny panel. Opis jest w [ADR-0015](decisions/0015-economy-g1.md) i w notatkach projektowych produkcji
i logistyki, a przebieg prac w [notatkach sesji](sessions/2026-11-05-economy-g1-impl-7.md). Testy logiki z §10 i §11
tych notatek powstaną w sesji przeglądowej. Rzeczy, które G1 świadomie zostawił (przyciski panelu, półki warsztatów,
myśli `?` nad jednostkami), czekają w backlogu na G2–G5. Funkcje spoza oryginału, które wyszły przy G1 (tryby drwala,
„zabierz”, flagi magazynu), czekają na decyzję właściciela w [kierunkach produktu](design/product-directions.md).

Etap G2 (budowa) jest otwarty (sesja 64). Research jest gotowy: sześć raportów o przydziale robotników, budowie
drogi, pola i domu, warunkach postawienia, menu budowy i rysowaniu budowy, plus mapa obecnego kodu. Następny krok to
dwie notatki projektowe G2 (symulacja oraz menu i render), ich przegląd, ADR i lista wycinków, według
[notatki sesji](sessions/2026-11-05-economy-g2-research.md). Właściciel rozstrzygnął pytania researchu: robotnicy
biorą najpierw naprawy, potem domy, na końcu drogi i pola (odstępstwo #34), a przydział idzie w każdym ticku (#35).

| Etap | Zakres | Research | |
|---|---|---|---|
| G1 | Towary, dom z wejściami i wyjściami, pracownik, drwal i tartak, drzewa, tragarze, magazyn, drogi cywilów, minimalny panel domu | E1–E11, E17, E18 | ✓ |
| G2 | Budowa: plan domu, robotnicy, plac budowy, drogi i pola, menu budowy | E12–E15 | ▶ |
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
