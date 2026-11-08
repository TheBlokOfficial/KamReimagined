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

Etap G2 (budowa) ma gotowy projekt (sesja 65): notatki [symulacji](design/economy-g2-construction.md)
i [menu oraz renderu](design/economy-g2-build-ui.md) po przeglądach oraz [ADR-0018](decisions/0018-economy-g2.md);
przebieg w [notatce sesji](sessions/2026-11-05-economy-g2-design.md).
Robotnicy biorą najpierw naprawy, potem domy, na końcu drogi i pola (odstępstwo #34), a przydział idzie w każdym
ticku (#35). Implementacja trwa (sesja 72, [notatka](sessions/2026-11-08-economy-g2-impl-7.md)): gotowe są G2-1
do G2-10 i G2-11a, czyli flaga terenu „Roadable”, zapytanie o postawienie, reguła kopalń, plany domów i pól
z komendami, blokady domów, przydział robotników, plac budowy z kopaniem, dostawy drewna i kamienia z pierwszeństwem,
cała budowa domu, gruz po zniszczeniu, naprawa (flaga `SetRepair`, robotnicy naprawiają po 5 HP na uderzenie, przed
wszystkimi innymi pracami) oraz kopanie drogi w ośmiu fazach. Droga czeka jeszcze na kamień: logistyka już kieruje go
do robotnika (G2-11b-1 na gałęzi `feat/sim-g2-builder-delivery`, poza `main`), ale tragarz jeszcze go nie oddaje.
Następny jest G2-11b-2, oddanie kamienia, i dopiero wtedy merge gałęzi. Plac nie jest jeszcze rysowany. Na właściciela
czeka później ocena w grze: wygląd odsłaniania budowy, płotki, cienie placu i animacje robotnika.

| Wycinek | Cel | Moduły | Linie | |
|---|---|---|---|---|
| G2-1 | Dane: `maxBuilders` i `releasedBy` w `houses.json`, typ robotnika, wspólny helper obrysu domu | data | ~120 | ✓ |
| G2-2 | Blokady kafli Fenced/Digged/RoadWork/FieldWork, przechodniość, niezmiennik wczytania, stan placu w `House`, rejestr pól | sim, game | ~250 | ✓ |
| G2-3a | Flaga „Roadable” terenu: rodzaje terenu, bit nadpisania kafla, ścisłe weto, import misji | data, sim, game | ~60 | ✓ |
| G2-3 | Zapytanie o postawienie: predykat budowy, reguły drogi i pola, znaczniki, `planAt`/`houseAt`, szwy na plany i blokady ręki | sim | ~250 | ✓ |
| G2-3b | Reguła kopalń: statyczne dane rudy z importu, znacznik kopalni | sim, game | ~100 | ✓ |
| G2-4 | Plany domów i pól w pulach z indeksem, komendy z kodekiem i sprawdzeniem właściciela, zapis | sim | ~280 | ✓ |
| G2-5 | Blokady domów gracza i odblokowania, komendy misji block/release | sim, game | ~180 | ✓ |
| G2-6 | Przydział robotników: koszt, dwie strategie, kolejność #34, takt #35, szkielet `BuildTask` | sim | ~250 | ✓ |
| G2-7a | Plac: otwarcie po dojściu, fazy kopania, kolejność kafli, droga pod wejściem, trasa po własnych wykopach | sim | ~150 | ✓ |
| G2-7b | Spłaszczanie terenu z rekurencją | sim | ~80 | ✓ |
| G2-7c | Zejście z placu, spychanie jednostek, rozbiórka placu, śmierć i anulowanie | sim | ~130 | ✓ |
| G2-8a | Zaopatrzenie placu: drewno i kamień do placu, popyt otwierany po zejściu robotnika, oddanie przy drzwiach | sim | ~120 | ✓ |
| G2-8b | Priorytet High4 przed zwykłym popytem | sim | ~45 | ✓ |
| G2-9a | Budowa domu: fazy podejścia i uderzeń, miejsca uderzeń, cykl 5 uderzeń, `assignBuilder` na plac, zapis v39 | sim | ~120 | ✓ |
| G2-9b | Postęp: towar na początku pasma, +5 za uderzenie, drewno → kamień, blokada domu, `houseHealth`, koniec „na sucho” | sim | ~105 | ✓ |
| G2-9c | Ukończenie: stan Done, popyt wejść, odblokowania, obiekty przy wejściu, zwolnienie robotników | sim | ~55 | ✓ |
| G2-9d | Przydział robotników do placów: progi, kwalifikacja S17, +500 za robotnika, `maxBuilders`, wznowienie kopania placu bez robotnika | sim | ~115 | ✓ |
| G2-9e | Uszkodzenie i zniszczenie placu: zniszczenie przy obrażeniach ≥ postęp, utrata towarów, droga pod wejściem | sim | ~10 | ✓ |
| G2-9f | Gruzy po zniszczonym domu (też gotowym), z researchem kafli i obiektów | sim | ~40 | ✓ |
| G2-10 | Naprawa: flaga, `SetRepair`, prace naprawcze | sim | ~95 | ✓ |
| G2-11a | Zadanie drogi: fazy 1–8, blokada RoadWork, zamknięcie planu, `killByRoad`, punkt oddania kamienia | sim | ~260 | ✓ |
| G2-11b-1 | Popyt robotnika w logistyce: `targetUnit`, parowanie High4, zwolnienie po śmierci, zapis v42 (gałąź) | sim | ~200 | ✓ |
| G2-11b-2 | Tragarz u robotnika: podejście na 1,42, ponowne podejście, oddanie 5 ticków z ponawianiem, merge gałęzi | sim | ~80 | ▶ |
| G2-12 | Pole i winnica | sim | ~220 | · |
| G2-13 | Misja: pola z misji w rejestrze, spłaszczenie pod domami z misji, jeśli go brak (X7), `SET_HOUSE_REPAIR_MODE` | game, sim | ~130 | · |
| G2-14 | Słownik scenariuszy budowy i scenariusz mierzący ticki uderzenia | sim, tests | ~200 | · |
| G2-15 | Zakładka budowy: panel, stan zakładki, tryby, skróty Q W E R | ui, game | ~280 | · |
| G2-16 | Kursor: znaczniki, malowanie przeciąganiem, gumka z potwierdzeniem | game, render | ~250 | · |
| G2-17 | Render planów: liny, tabliczki, znaczniki pól, płotki | render, game | ~220 | · |
| G2-18 | Render budowy: maska odsłaniania, towary na placu, test maski | data, render | ~250 | · |
| G2-19 | Panel domu: strona placu, przycisk naprawy, potwierdzenie burzenia | ui, game | ~200 | · |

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
