# KaM Remake: popyt domu i aktualizacja stanu domu (E7, faza 3)

Zakres: `UpdateDemands`, zużycie wejść, `UpdateState` domu. Ścieżki `path:line` w kopii Remake'a (`c24539f`), `src/`. Bez dublowania `simulation.md` §4. Logistykę (kolejka, koszt, przydział) tylko nazywam: `hands/KM_HandLogistics.pas`. **O** = Observable, **I** = Internal. Sekcja po r16397 (`Changelog.txt:17-24`) nie dotyka tych ustaleń.

## 1. Popyt domu (`TKMHouse.UpdateDemands`)

### 1.1 Limity i proporcje

| Wielkość | Wartość | Źródło | Zn. |
|---|---|---|---|
| Sloty wejść | 4; `wtAll`, `wtWarfare`, `wtNone` pomijane | `houses/KM_Houses.pas:2239-2241` | I |
| Maks. sztuk towaru w domu | 5; magazyn, koszary, rynek, ratusz bez limitu | `common/KM_Defaults.pas:299`; `KM_Houses.pas:1666-1673` | O |
| Maks. otwartych (niezaspokojonych) zamówień na slot | 5; ratusz 30 | `KM_Houses.pas:2223-2232` | O |
| Docelowy zapas slotu | proporcja gracza 0..5, per para towar-dom, domyślnie 5 | `KM_Houses.pas:2045-2048`; `hands/KM_WareDistribution.pas:73, 100` | O |
| Zamówienie | po 1 sztuce, zwykłe (`dtOnce`, `diNorm`) | `KM_Houses.pas:2263`; `KM_HandLogistics.pas:1127-1136` | I |

Proporcje z ustawieniem gracza (reszta par dom-towar, w tym tartak i pnie: stałe 5), `KM_WareDistribution.pas:12-17`; domyślne 3533 dla węgla i 25 dla drewna to zmiana sprzed r16397 (`Changelog.txt:81`):

| Towar | Domyślnie |
|---|---|
| żelazo | kuźnia broni 5, kuźnia zbroi 5 |
| węgiel | kuźnia żelaza 3, hutnik 5, kuźnia broni 3, kuźnia zbroi 3 |
| deski | warsztat zbroi 2, warsztat broni 5 |
| zboże | młyn 4, chlew 5, stajnia 3 |

### 1.2 Algorytm przebiegu (per slot, `KM_Houses.pas:2244-2275`)

`D` = `WareDeliveryCnt` (zapas w domu + zamówienia w drodze lub czekające), `C` = `WareDemandsClosing` (zamówienia skasowane, lecz towar już niesiony), `In` = sztuki w domu, `Z` = proporcja.

| Krok | Formuła |
|---|---|
| `r` | `D - C` |
| `doZapasu` | `Z - r` |
| `otwarte` | `r - In` |
| `doLimitu` | `maks.zamówień - otwarte` |
| `zmiana` | `min(doLimitu, doZapasu)` |
| `zmiana > 0` | tyle zamówień po 1 szt., `D += zmiana` (popyt rośnie) |
| `zmiana < 0` | kasowanie `-zmiana` zamówień, `D -= skasowane`, `C += zaplanowane` (popyt maleje) |

**O**: pusty tartak (`Z=5`): od razu 5 zamówień pni, `D=5`.

### 1.3 Kiedy popyt rośnie i maleje

