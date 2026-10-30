# Ekonomia: przyjmowanie i wydawanie towarów przez dom (E6)

Źródło: repo Remake'a `c24539f`; cytaty `path:line` względem niego. Czytane: `src/houses/KM_Houses.pas:1523-2060`, `:832-1025`,
`:2221-2277` (`UpdateDemands`, część E7), `src/units/KM_Units.pas:640-753`. Changelog po r16397 nie dotyka tych reguł. Nie dublujemy
`simulation.md` §4 (limit 5, pętla produkcji). Wywołania `Deliveries.Queue.*` (`KM_HandLogistics`) tylko nazwane.
**O** = Observable, **I** = Internal. Dom ma 4 sloty wejścia i 4 wyjścia (`KM_Houses.pas:1528`, `:1751`).

## 1. Przyjmowanie i wydawanie towaru

### 1.1 Limity

| Reguła | Wartość | Źródło | Typ |
|---|---|---|---|
| Max typu towaru w wejściu, zwykły dom | 5 (`MAX_WARES_IN_HOUSE`) | `KM_Defaults.pas:299`, `KM_Houses.pas:1666-1673` | O |
| Max w wejściu: magazyn, koszary, rynek, ratusz | bez limitu (`High(Word)`) | `KM_Houses.pas:1669-1670` | O |
| Docelowy zapas slotu = proporcja dystrybucji gracza (towar, dom) | `Stats.WareDistribution` | `KM_Houses.pas:2045-2048`, `:2247` | O |
| Zamówione-a-niedostarczone naraz, na slot | 5 (`MAX_DEMANDS_CNT`); ratusz 30 | `KM_Houses.pas:2222-2231` | O |
| Warsztat (`IsWorkshop`): pracownik nie startuje, gdy suma wyjść ≥ 5 | 5 (`MAX_WARES_OUT_WORKSHOP`) | `KM_Units.pas:662-663`, `KM_Defaults.pas:300` | O |
| Zadanie odrzucone, gdy wyjście produktu 1 lub 2 ≥ 5 | 5 | `KM_Units.pas:748-749` | O |
| Rybak, kamieniarz, winnica: bez zadania, gdy wyjście ≥ 5 | 5 | `KM_Units.pas:726-728` | O |
| `WareOrder` na slot | 0..999 | `KM_Defaults.pas:301`, `KM_Houses.pas:1560` | O |

Limit wyjścia jest sprawdzany **przy starcie pracy**, nie przy dodaniu: `WareAddToOut` nie ma limitu (`:1742-1774`), komentarz
dopuszcza „lekkie przepełnienie” przez kamieniarza (`:1790-1792`), więc wyjście bywa chwilowo > 5 (I). Limit wejścia też nie jest
sprawdzany przy dodaniu (`WareAddToIn` `:1710-1739`); chroni go to, że popyt nie powstaje ponad limit (1.3). Tylko skrypt ma obcięcia
(`:1721-1722`, `:1792-1794`).

### 1.2 Przyjęcie i wydanie

| Zdarzenie | Skutek | Źródło | Typ |
|---|---|---|---|
| Tragarz dostarcza: `WareAddToIn` | `ResIn += n`; `DeliveryCnt` bez zmian (zamknięty popyt już go liczył); `UpdateDemands` | `:1710-1739` | I |
| Towar nie jest wejściem domu | pomijany (`WareCanAddToIn` fałsz) | `:1717-1718`, `:1820-1828` | O |
| Pracownik pobiera wejście: `WareTakeFromIn` | `ResIn -= n`, `DeliveryCnt -= n`; za każdą pobraną sztukę, jeśli `DeliveryCnt < proporcja`, nowy popyt 1 szt. (jednorazowy, normalny) i `DeliveryCnt += 1` | `:1939-1970` | O |
| Praca kończy się: `WareAddToOut` | `ResOut += n`; **od razu oferta** (`AddOffer`); warsztat: wpis w puli wyświetlania (20 miejsc) | `:1742-1774` | O |
| Tragarz zabiera z wyjścia: `WareTakeFromOut` | `ResOut -= n`; warsztat: zwolnienie miejsca w puli od końca (UI). Oferty nie usuwa (`RemOffer` tylko w ścieżce skryptu); jej zniknięcie to logistyka (E8) | `:1973-2009` | O/I |
| Dostępność do wydania `WareOutputAvailable(t, n)` | `ResOut ≥ n`; w trybie „zabierz” (wg trybu **nowego**) także `ResIn − zablokowane ≥ n` | `:1913-1926` | I |
| Porzucenie dostawy **z** domu | gdy `WareOutputAvailable(t,1)` fałsz; tryb domu bez znaczenia | `:1015-1018` | I |
| Pełny slot wejścia | brak odrzucania przy drzwiach: dom po prostu nie zgłasza popytu; przy zmniejszeniu proporcji niepodjęte zamówienia są wycofywane | `:2268-2275` | O |
| Pełny slot wyjścia | oferta czeka na tragarza; dom nie zaczyna kolejnej pracy | `KM_Units.pas:663`, `:748-749` | O |

