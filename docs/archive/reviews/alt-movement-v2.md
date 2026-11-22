# Design review: ruch oddziałów v2 (`Flow`)

Przedmiot: [alt-movement-v2.md](../../design/alt-movement-v2.md) V1–V12, Otwarte 1–4. Wejścia: research group-movement-algorithms §1, §2, §6,
logic.md §1–2, ADR-0012 pkt 1–4, 6, 7, 10, kod z briefu. Wymagania 1–9 przyjęte jako dane.

## Werdykty

| El. | Klasa | Werdykt | Uzasadnienie / propozycja |
|---|---|---|---|
| V1 | Obs | keep | Jedna procedura spełnia wym. 1. Kształt szyku i kafel zastępczy ADR-0012 pkt 6 bez zmian. Rezerwacje zależą od zajętości w chwili rozkazu, więc zostają stanem `Group`, a pole bierze je jako źródła. |
| V2 | Int | keep | Wzór ADR-0012 pkt 1–3. Dopisać: `groupRules()` w `Flow` zwraca elementy `alternative` wyłączone, a `orderDoneEvery` bierze z sekcji v2. |
| V3 | Obs | keep | W kodzie to tylko `exactAssignmentMax = kMaxMembers` w `Flow` (`group_order.cpp:323-324`). Remis zostawić jak dziś (preferencja własnego indeksu), bo daje brak ruchu przy rozkazie bez zmian. |
| V4 | Int | **replace** | R3, R6, R9 niżej: korytarz obejmuje też bieżące pozycje, rzadki zapis pola, pole jako czysta funkcja stanu. |
| V5 | Int | **replace** | R1, R2, R5, R7: faza zamyka przybyłe kroki, start kroku bez wierzchołka, reguła zamiany, bez wyjątku dla krzyżujących się przekątnych. |
| V6 | Obs | **replace** | R4, R8: mapy odległości per slot w prostokącie szyku zamiast oktylnej, zamiana celów przez permutację `members`. |
| V7 | Obs | **replace** | R10: kanał interakcji tylko dla obcych, flaga marszu `Flow`, adopcja po pchnięciu. |
| V8 | Obs | **replace** | Postęp mierzony potencjałem grupy (suma odległości, najlepsza dotąd wartość + tick); obrót na celu przez `turnStay` jak dziś. |
| V9 | Int | keep | Przydział od nowa liczyć z `next` (węzeł docelowy), nie z `logicalTile`. |
| V10 | Int | **replace** | Lista stanu niepełna: dopisać najlepszy potencjał i tick (V8), stan ominięcia, permutację `members`. Pole i mapy slotów są czystą funkcją stanu (R6). |
| V11 | Obs | keep | Wierność prędkości wymaga R1. |
| V12 | pomiar | **replace** | Dopisać trzy scenariusze: (a) samotny członek, 10 kafli prosto = 100 ticków (pilnuje R1); (b) zapis w marszu, potem dom w korytarzu, wczytanie: hash równy przebiegowi bez zapisu (R6); (c) dwa oddziały `Flow` czołem w czoło w korytarzu 1 kafla. |

Keep: 5, replace: 7, open: 0.

## Ustalenia (od najpoważniejszych)

