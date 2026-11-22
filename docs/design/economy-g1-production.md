# Notatka projektowa: gospodarka G1, produkcja

Status: wejście do ADR-0015 (przyjęty 2026-10-30); decyzje są w ADR-ze.

Sektor G1 fazy 3 ([roadmapa](../roadmap.md), „Bieżący etap”): pierwsza pętla drwal → tartak → magazyn, domy gotowe
z misji. Ta notatka: dane domów, stan domu z towarami, pracownik zajmuje dom, cykl pracy drwala i tartaku, wycinka
i sadzenie drzew, minimalny panel domu. Towary, oferty, popyt w logistyce, tragarz, magazyn i trasy cywilów:
[economy-g1-logistics.md](economy-g1-logistics.md).

Źródła: research [E1](../research/kam-remake/economy-house-data.md), [E3](../research/kam-remake/economy-work-plan.md),
[E4](../research/kam-remake/economy-work-task.md), [E5](../research/kam-remake/economy-citizen-home.md),
[E6](../research/kam-remake/economy-house-wares.md), [E7](../research/kam-remake/economy-house-demand.md),
[E17](../research/kam-remake/economy-trees.md), [terrain-pace.md](../research/kam-remake/terrain-pace.md) §1, §5;
stan kodu: [code-inventory.md](../archive/recon/economy-recon/code-inventory.md). Tick = 100 ms. Liczby i kolejność zdarzeń są w
raportach; notatka podaje regułę i odsyłacz.

## 1. Zakres

| W G1 | Poza G1 (sektor) |
|---|---|
| domy: drwal, tartak, magazyn (stan towarów magazynu: logistyka) | budowa, plac, robotnicy, odblokowania budowy (G2) |
| pracownik: `FindHome`, wejście i wyjście z domu, pobyt w domu | szkoła i szkolenie, głód i karczma (E19–E21) |
| cykl pracy drwala (ścinanie, sadzenie) i tartaku | pozostałe domy produkcyjne, `WareOrder` (G3) |
| wzrost posadzonych drzew | wzrost pól (G3) |
| zdarzenie „dom nieobsadzony” w `sim` | wyświetlanie komunikatów w UI (gdy powstanie dziennik wiadomości) |
| minimalny panel domu: towary wejścia i wyjścia, stan pracownika | tryby dostawy, przyciski domu |

Funkcje Remake'a, których nie było w oryginale KaM, nie wchodzą do G1: dom zamknięty dla pracownika, punkt ścinki
drwala i tryby drwala `wmChop`/`wmPlant`, trzeci tryb dostawy „zabierz”. Drwal działa zawsze jak `wmChopAndPlant`,
a środkiem jego zasięgu jest wejście domu. Każdą z nich można później zgłosić jako propozycję w
[deviations.md](deviations.md).

## 2. Dane

| # | Element | Projekt | Typ |
|---|---|---|---|
| D1 | Wejścia i wyjścia domu (sloty w kolejności), typ pracownika | Własne pola w `assets_src/houses/houses.json`, źródło prawdy jak tabela w kodzie Remake'a (E1 „Źródła kolumn”). G1 wypełnia je dla wszystkich 29 domów z tabeli E1 §1; pola puste = brak | Observable (wartości), Internal (miejsce) |
| D2 | Koszt drewna i kamienia, `ResProductionX`, `WorkerRest`, liczby klatek `Work1..5` | Z `houses.dat` przez istniejący importer (`data/house_dat.hpp`). Łatki Remake'a (rybak `ResProductionX=1`, `WorkerRest=5`; rynek) jako nadpisania w `houses.json`, nie w kodzie | Observable |
| D3 | Zgodność `houses.dat` z D1 | Test na prawdziwych danych (`KR_KAM_REMAKE_DIR`): `workerType` z dat (Remake go czyta) równy typowi pracownika z `houses.json` dla wszystkich domów — różnica = błąd testu. Sloty towarów z dat (Remake ich nie czyta) test tylko wypisuje obok `houses.json` | Internal |
| D4 | `WorkerWork` z dat | Pomijany (Remake go nie czyta) | — |
| D5 | Czas pracy w terenie i animacje drwala | `WorkCyc` (ścinanie 15, sadzenie 12), `AfterWorkDelay` (20 / 0) i 10 ticków przed upadkiem: dane receptury w JSON (D6). Liczba klatek animacji pracy drwala i czas akcji wejścia/wyjścia z domu: z zaimportowanych danych jednostek (`unit.dat`), przypięte testem na prawdziwych danych w wycinku implementacji | Observable |
| D6 | Receptury cyklu | Nowy plik danych (np. `assets_src/houses/work_plans.json`): per dom wejścia na cykl, produkty, podkroki domu (`Work1×1, Work2×25, Work5×1` dla tartaku), parametry pracy w terenie. G1: drwal i tartak | Observable |

