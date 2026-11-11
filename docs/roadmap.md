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
Do sprawdzenia w grze: domy z robotnikiem z misji (szkoła dopiero w G4) i towarami z magazynu, przyciski −/+
zamówień (lewy ±1, prawy ±10, Shift ×100), blok „Cost:” pod zamówieniami, to, że kamień i rudy na mapach wyglądają
tak samo jak przed #4, oraz kamieniarz przy górze: wybór kamienia, animacje, obniżanie góry i jej znikanie (wygląd
wyczerpanego kamienia i przejść to jeszcze #6). Kopalnię dalej stawia się na kaflu brzegu góry bez rudy, jak
w Remake; złoże czyta tylko górnik. Przed każdym plasterkiem `sim` idzie tani plasterek mapujący. Skutek kopnięcia
dla terenu siedzi w jednej funkcji (`digStone`), żeby później dołożyć „grunt pod kamieniem” z nowego formatu map
([kierunki produktu](design/product-directions.md)). Przed #8 trzeba potwierdzić, czy Remake losuje wiek pól z misji przy wczytaniu, a
przed #11 jedno pytanie do researchera o kroki rybaka w domu i jego powrót po nieudanym połowie. Po #6 właściciel
porównuje w grze wygląd terenu wokół wyczerpanego kamienia. Nowe panele składa się z `kr/ui/panel_kit.hpp`, a nową
pracę na klatkę dokłada się do fazy z [ADR-0010](decisions/0010-in-game-ui.md).

| # | Cel | Pliki / obszar | Szac. linii | |
|---|---|---|---|---|
| 1 | Reguła czasu kroków, grupy i ułamkowe powtórzenia, plany młyna, piekarni, rzeźni, garbarni, huty żelaza i złota: domy pracują i produkują | `data` work_plans, `sim` cykl pracy, `work_plans.json` | 250 | ✓ |
| 2 | Stan zamówień, komenda `SetWareOrder` z kodekiem i zapisem, wiersze zamówień w panelu domu | `sim` dom i komendy, `ui` panel domu | 220 | ✓ |
| 3 | Receptury per towar, `PickOrder`, limit sumy wyjść, `WareOrderCompleted`, plany czterech warsztatów, blok „Costs” | `data` work_plans, `sim` cykl pracy, `ui` panel domu | 280 | ✓ |
| 4 | Bajt złoża obok bitów miejsc kopalni (`m_mineSites`): tabela `deposits.json`, zapis, przejezdność, import, wygląd z wariantami w renderze | `data`, `sim` teren, import mapy, render terenu | 280 | ✓ |
| 5 | Ogólne rodzaje celów, obszar szukania po ścieżce, kamieniarz i kopanie kamienia z wyrównaniem | `sim` praca w terenie, teren | 300 | ✓ |
| 6 | Wyczerpany kamień: czysty grunt, wygląd i przejścia kafli ze złożem, koszt przeliczenia przejść | `sim` teren, render terenu | 200 | ▶ |
| 7 | Górnicy: wybór kafla rudy, obniżanie etapu, plany trzech kopalni | `sim` cykl pracy, `work_plans.json` | 200 | · |
| 8 | Wiek pól i ściernisko, koło wzrostu, `cropField` z rejestru, wiek pól z misji | `sim` rejestr pól i wzrost, `map_objects.json`, import misji | 280 | · |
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
18,2 tys. dodanych linii w `src`), wybiera właściciel. Ta sesja napisze też testy logiki z §10 i §11 notatek produkcji
i logistyki G1.

## Dalej

Faza 4 to grywalna misja: warunki zwycięstwa, skrypty, AI i mgła wojny. Faza 5 to pełna gra z menu, zapisem z UI,
dźwiękiem i kampanią. Później edytor map i multiplayer. AI i edytor to odstępstwa #10 i #11 w
[deviations.md](design/deviations.md).