| # | Waga | Miejsce | Problem i scenariusz | Propozycja |
|---|---|---|---|---|
| R1 | major | V5; `unit.hpp:318`, `unit_walk.cpp:158-161` | `isStepping()` to `next != tile`. Kończy go `completeStep` w `updateUnit`, a ten biegnie po `updateGroups`. Członek przybywa w ticku T, a faza widzi go na węźle dopiero w T+1. Krok trwa wtedy 11/15 ticków zamiast 10/14 (−7–9% prędkości), wbrew V11. | Faza najpierw woła `completeStep` dla członków z `stepTotal > 0 && step == stepTotal`. `updateUnit` nie widzi już przybycia, a nowy krok dostaje `++step` w tym samym ticku. Okres zostaje równy `total`. |
| R2 | major | V5; `unit_walk.cpp:168-173`, `290` | Krok przekątny rozpoczęty w fazie przez `startStep` wchodzi na wierzchołek. Potem `updateUnit` w tym samym ticku widzi `step == 0 && !exchanging` i wchodzi drugi raz. Licznik `VertexOccupancy` się rozjeżdża. | Krok pojedynczy: faza rezerwuje `next` i zwalnia `tile` bez `enter`. Wierzchołek bierze gałąź z linii 168 (semantyka zawracania zwierzęcia, czekanie na kroku 0). Zamiana: jak `begin` w `updateExchange` (`unit_interaction.cpp:704-720`): `exchanging = true`, oba `enter`, przedtem `canCross`. |
| R3 | major | V4/V6 | Pole wieloźródłowe ma 0 na każdym slocie. Po zamianie celów B stoi na slocie, a jego nowy cel leży dalej niż `arrivalRadius`. B jedzie więc po polu, wszyscy sąsiedzi mają ≥ 10, B stoi w nieskończoność. Odległość oktylna w strefie ma też minima lokalne za przeszkodą. | Strefa dojścia = prostokąt szyku docelowego z marginesem, nie Czebyszew od celu. W prostokącie członek idzie po mapie odległości swojego slotu (BFS 10/14 ograniczony do prostokąta, n map × powierzchnia ≈ 100 × 400 = 4·10⁴ op na rozkaz, pamięć podręczna). Granica stref jest jedna i nie zależy od celu. Zejście w prostokącie go nie opuszcza, więc histereza granicy jest zbędna. |
| R4 | major | V6; `group_order.cpp:294`, `402`, `499-500` | Cel zapisany tylko w `MemberOrderTask` łamie niezmiennik „indeks w `members` = slot”. Opierają się na nim `slotOf` w teście `positioned`, `orderMember`, `reservedTile(group, i)` i `checkOrderDone`. | Zamiana celów zamienia wpisy `group.members[i]` ↔ `[j]` (i, j > 0) i przepisuje `orderTile` obu zadań. Rezerwacje kluczowane slotem zostają na miejscu. |
| R5 | major | V5 | PIBT jest opisany jednopoziomowo, a wyjątek histerezy „zamiana lub ustąpienie” dopuszcza oscylację. A przechodzi przez B stojącego na celu, B jest wypchnięty do tyłu, czoło A stoi, B rośnie w priorytecie i zamienia się z powrotem. | Reguła w Otwartym 1. Zamiana kafli tylko wtedy, gdy partner na kaflu A nie ma gorszej wartości niż na swoim. Partner na celu: zamiana celów (R4), nie kafli. W pozostałych przypadkach ustąpienie PIBT. |
| R6 | major | V4 c) | „Unieważnia przy zmianie terenu”: gdy przebudowa jest odroczona, przebieg ciągły i wczytany liczą pole z różnego terenu, więc stany się rozchodzą. | Pole i mapy slotów są czystą funkcją (trasa, cele, rezerwacje, `corridorHalfWidth`, bieżąca przechodność). Globalna epoka przechodności poza stanem rośnie przy każdej zmianie, a odczyt przy innej epoce przebudowuje pole. Po wczytaniu pamięć jest pusta i daje to samo. Sąsiedzi i przekątne takie same jak w pathfinderze (`canStepDiagonal`). Test V12 b. |
| R7 | minor | V5; `occupancy.hpp:81-82` | Zamiana po przekątnej idzie tą samą przekątną i `VertexOccupancy` już ją dopuszcza. Krzyżowanie przekątnych swoich wymagałoby zmiany struktury, a sprite'y nakładają się na wierzchołku. | Skreślić wyjątek. Reguły wierzchołka obowiązują wszystkich, zamiana ich nie łamie. |
| R8 | minor | V6 | Opis „pierwsi przybyli zostają, następni przechodzą” jest nieścisły. Po TSWAP przybyły B dostaje dalszy cel A i rusza w głąb szyku, a A staje na miejscu B. Gracz widzi przesuwanie się stojących. Kierunek jest zawsze naprzód, więc to nie miotanie. | Poprawić opis. Liczyć to w V12 jako `backSteps` = 0 dla przesunięć po zamianie. Warunek zamiany celów obowiązuje także poza strefą (pole kończy się na zajętym slocie). |
| R9 | minor | V4 | Gęsty pas korytarza (17 × D ≈ 3·10⁴ kafli) w prostokącie obejmującym trasę ukośną na mapie 1024² zajmuje do 4 MB na grupę. Tył bloku 10×10 leży poza pasem od dowódcy (Otwarte 4). | Korytarz = pas trasy ∪ prostokąt szyku docelowego ∪ prostokąt bieżących pozycji. Zapis w blokach 8×8: tablica indeksów bloków + bloki, odczyt O(1). |
| R10 | major | V7; `unit_walk.cpp:245-273`, `group_order.cpp:419-451`, `467-471` | Interakcje standardu wymagają `WalkAction` z trasą. `smoothDiagSideStep`, `checkForObstacle` i `interact` popchnęłyby swoich (przeciek do par swoich). `takeMemberOrder` puściłby A* standardu. Pchnięcie obcego (`walkAside`) nadpisuje akcję członka. | (1) `updateGroups` w `Flow` pomija `takeMemberOrder`. (2) Członek ma `WalkAction` z flagą `kFlow` i trasą jednego kroku (zamiar), więc `tryExchange` obcego widzi „czołem” (`unit_interaction.cpp:412-413`). (3) Na węźle `updateWalk` z `kFlow` woła `interact` tylko wtedy, gdy blokuje obcy, bez `smoothDiagSideStep`/`checkForObstacle`. (4) Członek z akcją bez `kFlow` albo z `kDoExchange` nie wchodzi do fazy i jest przeszkodą. Po końcu takiej akcji faza adoptuje go z powrotem. |

