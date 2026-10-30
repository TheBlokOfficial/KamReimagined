# Logistyka tragarzy: oferty i popyt (E8)

Repo Remake'a `c24539f`, ścieżki względem `src\`. `HL` = `hands\KM_HandLogistics.pas`, `H` = `houses\KM_Houses.pas`, `UTB` = `units\tasks\KM_UnitTaskBuild.pas`, `UTD` = `units\tasks\KM_UnitTaskDelivery.pas`. Nie dubluje `simulation.md:104-119`. Koszt pary: wycinek E9; przydział tragarzy: E10.

## 1. Cykl życia oferty i popytu

Model (Internal): oferta = (dom, towar, `Count`), jeden wpis na parę dom×towar, kolejne dodania zwiększają `Count` (HL:806-827); `BeingPerformed` = sztuki zarezerwowane przez tragarzy, oferta wolna gdy `BeingPerformed < Count` (HL:1191). Popyt = 1 sztuka na wpis, `AddDemand(…, n)` tworzy `n` wpisów (HL:1136). W edytorze map nic nie powstaje (HL:800).

### Oferta powstaje (Observable)

| Zdarzenie | Źródło |
|---|---|
| dom produkuje towar na wyjście (`WareAddToOut`): `AddOffer(dom, towar, ile)` | H:1769 |
| magazyn przyjmuje towar (`wtAll` = każdy towar po `aCount`) | houses\KM_HouseStore.pas:101-109 |
| koszary dostają broń | houses\KM_HouseBarracks.pas:199 |
| dom w trybie `dmTakeOut`: oferta na całe wejście (`ResIn - WareInLocked`) przy włączeniu trybu i na każdą później dowiezioną sztukę | H:851-860, 1873-1877 |
| szkoła anuluje szkolenie w `dmTakeOut`: 1 złoto | houses\KM_HouseSchool.pas:144-145 |

Towar z wejścia zwykłego domu (kłody w tartaku) nie jest ofertą poza `dmTakeOut` (wniosek z listy wywołań `AddOffer`; Targ nie czytany).

### Oferta się zmienia i znika

| Zdarzenie | Efekt | Źródło |
|---|---|---|
| tragarz zabiera towar: `WareTakeFromOut`, potem `TakenOffer` | `Count -1`, `BeingPerformed -1`; przy `Count=0` zamknięcie albo `IsDeleted`, jeśli ktoś jeszcze ją trzyma | UTD:384-387; HL:2212-2219 |
| `WareTakeFromOut` bez skryptu | nie rusza oferty, liczy dopiero `TakenOffer` | H:1973-2010 |
| skrypt zabiera towar; wyłączenie `dmTakeOut` | od razu `RemOffer(ile)` | H:1988, 840-847; houses\KM_HouseStore.pas:156 |
| `Count` spada do 0, a `BeingPerformed > 0` | `IsDeleted`: wpis żyje, dopóki tragarze w drodze | HL:902-906 |
| `AddOffer` na ofertę `IsDeleted` | ożywa z `Count := aCount` (nie `+=`) | HL:809-818 |
| zburzenie domu (budowa `hbsWood..hbsDone`) | `RemAllOffers`: `Count=0` + `IsDeleted` albo zamknięcie | hands\KM_Hand.pas:1565-1568; HL:858-883 |
| tragarz porzuca dostawę | zdejmuje tylko rezerwację, sztuk nie zwraca; `IsDeleted` bez rezerwacji zamykana | HL:2273-2281 |

Licznik (Observable): `Count` = sztuki realnie leżące w domu i jeszcze niezabrane; `BeingPerformed` = obiecane tragarzom.

### Popyt powstaje i znika