`WareInLocked` (wejście zarezerwowane) domyślnie 0, klasy pochodne mogą nadpisać (`:1860-1863`); nie sprawdzałem które.

### 1.3 Kiedy dom zgłasza ofertę i popyt

| Sygnał | Kiedy | Źródło | Typ |
|---|---|---|---|
| Oferta z wyjścia | w chwili `WareAddToOut`, `aCount` sztuk | `:1769` | O |
| Oferta z wejścia | tylko tryb „zabierz”: przy przełączeniu na niego `ResIn − zablokowane` na każdy slot; dowiezione później sztuki dostają ofertę od razu | `:851-861`, `:1866-1878` | O |
| Popyt, wzór (na slot wejścia, bez `wtAll/wtWarfare/wtNone`) | `wDrodze = DeliveryCnt − DemandsClosing`; `doMaks = proporcja − wDrodze`; `oczekujące = wDrodze − ResIn`; `doLimitu = 5 − oczekujące`; `zmiana = min(doLimitu, doMaks)` | `:2239-2258` | O |
| `zmiana > 0` | popyt na `zmiana` szt., jednorazowy, normalny; `DeliveryCnt += zmiana` | `:2260-2266` | O |
| `zmiana < 0` | wycofanie niepodjętych; `DeliveryCnt` spada o faktycznie wycofane, `DemandsClosing` rośnie o te w trakcie zamykania | `:2268-2275` | O/I |
| Kiedy liczone | po każdym `WareAddToIn/Out`, `WareTakeFromIn/Out`, zamknięciu popytu (`:1676-1684`), aktywacji domu (`:649`) | `:1738`, `:1772`, `:1967`, `:2008` | I |

Skutek (O): dom z proporcją 5 ma naraz najwyżej 5 sztuk na slot (zamówione + w środku); po zużyciu sztuki wraca popyt na jedną.
`UpdateDemands` **nie sprawdza trybu dostawy**; tryb działa w logistyce (3.2).

## 2. `WareOrder`: kolejka produkcji

`WareOrder[1..4]`: zamówione sztuki per slot wyjścia, tylko dla domów z `DoesOrders` (`KM_Units.pas:717`; lista w danych domów, E1).
W panelu do 4 wierszy (`KM_GUIGameHouse.pas:846-852`).

| Zasada | Szczegół | Źródło | Typ |
|---|---|---|---|
| Ustawienie | komenda `gicHouseOrderProduct(dom, slot, delta)`; nowa = stara + delta, obcięta do 0..999; kółko myszy krok 5 | `KM_GameInputProcess.pas:1030`, `KM_Houses.pas:1555-1560`, `KM_GUIGameHouse.pas:167`, `:1083-1095` | O |
| Moment wyboru | pracownik „bez roboty” w domu pyta `PickOrder`; 0 = nie pracuje | `KM_Units.pas:717-721` | O |
| Kolejność | rotacyjna (`FEAT_WARFARE_ORDER_SEQUENTIAL`, „jak KaM”): od slotu po ostatnio zrobionym, pierwszy spełniający warunki. Zamówienia 6 i 2 → 1 2 1 2 1 1 1 1 | `KM_Houses.pas:1573-1574`, `:1585-1601`, `KM_Defaults.pas:97` | O |
| Warunki slotu | `WareOrder > 0`; wyjście tego towaru < 5; wejścia wg `WARFARE_COSTS` (2 składniki: różne → po ≥ 1; takie same → ≥ 2; `wtNone` = brak) | `:1590-1595` | O |
| Zużycie zamówienia | `WareOrder -= 1` w chwili **wyboru**, nie po wyprodukowaniu | `:1637` | O |
| Brak składników | slot pominięty, zamówienie zostaje; pracownik odpoczywa (`WorkerRest`, min. 1 × 10 ticków) i próbuje znów | `KM_Units.pas:666-667` | O |
| Weryfikacja planu | po wyborze task jest sprawdzany (wejścia ≥ `Count1/2`, wyjścia < 5), inaczej odrzucany, a licznik już zmniejszony | `KM_Units.pas:744-752` | I |
| Komunikat końca | gdy nic nie wybrano, wszystkie 4 zamówienia = 0 i wcześniej coś wybrano: jednorazowo `TX_MSG_ORDER_COMPLETED`; zmiana zamówienia zeruje flagi | `:1642-1650`, `:1567-1568` | O |

