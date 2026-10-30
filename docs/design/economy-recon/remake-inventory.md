# Inwentaryzacja gospodarki KaM Remake (mapa źródeł do fazy 3)

Źródło: `D:\Projekty\kam_remake_ref` (`c24539f`, odczyt). Ścieżki względem repo Remake'a; liczby linii z grepu (zweryfikowane),
role z nazw procedur (nie czytałem implementacji). Changelog `r_____`: 3 wpisy (teren po pędzlach, powtórki bez AI, zwierzęta
blokujące jednostki), żaden nie dotyczy gospodarki.

## 1. Podsystemy

| # | Podsystem | Pliki (linie) | Byty | Zależy od |
|---|---|---|---|---|
| S1 | Dane statyczne | `res/KM_ResHouses.pas` (993), `KM_ResWares.pas` (318), `KM_ResUnits.pas` (714), `KM_ResTypes.pas` (345) | specyfikacje, `HOUSE_DAT_X`, `WARFARE_COSTS`, ceny rynku | `houses.dat`, `unit.dat` |
| S2 | Dom bazowy | `houses/KM_Houses.pas` (2659), `KM_HouseCollection.pas` (474) | wejścia/wyjścia towarów, `UpdateDemands`, `UpdateState`, tryb dostawy | S1, S3, S5 |
| S3 | Logistyka tragarzy | `hands/KM_HandLogistics.pas` (3130), `KM_WareDistribution.pas` (143), `units/tasks/KM_UnitTaskDelivery.pas` (607) | oferty, popyt, kolejka, koszt trasy, cache | S2, S5, teren |
| S4 | Budowa | `hands/KM_HandConstructions.pas` (1443), `tasks/KM_UnitTaskBuild.pas` (1032), `hands/KM_HandLocks.pas` (170) | listy planów/pól/napraw, przydział budowniczych | S2, S3, S5, S6 |
| S5 | Obywatele, plan pracy | `units/KM_Units.pas` (2883), `KM_UnitWorkPlan.pas` (688), `tasks/KM_UnitTaskMining.pas` (442), `KM_UnitsCollection.pas` (415) | cykl pracy per dom, szukanie domu | S1, S2, S6 |
| S6 | Teren gospodarczy | `terrain/KM_Terrain.pas` (5501, wycinki), `KM_TerrainDeposits.pas` (219), `KM_TerrainFinder.pas` (302), `KM_TerrainWalkConnect.pas` (454), `res/KM_ResMapElements.pas` (307) | pola, drzewa, kamień, złoża, ryby, `CanPlaceHouse`, `CanAddField` | `mapelem.dat`, `tiles.json` |
| S7 | Magazyn | `houses/KM_HouseStore.pas` (280) | liczniki, flagi „nie przyjmuj/nie wydawaj” | S2, S3 |
| S8 | Szkoła | `houses/KM_HouseSchool.pas` (366), `tasks/KM_UnitTaskSelfTrain.pas` (129), `KM_Hand.pas` (`TrainUnit` 538) | kolejka, 1 złoto/obywatel | S2, S3, S5 |
| S9 | Głód, karczma | `houses/KM_HouseInn.pas` (179), `tasks/KM_UnitTaskGoEat.pas` (209), `KM_UnitTaskGoOutShowHungry.pas` (61), `KM_Units.pas` (kondycja) | sloty, kondycja, myśli | S2, S5 |
| S10 | Rynek | `houses/KM_HouseMarket.pas` (643), ceny w `KM_ResWares.pas` | `AttemptExchange`, `RatioFrom/To`, `MARKET_TRADEOFF_FACTOR=2.2` (`KM_ResWares.pas:51`) | S1, S2, S3 |
| S11 | Domy specjalne | `houses/KM_HouseWoodcutters.pas` (107), `KM_HouseSwineStable.pas` (116), `KM_HouseArmorWorkshop.pas` (82) | drwal (punkt flagi), chlew, zbrojownia | S2, S5 |
| S12 | UI gospodarcze | `gui/pages_game/KM_GUIGameHouse.pas` (1704), `KM_GUIGameBuild.pas` (223), `KM_GUIGameRatios.pas` (220), `KM_GUIGameStats.pas` (292), `hands/KM_HandStats.pas` (1074) | panel domu, menu budowy, proporcje | S2-S4 |