| Zdarzenie | Efekt | Źródło | Zn. |
|---|---|---|---|
| Aktywacja domu | jeden przebieg (`wtAll`/`wtWarfare`: stałe zamówienie) | `KM_Houses.pas:649-666, 701` | O |
| Pobranie wejścia (`WareTakeFromIn`) | `D`, `In` maleją o ilość; za każdą sztukę, gdy `D < Z`, +1 zamówienie; potem przebieg | `:1956-1967` | O |
| Wejście tragarza z towarem (`WareAddToIn`) | `In += ile`, `D` bez zmian (zamówienie zamyka się); przebieg | `:1723-1738` | I |
| Zamknięcie zamówienia (`HouseDemandWasClosed`) | `D -= 1` (chyba że tragarz już wszedł), `C -= 1`; przebieg | `:1676-1705` | I |
| `WareAddToOut`, `WareTakeFromOut` | tylko przebieg | `:1772-1773, 2007-2008` | I |
| Zmiana proporcji (komenda gracza) | przebieg dla wszystkich ukończonych domów gracza | `houses/KM_HouseCollection.pas:416-423`; `game/gip/KM_GameInputProcess.pas:1057-1061` | O |

- **O**: popyt nie ma zegara. Zmienia się tylko przez zdarzenia z tabeli; `UpdateState` go nie dotyka (sekcja 3).
- **O**: obniżenie proporcji nie zabiera towaru z domu ani nie odbiera niesionego. Natychmiast kasowane są tylko zamówienia nie podjęte (`BeingPerformed = 0`); podjęte dojdą do celu (`KM_HandLogistics.pas:1038-1070`). Autorzy opisują tę lukę w komentarzu (`KM_Houses.pas:2217-2220`).
- **O**: tryb dostawy (`dmClosed`, `dmDelivery`, `dmTakeOut`) nie występuje w `UpdateDemands`; wpływa na przyjmowanie i oferty (E6, `WareCanAddToIn` `:1820`; logistyka `KM_HandLogistics.pas:1251, 1270-1282, 1868`). Nie zweryfikowano, gdzie `dmClosed` blokuje zwykły dom.
- **I**: rynek nadpisuje `UpdateDemands` (`houses/KM_HouseMarket.pas:455`); poza pierwszą pętlą.

## 2. Zużycie wejść przy produkcji

Nie w `KM_Houses.pas` (tam tylko księgowanie `WareTakeFromIn`). Plan: `units/KM_UnitWorkPlan.pas:124-131` (`ResourcePlan`), pobranie: `units/tasks/KM_UnitTaskMining.pas:344-351`.

| Zasada | Wartość | Źródło | Zn. |
|---|---|---|---|
| Plan | do 2 wejść (towar, ilość) i 1-2 wyjścia | `KM_UnitWorkPlan.pas:124` | O |
| Ilość wyjścia na cykl | `ResProductionX` domu z `houses.dat`, ta sama dla obu wyjść; rybak 1 (`res/KM_ResHouses.pas:801`) | `KM_UnitWorkPlan.pas:128-130` | O |
| `ResProductionX` drwala i tartaku | **nieustalone**: plik binarny nie jest w checkoucie (pole w `data-formats.md:240`, otwarte w `terrain-resources.md:193`) | | -- |
| Warunek startu cyklu | wejścia w domu >= wymagane **i** wyjście każdego produktu `< 5`; inaczej plan odrzucony | `units/KM_Units.pas:744-750` | O |
| Pobranie wejść | na początku pracy, po wejściu pracownika, razem z `hstWork` | `KM_UnitTaskMining.pas:339-348` | O |
| Oddanie wyjścia | po animacji, tylko gdy zasób zdobyty (`ResAcquired`); wejścia przy porażce przepadają; potem `hstIdle` i `AfterWorkIdle` | `:399-424` | O |

Zużycie na jeden cykl (`KM_UnitWorkPlan.pas`):

| Dom | Wejście | Wyjście (x`ResProductionX`) | Linia |
|---|---|---|---|
| Drwal | brak | pień | 267 |
| Tartak | 1 pień | deska | 378 |
| Młyn, piekarnia | 1 zboże; 1 mąka | mąka; chleb | 454, 461 |
| Rzeźnia, garbarnia | 1 świnia; 1 skóra | kiełbasa; skóra wyprawiona | 479, 471 |
| Chlew, stajnia | 1 zboże | świnia i skóra; koń | 328, 341 |
| Warsztat broni | 1 deska (tarcza); 2 deski (topór, włócznia, łuk) | broń | 400, 413, 427, 441 |
| Warsztat zbroi | 1 skóra | zbroja skórzana | 387 |
| Kuźnie broni i zbroi | 1 żelazo + 1 węgiel | wyrób | 516-572 |
| Hutnik, huta złota | 1 ruda + 1 węgiel | żelazo; złoto | 585, 597 |