Remake liczy `MaxHealth = (drewno + kamień) × 50` (E1); zdrowie domów jest już w kodzie (ADR-0011), G1 go nie zmienia.

## 3. Stan domu

| # | Element | Projekt | Typ |
|---|---|---|---|
| H1 | Towary | `House` dostaje `wareIn[4]`, `wareOut[4]` (liczniki per slot z D1). Limit 5 na slot wejścia zwykłego domu, magazyn bez limitu (E6 §1.1); wyjście bez twardego limitu przy dodaniu, limit 5 sprawdza start pracy | Observable |
| H2 | Księgowanie popytu | Liczniki popytu per slot wejścia `open` i `inTransit` według L5 notatki logistyki (Remake: `DeliveryCnt = In + open + inTransit`, `DemandsClosing` dopiero z proporcjami, L8). Właściciel zdarzeń popytu i ofert: logistyka | Observable (skutek) |
| H3 | Pracownik | `House::worker` (`EntityId` jednostki, pusty = brak); jeden etat, dom z typem pracownika „brak” (magazyn) nie ma etatu (E5 §2.1) | Observable |
| H4 | Stan pracy | `Empty` / `Idle` / `Work` (Remake `hstEmpty/Idle/Work`); dym tylko w `Work` (render) | Observable |
| H5 | Licznik „nieobsadzony” | Start 2400 przy wstawieniu domu, −1 co tick, gdy dom ma etat i nie ma pracownika; przy 0 zdarzenie `WorldEvent` (dom, typ) i powrót do 2400; `House::worker` niepusty (już od rezerwacji W3) = powrót do 2400 (E5 §2.2–2.3). Dom z misji jest „ukończony” od wstawienia | Observable |
| H6 | Flaga „wyczerpany” | Jednorazowe zdarzenie „brak drzew”, gdy wybrano ścinanie, a w zasięgu nie ma żadnego drzewa w **dowolnym** stadium (`CanFindTree`: młode drzewa blokują komunikat); zerowane po znalezieniu drzewa (E3 §2, E17 §1.2, §1.4). Brak miejsc do sadzenia nie jest wyczerpaniem | Observable |
| H7 | Zapis | Nowe pola `House` (H1–H6) i `Unit` (W6: `home`, `insideHouse`; nowe alternatywy `UnitTask`) w `visit` i `hashState`, bump `kWorldSaveVersion` (bez migracji) | Internal |

## 4. Pracownik zajmuje dom