Poza zakresem (wojsko): `KM_HouseBarracks.pas` (438), `KM_HouseTownHall.pas` (209), `KM_UnitWarrior.pas`.

**Dane:** `houses.dat`, `unit.dat` binarne, z instalacji, nie ma ich w repo (`KM_ResHouses.pas:799`, `KM_ResUnits.pas:531`);
`mapelem.dat` binarny w repo (`KM_Resource.pas:192`); `tiles.json` JSON; `text.*.libx` tekst. Zahardkodowane w kodzie: towary,
ceny rynku, koszty uzbrojenia (`KM_ResWares.pas:51-72`), tabela domów `HOUSE_DAT_X`.

**Pliki wspólne:**

| Plik | Dzielą |
|---|---|
| `KM_Houses.pas` | S2-S4, S7-S12 |
| `KM_Units.pas`: `TKMCivilUnit` 421, `TKMSettledUnit` 462, `TKMUnitCitizen` 678, `TKMUnitSerf` 793, `TKMUnitWorker` 964 | S3, S4, S5, S8, S9 |
| `KM_HandLogistics.pas` | S3 i każdy dom z towarami |
| `KM_Hand.pas` (`AddHouse` 1286, `AddRoad` 971, `AddField` 977, `FindInn` 1445, `HouseDestroyed` 1562) | S4, S8, S9, S12 |
| `KM_Terrain.pas` | S4, S5, S6 |
| `KM_UnitActionGoInOut.pas` (522), `KM_UnitActionWalkTo.pas` (1424) | S3, S4, S5 |

## 2. Pokrycie istniejącym researchem (`docs/research/kam-remake/`)

| Podsystem | Stan | Odsyłacz; luka |
|---|---|---|
| S1 | częściowo | `data-formats.md` §6 (układ binarny); brak: zawartość domów, koszty, cennik, drzewo odblokowań |
| S2 | częściowo | `simulation.md` §4 (limit 5, pętla produkcji); brak: `UpdateDemands`, tryby dostawy |
| S3 | częściowo | `simulation.md:104-119` (ważność, koszt, kary); brak: wzory, cache, ponowny przydział, `Abandon*`, proporcje |
| S4 | częściowo | `simulation.md:120-124`; brak: zadania budowy, drogi, pola, naprawa, walidacja miejsca |
| S5 | częściowo | `simulation.md:93-102` (przykład górnika); brak: plany pozostałych domów, `FindHome` |
| S6 | częściowo | `terrain-pace.md` (wzrost, skan); brak: wycinka, kamień, złoża, ryby, sadzenie |
| S7, S10, S11 | brak | (S7: tylko kara +1000 w ocenie) |
| S8 | częściowo | `simulation.md:131-134`; brak: czasy, kolejka |
| S9 | częściowo | `simulation.md:125-130` (2700/360, jedzenie); brak: karczma, `GoEat`, myśli |
| S12 | brak | `gui-gameplay-layout.md` ma tylko ogólny panel |

ADR-0007 (`docs/decisions/0007-houses.md`) dotyczy danych i stanu domów; zakresu nie weryfikowałem.

## 3. Wycinki researchu (≤3 pytania, 300-500 linii lub plik danych; linie to starty funkcji z grepu)

