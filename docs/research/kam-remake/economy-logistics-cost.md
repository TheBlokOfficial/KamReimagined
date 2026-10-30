# Remake: koszt pary oferta-popyt w logistyce tragarzy

Źródło: repo Remake'a `D:\Projekty\kam_remake_ref` (`c24539f`), odczyt. Skrót `L` = `src/hands/KM_HandLogistics.pas`,
`D` = `src/units/tasks/KM_UnitTaskDelivery.pas`. Znacznik: **O** = Observable, **I** = Internal. Sekcja `r_____`
w `Changelog.txt:17-23` nie dotyka dostaw (wpisy o dostawach są starsze, `Changelog.txt:296-399`), więc opis jest też
zachowaniem r16397. Nie dublujemy `simulation.md:104-119`. Oferty i popyt (powstawanie, `ValidDelivery`) to E8,
przydział tragarza (`UpdateState`) to E10. Wartości liczbowe z kodu, bez uruchomienia.

## 1. Wzór kosztu pary

**O** Kandydaci są porządkowani najpierw ważnością popytu (wyższa wygrywa zawsze), dopiero potem kosztem (niższy
wygrywa) (`L:2364-2367`). Koszt pary:

`koszt = SerfToOffer + OfferToDemand + Addition` (`L:3002-3004`)

| Składnik | Znaczenie | Źródło |
|---|---|---|
| `SerfToOffer` | trasa tragarza do oferty; 0, gdy brak tragarza (np. `CheckForBetterDemand`: "bid without serf") | `L:1401-1411` |
| `OfferToDemand` | trasa od oferty do popytu (wejście = punkt pod wejściem domu) | `L:1544`, `L:1561` |
| `Addition` | suma kar i bonusów z tabeli w pkt 2, start 0 | `L:3027` |

Para bez trasy ma koszt `MaxSingle` i odpada (`L:360`, `L:2997-3000`).

**Miara odległości** (tabela dwóch faz):

| Faza | Kiedy | Wartość | Źródło |
|---|---|---|---|
| szybka (`dckFast`) | wszyscy kandydaci | odległość "diagonalna" `d = max(\|dx\|,\|dy\|) + 0,41 * min(\|dx\|,\|dy\|)`, bez uwzględnienia dróg; wcześniej test łączności (`RouteCanBeMade`) | `L:1462`, `L:2811`, `KM_Points.pas:273-284` |
| dokładna (`dckAccurate`) | tylko 5 najlepszych szybkich (`BIDS_TO_COMPARE=5`), jeśli kandydatów > 1 | gdy `d < 40` (`BID_CALC_MAX_DIST_FOR_PATHF`): długość trasy A* (suma kroków liczonych tą samą miarą diagonalną) * 0,9 (`BID_CALC_PATHF_COMPENSATION`); gdy `d >= 40`: `d`; brak trasy: para odpada | `L:2789-2806`, `L:385`, `L:1983-1986`, `KM_Utils.pas:53-60` |
| cache | dokładnych kosztów | TTL 50 ticków (oferta-popyt), 30 (tragarz-oferta); **I** | `L:382-383` |

- **O** W praktyce: najbliższa po drodze, z szumem; **I** dwustopniowy dobór (5 kandydatów) dla wydajności.
- **O** Rodzaj przejścia: `OfferToDemand` najpierw tylko po drogach (`tpWalkRoad`); `SerfToOffer` najpierw po drogach, w
  razie braku `tpWalk` (poza drogą) (`L:1406-1411`, `L:1541`, `L:1447-1452`). Dom-dom bez trasy po drogach
  (`aAllowOffroad=False`) = para niedostępna. Popyt jednostki (robotnik, żołnierz): `tpWalk` do pozycji jednostki
  (`L:1559-1561`).
- **O** Dokładna faza nie przelicza `Addition`: kary i losowość z fazy szybkiej zostają (`L:1550-1551`, `L:1568-1569`).

## 2. Kary, preferencje, losowość

`Addition` w kolejności doliczania (`L:1528-1646`). Liczby po "+" zwiększają koszt (gorzej), po "-" zmniejszają.