Rynek używa `WareOrder[1]` jako liczby wymian (E22, poza zakresem). Tartak nie ma kolejki zamówień (dom bez `DoesOrders`, do
potwierdzenia w E1); `WareOrder` nie jest potrzebne w pierwszej pętli. Niezweryfikowane: czy odrzucenie taska po `PickOrder`
zdarza się w praktyce (zgubiłoby sztukę zamówienia).

## 3. Tryby dostawy

`TKMDeliveryMode = (dmClosed, dmDelivery, dmTakeOut)` (`KM_Houses.pas:14`), domyślnie `dmDelivery` (`:534`). Zmiana tylko dla domów
z `AcceptsWares` (`:955-958`, dane domu, E1). Nazwy „dostarczaj / nie dostarczaj / zabierz” z briefu to ikony przycisku
(`KM_GUIGameHouse.pas:676`); mapowania ikon na nazwy nie sprawdzałem.

### 3.1 Przełączanie

| Zasada | Szczegół | Źródło | Typ |
|---|---|---|---|
| Przycisk | LPM „następny”, PPM „poprzedni” | `KM_GUIGameHouse.pas:1030-1033` | O |
| Cykl LPM | dostarczaj → zamknięty → zabierz → dostarczaj (`(Ord+2) mod 3`); PPM odwrotnie | `KM_Houses.pas:935-944` | O |
| Opóźnienie | stały tryb po 10 tickach (`UPDATE_DELIVERY_MODE_DELAY`) od **ostatniego** kliknięcia; UI pokazuje nowy od razu | `:377`, `:922-932`, `:2366-2368` | O |
| Zastosowanie | `UpdateDeliveryMode`: najpierw porządek ofert (poniżej), potem podmiana | `:904-918` | I |
| Natychmiast | tylko skrypty i AI | `:948-952` | I |

### 3.2 Skutki dla towarów

| Tryb | Dostawy DO domu | Oferty Z domu | Towary w domu | Źródło | Typ |
|---|---|---|---|---|---|
| `dmDelivery` | przyjmuje | wyjścia | wejścia do zużycia | `:1001-1004` | O |
| `dmClosed` | `ShouldAbandonDeliveryTo` prawda dla każdego towaru: dostawy w toku i nowe porzucane | wyjścia nadal oferowane | nic nie znika; pracownik pracuje dalej (`TaskGetWork` nie sprawdza trybu), zapas topnieje bez uzupełnień | `:1001-1004`, `:1015-1018`, `KM_Units.pas:704-753` | O |
| `dmTakeOut` | też porzucane | wyjścia **plus** wszystkie wejścia (`ResIn − zablokowane`) | wejścia wywożone przez tragarzy | `:851-861`, `:1913-1926`, `:2012-2041` | O |
| wyjście z `dmTakeOut` | – | `RemOffer` wejść | wejścia zostają | `:838-847` | O |

Szczegóły (I): wywiezienie sztuki z wejścia odtwarza popyt wg proporcji (`:2033-2038`), ale dostawy są blokowane do powrotu
do `dmDelivery`. Sztuka dowieziona w trakcie zmiany na „zabierz” dostaje ofertę (`:1866-1878`). Kontrola „natychmiastowa” używa trybu
nowego, pozostałe rzeczywistego (`:895-901`). Reguły mode-zależne magazyn/koszary (`KM_HandLogistics.pas:1248-1282`, `:1868`) to E8;
flagi magazynu E18.

## Dla projektu (kontekst)

Pierwsza pętla potrzebuje: limit 5 na slot wejścia (tartak: pień), wzór popytu z 1.3 (proporcja jako stała do czasu E24), ofertę
przy dodaniu do wyjścia, test „wyjście < 5” przed startem pracy, magazyn bez limitu. Tryby i `WareOrder` można odłożyć, bez
zamykania drogi (3 tryby, 10 ticków, rotacja).

## Granice weryfikacji

Nie czytałem `KM_HandLogistics.pas` (poza ilustracją), `TKMHouseStore`, `houses.dat` (flagi `DoesOrders`, `AcceptsWares`,
`IsWorkshop`). Domyślne proporcje i ich zakres w UI: E24.