| ID | Źródło | Pytania (zachowanie obserwowalne) |
|---|---|---|
| E1 S1 | `KM_ResHouses.pas` 51-230, 799-993 + `houses.dat` | Co każdy dom przyjmuje i produkuje? Koszty budowy? Pracownik, `WorkerWork/Rest`? |
| E2 S1 | `KM_ResWares.pas` 1-318 | Lista towarów i kategorie? Model ceny rynkowej? |
| E3 S5 | `KM_UnitWorkPlan.pas` 240-616 | Cykl pracy każdego domu (kroki, ticki)? Warunki braku pracy? Wybór drzewa/pola? |
| E4 S5 | `KM_UnitTaskMining.pas` | Automat cyklu i czasy? Odkładanie wyniku, odpoczynek? Dom zamknięty lub zniszczony? |
| E5 S5 | `KM_Units.pas` 421-760 | `FindHome`, wolne etaty? Komunikaty „brak pracownika”? Dom zamknięty dla pracownika? |
| E6 S2 | `KM_Houses.pas` 1523-2060 | Reguły przyjmowania i wydawania, limity? `WareOrder`? Tryby dostawy? |
| E7 S2 | `KM_Houses.pas` 2221-2440 | Popyt domu na towar? Zużycie wejść? Kolejność w `UpdateState`? |
| E8 S3 | `KM_HandLogistics.pas` 796-1330 | Kiedy powstaje i znika oferta/popyt? `ValidDelivery`? Rodzaje popytu? |
| E9 S3 | `KM_HandLogistics.pas` 1398-1780 | Wzór kosztu pary? Kary i preferencje? Lepszy popyt w drodze? |
| E10 S3 | `KM_HandLogistics.pas` 503-615, 1978-2370 | Kto bierze które zlecenie? Porzucenie dostawy? Kolejność zdarzeń? |
| E11 S3 | `KM_UnitTaskDelivery.pas` | Fazy i czasy dostawy? Dostawa do jednostki? Po porzuceniu? |
| E12 S4 | `KM_HandConstructions.pas` 175-258, 1129-1443 | Przydział budowniczych, priorytety? Liczba robotników? |
| E13 S4 | `KM_UnitTaskBuild.pas` 1-520 | Etapy drogi, pola, winnicy? Czasy, zużycie towarów? |
| E14 S4 | `KM_UnitTaskBuild.pas` 520-1032, `KM_Houses.pas` 1197-1296 | Etapy domu, postęp drewno→kamień? Naprawa? |
| E15 S6 | `KM_Terrain.pas` 4611-4900, `KM_HandLocks.pas` | Warunki postawienia domu, pola, drogi? Blokady? |
| E16 S6 | `KM_Terrain.pas` 2392-2760, `KM_TerrainDeposits.pas` | Pola, winnice, droga, kamień, ruda, złoża? |
| E17 S6 | `KM_Terrain.pas` 2756-3260 | Wybór drzewa i kierunku, sadzenie, wycinka, ryby, czasy? |
| E18 S7 | `KM_HouseStore.pas` | Pojemność, flagi, wpływ na logistykę? |
| E19 S8 | `KM_HouseSchool.pas`, `KM_UnitTaskSelfTrain.pas` | Kolejka, czas, złoto, wyjście absolwenta, anulowanie? |
| E20 S9 | `KM_HouseInn.pas`, `KM_UnitTaskGoEat.pas`, `KM_UnitTaskGoOutShowHungry.pas` | Sloty, wybór jedzenia, przyrost kondycji, kiedy idzie, komunikat? |
| E21 S9 | `KM_Units.pas` 1934-2200, 2560-2700 | Spadek kondycji, progi, śmierć z głodu, myśli? |
| E22 S10 | `KM_HouseMarket.pas` (134-300, 376-530) | Kurs, czas transakcji, kolejność dostaw, limity? |
| E23 S11 | `KM_HouseWoodcutters.pas`, `KM_HouseSwineStable.pas`, `KM_HouseArmorWorkshop.pas` | Wyjątki produkcji? |
| E24 S3 | `KM_WareDistribution.pas`, `KM_GUIGameRatios.pas` | Domyślne proporcje, wpływ na wybór, UI? |
| E25 S12 | `KM_GUIGameHouse.pas` (wybrane), `KM_GUIGameBuild.pas` | Panel domu, menu budowy, odblokowanie? |

## 4. Minimalna pierwsza pętla: drwal → tartak → magazyn z tragarzem

| Krok | Wycinki | Po co |
|---|---|---|
| 1 | E1 (drwal, tartak, magazyn, szkoła), E2 (pień, deska) | dane domów i towarów |
| 2 | E6, E7 | wejścia, wyjścia, popyt domu |
| 3 | E3, E4 (drwal, tartak), E17 | cykl pracy i wycinka |
| 4 | E8, E9, E10, E11 | tragarz: oferta, przydział, dostawa (rdzeń) |
| 5 | E18 | magazyn jako odbiorca i źródło |
| 6 | E5 | pracownik zajmuje dom |

Następnie: E15, E12-E14 (budowa), E19-E21 (szkoła, głód), E16, E22-E25. Pierwsza pętla bez budowy: domy ukończone od
startu (jak z misji, ADR-0007).

## Attention

- Granice linii w §3 to starty funkcji, nie sprawdzone zakresy; brief je doprecyzuje.
- `houses.dat`/`unit.dat` nie ma w kopii referencyjnej; E1 wymaga instalacji `D:\Gry\KaM Remake Beta r16397`.
