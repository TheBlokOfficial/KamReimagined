# Roadmapa

Co trwa, co dalej i co czeka na decyzję właściciela projektu. Fazy 0 (pierwszy obraz), 1 (świat z misji) i 2 (wojsko)
są zamknięte, trwa faza 3, gospodarka. Rzeczy zauważone, ale jeszcze nie zaplanowane, są w [backlogu](backlog.md),
a decyzje w [rejestrze ADR-ów](decisions/README.md). Stan faz zmienia tylko właściciel projektu.

## Gospodarka

Etapy G1 ([ADR-0015](decisions/0015-economy-g1.md)) i G2 ([ADR-0018](decisions/0018-economy-g2.md)) są zamknięte.
G3, pozostałe łańcuchy produkcji ([notatka](design/economy-g3-production.md),
[ADR-0019](decisions/0019-economy-g3.md)), ma całą kolejkę poniżej scaloną i czeka na sprawdzenie w grze. Młyn, piekarnia,
rzeźnia, garbarnia, huta żelaza i złota oraz cztery domy broni i zbroi pracują; te ostatnie robią to, co gracz
zamówi w panelu domu. Kamieniołom też pracuje: kamieniarz szuka kamienia w zasięgu liczonym po ścieżce, kopie go
twarzą na północ, każde kopnięcie obniża złoże o etap i wyrównuje teren, a po powrocie praca w domu daje 3 kamienie.
Po ostatnim kopnięciu zostaje grunt, który ostatni kawałek kamienia już pokazywał, a sąsiednie kafle z czystą trawą
zachowują wygląd z mapy. Kopalnie węgla, żelaza i złota też pracują: górnik nie wychodzi z domu, na początku cyklu
wybiera kafel najbogatszego etapu w prostokącie wokół wejścia, a na końcu obniża go o etap. Wyczerpany węgiel staje
się ziemią, a żelazo i złoto zostają wyczerpaną górą. Pola mają już wiek i ściernisko zamiast etapu, a wygląd
wynika z wieku. Pola rosną (zboże dojrzewa po 6001–6200 tickach, wino po 4601–4800), a pola z misji dostają losowy
wiek w swoim etapie, więc dojrzewają w rozsypce. Rolnik pracuje: ścina dojrzałe zboże (pole staje się
ścierniskiem) i sieje na pustych polach, najpierw w promieniu 5 kafli, a przy 5 zbożach w domu tylko sieje.
Winiarz zbiera dojrzałe winogrona twarzą na północ (winorośl wraca do pierwszego etapu), a wino powstaje po pracy
w domu. Rybak staje przy wodzie, zarzuca, czeka i wyciąga (trzy animacje po kolei), łowi z największej ławicy
w akwenie, a pusta ławica znika. Gdy nic nie złowi, wraca z pustymi rękami. Ticki rybaka zgadzają się z Remake.
Chlewnia i stajnia hodują zwierzęta: każdy cykl zjada zboże i postarza jedno z pięciu zwierząt, a dopiero
zwierzę po wieku 3 wychodzi jako świnia ze skórą albo koń. Zwierzęta widać w domu, rosną z wiekiem. Domy, którym
skończył się surowiec (drwal, kamieniarz, trzy kopalnie, rybak „za daleko od wody” albo „nic nie złowi”), mają
powód wyczerpania, zgłaszają go raz i pokazują szary napis w panelu domu, dopóki surowiec się nie znajdzie.