- **O**: tartak: animacja Work1 x1, Work2 x25, Work5 x1 (`:379-381`; to argumenty `SubActAdd`, czas w tickach nieustalony).
- **O**: pobranie wejścia uruchamia dozamówienie sztuki (1.3), więc przy towarze w magazynie dom ma stale w drodze następny pień.

## 3. `UpdateState` i okresowe aktualizacje domu

Wywołanie co tick, pętla od ostatniego domu do pierwszego, zniszczone pomijane (`KM_HouseCollection.pas:426-436`). Tick = 100 ms (przyjęte: `TIME_BETWEEN_MESSAGES = 4*600` = "4 minuty", `KM_Defaults.pas:390`).

| Krok (`KM_Houses.pas:2334-2392`) | Co | Okres | Zn. |
|---|---|---|---|
| 1 | Dom nieukończony: flaga "gotowy do budowy", gdy jest dostawa do domu; ujawnianie terenu planu; **koniec funkcji** | co 20 ticków (`:2337, 2347-2361`) | I |
| 2 | `fTick := aTick` | tick | I |
| 3 | Zamiana trybu dostawy z "nowego" na rzeczywisty | 10 ticków po kliknięciu (`:377, 929, 2367`) | O |
| 4 | Licznik "dom bez pracownika": -1 co tick, gdy dom może mieć pracownika, nie ma go, nie jest zamknięty dla pracownika ani koszarami; przy 0 komunikat i reset | 2400 ticków (`:2372-2387`, `:552`); reset przy obecności pracownika | O |
| 5 | `MakeSound` | tick | O |
| 6 | `IncAnimStep` | tick | I |

- **O**: pierwszy komunikat "dom bez pracownika" po 4 min od ukończenia (licznik startuje przy tworzeniu, maleje po ukończeniu), potem co 4 min. Filtr "dom człowieka" z komentarza (`:2370`) nie jest w tej funkcji (nie zweryfikowano, czy w `ShowMsg`).
- **I**: `UpdateState` nie zawiera zegara popytu, produkcji ani wydawania towaru. Produkcja idzie zadaniem pracownika, popyt zdarzeniami (1.3), oferty przez `WareAddToOut`.
- **I**: mgła wojny co `FOW_PACE = 10` ticków (`KM_Defaults.pas:18`; `KM_Houses.pas:2204, 2352`), śnieg (`:2200`); poza zakresem.

Kolejność widoczna w grze (pętla tartaku):

| # | Zdarzenie | Stan |
|---|---|---|
| 1 | Dom ukończony | 5 zamówień pni, `D=5` |
| 2 | Tragarz wnosi pień | `In=1`, `D=5` |
| 3 | Pracownik: `In >= 1` i `Out < 5` | cykl startuje |
| 4 | Początek pracy | `In=0`, `D=4`, potem nowe zamówienie `D=5`, `hstWork` |
| 5 | Animacja | zapasy bez zmian |
| 6 | Koniec animacji | `Out += ResProductionX`, oferta dla logistyki, `hstIdle`, odpoczynek |

Źródła: `KM_Houses.pas:1724, 1956-1967`; `KM_UnitTaskMining.pas:342-348, 415, 423`; `KM_Houses.pas:1754, 1769`.

## Attention

- `ResProductionX` drwala i tartaku wymaga czytnika `houses.dat` (importer, E1).
- Poza E7: blokada `dmClosed` (E6); `CloseDemand` i wywołanie `HouseDemandWasClosed` (E8+).