| # | Element | Projekt | Typ |
|---|---|---|---|
| W1 | Kierunek | Szuka obywatel bez domu, nie dom (E5 §1). Kandydat: ten sam gracz, typ pracownika = typ jednostki, bez pracownika, niezniszczony, trasa piesza do kafla pod wejściem istnieje (test spójności z `walk_connect.hpp`, O(1), bez A*) | Observable |
| W2 | Wybór | Najmniejszy kwadrat odległości od pozycji obywatela (kafel bieżący, zaokrąglony jak w E5 §1.4) do pozycji domu; remis: niższy slot puli domów. Remake rozstrzyga remis kolejnością dodania; `Pool` oddaje zwolnione sloty LIFO (`pool.hpp:23`), więc po zniszczeniu domu kolejność się rozjeżdża — tylko przy równej odległości. Licznik kolejności utworzenia w `House`, jeśli G2 (budowa) pokaże różnicę | Observable (wybór), Internal (remis) |
| W3 | Rezerwacja | `House::worker` ustawiany w tym samym ticku co wybór, więc kolejny szukający go nie weźmie | Observable |
| W4 | Rytm | Brak domu: postój 20 ticków z myślą `?`, potem nowa próba (E5 §1.7–1.8). Ma dom, jest na zewnątrz, brak trasy: postój 60 ticków (E5 §1.11) | Observable |
| W5 | Koszt szukania | Pełny przegląd domów gracza przy każdej próbie (tylko bezdomni, co 20 ticków). Indeks wakatów per typ dopiero, gdy pomiar pokaże koszt | Internal |
| W6 | Jednostka i dom | `Unit::home` (dom pracy) z inwariantem `house.worker == u ⇔ u.home == house`, ustawiane razem w W3 i czyszczone razem (P1, P5). `Unit::insideHouse` (`EntityId`): jednostka w domu nie zajmuje kafla, nie jest rysowana ani wykrywana przez walkę. Wejście i wyjście to akcje o czasie z D5 po dojściu do kafla pod wejściem; jednostka w trakcie wejścia lub wyjścia liczy się jako w domu (P2). Wyjście przy zajętym kaflu pod wejściem: wolny sąsiedni kafel lewy lub prawy (los, gdy oba), inaczej czekanie (E11 §1, reguła wspólna z tragarzem) | Observable (niewidoczność, wyjście), Internal (pola) |
| W7 | Po wejściu | Myśl „dom” znika, dom `Idle`, postój 5 ticków, potem pytanie o pracę (E5 §1.10, §3.5) | Observable |
| W8 | Obywatele z misji | Startują bez domu i przechodzą przez W1 (E5 §2.7) | Observable |
| W9 | Cywile a walka | Cywil jest celem wroga, gdy w zasięgu nie ma wojownika, nie szuka wroga i nie oddaje (sprawdzone w kodzie: `combat_detect.cpp:148-158`, `unit_walk.cpp:292`). Warunek: cywil nigdy nie należy do grupy; jednostka z `insideHouse` wyłączona z wykrywania. Śmierć pracownika: P5 | Observable |

## 5. Cykl pracy

Zadanie pracy to nowa alternatywa `UnitTask` (dopisana na końcu wariantu). Fazy i czasy z E4 §1; zamiast numerów faz
Remake'a ze skokami jawny stan i licznik ticków do końca podkroku.

| # | Element | Projekt | Typ |
|---|---|---|---|
| C1 | Bramka startu | Pracownik w domu bez zadania: najpierw plan (drwal: wybór ścinania lub sadzenia, T3), potem bramka na **produktach planu**: wejścia z receptury są w domu i wyjście każdego produktu planu < 5 (plan sadzenia nie ma produktu, więc drwal przy 5 pniach sadzi). Plan nie powstał lub bramka nie przeszła: postój `max(WorkerRest,1)×10` ticków i nowa próba (E3 §2, E4 §2) | Observable |
| C2 | Tartak | Bez wyjścia z domu. Start: pień zdjęty z wejścia, dom `Work`; podkroki `Ti = round(klatki × krotność)`, czekanie `T0−1`, potem `Ti−2` (min. 1); od startu do produktu `T0+T1+T2−4` ticków (dla `T0≥2, T1≥3, T2≥3`); potem `ResProductionX` desek do wyjścia, dom `Idle`, odpoczynek `max(WorkerRest×10−1, 1)` (E4 §1, §2) | Observable |
| C3 | Drwal, ścinanie | Wyjście (dom `Empty`), marsz do punktu cięcia, kontrola celu (1 tick), pauza (1 tick), praca `15 × klatki`, 10 ticków, ścięcie (pień na kaflu od razu), 20 ticków, powrót z kłodą i myślą „dom”, wejście, pień do wyjścia po 2 tickach, odpoczynek (E4 §1–2, E17 §2.1) | Observable |
| C4 | Drwal, sadzenie | Jak C3 do pracy; praca `12 × klatki`, kierunek N, bez 10 ticków przed efektem (faza 5 = 1 tick, `KM_UnitTaskMining.pas:299-303`), sadzonka tylko gdy kafel wciąż się nadaje, po pracy 1 tick; bez produktu | Observable |
| C5 | Utrata celu | Kontrola tylko w marszu i na miejscu: inny cel z pominięciem poprzedniego, bez powrotu do domu; brak zamiennika = powrót bez towaru. Drzewo ścięte przez innego w trakcie pracy: cykl stracony (E4 §3) | Observable |
| C6 | Wejścia przy przerwaniu | Zdjęte na starcie, nie wracają (E4 §2) | Observable |
| C7 | Losowość | Każde losowanie przez klucz RNG z ADR-0002 (`RngKey{seed, domain, salt, subject, nonce}`): domena „praca”, `subject` = id jednostki, `nonce` = tick, `salt` = cel losowania (T3 ścinać/sadzić, T4 pozycja, T5 gatunek sadzonki, ponowny wybór C5). Kolejność kandydatów = skan kafli wierszami | Internal |