| Zdarzenie | Efekt | Źródło |
|---|---|---|
| aktywacja ukończonego domu | wejście `wtAll`/`wtWarfare`: 1 popyt `dtAlways`/`diNorm`; reszta przez `UpdateDemands` | H:649-666 |
| `UpdateDemands` po zmianie wejścia | `nowe = min(5 - (zamówione - w_domu), rozkład - zamówione)`; ujemne = zdjęcie popytów; `MAX_DEMANDS_CNT=5` (Ratusz: 30) | H:2223-2276 |
| dom zużywa towar z wejścia | jeśli `zamówione < rozkład`: 1 popyt `dtOnce`/`diNorm` na sztukę | H:1956-1966 |
| tragarz dowozi: `WareAddToIn`, `GaveDemand` | popyt `dtOnce` zamknięty | UTD:423-426; HL:2248-2250 |
| plan domu wykopany (`hbsWood`) | 2 popyty: drewno (`WoodCost`) i kamień (`StoneCost`), `dtOnce`/`diHigh4` | UTB:635-638 |
| budowniczy: droga / pole | popyt jednostki na 1 kamień / 1 drewno, `diHigh4` | UTB:241, 388 |
| głodny żołnierz (kondycja poniżej `MAX*TROOPS_FEED_MAX`, bez zamówienia) | 1 popyt `wtFood` jednostki, `diHigh2` | units\KM_UnitWarrior.pas:290-296 |
| zburzenie domu | `RemDemand(dom)`: niewykonywane zamknięte, wykonywane `IsDeleted` | hands\KM_Hand.pas:1565-1568; HL:919-942 |
| śmierć jednostki; koniec zadania budowy | `RemDemand(jednostka)`, tylko żołnierz (`wtFood`) i robotnik (`wtStone`,`wtTimber`) | hands\KM_Hand.pas:2081; UTB:176, 341; HL:957-990 |
| zdjęcie popytu z rezerwacją | `IsDeleted` + `ddtDeleting`; jeśli tragarz zdążył dostarczyć: `ddtDeleteNotCompleted` | HL:1023-1070, 2243-2246 |

Dla pętli drwal → tartak → magazyn: wyjście domu staje się ofertą natychmiast przy produkcji; wejście tartaku trzyma popyty do rozkładu (domyślnie zapas do `MAX_WARES_IN_HOUSE=5`, `simulation.md:103`); magazyn ma stały popyt `wtAll` i oferuje wszystko, co przyjął.

## 2. `ValidDelivery` (HL:1205-1283)

Para jest ważna, gdy spełnione są wszystkie warunki (Observable).

Filtry wpisów (HL:1179-1201):

| Warunek |
|---|
| oferta: aktywna, `BeingPerformed < Count`, nie `IsDeleted` |
| popyt: aktywny, nie `IsDeleted`, oraz `dtAlways` albo `BeingPerformed = 0` |
| towar: równy, albo popyt `wtAll`, albo `wtWarfare` i towar w `WARES_WARFARE`, albo `wtFood` i towar w `WARES_FOOD` |

Warunki pary:

| # | Warunek | Źródło |
|---|---|---|
| 1 | popyt domu: istnieje trasa po drodze (`tpWalkRoad`) między wejściami; popyt jednostki: wystarczy trasa pieszo (`tpWalk`, dystans 1) | HL:1217-1226 |
| 2 | odbiorca ukończony: `ShouldAbandonDeliveryTo` fałsz (bazowo tryb = `dmDelivery`); dom w budowie przyjmuje zawsze | HL:1229-1231; H:1001-1004 |
| 3 | nadawca: `ShouldAbandonDeliveryFrom` fałsz (bazowo `WareOutputAvailable(towar,1)`; w `dmTakeOut` także wejście); pomijane przy `aIgnoreOffer` | HL:1234; H:1015-1018, 1913-1926 |
| 4 | `ShouldAbandonDeliveryFromTo` fałsz (bazowo zawsze) | HL:1236; H:1022-1025 |
| 5 | broń do magazynu: zakaz, gdy gracz ma koszary w `dmDelivery` przyjmujące ten towar | HL:1239-1259 |
| 6 | zakaz dom → ten sam dom | HL:1261-1262 |
| 7 | zakaz magazyn → magazyn, chyba że odbiorca w budowie albo nadawca w `dmTakeOut` i brak `NotAllowTakeOutFlag[towar]` | HL:1264-1270 |
| 8 | zakaz koszary → koszary, chyba że nadawca w `dmTakeOut` | HL:1272-1276 |
| 9 | zakaz koszary → magazyn, chyba że nadawca w `dmTakeOut` | HL:1278-1282 |

