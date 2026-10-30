# Logistyka: przydział zleceń tragarzom i porzucanie dostaw (E10)

Źródła (repo Remake'a, `c24539f`): HL = `src/hands/KM_HandLogistics.pas`, TD = `src/units/tasks/KM_UnitTaskDelivery.pas`, U = `src/units/KM_Units.pas`, H = `src/hands/KM_Hand.pas`. Wpisy `Changelog.txt` po r16397 (linie 1-23) nie dotyczą dostaw; opis dotyczy r16397.
Odsyłacze: oferty i popyt E8, koszt i ważność E9, fazy i czasy zadania E11.

## 1. Kto bierze które zlecenie

### Częstotliwość i liczba na przebieg

| Fakt | Znacznik | Źródło |
|---|---|---|
| Logistyka ręki biegnie w tiku, gdy `tick mod liczba_rąk = id_ręki`: 1 ręka co tick, N rąk co N ticków na rękę (liczą się wszystkie ręce mapy) | Observable (opóźnienie przydziału) | H:2116-2119 |
| Przebieg kończy się bez przydziału, gdy brak wolnych tragarzy lub brak możliwych dostaw | Observable | HL:530-534 |
| Dostaw więcej niż wolnych tragarzy: każdy wolny tragarz, w kolejności listy tragarzy, wybiera dla siebie najlepsze zlecenie (max 1 na tragarza) | Observable | HL:536-541, 2041-2088 |
| Dostaw nie więcej niż tragarzy: tyle iteracji, ile dostaw; każda wybiera globalnie najlepszą parę oferta-popyt, potem najlepszego tragarza (1 dostawa na iterację) | Observable | HL:542-605 |
| Wniosek: w jednym przebiegu najwyżej min(wolni tragarze, możliwe dostawy) zleceń | Observable | HL:536-605 |
| Przydział natychmiast tworzy zadanie tragarza i rezerwuje 1 sztukę oferty i popytu | Observable | HL:2168-2193, U:800-804 |
| Liczba możliwych dostaw: popyt jednorazowy liczy 1 na parę (do liczby sztuk oferty), popyt stały (magazyn, koszary) liczy wszystkie sztuki oferty | Internal | HL:1366-1385 |

### Wybór pary i tragarza (tryb dostaw <= tragarzy)

| Krok | Kryterium | Źródło |
|---|---|---|
| Para | wyższa ważność popytu, przy równej mniejszy koszt (E9); para liczy się tylko, gdy choć jeden wolny tragarz może dojść do domu oferty | HL:551-575, 2364-2367 |
| Dokładność | koszt szybki dla wszystkich par, dokładny dla 5 najlepszych (`BIDS_TO_COMPARE = 5`); kandydaci o niższej ważności odpadają | HL:385, 1983-2017 |
| Tragarz | wolny, może dojść do domu oferty; najmniejszy koszt trasy tragarz -> dom oferty, ważność ignorowana, dokładnie dla 5 najlepszych | HL:579-596, 2033-2036 |
| Trasa tragarza | najpierw po drodze (`tpWalkRoad`), w drugim przebiegu po dowolnym terenie (`tpWalk`); tragarz w domu liczony z punktu pod wejściem | HL:1405-1411, 1298-1305 |

### Wolny tragarz i obejścia przebiegu

| Fakt | Znacznik | Źródło |
|---|---|---|
| Wolny = brak zadania i niezablokowany `Stay`; bez zadania tragarz stoi `Stay` 60 ticków | Observable | U:2428-2431, 941 |
| Po dostarczeniu do domu, jeśli nie jest głodny, tragarz od razu bierze zlecenie wychodzące z tego domu, bez czekania na przebieg logistyki; nowe zadanie startuje od fazy 2 (już w środku) | Observable | TD:439-444, U:822-841 |
| Gdy nie ma takiego zlecenia, może przejąć trwającą dostawę z tego domu, której tragarz dopiero idzie po towar; poprzedni tragarz traci zadanie | Observable | HL:2090-2126, 2135-2148, U:845-854 |
| Przejęcie możliwe tylko w fazie "w drodze po towar" | Internal | TD:308, 345-346 |

## 2. Porzucenie dostawy

`AbandonDelivery` zdejmuje rezerwacje oferty i popytu, domyka element oznaczony do usunięcia, zwalnia slot kolejki; nie zwraca towaru nigdzie (HL:2257-2301). Oferta i popyt zostają na listach, więc można je sparować od nowa. Funkcja jest też wołana po udanym `GaveDemand` jako zwykłe zamknięcie (TD:426-427, 477-478, 522-523). **Internal.**

### Przyczyny

Sprawdzane w `WalkShouldAbandon` na granicach faz i akcji, tylko dopóki faza nie przekroczy limitu (dom <=8, budowa <=7, jednostka <=6) (TD:173-199, 330-339, 361).

| Przyczyna | Kiedy | Skutek | Źródło |
|---|---|---|---|
| Popyt usunięty lub brak popytu | w limicie faz | szukanie nowego celu | TD:180-181, HL:946-952 |
| Dom-źródło zniszczony | fazy <=2 (przed zabraniem) | koniec zadania | TD:184-186, 242-246 |
| Dom-źródło nie ma już towaru lub każe porzucić (koszary zużyły, skrypt zabrał, ewakuacja magazynu) | fazy <=2; w fazie 2 tragarz czeka ok. 5 ticków w środku, wychodzi i kończy | koniec zadania | TD:187-188, 372-382, 405-412 |
| Dom docelowy zniszczony lub nie chce towaru (chyba że dostawa wymuszona) | w limicie faz | nowy cel albo koniec | TD:194-196 |
| Jednostka docelowa nie istnieje lub umiera | w limicie faz | nowy cel albo koniec | TD:197 |
| Nieudane wejście do domu docelowego (faza 6) | dostawa do domu | ponowne szukanie celu | TD:203-208 |
| Śmierć tragarza | zawsze | zadanie niszczone | U:1569-1574, TD:148-169 |
| Głód: gdy jest gospoda, `CheckCondition` co tick uruchamia `GoEat`, które niszczy zadanie (wniosek z kodu, czas w E11) | zawsze | zadanie niszczone | U:929, 421-431, 446-452 |

Wszystko powyżej: **Observable**.

### Nowy cel (tylko po zabraniu towaru)

| Fakt | Źródło |
|---|---|
| Fazy <=2 nie szukają celu (zadanie się kończy); od fazy 4 `FindBestDestination` szuka innego popytu | TD:242-251, 361 |
| Kolejność: inny popyt (ważność, koszt, E9) -> magazyn otwarty na dostawy, który przyjmuje towar -> dowolny niezniszczony magazyn lub koszary (wtedy dostawa wymuszona, ignoruje "nie chcę towaru") | HL:1857-1904, TD:253-254 |
| Cel znaleziony: tragarz wraca do fazy 4 i idzie do nowego celu; nic nie znaleziono: koniec zadania | TD:260-284, 361-362 |

### Towar w rękach

| Sytuacja | Skutek | Źródło |
|---|---|---|
| Zadanie kończy się z towarem w rękach (w tym śmierć tragarza) | towar znika: liczony jako zużyty (`WareConsumed`), ręce puste; nie wraca do oferty, nie leży na ziemi. **Observable** | TD:158-162 |
| Porzucenie przed zabraniem (faza <=2) | towar zostaje w domu-źródle, zdjęte tylko rezerwacje. **Observable** | TD:376-387, HL:2272-2281 |
| Zabranie (`TakenOffer`) | licznik oferty -1; przy 0 oferta zamknięta (lub oznaczona do usunięcia, gdy są inne rezerwacje). **Internal** | HL:2198-2223 |

Otwarte: kiedy `ShouldAbandonDeliveryFrom/To` zwracają true w poszczególnych domach to kod domów (S2/S7), poza wycinkiem.

## 3. Kolejność zdarzeń

| # | Zdarzenie | Ticki | Źródło |
|---|---|---|---|
| 1 | Dom zgłasza ofertę i popyt | w tiku zgłoszenia (E8) | |
| 2 | Najbliższy przebieg logistyki ręki; wymaga wolnego tragarza i ważnej pary | 0 do N-1 oczekiwania (N = liczba rąk) | H:2116-2119 |
| 3 | Przydział: zadanie, rezerwacje, tragarz rusza | ten sam tick | HL:2172-2193 |
| 4 | Marsz do domu-źródła, wejście (fazy 0-1) | zależy od trasy (E11) | TD:366-371 |
| 5 | W środku postój 5 ticków, potem sprawdzenie lepszego celu, `TakenOffer`, towar z domu do rąk | 5 | TD:372-387 |
| 6 | Wyjście i marsz do celu; przyczyny z §2 sprawdzane na granicach akcji | zależy od trasy | TD:389-398 |
| 7a | Dom: wejście, 5 ticków w środku, `WareAddToIn`, `GaveDemand` | 5 | TD:419-428 |
| 7b | Budowa: `WareAddToBuild`, towar zużyty, postój | 1 | TD:459-480 |
| 7c | Jednostka: przekazanie, postój | 5 | TD:490-525 |
| 8 | Po 7a niegłodny tragarz od razu bierze zlecenie z tego domu; inaczej wychodzi i stoi 60 ticków | 0 | TD:439-448, U:941 |

Czas ticka w sekundach nie sprawdzany (`KM_Defaults.pas:315` to mnożnik prędkości).

## Dla notatki projektowej

- Do przypięcia testem: 1 zlecenie na tragarza i iterację; ważność potem koszt; tragarz wg kosztu dojścia do oferty; towar ginie, gdy zadanie kończy się bez nowego celu; postoje 5 ticków; natychmiastowe zlecenie z domu po dostawie.
- Internal pomijalne: kopiec kandydatów, `BIDS_TO_COMPARE`, sloty kolejki, cache tras.
- Ukryte sprzężenie: opóźnienie przydziału rośnie z liczbą rąk na mapie (H:2116). Do decyzji, czy zachować.
- Nie zweryfikowano: kolejność na liście tragarzy (`AddSerf`, HL:450-460) przy niedoborze tragarzy.