## 6. Drzewa

| # | Element | Projekt | Typ |
|---|---|---|---|
| T1 | Zasięg | Środek: wejście domu; promień 10; metryka `max + 0,41 × min` liczona całkowicie: `100·max + 41·min ≤ 100·r` (E17 §1.1) | Observable |
| T2 | Drzewo do ścięcia | Warunki E17 §1.2 (pełny wiek, dojście, czystość 4 kafli wokół, punkt cięcia); kierunek podejścia E17 §1.3 | Observable |
| T3 | Ścinać czy sadzić | ≥ 5 pni w wyjściu: sadzi; bez miejsca do sadzenia plan nie powstaje (postój C1, bez komunikatu). Inaczej ścina, gdy drzew > 8, brak miejsc do sadzenia lub los `rand(15n + p) < 15n` (rozkład = `n / (n + p/15)` z E17 §1.4); `n` = drzewa do ścięcia, `p` = miejsca do sadzenia z obu warstw (pnie + puste) | Observable |
| T4 | Wybór z listy | Losowanie ważone `100 / odległość`, środek 200 (E17 §1.4); odległość od środka zasięgu do kafla stania drwala (przy drzewie: punkt cięcia, nie drzewo). Wagi stałoprzecinkowe: odległość przez `isqrt` z kwadratu odległości | Observable (rozkład) |
| T5 | Miejsce do sadzenia | Warunki E17 §1.5; najpierw pnie, puste kafle tylko gdy pni brak; obiekt sadzonki wg terenu (E17 §2.4) | Observable |
| T6 | Ścięcie | Obiekt drzewa → pień od razu, przejezdność przez `TerrainDirty` w tym ticku. Animacja upadku tylko w render: `sim` emituje zdarzenie (kafel, gatunek). Pień znika sam tylko na kaflu pod wejściem domu lub w jego skosie SE, po `Count−1` tickach animacji upadku (E17 §2.2) | Observable |
| T7 | Wzrost | Faza kafla `idx mod 200`, `TreeAge` +1 na obsługę, zmiana obiektu przy 12, 25, 40 (terrain-pace §5). Mechanizm: koło 200 kubełków (timing wheel), kubełek `tick mod 200` z indeksami kafli rosnących drzew w kolejności rosnącej; O(rosnące drzewa) zamiast skanu mapy (ADR-0002, ADR-0004 pkt 14), wspólne z polami w G3. Zmiana stadium idzie przez `TerrainDirty`, gdy zmienia przejezdność | Observable (czasy), Internal (koło) |
| T8 | Drzewa z mapy | Przy wczytaniu `TreeAge` ze stadium obiektu: Age1 → 1, Age2 → 12, Age3 → 25, Full → 40; obiekt wspólny dla Age3 i Full → 40 (`KM_Terrain.pas:535-538`, ostatnie dopasowanie wygrywa). `TreeAge < 40` wchodzi do koła T7 | Observable |
| T9 | Stan w zapisie | Rzadka mapa `idx kafla → TreeAge` (posortowana) w `Terrain::visit` i `hashState`; koło T7 odtwarzane przy wczytaniu, nie zapisywane | Internal |

## 7. Przerwania i sprzątanie