Nadpisania w typach domów: magazyn jako odbiorca odrzuca też towar z `NotAcceptFlag` (houses\KM_HouseStore.pas:260-263); magazyn jako nadawca do ukończonego magazynu wymaga `dmTakeOut` i braku `NotAllowTakeOutFlag` (:267-276); koszary przyjmują tylko `WARFARE_MIN..MAX` bez `NotAcceptFlag` (houses\KM_HouseBarracks.pas:297-302), wysyłają tylko broń i tylko do Targu, Magazynu, Koszar (poza Targiem wymagany `dmTakeOut`, :305-322).

Liczb progowych w `ValidDelivery` nie ma; jedyna stała to dystans 1 (pkt 1). Kara +1000 (magazyn jako źródło, `wtAll` jako cel; HL:1587-1590) należy do E9.

## 3. Rodzaje popytu i priorytety

| Rodzaj | Kto | Zachowanie | Źródło |
|---|---|---|---|
| `dtOnce` | wejścia domów, budowa, jednostki | 1 sztuka, jeden tragarz naraz, zamykany po dostawie | HL:24-25, 1199, 2248 |
| `dtAlways` | magazyn (`wtAll`), koszary (`wtWarfare`) | nigdy nie zamykany; wielu tragarzy naraz | H:659-660; HL:73, 1199 |
| „dowolny towar” `wtAll` | magazyn | pasuje każda oferta; kara 1000 w wyborze, więc dom → dom wygrywa z dom → magazyn | HL:1182, 1587-1590 |
| „dowolna broń” `wtWarfare` | koszary | pasuje `WARES_WARFARE`, bez kary 1000 przy magazynie jako źródle | HL:1183, 1587-1589 |
| „dowolne jedzenie” `wtFood` | żołnierz | pasuje `WARES_FOOD` | HL:1184 |
| budowa domu | dom po wykopaniu planu | 2 wpisy (drewno, kamień), ilości z kosztów domu | UTB:637-638 |
| popyt jednostki | robotnik, żołnierz | `Loc_Unit`, trasa pieszo | HL:1223-1226 |

Ważność od najniższej (HL:30-36):

| Ważność | Przypisanie | Źródło |
|---|---|---|
| `diNorm` | domyślna (wejścia domów, magazyn, koszary) | H:659-660, 1964, 2263 |
| `diHigh4` | materiały budowy i budowniczych | UTB:241, 388, 637-638 |
| `diHigh3` | chleb, kiełbasa, wino, ryba do karczmy (nadpisanie w `AddDemand`) | HL:1168-1171 |
| `diHigh2` | jedzenie dla żołnierzy | units\KM_UnitWarrior.pas:294 |
| `diHigh1` | złoto do szkoły (nadpisanie w `AddDemand`) | HL:1163-1166 |

Wybór (Observable): najpierw wyższa ważność, przy równej niższy koszt (HL:2364-2367). Nadpisania działają niezależnie od przekazanej ważności i tylko dla domu danego typu.

## Attention

- Nie czytano: Targ (`KM_HouseMarket.pas`), `ShouldAbandonDeliveryTo` Ratusza i Zbrojowni, znaczenie parametru 1 w `RouteCanBeMade`, rozkład towarów (`WareDistribution`), początek `UpdateDemands` (czytano część liczącą H:2225-2276).
- Nie sprawdzono wpisów `Changelog.txt` po r16397 dotykających tych funkcji.