| # | Warunek | Zmiana kosztu | Źródło |
|---|---|---|---|
| 1 | popyt = dom; `distr` = proporcja dystrybucji (0-5) dla (towar, typ domu), domyślnie 5 dla kombinacji bez ustawienia | zwykły dom: `+ Rnd(16 - 3*distr)` | `L:1511`, `L:1554`, `KM_WareDistribution.pas:73` |
| 1a | jak 1, ale dom ukończony, "z zamówieniami" lub kuźnia żelaza, oferta ma <= 2 szt., dom ma <= 1 szt. towaru | odległość pomijana: `OfferToDemand = 5 + (5-distr)*4 + Rnd(16-3*distr)` | `L:1516-1528` |
| 2 | dom w budowie | `- 4 * (dostarczone materiały / (drewno+kamień))`, czyli bonus do -4 dla prawie ukończonej budowy; kamień dodatkowo `+0,1`; bez szumu z pkt 3 | `L:1572-1579`, `KM_Houses.pas:1225-1228` |
| 3 | inny popyt (dom ukończony lub jednostka) | `+ Rnd(10)` | `L:1581-1585` |
| 4 | popyt `wtAll` (magazyn jako odbiorca) albo oferta z magazynu (z wyjątkiem popytu `wtWarfare`) | `+ 1000` | `L:1587-1590` |
| 5 | popyt = dom, towar nie `wtAll`/`wtWarfare`, nie ratusz | `+ 20 * ilość tego towaru już w domu` (`CheckWareIn`) | `L:1614-1618`, `KM_Houses.pas:1523-1531` |
| 6 | popyt = ratusz | złoto w ratuszu > 500: `+5000`, inaczej `+2` | `L:1620-1628` |
| 7 | oferta z magazynu do koszar, w koszarach > 50 szt. tej broni | `+10000` | `L:1633-1637` |
| 8 | popyt = jednostka, towar `wtFood` | oferta o liczności 0: `+ Rnd(155)`; inaczej `+ Rnd(5 + 100 div liczność)` | `L:1640-1647` |

- **Magazyn (O):** tragarz bierze towar z domu produkcyjnego przed magazynem (+1000 dla oferty z magazynu) i
  dostarcza do domu przed magazynem (+1000 dla popytu `wtAll`). Magazyn jest więc ostatecznością. Wyjątek: broń z
  magazynu do koszar (`wtWarfare`) bez kary.
- **Dom w budowie (O):** budowa dostaje bonus do 4 jednostek za postęp (wykańczana najpierw przy równej odległości), bez
  losowego szumu. Materiały dla budowy mają ponadto ważność `diHigh4` (wyżej niż zwykły popyt), więc wygrywają niezależnie od
  kosztu (`L:30-36`, `KM_UnitTaskBuild.pas:637-638`).
- **Proporcje dystrybucji (O):** wpływają tylko na szum (przy `distr=5` szum pkt 1 = `Rnd(1)` = 0) i na wyjątek 1a.
  Domyślne wartości `DISTRIBUTION_DEFAULTS` (`KM_WareDistribution.pas:12-17`) dotyczą broni, zboża i węgla; pierwsza pętla
  (pień, deska, tartak, magazyn) ich nie dotyka (domyślnie 5). Zmiana z gry: `KM_GameInputProcess.pas:1056`.
- **Karczma (O):** jedzenie (chleb, kiełbasa, wino, ryba) do karczmy ma ważność `diHigh3` (`L:1168-1171`). Ważność
  rośnie: `diNorm` < `diHigh4` (materiały dla robotników) < `diHigh3` (jedzenie do karczmy) < `diHigh2` (jedzenie dla
  żołnierzy) < `diHigh1` (złoto do szkoły, `L:1164-1166`). Karczma nie ma osobnej kary w koszcie; podlega regule 5.
- **Losowość:** `KaMRandom(n)` = liczba całkowita 0..n-1, `Trunc(U * n)` (`KM_CommonUtils.pas:1486-1491`); `U` z
  generatora Parka-Millera (A=16807, M=2^31-1, ziarno wspólne, `KM_CommonUtils.pas:1425-1447`, `KM_Defaults.pas:86`).
  **I** Losowania wołane są przy każdym przeliczeniu kosztu, w tym w `CheckForBetterDemand` (pkt 3), więc zmieniają
  ciąg RNG symulacji (determinizm: nie wolno losować poza wspólnym RNG).

