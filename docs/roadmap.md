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
ticku (#35). Implementacja jest prawie skończona (sesja 76, [notatka](sessions/2026-11-10-economy-g2-impl-11.md)). Symulacja budowy
jest gotowa (G2-1 do G2-13): plany domów i pól z komendami, blokady domów, przydział robotników, plac z kopaniem,
dostawy z pierwszeństwem, cała budowa domu, gruz, naprawa, a teraz także droga z kamieniem donoszonym robotnikowi,
pole zboża i winnica z drewnem oraz tryb naprawy z misji. Scenariusze testowe wydają komendy planów (G2-14a)
i sprawdzają stan kafla oraz budowy domu na kaflu (G2-14b); scenariusze drogi, zboża, winnicy i drogi przez pole
zgadzają się z tickami specyfikacji. Jest już zakładka budowy z trybami,
skrótami Q W E R i siatką domów (G2-15), a lewy przycisk stawia plany domów, maluje drogi i pola przeciąganiem
i wymazuje; Ctrl+Shift na domu w trybie gumki burzy go (G2-16a, G2-16b). Na mapie widać już kursor budowy (niebieskie
ramki i znaczniki GUI, G2-16c), plany pól, liny i tabliczki planów domów oraz płotki placów i pól (G2-17), rysowane
jako płaskie „naklejki” na terenie. Test na prawdziwych danych potwierdza maski odsłaniania wszystkich 29 domów
(G2-18a). Dom w budowie odsłania się teraz piksel po pikselu, najpierw drewno, potem kamień, a dostarczone drewno
i kamień leżą na placu (G2-18b). Panel domu ma stronę placu z dostarczonymi towarami (G2-19a), przycisk naprawy
gotowego domu i potwierdzenie burzenia po kliknięciu gumką (G2-19b). Błędy
z pierwszej oceny w grze ([notatka poprawek](design/economy-recon/g2-ingame-fixes.md)) są naprawione w sesji 77
(G2-20 do G2-26, [notatka](sessions/2026-11-10-economy-g2-fixes.md)). Droga buduje się bez drogi przy magazynie,
a kopanie, drogi i pola są widoczne na ekranie. Robotnik ma animację kopania placu, a uderzenie trwa 11 ticków.
Zakładka budowy ma płaskie przyciski, tytuł i ikony w naturalnym rozmiarze. Kursor pokazuje czerwony X i grubsze
ramki jak w Remake, a tabliczka planu stoi przed drzwiami. Płotki i znaczniki planów mają gładkie cienie zamiast
kratownicy. Druga ocena w grze dała sesję 78 (G2-27 do G2-32,
[notatka](sessions/2026-11-10-economy-g2-fixes-2.md)). Plan domu pojawia się bez mignięcia, a obrazki panelu domu
i komórki magazynu wyglądają jak w Remake. Mapy kampanii dostają towary startowe z `ADD_WARE_TO_LAST`. Robotnik
czekający na kamień lub drewno stoi nieruchomo (dymki myśli przyjdą w G4), a gotowe pole zmienia kafel na zaoraną
ziemię. Blokady towarów w magazynie i koszarach zostają na G5. Assert siatki zajętości, który wywalał grę na każdej
mapie, jest naprawiony. Sesja 79 (G2-33, [notatka](sessions/2026-11-10-economy-g2-fixes-3.md)) usunęła resztę:
kursor zmienia się na drogę w tej samej klatce, w której pojawia się plan domu, ikony w wierszu towarów leżą jak
w Remake (skrajna prawa na wierzchu), droga pod wejściem placu pojawia się dopiero po wykopaniu kafla drzwi, a wersja
release się buduje. Wolnego donoszenia kamienia na TSK20 nie udało się odtworzyć bez okna: tragarz dostaje zlecenie
w tym samym ticku, a kamień dociera po 2–10 s. Teraz właściciel ocenia grę. Jeśli robotnicy dalej czekają na kamień
obok wolnych tragarzy, potrzebne są mapa, ziarno meczu wypisane przy starcie, miejsca planów dróg i zrzut ekranu.
Potem G2 można zamknąć.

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
| G2-11b-1 | Popyt robotnika w logistyce: `targetUnit`, parowanie High4, zwolnienie po śmierci, zapis v42 | sim | ~200 | ✓ |
| G2-11b-2 | Tragarz u robotnika: podejście na 1,42, ponowne podejście, oddanie 5 ticków z ponawianiem, zapis v43 | sim | ~80 | ✓ |
| G2-12a | Maszyna prac polowych według rodzaju, pole zboża | sim | ~120 | ✓ |
| G2-12b | Winnica z dostawą drewna | sim | ~90 | ✓ |
| G2-13 | Misja: `SET_HOUSE_REPAIR_MODE` (pola z misji i spłaszczenie pod domami już były) | game | ~20 | ✓ |
| G2-14a | Scenariusze: komendy planów i naprawy z `hand` | data, game | ~200 | ✓ |
| G2-14b | Scenariusze: podmiot „kafel” (wykop, blokada, pole) i stan budowy domu, scenariusze drogi, zboża i winnicy | data, game | ~200 | ✓ |
| G2-14c | Ticki uderzenia (S13): zastąpione przez G2-23 | tests | — | ✓ |
| G2-15 | Zakładka budowy: panel, stan zakładki, tryby, skróty Q W E R | data, ui, game | ~450 | ✓ |
| G2-16a | Komenda `DemolishHouse`, rozkaz scenariusza `demolish` | sim, data, game | ~60 | ✓ |
| G2-16b | Kursor: stawianie domu, malowanie przeciąganiem, gumka | game | ~300 | ✓ |
| G2-16c | Nakładka kursora: niebieskie ramki po wysokościach, znaczniki GUI 479–482 na mapie | render, game | ~150 | ✓ |
| G2-17a | Naklejki na terenie (program, trzy kształty), znaczniki planów pól | render, game | ~190 | ✓ |
| G2-17b | Liny i tabliczki planów domów, pozycja znaczników kursora jak w oryginale | game | ~150 | ✓ |
| G2-17c | Płotki placów i pól | game | ~60 | ✓ |
| G2-18a | Nazwa `mask`, test masek domów na prawdziwych danych, kroki odsłaniania (C2) | data, render | ~140 | ✓ |
| G2-18b | Dom w budowie: dwa ciała z odsłanianiem w shaderze, towary na placu, zasięg obcinania | render, game | ~250 | ✓ |
| G2-19a | Panel domu: strona placu z dostarczonymi towarami | ui, game | ~90 | ✓ |
| G2-19b | Panel domu: przycisk naprawy, potwierdzenie burzenia | ui, game | ~110 | ✓ |
| G2-20 | Nakładki prac polowych docierają do renderu (bit Overlay w brudnym prostokącie), test C++ | sim, render | ~40 | ✓ |
| G2-21 | Tragarz z kamieniem do robotnika bez drogi przy drzwiach (Remake wymaga tylko ścieżki pieszej), scenariusz `build_road_store_no_road` bez `knownBug` | sim | ~10 | ✓ |
| G2-22 | Animacja Work1 przy kopaniu placu, 44 ticki na kafel | sim | ~10 | ✓ |
| G2-23 | Cykl uderzenia 5+6, obrót 1 tick po przejściu, test 11 ticków na uderzenie | sim, tests | ~60 | ✓ |
| G2-24 | Zakładka budowy: płaskie przyciski, tytuł przy Wstecz, ikony w naturalnym rozmiarze, poprawka B2–B4 | ui, game | ~120 | ✓ |
| G2-25 | Czerwony X kursora w trybach pól, tabliczka planu o kafel w prawo i w dół, poprawka W4 | game | ~15 | ✓ |
| G2-26 | Grube, wygładzone ramki kursora (2 px × zoom), płotki i znaczniki z `GUI_a.rxx` z gładkimi cieniami | render, game | ~60 | ✓ |
| G2-27 | Przełączenie kursora na drogę dopiero po ticku z planem domu (bez mignięcia) | game | ~15 | ✓ |
| G2-28 | Panel domu: obrazki w naturalnym rozmiarze, wyśrodkowane, liczniki placu czcionką Grey; komórki magazynu jako płaskie przyciski | ui | ~10 | ✓ |
| G2-29 | Import misji: `ADD_WARE_TO_LAST` do magazynu, test TSK01 i TSK20 | game, tests | ~90 | ✓ |
| G2-30 | Czekanie robotnika drogi i winnicy na stałej klatce Work1 | sim | ~20 | ✓ |
| G2-31 | Kafel gotowego pola z rejestru pól (bit `Field` w brudnym prostokącie) | sim, render, game | ~110 | ✓ |
| G2-32 | Assert siatki zajętości: wyjście z domu nie zwalnia wejścia zajętego przez wchodzącego | sim, tests | ~40 | ✓ |
| G2-33 | Kursor drogi w klatce planu, wiersz towarów jak w Remake, droga pod wejściem po kaflu drzwi, build release; donoszenie kamienia nieodtworzone | sim, render, ui, game | ~60 | ✓ |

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
([sesja 45](sessions/2026-10-27-combat-review.md)), a termin następnej sesji przeglądowej, `c45fb84..main` (około
16 tys. dodanych linii w `src`), wybiera właściciel.

## Dalej

Faza 4 to grywalna misja: warunki zwycięstwa, skrypty, AI i mgła wojny. Faza 5 to pełna gra z menu, zapisem z UI,
dźwiękiem i kampanią. Później edytor map i multiplayer. AI i edytor to odstępstwa #10 i #11 w
[deviations.md](design/deviations.md).
