# Roadmapa

Co trwa, co dalej i co czeka na decyzję właściciela projektu. Fazy 0 (pierwszy obraz), 1 (świat z misji) i 2 (wojsko)
są zamknięte, trwa faza 3, gospodarka. Rzeczy zauważone, ale jeszcze nie zaplanowane, są w [backlogu](backlog.md),
a decyzje w [rejestrze ADR-ów](decisions/README.md). Stan faz zmienia tylko właściciel projektu.

## Gospodarka

Etapy G1 ([ADR-0015](decisions/0015-economy-g1.md)) i G2 ([ADR-0018](decisions/0018-economy-g2.md)) są zamknięte.
W G3, pozostałych łańcuchach produkcji, research, projekt ([notatka](design/economy-g3-production.md)) i
[ADR-0019](decisions/0019-economy-g3.md) są gotowe, implementacja trwa według kolejki poniżej. Młyn, piekarnia,
rzeźnia, garbarnia, huta żelaza i złota oraz cztery domy broni i zbroi pracują; te ostatnie robią to, co gracz
zamówi w panelu domu. Kamieniołom też pracuje: kamieniarz szuka kamienia w zasięgu liczonym po ścieżce, kopie go
twarzą na północ, każde kopnięcie obniża złoże o etap i wyrównuje teren, a po powrocie praca w domu daje 3 kamienie.
Po ostatnim kopnięciu zostaje grunt, który ostatni kawałek kamienia już pokazywał, a sąsiednie kafle z czystą trawą
zachowują wygląd z mapy. Kopalnie węgla, żelaza i złota też pracują: górnik nie wychodzi z domu, na początku cyklu
wybiera kafel najbogatszego etapu w prostokącie wokół wejścia, a na końcu obniża go o etap. Wyczerpany węgiel staje
się ziemią, a żelazo i złoto zostają wyczerpaną górą. Pola mają już wiek i ściernisko zamiast etapu, a wygląd
wynika z wieku. Rosnąć zaczną dopiero w #8b.

Do sprawdzenia w grze: domy z robotnikiem z misji (szkoła dopiero w G4) i towarami z magazynu, przyciski −/+
zamówień (lewy ±1, prawy ±10, Shift ×100), blok „Cost:” pod zamówieniami, kamieniarz przy górze (wybór kamienia,
animacje, obniżanie i znikanie góry), wygląd terenu wokół wyczerpanego kamienia (czy trawa obok już nie obraca się
i czy grunt pasuje do ostatniego kawałka), górnicy w trzech kopalniach (wydobycie, wyczerpany węgiel jako ziemia)
oraz to, że pola z misji wyglądają tak samo jak wcześniej.

Czeka na decyzję właściciela: dojrzałe pole z misji (zboże w etapie 5, wino w etapie 3). Remake daje mu wiek tuż
przed dojrzałością, więc da się je zebrać dopiero przy pierwszej wizycie koła wzrostu, czyli po 1–200 tickach. U nas
wygląd wynika z wieku, więc do wyboru są dwie opcje. Pierwsza to wiek 255: wygląd dojrzały i zbiór od razu, do 20 s
wcześniej niż w Remake. Druga to wiek jak w Remake: czas taki sam, ale do 20 s wygląd poprzedniego etapu.
Rekomendacja: 255, bo różnica jest krótka, a pole wygląda poprawnie.

Przed każdym plasterkiem `sim` idzie tani plasterek mapujący. Skutek kopnięcia dla terenu siedzi w jednej funkcji
(`digStone`), żeby później dołożyć „grunt pod kamieniem” z nowego formatu map
([kierunki produktu](design/product-directions.md)). Przed #11 trzeba jednego pytania do researchera o kroki rybaka
w domu i jego powrót po nieudanym połowie. Nowe panele składa się z `kr/ui/panel_kit.hpp`, a nową pracę na klatkę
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
| 8b | Koło wzrostu pól (200 kubełków, przed jednostkami), scenariusz zboża 6001–6200 i wina 4601–4800 ticków | `sim` nowy `field_growth.cpp`, `world` | 150 | · |
| 8c | Losowy wiek pól z misji (połowa przerwy do następnego etapu, `RngKey`), `cropField` z rejestru | `game` import misji, `mission_terrain.cpp` | 140 | · |
| 9 | Rolnik: żniwa i siew, listy bliska i daleka, zmiana celu na siew | `sim` praca w terenie, `work_plans.json` | 220 | · |
| 10 | Winiarz | `sim` praca w terenie, `work_plans.json` | 120 | · |
| 11 | Rybak: cel z kierunkiem, połów z ławicy w akwenie | `sim` praca w terenie, zwierzęta | 220 | · |
| 12 | Chlewnia i stajnia: wiek zwierząt, karmienie, wypuszczanie | `sim` cykl pracy i dom, `work_plans.json` | 180 | · |
| 13 | Render zwierząt w chlewni i stajni | render domów | 150 | · |
| 14 | Powody wyczerpania, zdarzenie `HouseExhausted`, etykieta w panelu domu | `sim` szukanie i dom, `ui` panel domu | 200 | · |

| Etap | Zakres | Research | |
|---|---|---|---|
| G1 | Towary, dom z wejściami i wyjściami, pracownik, drwal i tartak, drzewa, tragarze, magazyn, drogi cywilów, minimalny panel domu | E1–E11, E17, E18 | ✓ |
| G2 | Budowa: plan domu, robotnicy, plac budowy, drogi i pola, menu budowy | E12–E15 | ✓ |
| G3 | Pozostałe łańcuchy produkcji | E16, E23 | ▶ |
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
18,5 tys. dodanych linii w `src`), wybiera właściciel. Ta sesja napisze też testy logiki z §10 i §11 notatek produkcji
i logistyki G1.

## Dalej

Faza 4 to grywalna misja: warunki zwycięstwa, skrypty, AI i mgła wojny. Faza 5 to pełna gra z menu, zapisem z UI,
dźwiękiem i kampanią. Później edytor map i multiplayer. AI i edytor to odstępstwa #10 i #11 w
[deviations.md](design/deviations.md).