## Otwarte 1–4

| # | Rozstrzygnięcie |
|---|---|
| 1 | **Rezerwacja na czas kroku sąsiada nie jest potrzebna.** Model już ją ma: `next` zarezerwowany przez cały krok, `tile` zwolniony od razu (`unit_walk.cpp:281-291`). Reguła na tick: zbiór N = członkowie na węźle (z R1) poza R10(4). Porządek: priorytet (ticki bez postępu, 0 na celu), potem odległość malejąco, potem slot. Rekurencyjny PIBT ze zbiorem odwiedzonych: kandydat zajęty przez obcego, członka w kroku albo zaplanowany cel jest zablokowany. Kandydat zajęty przez członka z N niezaplanowanego: zamiana (R5) albo rekurencja z dziedziczeniem priorytetu, a dziecko nie wchodzi na kafel rodzica. Wykonanie w kolejności post-order (liść pierwszy, `tile` zwolniony przed wejściem rodzica). Cykle dłuższe niż 2 nie są obsługiwane, rozkłada je ciąg zamian. Deadlock wśród swoich: czekanie dotyczy tylko członka w kroku, który kończy w ≤ 14 tickach, więc trwała blokada wymaga obcego (V7). Livelock: starzenie priorytetu + R5 + stop V8 na potencjale. |
| 2 | **Suma kwadratów** (wypukła, karze długie odcinki, więc przybliża makespan). Po zamianach celów przydział startowy waży mniej. Pomiar `orderDoneTick` ostatniego członka w V12. Bez nowego solvera. |
| 3 | **Reguła ustąpienia oddziału niepotrzebna.** `interaction.exchange` = 0 (`movement.json:5`), a `tryExchange` nie sprawdza grupy, więc idący czołem w czoło wymieniają się od razu i kolumny przechodzą przez siebie jak w Remake'u. Warunek: zamiar w trasie (R10(2)). Ominięcie V7 tylko przy blokadzie bez wymiany (stojący, zablokowany, `locked`). Bez ominięcia czekanie, potem stop V8. |
| 4 | **Mieści się.** Prostokąt pozycji w korytarzu (R9) obsługuje blok i obrót. Rozproszonym poza nim A* do najbliższego kafla korytarza z limitem węzłów; kroki po tej trasie też przechodzą przez fazę (kandydat z trasy pierwszy), bo inaczej pchałyby swoich. Szacunek 100 × ~2,5·10³ ekspansji ≈ 2,5·10⁵ jednorazowo. |

## Ukryte sprzężenia

| Sprzężenie | Skutek widoczny | Zachowanie efektu |
|---|---|---|
| Faza przed `completeStep` | wolniejszy marsz | R1 |
| `members` = sloty | zły test „na miejscu”, rezerwacje | R4 |
| Pole odroczone | rozjazd replay/zapis | R6 |
| `updateWalk` dla członka `Flow` | pchanie swoich | R10 |

## Wycinki implementacji (≤ ~300 linii produkcyjnych)

| W | Zakres | Zależy | Linie |
|---|---|---|---|
| 1 | `Flow` w enum, CLI, sekcja v2 `movement.json` + parser, `groupRules()` dla `Flow`, nowe pola stanu z `visit`, wersja zapisu | — | ~150 |
| 2 | Wejście rozkazu `Flow` (V1, V3 przez konfigurację), trasa grupy, V9, pominięcie `takeMemberOrder` | 1 | ~120 |
| 3 | Korytarz (R9), Dijkstra pola, mapy slotów (R3), bloki 8×8, epoka (R6) | 2 | ~280 |
| 4 | Faza: zbiór N z R1, priorytet, PIBT rekurencyjny bez zamiany, start kroku R2, histereza | 3 | ~250 |
| 5 | Zamiana kafli (R5, R2) i zamiana celów przez permutację (R4) | 4 | ~150 |
| 6 | Obcy: `kFlow`, `interact` tylko obcy, adopcja, ominięcie A* z limitem, Otwarte 4 | 4 | ~220 |
| 7 | V8: potencjał, stop, obrót `turnStay` | 4 | ~100 |
| 8 | Harness `--movement-mode flow` + scenariusze V12 (narzędzie) | 4–7 | ~80 |

Razem ~1270 linii produkcyjnych. Każdy wycinek mieści się w limicie. Najciaśniejsze są W3 i W4: gdy W4 przekroczy limit, histereza przechodzi do W5.