Sesja 90 domknęła kolejkę G3 (#12–#14). Następny krok wybiera właściciel: research i projekt G4 albo sesja
przeglądowa kodu. Szczegóły są w [notatce sesji 90](sessions/2026-11-13-economy-g3-impl-8.md).

Do sprawdzenia w grze: domy z robotnikiem z misji (szkoła dopiero w G4) i towarami z magazynu, przyciski −/+
zamówień (lewy ±1, prawy ±10, Shift ×100), blok „Cost:” pod zamówieniami, kamieniarz przy górze (wybór kamienia,
animacje, obniżanie i znikanie góry), wygląd terenu wokół wyczerpanego kamienia (czy trawa obok już nie obraca się
i czy grunt pasuje do ostatniego kawałka), górnicy w trzech kopalniach (wydobycie, wyczerpany węgiel jako ziemia),
pola z misji (wygląd jak wcześniej, dojrzewanie w rozsypce), rolnik (żniwa, siew, animacje), dostawa na plac budowy
(czy towar znika z rąk i pojawia się na placu naraz), przeciąganie planu drogi (czy plan pojawia się od razu),
winiarz (zbiór, winogrona w rękach, wino w domu), rybak (wybór miejsca nad wodą, trzy animacje, ryba w rękach,
malejąca i znikająca ławica), chlewnia i stajnia (zwierzęta w domu, ich rośnięcie, hodowca nad zwierzętami, świnie,
skóry i konie co kilka cykli) oraz napis wyczerpania w panelu (położenie, zawijanie, znikanie po odnowieniu).

Dojrzałe pole z misji dostaje wiek 255, więc da się je zebrać od razu. W Remake trzeba poczekać do 20 s
(odstępstwo #36).

Przed każdym plasterkiem `sim` idzie tani plasterek mapujący. Skutek kopnięcia dla terenu siedzi w jednej funkcji
(`digStone`), żeby później dołożyć „grunt pod kamieniem” z nowego formatu map
([kierunki produktu](design/product-directions.md)). Praca w terenie ma listę faz animacji (`workPhases` w
`work_plans.json`). Nowe panele składa się z `kr/ui/panel_kit.hpp`, a nową pracę na klatkę
dokłada się do fazy z [ADR-0010](decisions/0010-in-game-ui.md).

| # | Cel | Pliki / obszar | Szac. linii | |
|---|---|---|---|---|
| 1 | Reguła czasu kroków, grupy i ułamkowe powtórzenia, plany młyna, piekarni, rzeźni, garbarni, huty żelaza i złota: domy pracują i produkują | `data` work_plans, `sim` cykl pracy, `work_plans.json` | 250 | ✓ |
| 2 | Stan zamówień, komenda `SetWareOrder` z kodekiem i zapisem, wiersze zamówień w panelu domu | `sim` dom i komendy, `ui` panel domu | 220 | ✓ |
| 3 | Receptury per towar, `PickOrder`, limit sumy wyjść, `WareOrderCompleted`, plany czterech warsztatów, blok „Costs” | `data` work_plans, `sim` cykl pracy, `ui` panel domu | 280 | ✓ |
| 4 | Bajt złoża obok bitów miejsc kopalni (`m_mineSites`): tabela `deposits.json`, zapis, przejezdność, import, wygląd z wariantami w renderze | `data`, `sim` teren, import mapy, render terenu | 280 | ✓ |
| 5 | Ogólne rodzaje celów, obszar szukania po ścieżce, kamieniarz i kopanie kamienia z wyrównaniem | `sim` praca w terenie, teren | 300 | ✓ |
| 6 | Wyczerpany kamień: czysty grunt, wygląd i przejścia kafli ze złożem, koszt przeliczenia przejść | `sim` teren, render terenu | 200 | ✓ |
| 7 | Górnicy: wybór kafla rudy, obniżanie etapu, plany trzech kopalni | `sim` cykl pracy, `work_plans.json` | 200 | ✓ |
| 8a | Wiek pól i ściernisko w rejestrze, wygląd z progów w `map_objects.json`, zapis 46 | `sim` rejestr pól, `data` | 200 | ✓ |
| 8b | Koło wzrostu pól (200 kubełków, przed jednostkami), scenariusz zboża 6001–6200 i wina 4601–4800 ticków | `sim` nowy `field_growth.cpp`, `world` | 150 | ✓ |
| 8c | Losowy wiek pól z misji (`missionDraw`, `RngKey`) | `sim` world, `data` | 60 | ✓ |
| 8d | `cropField` z rejestru zamiast wyglądu kafli, kontrola przy wczytaniu (F6) | `game` `mission_terrain.cpp` | 80 | ✓ |
| 9 | Rolnik: żniwa i siew, listy bliska i daleka, zmiana celu na siew | `sim` praca w terenie, `work_plans.json` | 220 | ✓ |
| 10 | Winiarz | `sim` praca w terenie, `work_plans.json` | 120 | ✓ |
| 11 | Rybak: cel z kierunkiem, połów z ławicy w akwenie | `sim` praca w terenie, zwierzęta | 220 | ✓ |
| 12 | Chlewnia i stajnia: wiek zwierząt, karmienie, wypuszczanie | `sim` cykl pracy i dom, `work_plans.json` | 180 | ✓ |
| 13 | Render zwierząt w chlewni i stajni | render domów | 150 | ✓ |
| 14 | Powody wyczerpania, zdarzenie `HouseExhausted`, etykieta w panelu domu | `sim` szukanie i dom, `ui` panel domu | 200 | ✓ |

| Etap | Zakres | Research | |
|---|---|---|---|
| G1 | Towary, dom z wejściami i wyjściami, pracownik, drwal i tartak, drzewa, tragarze, magazyn, drogi cywilów, minimalny panel domu | E1–E11, E17, E18 | ✓ |
| G2 | Budowa: plan domu, robotnicy, plac budowy, drogi i pola, menu budowy | E12–E15 | ✓ |
| G3 | Pozostałe łańcuchy produkcji | E16, E23 | ✓ |
| G4 | Ludzie: szkoła, głód, karczma, myśli | E19–E21 | · |
| G5 | Rynek, dystrybucja, statystyki, pełny panel domu | E22, E24, E25 | · |

Numery E odsyłają do [inwentarza researchu](design/economy-recon/remake-inventory.md).

## Czeka na właściciela

- Funkcje spoza oryginału z G1 (tryby drwala, „zabierz”, flagi magazynu) w
  [kierunkach produktu](design/product-directions.md).
- Ocena w grze `shieldLeader` i `rowDepart` (M4) z [sesji 54](sessions/2026-10-30-astar-shape-ranged-facing.md) oraz
  decyzja o [odstępstwach szturmu](design/combat-recon/storm-collision.md).
- Ocena w grze scenariusza marszu przez przejście
  (`kam_reimagined --scenario tests/data/scenarios/march_obstacle.json`) i prędkości gry F5–F8 ze wskaźnikiem.

## Przegląd kodu

Ostatni przegląd kodu: `c45fb84`. Część poprawek z niego jest wciąż otwarta
([sesja 45](sessions/2026-10-27-combat-review.md)), a termin następnej sesji przeglądowej, `c45fb84..main` (około
19,6 tys. dodanych linii w `src`), wybiera właściciel. Ta sesja napisze też testy logiki z §10 i §11 notatek produkcji
i logistyki G1.

## Dalej

Faza 4 to grywalna misja: warunki zwycięstwa, skrypty, AI i mgła wojny. Faza 5 to pełna gra z menu, zapisem z UI,
dźwiękiem i kampanią. Później edytor map i multiplayer. AI i edytor to odstępstwa #10 i #11 w
[deviations.md](design/deviations.md).
