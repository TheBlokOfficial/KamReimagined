# Zadanie dostawy tragarza (E11)

Źródło (repo Remake'a, `c24539f`): `units/tasks/KM_UnitTaskDelivery.pas` (`D:`), `units/actions/KM_UnitActionGoInOut.pas` (`GIO:`), `KM_UnitActionStay.pas` (`ST:`), `KM_UnitActionWalkTo.pas` (`WT:`), `units/KM_Units.pas` (`U:`), `hands/KM_HandLogistics.pas` (`HL:`). Changelog po r16397 (`Changelog.txt:17-23`) nie dotyka dostawy. Wybór oferty i popytu: E8-E10, tu tylko odsyłacze.

**Faza N** = wartość `fPhase` w chwili wyboru akcji (`D:364-400`). Następna akcja jest ustawiana w tym samym ticku, w którym skończyła się poprzednia, i rusza w następnym (Internal, `U:2652-2674`). `Stay(n)` trwa n ticków (`ST:117-120`).

## 1. Fazy zadania

Dom → ukończony dom (`dkToHouse`):

| Faza | Akcja | Czas | Zdarzenie | Źródło |
|---|---|---|---|---|
| 0 | `WalkToSpot(kafel pod drzwiami źródła)` | marsz | dojście do oferty | `D:367` |
| 1 | `GoIn` | ok. 10 ticków* | wejście, niewidzialny od `fStep <= 0` | `D:370`, `GIO:442-446` |
| 2 | `LockedStay(5)` | 5 | na starcie: kontrola oferty, `CheckForBetterDestination`, zdjęcie towaru, `CarryGive`, `TakenOffer` | `D:372-388` |
| 3 | `GoOut` (`Stay(0)`, gdy źródło zburzone) | ok. 10* | wyjście z towarem; faza 4 pomijana | `D:389-395` |
| 4 | `Stay(5)` + myśl `?` | 5 | tylko po zmianie celu (pkt 3) | `D:396-399` |
| 5 | `WalkToSpot(kafel pod drzwiami celu)` | marsz | niesie towar | `D:419` |
| 6 | `GoIn` | ok. 10* | wejście do celu | `D:420` |
| 7 | `LockedStay(5)` | 5 | chwila w środku | `D:421` |
| 8 | oddanie | 0 | `WareAddToIn`, `CarryTake`, `GaveDemand`, `AbandonDelivery`, `fDeliverID := NO_ID`; potem jeden z wariantów niżej | `D:422-449` |
| 9 | koniec zadania | - | - | `D:450` |

\* Czas wejścia/wyjścia = 1 / `GetEffectiveWalkSpeed` ticków (`GIO:440-446`, `res/KM_ResUnits.pas:456-462`). Wartość 10 to **wniosek** z `Speed/240 = 0,1` (`unit-walk.md`), nie odczyt `unit.dat` dla tragarza.

| Ustalenie | Znacznik | Źródło |
|---|---|---|
| Tragarz wchodzi i wychodzi osobną animacją kroku przez drzwi (do kafla drzwi i z powrotem na kafel ulicy), po marszu na kafel pod drzwiami | Observable | `D:367-370`, `GIO:442-444` |
| Towar znika z domu na starcie 5-tickowego postoju, nie po nim | Observable | `D:383-387` |
| Wyjście przy zajętym kaflu ulicy: wolny sąsiedni lewy/prawy (losowo, gdy oba), inaczej popchnięcie bezczynnego sojusznika lub czekanie | Observable (przybliżenie) | `GIO:182-232` |
| Po oddaniu do domu tragarz niegłodny **od razu** szuka dostawy ze środka tego domu; nowe zadanie startuje od fazy 2 (bez wyjścia i wejścia) | Observable | `D:442-444`, `U:822-841` |
| Głodny tragarz po oddaniu w Gospodzie z jedzeniem i miejscem idzie jeść; głodny gdzie indziej tylko wychodzi | Observable | `D:430-448` |
| Bez nowej dostawy: wyjście na kafel pod drzwiami i bezczynność (`Stay(60)` w pętli, ok. 50% szans na `?`); nie wraca do żadnego domu | Observable | `D:448`, `U:933-942` |

## 2. Plac budowy i jednostka

Fazy 0-4 (źródło, odbiór) wspólne dla wszystkich rodzajów.

| Aspekt | Ukończony dom | Plac budowy (`dkToConstruction`) | Jednostka (`dkToUnit`) |
|---|---|---|---|
| Faza 5 | dojście dokładnie pod drzwi | pod drzwi z dystansem 1,42 (kończy też na ukosie) | `WalkToUnit` do odległości oktylowej <= 1,42 |
| Faza 6 | `GoIn` | gdy pod drzwiami stoi budowniczy z `BuildHouse` w fazie >= 1: marsz na kafel drzwi (1,42), inaczej pod drzwi | jeśli jednostka oddaliła się > 1,5: ponowny marsz i powrót do fazy 6 (pętla) |
| Wejście do środka | tak, 5 ticków w środku | **nie** | **nie** |
| Faza oddania | 8 | 7, potem `Stay(1)` | 6, potem `LockedStay(5)` ("podanie") |
| Efekt | towar w wejściu domu | twarzą do drzwi, `WareAddToBuild`, `WareConsumed` | budowniczy: poniżej; żołnierz: `Feed(UNIT_MAX_CONDITION)`, `RequestedFood := False`; `WareConsumed` |
| Po oddaniu | następna dostawa ze środka lub wyjście | koniec (faza 8) | żołnierz: głodny idzie do Gospody, inaczej `TryDeliverFrom(nil)`, inaczej wraca pod dom źródłowy (dystans 5, także zburzony); budowniczy: koniec |
| Ostatnia faza ze zmianą celu | 8 | 7 | 6 |
| Źródło | `D:415-451` | `D:454-483`, `D:331-338` | `D:486-555` |

Budowniczy jako cel (`D:500-513`):

| Zasada | Znacznik |
|---|---|
| Gdy jeszcze kopie (`BuildWine` faza < 5, `BuildRoad` faza < 4): tragarz czeka `LockedStay(5)` i ponawia fazę 6 | Observable |
| Po kopaniu: faza zadania budowniczego +1 i reset jego akcji na `LockedStay(0, uaWork1)`, co wznawia pracę | Observable |
| Cele jednostkowe: tylko żołnierz lub robotnik (`D:98`); w pętli drwal-tartak-magazyn ten wariant nie występuje | Internal |

## 3. Porzucenie i zmiana celu

Sprawdzanie: `WalkShouldAbandon` co tick marszu (`WT:660`, marsz kończy się wcześniej) i na początku `Execute`, **tylko gdy tragarz jest widoczny** (`D:361`), czyli nigdy w środku domu (Internal, `GIO:444`). Przy `true` działa `FindBestDestination`: inny popyt, otwarty magazyn, dowolny magazyn z `ForceDelivery` (E9-E10, `HL:1839-1906`); przy `false` zadanie się kończy (`D:361-362`).

Warunki (`D:173-199`): dostawa niedozwolona w kolejce; w fazie <= 2 źródło zburzone lub bez towaru; `GoIn` do celu nie wystartował (tylko dom, faza 6, `D:203-208`); cel zburzony lub (bez `ForceDelivery`) odmawia towaru; jednostka martwa albo zniknęła. Zburzony cel i martwa jednostka uruchamiają szukanie nowego celu, nie kończą zadania (`D:192`).

| Moment | Towar | Dokąd idzie tragarz | Źródło |
|---|---|---|---|
| Faza 0-1 (marsz do źródła) | zostaje w źródle; rezerwacje oferty i popytu zwolnione, dostawa zamknięta | zadanie kończy się w miejscu, potem bezczynność | `D:183-188, 242-246`, `D:155-156` |
| Faza 2, oferta znikła po wejściu (Observable) | nie zabrany | `LockedStay(5)`, faza 120 `GoOut`, faza 99 koniec; kończy pod drzwiami | `D:376-381, 405-412` |
| Faza 2, lepszy popyt przy odbiorze | zabrany normalnie | idzie od razu do nowego celu, rodzaj dostawy przeliczony, bez pauzy fazy 4 | `D:384`, `D:211-233` |
| Faza 3 (wychodzi z towarem) | zachowany; sprawdzenie zwraca `true` bez szukania | dotychczasowy cel; zburzone źródło nie przeszkadza | `D:247-251, 390-393` |
| Faza 5-7 (dom: 5-8), widoczny, nowy cel jest | w rękach, przepisany do nowej dostawy | faza 4 (`Stay(5)` z `?`), potem marsz do nowego celu **z miejsca, gdzie stoi**; nie wraca do źródła | `D:259-280, 396-399` |
| Jak wyżej, brak nowego celu (brak niezburzonego magazynu) | **przepada** (`WareConsumed`), ręce puste | zadanie kończy się w miejscu | `D:281-284, 158-162` |
| Wewnątrz celu (dom, niewidoczny) | oddanie normalne w fazie 8 | - | `D:361`, `GIO:444` |
| Po oddaniu | oddany; `NO_ID` chroni przed ponownym zwolnieniem rezerwacji | - | `D:424-428, 478, 524` |
| Śmierć lub anulowanie zadania z towarem | **przepada** (`WareConsumed`), dostawa porzucona | - | `D:148-163` |
| Delegowanie zadania | niezmieniony | inny tragarz przejmuje zadanie, dozwolone tylko w marszu do źródła | `D:342-352` |
| Anulowanie (np. zwolnienie) | jak śmierć | dozwolone tylko w fazach marszu: `fPhase - 1 <= 0` lub `== 5` | `D:291-297` |

| Uwaga | Znacznik | Źródło |
|---|---|---|
| Przy zmianie celu stara rezerwacja popytu jest zwalniana, nowa zajmowana; dostawa "zawsze startuje z rąk tragarza" | Internal | `HL:1948-1961` |
| Brak celu: `DeliveryFindBestDemand` sam zamyka dostawę, a destruktor zadania woła `AbandonDelivery` jeszcze raz; ochrona przed podwójnym zwolnieniem niewidoczna w tym pliku | Internal (do sprawdzenia) | `HL:1938`, `D:155-156` |

## Dla pierwszej pętli (drwal, tartak, magazyn)

- Wystarczy `dkToHouse`: fazy 0-3 i 5-8, zmiana celu w fazach 5-7, magazyn jako cel ostatniej szansy.
- Towar przepada tylko, gdy nie ma żadnego niezburzonego magazynu albo tragarz zginie.
- Oddanie z kolejnym zleceniem "ze środka" pomija wyjście i wejście (ok. 20 ticków wg wniosku z prędkości).
- Poza zakresem: prędkość tragarza (`unit.dat`), przydział (E10), koszt pary (E9).