## 3. Zamiana popytu w trakcie dostawy

Dwa niezależne mechanizmy, oba w zadaniu dostawy (`D`).

| | `CheckForBetterDemand` | `DeliveryFindBestDemand` |
|---|---|---|
| Kiedy | tragarz jest wewnątrz domu oferty (faza 2), tuż przed zabraniem towaru: `D:384`. Wywołanie bezwarunkowe | `WalkShouldAbandon` i tragarz widoczny i poza fazami 0-2 (`FindBestDestination`): `D:361`, `D:242-251`; towar już w ręce |
| Wyzwalacz | każda dostawa (**O**: tragarz nieraz zmienia cel po wejściu po towar) | cel zniszczony; dom nie przyjmuje (tryb dostaw wyłączony, `KM_Houses.pas:1001-1004`) bez `fForceDelivery`; jednostka martwa; dostawa niedozwolona (`D:180`, `D:194-197`); okno: faza <= 8 (dom), <= 7 (budowa), <= 6 (jednostka) (`D:330-339`) |
| Wyjątek | cel = jednostka (robotnik, żołnierz): nigdy nie zmienia (`L:1672-1688`) | brak |
| Kandydaci | wszystkie popyty pasujące do towaru, poza starym, o ważności >= najlepszej dotychczasowej (`L:1711-1717`); stary popyt (jeśli nie usunięty) wchodzi jako pierwszy z własną ważnością | popyty o ważności >= najlepszej, poza starym; dom ukończony musi przyjmować dostawy i być innym domem niż stary; jednostka żywa i inna niż stara; budowa tylko, gdy każdy ukończony dom mogący mieć ten towar ma drogę (`tpWalkRoad`) do placu (`L:1778-1855`) |
| Koszt | ten sam wzór co pkt 1-2, bez tragarza (`SerfToOffer = 0`) | `TryCalculateBidBasic` od pozycji tragarza (oferta = "tragarz", `htNone`: bez kary magazynu), z dozwoloną drogą poza drogami (`tpWalk`); bez kar 5-8 (`L:1848`) |
| Próg | brak histerezy: wygrywa najwyższa ważność, potem najniższy koszt (5 najlepszych liczonych dokładnie). Stary popyt konkuruje z nowym kosztem z nowym szumem (`Rnd`), więc przy bliskich kosztach cel może się zmienić z samego szumu | stary cel wyłączony z kandydatów, wygrywa najlepszy inny |
| Efekt | rezerwacja (`BeingPerformed`) przechodzi na nowy popyt, tragarz idzie do nowego celu (`L:1746-1761`, `D:211-233`) | jw. i `IsFromUnit=True`; faza cofnięta do 4 (`D:268-279`) |
| Brak celu | zostaje stary (nawet nieważny; zadanie to obsłuży) (`L:1733-1743`) | kolejno: otwarty magazyn (tryb dostaw, przyjmuje towar); dowolny magazyn lub koszary (`aForceDelivery=True`); brak: dostawa anulowana (`L:1859-1913`, `L:1927-1941`) |

**O** Skutek dla gracza: tragarz wyruszający z fabryki potrafi skręcić do bliższego lub ważniejszego odbiorcy
(np. budowa, która wcześniej poprosiła o drewno, przechwytuje deskę idącą do magazynu), ale nigdy nie zmienia dostawy
dla jednostki. Porzucona dostawa kończy w magazynie, który przyjmuje towar.

## Otwarte

- Nie sprawdzono kolejności elementów w kopcu przy równym koszcie (`TObjectBinaryHeap`) ani, czy `CheckWareIn` dla placu budowy
  zwraca 0 (wnioskowane: wejścia domu to `ResIn`, materiały budowy liczone osobno).
- Ścieżka, gdy `FindBestDestination` zwraca `False` po fazie 3 (los towaru w ręku tragarza): poza zakresem.