| # | Zdarzenie | Projekt | Typ |
|---|---|---|---|
| P1 | Dom zniszczony, pracownik na zewnątrz | Marsz i zadanie przerwane w tym ticku, `House::worker` i dom jednostki wyczyszczone, wejścia i produkt cyklu przepadają, potem W1 (E4 §3, E5 §3.8) | Observable |
| P2 | Dom zniszczony, pracownik w środku | Jednostka pojawia się na najbliższym wolnym kaflu spiralnie od wejścia; brak miejsca = ginie bez animacji (E5 §3.9) | Observable |
| P3 | Rozszerzenie `destroyHouse` | Obecnie kończy tylko marsze `WalkAction::house` (code-inventory §3); G1 dodaje P1, P2 i zdarzenia logistyki (dostawy do/z domu: notatka logistyki) | Internal |
| P4 | Plan domu na miejscu sadzenia | Zostaje do G2 (brak planów domów w G1) | — |
| P5 | Pracownik zginął | `House::worker` i `Unit::home` czyszczone (`KM_Units.pas:1416-1419`); stan domu bez zmian (pracownik ginie tylko na zewnątrz, a wtedy dom jest już `Empty`, C3); licznik H5 rusza od nowa. Dotyczy też śmierci w drodze do domu po rezerwacji W3 | Observable |

## 8. Rozstrzygnięte pytania z sesji 55

| Pytanie | Rozstrzygnięcie |
|---|---|
| Dane domów: `HOUSE_DAT_X` czy `houses.dat` | D1–D3: towary i pracownik w `houses.json`, liczby z dat, test zgodności |
| `IsClosedForWorker` | Funkcja Remake'a, poza G1 (§1); ewentualnie propozycja odstępstwa |
| `PickOrder` zmniejsza `WareOrder` przed walidacją | Nie dotyczy G1 (brak zamówień); do notatki G3: zmniejszać po walidacji planu, jeśli recenzja uzna to za zmianę niewidoczną |
| Liczby z `unit.dat` | D5: z zaimportowanych danych jednostek, przypięte testem w wycinku implementacji |
| Walka a cywile | W9: kod walki obsługuje cywila jako cel; zmiany niepotrzebne, cywile poza grupami |
| Ikony towarów | Panel domu (§9); źródło ikon ustala mapa kodu G1 |

## 9. Panel domu (minimum G1)

Panel domu (`ui/house_panel.hpp`) dostaje wiersze towarów wejścia i wyjścia z liczbą sztuk i ikoną towaru oraz stan
pracownika (obecny / brak). Układ jak panel domu Remake'a; ikony towarów z zasobów gry (indeksy 351–378 według
inwentaryzacji; plik `.rx` — TODO, mapa kodu G1). Wygląd panelu sprawdza użytkownik w grze.

## 10. Testy do przypięcia

| Test | Oczekiwanie (źródło) |
|---|---|
| Cykl tartaku | od zdjęcia pnia do desek 306 ticków (`T0+T1+T2−4` z klatek 30, 25×10, 30), odpoczynek 49, 2 deski (E1 §2, E4 §2); pełny okres cyklu łącznie ze `Stay(0)` startu zadania (E4 §0) |
| Bramka startu | 5 desek w wyjściu: brak cyklu, ponowna próba po `max(WorkerRest,1)×10` (E4 §2) |
| Drwal przy 5 pniach | sadzi zamiast ścinać (E3 §2) |
| `FindHome` | najbliższy z dwóch domów; drugi obywatel nie bierze zajętego; próba co 20 ticków (E5 §1) |
| Komunikat „nieobsadzony” | pierwsze zdarzenie po 2400 tickach, kolejne co 2400 (E5 §2.2) |
| Wzrost drzewa | zmiany obiektu w obsługach 12, 25, 40 fazy `idx mod 200` (terrain-pace §1, §5) |
| Determinizm | ten sam seed i komendy → ten sam hash po N tickach pętli drwal → tartak |
| Dane | test zgodności D3 na prawdziwych danych |

## 11. Otwarte

- Czy `units.json` ma statystyki obrony i HP dla 14 cywilów (potrzebne W9) — mapa kodu G1.
- Kolejność aktualizacji jednostek a „kto pierwszy weźmie dom” (W3): u nas kolejność slotów puli jednostek; Remake
  nie sprawdzony (E5).
