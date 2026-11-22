# Design review: ruch jednostek (przed ADR-0009, przyjętym 2026-10-21)

Źródła: [unit-walk.md](../../research/kam-remake/unit-walk.md), [pathfinding.md](../../research/kam-remake/pathfinding.md),
[group-orders.md](../../research/kam-remake/group-orders.md), [animal-movement.md](../../research/kam-remake/animal-movement.md),
[unit-placement.md](../../research/kam-remake/unit-placement.md) §3, O1, O2, [ADR-0002](../../decisions/0002-simulation-core.md),
[ADR-0008](../../decisions/0008-units.md), [simulation-core.md](simulation-core.md) §K1–K10, [deviations.md](../../design/deviations.md),
nagłówki `unit.hpp`, `group.hpp`, `world.hpp`, `occupancy.hpp`, `passability.hpp`, `walk_connect.hpp`, `placement.hpp`,
`rng_domain.hpp`, `snapshot.hpp`.

Ogólnie: obserwowalna część ruchu Remake'a jest dobrze opisana liczbami (ticki na kafel, progi interakcji, koszty
trasy, kadencje grupy, losowania zwierząt) i przenosimy ją bez zmian, z progami w danych. Wnętrze Remake'a ma pięć
słabych miejsc: pozycja we floatach, globalny RNG, cache tras wpływający na kształt tras, flaga `fDoesWalking` zależna od
kolejności aktualizacji i kopiec A* bez decrease-key. Każde z nich ma prosty zamiennik, który nie zmienia tego, co widzi
gracz. Jedyną decyzją o widocznym skutku, której nie da się dziś zamknąć, jest kształt trasy przy remisach (luka L1).

Skróty: **O** obserwowalne, **I** wewnętrzne. Współrzędne u nas 0-based (kafel Remake'a `(X,Y)` = nasz `(X−1,Y−1)`).
`N` = ticki kroku prostego, `D` = ticki kroku ukośnego.

## 1. Werdykty per element

### 1.1 Krok między kaflami ([unit-walk §Q1](../../research/kam-remake/unit-walk.md#q1-krok-między-kaflami))

| # | Element | Klasa | Remake | Werdykt | Uzasadnienie |
|---|---|---|---|---|---|
| K1 | Prędkość z `unit.dat` (`Speed`), `N = Round(240/S)`, `D = Round(338,4/S)`, szturm ×1,5 | O | float `Speed/240`, `Round` | **keep** (liczby), formuła całkowita | Tabela 4 wartości per typ liczona raz przy ładowaniu definicji (§3). Łatka jazdy 39→40 już jest w `statPatches` (ADR-0008 pkt 1). |
| K2 | Postęp kroku jako `PositionF` (2× `Single`) | I | sumowanie floatów per oś | **replace** | Całkowity licznik `step` i `stepTotal` w `Unit` (ADR-0002 pkt 4, K6). Pozycja `tile + (next − tile)·step/stepTotal` jest identyczna z Remake'owym `k/N` per oś. |
| K3 | Wykrycie przybycia progiem `dist/2` na obu osiach | I | porównanie floatów | **replace** | `step == stepTotal`. Dla każdej prędkości z danych daje dokładnie `N`/`D` ticków (próg `1/(2N)` < `1/D`, bo `D < 2N`). |
| K4 | Rytm: przybycie, decyzje i pierwszy ruch nowego kroku w jednym ticku, bez ticka przerwy | O | `Execute` WalkTo | **keep** | Między tickami jednostka po ostatnim ruchu ma `step == stepTotal` i `tile ≠ next`. Przybycie przetwarza dopiero jej następna aktualizacja, jak w Remake'u (§3.2). |
| K5 | Rezerwacja `next` i zwolnienie poprzedniego kafla na początku kroku | O | `Land.IsUnit` | **keep** | `UnitOccupancy` pochodna od `Unit::next` zamiast `Unit::tile` (zmiana definicji z ADR-0008). Dalej bez zapisu i hasha. |
| K6 | Kafel logiczny `PositionRound` (bliższy z `prev`/`next`, remis → `next`) | O | pole aktualizowane przed i po `Execute` | **replace** (na funkcję) | `logicalTile(unit)` = `next`, gdy `2·step ≥ stepTotal`, inaczej `tile`. Bez pola, więc brak rozjazdu „przed i po”. Przełączenie: 5/10, 7/14, 3/6, 4/8. |
| K7 | Wierzchołek przekątnej (`IncVertex`/`DecVertex`, NWSE/NESW) | O | licznik w kaflu | **keep** (zachowanie), cache pochodny | `VertexOccupancy`: per wierzchołek typ użycia i licznik, odbudowywalne z puli (krok ukośny w toku ⇔ `tile ≠ next` po przekątnej). Debug porównuje z przebudową jak zajętość. |
| K8 | Kierunek zmieniany natychmiast; obrót do celu na końcu; przywrócenie kierunku i `AnimStep` przy przeszkodzie | O | WalkTo | **keep** | Test T5. |
| K9 | `AnimStep` +1 w każdym ticku ruchu, zamarza w czekaniu; start z klatki stojącej | O | jak obok | **keep** | Pole już w `Unit` (ADR-0008). |
| K10 | Boczny „slide” przy wymianie (`SLIDE_LOOKUP`, 9/7 px) | O | w jednostce, render | **keep**, przenieść | Tabela do sekcji `render` w `units.json`. `sim` daje tylko flagę `kExchanging` w snapshocie, a `game` liczy przesunięcie z postępu osi. |
| K11 | `AbandonWalk`: dokończenie bieżącego kroku | O | osobna akcja z własnością wierzchołka | **keep** (jako wariant) | Postęp jest w `Unit`, więc `AbandonWalkAction` jest pusty. Przekazywanie `fVertexOccupied` znika, bo wierzchołek jest pochodny. |
| K12 | Zabicie jednostki, gdy jej `next` stał się nieprzechodni | O (rzadkie) | `UpdateState` | **keep** | Niezmiennik „jednostka nie stoi na kaflu nieprzechodnim dla swojej przechodniości” z testem; dziś może to wywołać tylko edycja terenu. |

### 1.2 Szukanie ścieżki ([pathfinding §Q1–Q5](../../research/kam-remake/pathfinding.md))

| # | Element | Klasa | Remake | Werdykt | Uzasadnienie |
|---|---|---|---|---|---|
| P1 | Trzy algorytmy, wybór stałą kompilacji | I | `PATHFINDER_TO_USE = 1` | **replace** | Jeden A* za interfejsem `Pathfinder` (§4.4). JPS ignoruje koszty, więc nie wchodzi w grę. |
| P2 | Koszt 10/14, kary +15 (jednostka), +200 (zajęty pracownik, tryb omijania), +25 (zejście z drogi, tryb omijania), brak kar na kaflu celu, brak kosztu wysokości i terenu | O | `MovementCost` | **keep** (do danych) | Liczby w `movement.json` (§9.2). Test T6. |
| P3 | Heurystyka oktylna 10/14, niepomniejszana o dystans | O (wybór kafla w pierścieniu dystansu) | `EstimateToFinish` | **keep** | Pomniejszenie zmieniłoby kafel, na którym staje łucznik. Koszt utrzymania zerowy. |
| P4 | Kopiec binarny bez decrease-key, remis → prawe dziecko, sąsiedzi NW..SE | I (wynik O: kształt trasy) | `BinaryHeap`, `AStarNew` | **replace**, kształt **open** (L1) | Kopiec z leniwymi duplikatami i jawnym kluczem `(f, h, seq)`, §4.2. Remake może dawać trasy nieoptymalne (węzeł z poprawionym `g` zostaje na starym miejscu w kopcu); u nas zawsze optymalne. |
| P5 | Statyczne tablice 257², kopiec `Word` (65 535), `fRouteID` zamiast czyszczenia | I | `AN:26, 49` | **replace** (rozmiar), **keep** (idea) | Bufory rozmiaru mapy ze znacznikiem generacji (to samo co `fRouteID`), kopiec rosnący. Bez limitu 65 535 otwartych węzłów, który pęka przy 1024². |
| P6 | Przechodniość binarna; przekątna blokowana tylko przez `DiagonalBlocked` obiektu na wspólnym rogu; ścinanie rogów dozwolone | O | `CanWalkDiagonally` | **keep** | Jedna funkcja `canStepDiagonal` używana przez A*, `labelWalkConnect`, Steer i interakcje. Dziś ta reguła siedzi w `walk_connect.cpp`; trzeba ją wydzielić, żeby nie powstały dwie kopie. |
| P7 | `WalkConnect` jako szybkie „brak drogi” przed A* | O/I | `RouteCanBeMade` | **keep** | O(1) dla nieosiągalnych celów. |
| P8 | `RouteCanBeMade` z dystansem > 0: dwa niezależne warunki (może przepuścić cel nieosiągalny, A* wtedy zawodzi) | I | `T:4133-4152` | **replace** | Dokładny test: istnieje kafel w kole dystansu, przechodni **i** z tym samym `AreaId`. Wynik dla gracza ten sam (brak trasy w tym samym ticku), oszczędzamy pełne przeszukanie wyspy. |
| P9 | Cele: kafel (`octile ≤ d`), dom (euklidesowo do obrysu), sieć dróg (`ReturnToWalkable`) | O | `DestinationReached` | **keep** | Odległości w setnych kafla, całkowicie: `octile100 = 100·max + 41·min`, dom: `(100dx)² + (100dy)² ≤ d100²` w int64. |
| P10 | `CheckWalkComplete` z `Round(octile) ≤ d` obok `DestinationReached` bez `Round` | O | dwa predykaty | **keep** (oba) | Ukryte sprzężenie H5: przy `d = 1` jednostka kończy chód na sąsiedzie ukośnym (1,41 → 1), choć A* prowadzi ją na ortogonalny. Test T7. |
| P11 | Cache 12 tras (> 30 węzłów), zapisywany w save, wpływa na kształt tras | I (skutek O) | `FEAT_CACHE_PATHFINDING` | **replace** (porzucić) | Trasa jako czysta funkcja stanu: bez zapisu i hasha cache, bez zależności od historii zapytań (ADR-0002 pkt 9). Wydajność daje A* z §4.2. Skutek widoczny jest tylko hipotetycznie (kandydat C2, luka L11). |
| P12 | Cache negatywny „omiń zajęte jako nieprzechodnie” (24 sloty, TTL 100) | I | atak na dom | **replace** (porzucić) | Dotyczy tylko ataku na dom. Dławienie prób robi licznik jednostki `TRY_SET_ACTION_WALK_FREQ = 40`; to sprawa ADR-u walki. |
| P13 | Synchroniczne wołanie z akcji, jeden globalny obiekt | I | `gGame.Pathfinding` | **keep** (synchronicznie), **replace** (własność) | `Pathfinder` jest członkiem `World` z buforami roboczymi; nie jest stanem. Kolejka żądań w fazie 6 to propozycja na później (§4.5). |
| P14 | Trasa jako lista wszystkich kafli | I | `TKMPointList` | **replace** | `std::vector<std::uint8_t>` kodów kierunków w `WalkAction` + indeks. 1 B zamiast 8 B na węzeł, a pule są hashowane w całości co tick (ADR-0002 pkt 9). Edycje (`ChangeStepTo`, wstawienie węzłów przy wymuszonej zamianie) działają na kodach. |
| P15 | Cywile: `tpWalkRoad` jako twarde ograniczenie, `ReturnToWalkable`, spadek do `tpWalk`; `wcRoad` 4-sąsiedzki | O | WalkTo + `WalkConnect` | **keep**, później | Wchodzi z ADR-em zadań. `Passability` dopisze wtedy `WalkRoad = 4` i `Worker = 5` (append-only), z `WalkConnect` 4-sąsiedzkim dla dróg. API A* przyjmuje przechodniość już teraz. |
| P16 | `PathfindingShouldAvoid`: kara tylko za stojącego; serf omija każdego | O | `U:2399` | **keep** | Predykat stanu sąsiada (akcja ≠ Walk i brak oczekującego rozkazu). |
| P17 | `GetClosestTile`: spirala 0..255 | O | `T:4171-4208` | **keep** | `positionFromIndex` ma dziś warunek `index < 51` (`kSpiralSize`). Wzór jest nieograniczony, więc rozszerzamy warunek do 256, a głębokość przekazujemy parametrem. |

### 1.3 Interakcje i eskalacja ([unit-walk §Q2](../../research/kam-remake/unit-walk.md#q2-interakcje))

| # | Element | Klasa | Remake | Werdykt | Uzasadnienie |
|---|---|---|---|---|---|
| I1 | Interakcja tylko w ticku przybycia, krok rozpoczęty nie jest cofany | O | `DoUnitInteraction` | **keep** | |
| I2 | Wczesne wyjścia bez licznika: wierzchołek zajęty, rezerwacja bez jednostki, zwierzę, `GoInOut` | O | `WT:1012-1059` | **keep** | Za zwierzęciem człowiek czeka bez eskalacji, aż zwierzę zejdzie. To zamyka pytanie 2 z animal-movement.md. |
| I3 | Kolejność rozwiązań i progi (0/1/10/5:8/10:50/10:15/40) | O | stałe w kodzie | **keep** (liczby), **replace** (miejsce) | Progi w `movement.json`, każde rozwiązanie jako jedna funkcja w stałej kolejności (§5.1). |
| I4 | `highestInteractionCount = max(własny, przeciwnika)`, w `fDestBlocked` tylko własny | O (subtelne) | `WT:1050` | **keep** | |
| I5 | Statusy `None/Pushing/Pushed/Trying/Waiting`, `fDestBlocked`, `fDoExchange` | I | pola akcji | **keep** | Enum + flagi w `WalkAction`. To najprostszy zapis maszyny, której progi są obserwowalne. |
| I6 | `GetOutOfTheWay`: waga `40·wolny + 1·pchalny − 0,3·Jam + 2·rand` | O (rozkład) | float + `KaMRandom` | **replace** (arytmetyka) | Wagi ×1000: `40000·wolny + 1000·pchalny − 300·Jam + below(2000)`. Remis → pierwszy w kolejności sąsiadów (ściśle większa wygrywa). Rozkład różni się od Remake'a o kwantyzację 1/1000. |
| I7 | `JamMeter`: +1 przy pchnięciu, +50 przy złej wymianie, −3 co 200 ticków skanem terenu, 0..255 | O | pole kafla + skan | **replace** (mechanizm) | Leniwy zanik: per kafel `u8` wartość + `u16` epoka ostatniego zapisu; odczyt odejmuje 3 × liczbę faz kafla od tej epoki. Zero kosztu co tick, wynik identyczny. Faza: `f(tileIndex)` z ADR-0004 (Q-T5). Stan terenu: zapis i hash przez chunki. |
| I8 | `fDoesWalking` (czy przeciwnik ruszył się w swojej ostatniej aktualizacji) | I (sprzężenie z kolejnością) | flaga zerowana w `Execute` | **replace** | Predykat stanu `opponent.tile == opponent.next`. Przy reprezentacji z §3.2 daje dokładnie tę samą wartość we wszystkich czterech przypadkach (stoi zablokowany, właśnie doszedł i czeka na aktualizację, już ruszył w tym ticku, już zablokowany w tym ticku). |
| I9 | Kolejność aktualizacji: ręce rosnąco, w ręce grupy → jednostki od końca listy, zwierzęta na końcu | I (skutek O w remisach) | `KM_UnitsCollection:360` | **replace** | Fazy system-major: wszystkie grupy, potem jednostki po slotach rosnąco, potem zwierzęta; rezerwacja natychmiastowa. Analiza skutków w §5.3. |
| I10 | Globalny `KaMRandom` w chodzie | I | Park-Miller | **replace** | `RandomStream` tworzony raz na aktualizację jednostki, domena `UnitMove`, `subject` = slot (§5.4). |
| I11 | Nowy rozkaz tylko na kaflu (`CanAbandonExternal`), inaczej wyjątek | O | `WT:341` | **keep** | U nas asercja; API rozkazów sprawdza `canAbandon()`, więc stan niedozwolony nie powstaje. |
| I12 | `ChangeWalkTo`: przeliczenie trasy po dojściu do bieżącego węzła | O | `fNewWalkTo` | **keep** | |
| I13 | Śledzenie jednostki: przeliczenie co `max(Round(d) div 8, 1)` węzłów | O | `WT:1203` | **keep** | `Round` = half-even na `octile100`. |
| I14 | Nowa przeszkoda: krok bokiem bez progu → pełne przeliczenie od następnego ticka → przerwanie | O | `WT:586-609` | **keep** | |
| I15 | `SmoothDiagSideStep` | O? | sprzeczne raporty | **open** (L2) | unit-walk.md podaje wywołanie `WT:1241-1243`, pathfinding.md twierdzi, że to martwy kod. |
| I16 | Opóźnienie startu o 1 tick: akcja wykonuje się przed zadaniem, więc nowa akcja chodu rusza w następnym ticku | O | `U:2560-2683` | **keep** | Kolejność „akcja, potem zadanie” w aktualizacji jednostki jest częścią zachowania. Test T13. |

### 1.4 Rozkaz ruchu grupy ([group-orders §Q1–Q3](../../research/kam-remake/group-orders.md))

| # | Element | Klasa | Remake | Werdykt | Uzasadnienie |
|---|---|---|---|---|---|
| G1 | `OrderWalk`: kierunek z fallbackiem, `IsPositioned` → nic, przydział, wszyscy członkowie naraz, chorąży na miejscu 0 | O | `U:1899-1939` | **keep** | |
| G2 | Flaga `Exact` (w mapie, `tpWalk`, ten sam `WalkConnect` co członek), inaczej najbliższy wolny w spirali 256 | O | `U:540-549` | **keep** | P17. |
| G3 | Przydział: dokładny węgierski do 25 agentów, powyżej zachłanny „Lewin” + 4 przebiegi zamian + test tożsamości; koszt `Round(Sqr(10·octile))` | O (wynik) | `KM_Hungarian.pas` | **replace** (≤ 25), **keep** (> 25) | §6.1: dokładny solver całkowitoliczbowy z kosztem leksykograficznym. Zachłanny opis jest kompletny i tani, więc odtwarzamy go wiernie. |
| G4 | Brak synchronizacji marszu, szyk dopiero na miejscu | O | | **keep** | |
| G5 | `CheckForFight` co 5, `CheckOrderDone` co 7 ticków licznika grupy | O | `fTicker` | **keep** | Faza z `tick − bornTick` (ADR-0008), bez licznika w stanie. |
| G6 | Członek obraca się po dojściu (≤ 7 ticków) i dostaje `Stay(50, walk)` | O | `U:1014-1022` | **keep** | Luka L6: czy `Stay(50)` liczy się jako bezczynność. |
| G7 | Limit korekt `Round(n^1,07 · 2,5)` | O | `Power` na floatach | **replace** (arytmetyka) | Całkowite `pow` w stałym przecinku (log2/exp2 na Q32.32 w int64), test z tabelą 1..300; `n = 1` → 2 (half-even). Parametry w danych. |
| G8 | `Halt` = `OrderWalk` na `next` chorążego; `OrderFormation` (obrót ±k·45°, liczba w rzędzie), `OrderRepeat` | O | | **keep** | |
| G9 | Śmierć członka (zamiana z indeksem 0, przydział, `OrderRepeat`), dołączenie (`Ceil(Sqrt(n))`) | O | | **keep**, później | ADR walki i rekrutacji; ruch daje funkcje przydziału i `orderRepeat`. |
| G10 | Rozkaz członka (`fNextOrder`, `fOrderLoc`, `fUseExactTarget`, `FaceDir`) w klasie wojownika | I | `TKMUnitWarrior` | **replace** | Alternatywa `MemberOrderTask` w `UnitTask` (dwie warstwy z ADR-0002 pkt 7). |
| G11 | `SEND_GROUP` przy wczytaniu, w kolejności pliku, przed 1. tickiem, bez bramek | O | `PostLoadMission` | **keep** | `game` woła `World::orderGroupWalk(..., OrderSource::Mission)` bezpośrednio, jak `insertGroup`, a nie przez `Command`. Komenda wykonałaby się na końcu ticku 1, czyli tick za późno. |
| G12 | Rozkaz gracza przez kolejkę komend | I | GIP | **keep** | `sim::Command`: `OrderGroupWalk`, `OrderGroupHalt`, `OrderGroupFormation` (§9.3). |
| G13 | Przydział ignoruje typy jednostek | O | TODO w Remake'u | **keep** | |

### 1.5 Zwierzęta ([animal-movement §Q1–Q5](../../research/kam-remake/animal-movement.md))

| # | Element | Klasa | Remake | Werdykt | Uzasadnienie |
|---|---|---|---|---|---|
| Z1 | Steer: bez celu; skręt z P = `min(k,10)/10`; wagi 6 (±45°) / 1 (reszta); wymuszony skręt przy zablokowanym kaflu | O | `ChooseNextStep` | **keep** | |
| Z2 | `KaMRandom(10)`, `GetRandom` | I | globalny RNG | **replace** | Domena `Animal`, `subject` = slot, `nonce` = tick; jedno losowanie decyzji i jedno wyboru na krok. |
| Z3 | 10 ticków `LockedStay` po stworzeniu | O | | **keep** | `StayAction{ticksLeft, locked}`. |
| Z4 | Zakleszczenie > 200 ticków → przerwanie → test „utknęło” → śmierć bez animacji albo nowy Steer | O | `STUCK_MAX_TIME` | **keep** | Śmierć: flaga `dying` + sweep (ADR-0002 pkt 6), poprzedzona fazami `TaskDie` (luka L9). |
| Z5 | Brak testu „utknęło” w trakcie ruchu | O | | **keep** | |
| Z6 | Zwierzęta po wszystkich rękach | I | `PlayerAnimals` | **keep** | Faza 5 ADR-0002. |
| Z7 | Rezerwacja kafla i wierzchołka jak w WalkTo; czekanie na wierzchołek bez limitu | O | `Steer.pas:177-196` | **keep** | Wspólna maszyna kroku (§3). Czas kroku ukośnego zwierzęcia: luka L5. |

### 1.6 Bramka rozkazów i walka ([group-orders §Q4](../../research/kam-remake/group-orders.md#q4-wymuszona-walka))

| # | Element | Klasa | Remake | Werdykt | Uzasadnienie |
|---|---|---|---|---|---|
| B1 | `CanTakePlayerOrders` / `CanTakeOrdersByScript` | O | dwie metody grupy | **replace** (miejsce) | Jedna funkcja `acceptsGroupOrder(context, source)` (§8). |
| B2 | Bramka tylko w UI; egzekutor komend jej nie sprawdza | I (skutek O w MP) | GIP | **replace** | Sprawdzana w `sim` przy wykonaniu komendy. UI pyta tę samą funkcję. Kandydat C3. |
| B3 | Blokada akcji walki, `CheckForFight` + napastnicy, `CheckForEnemy` co 6 | O | 3 miejsca | **open** (ADR walki) | Ruch zostawia tylko punkty zaczepienia (§8.2). |

### 1.7 Granice i dane

| # | Element | Klasa | Remake | Werdykt | Uzasadnienie |
|---|---|---|---|---|---|
| M1 | Progi, koszty i kadencje jako stałe w kodzie | I | `const` w unitach | **replace** | `assets_src/units/movement.json` (§9.2), reguła „dane w plikach” i decyzja o miękkich regułach. |
| M2 | Pathfinding jako osobny moduł | I | | **keep w `sim`** | AI i logistyka i tak zależą od `sim`. Nowy moduł oznacza zmianę grafu bez zysku. Interfejs w `kr/sim/pathfinder.hpp` czyta tylko widoki `const`. |

## 2. Rekomendacje per punkt briefu

| Pkt | Rekomendacja | Poprawność | Wydajność | Modułowość | Utrzymanie |
|---|---|---|---|---|---|
| 1 | `Unit::next`, `step`, `stepTotal` (całkowite); `step ∈ [1, stepTotal]` w ruchu, `stepTotal == step` między tickami oznacza „doszedł, nieprzetworzony”; tabela 4 liczb ticków per typ w definicjach | Dokładnie `N`/`D` ticków; semantyka przybycia i `fDoesWalking` jak w Remake'u | 3 pola całkowite, brak floatów | Postęp wspólny dla WalkTo, AbandonWalk, Steer i przyszłego GoInOut | Jedna formuła, test tabeli |
| 2 | Własny A*: koszt i kary Remake'a z danych, heurystyka oktylna, klucz `(f, h, seq)`, bufory z generacją, brak cache tras, dokładny pre-check `WalkConnect`; interfejs `Pathfinder` z miejscem na wariant hierarchiczny | Trasy optymalne, deterministyczne, niezależne od historii | Nurkowanie przy remisie: na otwartym terenie liczba rozwiniętych węzłów ≈ długość trasy | Czysta funkcja nad widokami `const` | Brak stanu cache w zapisie i hashu |
| 3 | Maszyna eskalacji jak Remake, każde rozwiązanie jedną funkcją, progi w danych; aktualizacja sekwencyjna po slotach z natychmiastową rezerwacją; `fDoesWalking` → `tile == next` | Liczby i kolejność progów 1:1 | O(jednostki) na tick | Reguły wymienne pojedynczo | Brak dwufazowego rozwiązywania konfliktów |
| 4 | Dokładny solver całkowity z preferencją tożsamości do progu 25 (dane), zachłanny Remake'a powyżej; korekta co 7 z fazy `bornTick`; `SEND_GROUP` jako bezpośrednie wywołanie przy wczytaniu | Ta sama suma kosztów, remisy rozstrzygnięte „schludnie” | O(n³) dla n ≤ 25, O(n²) powyżej | Przydział to czysta funkcja | Jeden kod dla gracza, AI i misji |
| 5 | Steer z RNG domeny `Animal` (`subject` = slot), śmierć przez `dying` + sweep po fazach `TaskDie` | Rozkłady 1:1 | Brak | Zwierzęta w fazie 5 | |
| 6 | `acceptsGroupOrder(GroupOrderContext, OrderSource)`: jedna funkcja, wołana przez wykonanie komendy w `sim` i przez UI; `inFight` na razie zawsze fałsz | Jeden autorytet | | Walka podmienia tylko `inFight` i ewentualnie regułę | Jedno miejsce na odstępstwo „wyjście z walki” |
| 7 | `data`: `movement.json` i czytnik; `sim`: krok, A*, interakcje, rozkazy, Steer, bramka, komendy; `game`: import `SEND_GROUP`, slide w renderze, komendy z UI | | | Zgodne z grafem z overview.md, bez nowego modułu | |
| 8 | 9 wycinków (§11), pierwszy widoczny efekt w W3 (zwierzęta), drugi w W6 (`SEND_GROUP`) | | | | |

## 3. Krok i prędkość (pkt 1)

### 3.1 Liczby (test T1)

Formuły całkowite: `N = roundHalfEven(240, S)`, `D = roundHalfEven(3384, 10·S)`, szturm `Ns = roundHalfEven(160, S)`,
`Ds = roundHalfEven(2256, 10·S)`. Stałe 240, 141 i 150 są w `movement.json`. Remisy `.5` są możliwe tylko dla
`N` i `Ns` (np. `S = 32` → 7,5, `S = 64` → 2,5) i nie występują w danych gry; Remake liczy je na floatach, więc wynik
przy remisie jest tam nieustalony. Przyjmujemy half-even jak `Round` w Delphi i zapisujemy to w teście.

| Typy | `S` | `N` | `D` | `Ns` | `Ds` |
|---|---|---|---|---|---|
| cywile, piechota, łucznicy, Watersnake | 24 | 10 | 14 | 7 | 9 |
| Scout, Knight, Vagabond (po łatce), Fish | 40 | 6 | 8 | 4 | 6 |
| Wolf (bez łatki) | 39 | 6 | 9 | – | – |
| Crab | 8 | 30 | 42 | – | – |
| Duck | 6 | 40 | 56 | – | – |
| Seastar, Waterflower, Waterleaf | 2 | 120 | 169 | – | – |

`stepTotal` mieści się w `u8` (maks. 169), ale bierzemy `u16`, bo `unit.dat` może zawierać `S = 1` (`D = 338`).

### 3.2 Reprezentacja i pola zapisu

| Pole | Typ | Gdzie | Znaczenie |
|---|---|---|---|
| `tile` | `TilePos` | `Unit` (jest) | węzeł ostatnio przetworzony (Remake `PositionPrev`) |
| `next` | `TilePos` | `Unit` (nowe) | kafel zarezerwowany (`PositionNext`); postój: `next == tile` |
| `step` | `u16` | `Unit` (nowe) | 0 w postoju; w kroku 1..`stepTotal` |
| `stepTotal` | `u16` | `Unit` (nowe) | `N`/`D`/`Ns`/`Ds` ustalone przy starcie kroku; zmiana prędkości w trakcie nie dotyka bieżącego kroku |
| `exchanging` | `bool` | `Unit` (nowe) | `IsExchanging`, do końca kroku; trafia do snapshotu jako `kExchanging` |

Przebieg aktualizacji jednostki (kolejność obserwowalna):

| Krok | Co | Remake |
|---|---|---|
| 1 | Jeśli `step == stepTotal > 0`: `tile = next`, `step = 0`, `exchanging = false` (przybycie) | wykrycie przybycia w ticku 0 |
| 2 | Akcja decyduje: koniec chodu, nowy cel, interakcja, nowy krok | `Execute` WalkTo |
| 3 | Nowy krok: `next = node`, `step = 0`, `stepTotal`, kierunek, rezerwacja `next` w zajętości, zwolnienie `tile` | `Walk(prev, next)` |
| 4 | Ruch: `++step`, `++animStep` | pierwszy ruch o `dist` |
| 5 | Zadanie (`task`) | `fTask.Execute` po akcji |

Wartości pochodne (bez pól): pozycja `Fixed` do snapshotu, `logicalTile()`, wierzchołek w użyciu (`tile` i `next`
ukośnie i `step ≥ 1`), zajętość. Zmiana w ADR-0002 pkt 4: zakres `step ∈ [0, StepsPerTile)` zastępuje
`step ∈ [0, stepTotal]` z powyższą semantyką.

## 4. Szukanie ścieżki (pkt 2)

### 4.1 Model kosztu (O, w danych)

| Składnik | Wartość | Warunek |
|---|---|---|
| krok prosty / ukośny | 10 / 14 | ukośny tylko bez `DiagonalBlocked` na wspólnym rogu |
| jednostka na kaflu | +15 | zajęty kafel i (zapytanie po drogach albo jednostka „stoi” wg P16) |
| zajęty pracownik | +200 | tryb `AvoidLockedAsCost` |
| zejście z drogi | +25 | tryb omijania, kafel bez przechodniości `best` |
| kafel celu | bez kar | zawsze |
| heurystyka | `10·max + 4·min` do celu | niepomniejszana o dystans |

### 4.2 Algorytm (I)

| Element | Wybór | Dlaczego |
|---|---|---|
| Otwarta lista | kopiec binarny `std::vector`, leniwe duplikaty (wpis przestarzały pomijany przy zdjęciu, gdy `g` w buforze mniejsze) | Prostsze od kopca indeksowanego, poprawne bez decrease-key |
| Klucz | `(f rosnąco, h rosnąco, seq malejąco)` | Przy równym `f` wygrywa węzeł bliższy celu: A* „nurkuje”, na otwartym terenie rozwija ≈ długość trasy. `seq` (LIFO) czyni klucz całkowitym porządkiem |
| Kolejność sąsiadów | NW, N, NE, W, E, SW, S, SE (jak Remake) | Zero kosztu, zwiększa szansę zgodności kształtu |
| Kształt na otwartym terenie | Przekątne na początku, potem prosto (wynika z „`h` rosnąco”: krok ukośny ma większe `g`) | Jeden zakręt na trasę, bez zygzaka co kafel. Zgodność z Remake'iem: luka L1 |
| Bufory | `g`, rodzic (kod kierunku), znacznik generacji per kafel; zerowanie przez `++generation` | Rozmiar mapy, bez limitu 65 535 |
| Zakończenie | test celu przy zdjęciu z kopca | Jak Remake (wybór kafla w pierścieniu dystansu) |
| Arytmetyka | `i32` | Maks. ~15 mln przy 1024² z karami |

Reguła remisu jest jednym komparatorem. Jeśli L1 pokaże inny kształt Remake'a (np. najpierw prosto), zmieniamy tylko
komparator albo kolejność sąsiadów.

### 4.3 Czy kształt przy remisach to odstępstwo

| Wynik L1 | Status |
|---|---|
| Remake ma stały kształt, który da się wyrazić kluczem lub kolejnością sąsiadów | Odtwarzamy, nie ma odstępstwa |
| Remake ma kształt nieregularny (artefakty kopca) | Nasz stały kształt staje się kandydatem C1 do deviations.md (D3) |
| L1 nierozstrzygnięta przy implementacji | Implementujemy „przekątne najpierw”; kandydat C1 wpisany jako tymczasowy |

### 4.4 Interfejs i miejsce na wariant hierarchiczny

| Element | Kształt |
|---|---|
| Zapytanie | `RouteQuery{from, goal, passability, passabilityBest?, avoid (None / LockedAsCost / LockedAsUnwalkable), unitPenalty}`; `goal` = `Tile{pos}` / `NearTile{pos, d100}` / `NearHouse{house, d100}` / `Area{passability, areaId}` |
| Widok | `PathView` (`const`): `PassabilityCache`, `UnitOccupancy`, predykat „stoi/pracuje” sąsiada, rozmiar mapy |
| Wynik | `std::optional<Route>`; `Route` = `origin` + kody kierunków |
| Wariant przyspieszony (mapy > 256, deviations #3) | Ten sam model kosztu. HPA* na chunkach 32×32 (granice jak chunki hasha terenu) z inwalidacją przy `PassabilityCache::update`, albo ALT jako heurystyka. Warunek: na mapach ≤ 256 zawsze dokładny A* z §4.2. Na większych dopuszczamy inny kształt przy remisach i trasy prawie optymalne; to część odstępstwa #3, bez nowego wpisu |
| Budżet węzłów na tick | **Odrzucony**: przesuwa moment startu marszu, czyli zmienia zachowanie widoczne dla gracza |

### 4.5 Kolejka żądań (propozycja na później)

Trasy liczone przy tworzeniu akcji chodu (start, obejście, przeszkoda) i tak ruszają w następnym ticku (I16). Można je
zbierać w fazie 6 ticku („pathfinding” w ADR-0002 pkt 2) i liczyć równolegle (zadania na wątkach nad zamrożonym widokiem,
wyniki przypisywane w kolejności żądań). Moment startu zostaje ten sam. Kara +15 czytałaby wtedy zajętość po fazie
jednostek, a nie z połowy fazy, więc trasy różniłyby się nieznacznie, deterministycznie. `ChangeWalkTo` i śledzenie
celu zostają synchroniczne, bo ich trasa jest używana w tym samym ticku. Wdrażamy dopiero, gdy benchmark map 1024²
tego wymaga.

## 5. Eskalacja i kolejność aktualizacji (pkt 3)

### 5.1 Maszyna stanów (O, progi w danych)

`checkFreq(count, timeout, freq)` = `count ≥ timeout && (count − timeout) % freq == 0`. Każdy wiersz to jedna funkcja
`InteractionResult try<Name>(InteractionContext&)` w stałej kolejności. Podmiana reguły to podmiana jednej funkcji
albo progu.

| Kol. | Funkcja | Warunek (z danych) | Efekt | Licznik |
|---|---|---|---|---|
| 0a | `waitVertex` | krok ukośny, wierzchołek zajęty | czeka | bez zmiany |
| 0b | `waitReserved` | kafel zarezerwowany, jednostki jeszcze nie ma | czeka | bez zmiany |
| 0c | `waitAnimal` | blokujący to zwierzę | czeka | bez zmiany |
| 0d | `waitDoorway` | blokujący w `GoInOut` | czeka | bez zmiany |
| 1 | `checkPushing` | status `Pushing` | czeka na zejście popchniętego; gdy ktoś zajął jego miejsce: licznik 0, `Trying` | |
| 2 | `tryPush` | `highest ≥ push (1)`, blokujący bezczynny i nie zablokowany, nie widzi wroga | blokujący dostaje chód „pushed” do `getOutOfTheWay`; ja `Pushing` | |
| 3 | `tryExchange` | `highest ≥ exchange (0)`, nie `destBlocked`, blokujący ma chód, `tile == next`, jego następny węzeł = mój kafel, mój kafel przechodni dla niego, wierzchołek wolny; albo blokujący `Waiting` (wymuszona, wstawienie węzłów) | `doExchange` obu, przejście w następnym ticku | |
| 4 | `checkPushed` | status `Pushed`; `own ≥ pushed (10)` | nowy cel z `getOutOfTheWay` bez pchającego | |
| 5 | `tryDodge` | `checkFreq(highest, 5, 8)`, sąsiad ±45° chce na mój kafel | zamiana z nim (`changeStepTo`) | |
| 6 | `tryAvoid` | `checkFreq(own, 10, 50)` (także gdy `destBlocked`); blokujący zajęty | `RouteQuery` z `LockedAsCost`; nadal zajęte lub blokujący na celu → `destBlocked`, `Waiting` | |
| 7 | `trySideStep` | `checkFreq(own, 10, 15)`, blokujący nie na celu, brak wymiany | losowy wolny kafel obok mnie i obok blokującego | |
| 8 | `markWaiting` | `own ≥ waiting (40)` lub `destBlocked` | status `Waiting` | +1 |

Licznik zeruje się przy udanym kroku i przy wymianie. Predykaty walki („widzi wroga”, „w walce”) wołamy przez
`combatHooks` (§8.2), na razie zawsze fałsz.

### 5.2 Pola `WalkAction` (zapis)

| Pole | Typ | Remake |
|---|---|---|
| `target`, `newTarget` (opcjonalny) | `TilePos` | `fWalkTo`, `fNewWalkTo` |
| `distance` | `u16`, setne kafla | `fDistance` (`Single`) |
| `targetUnit`, `targetHouse` | `EntityId<>` | UID |
| `passability` | `Passability` | `fPass` |
| `route`, `routeIndex` | `vector<u8>`, `u16` | `fNodeList`, `fNodePos` |
| `interactionCount` | `u32` | `fInteractionCount` |
| `status` | enum `u8` | `fInteractionStatus` |
| `flags` | `u8`: `destBlocked`, `doExchange`, `avoidLockedAsCost`, `waitingOnStep` | jak obok |
| `lastSideStepNode` | `i32` | `fLastSideStepNodePos` |

Znika: `fDoesWalking` (I8), `fVertexOccupied` (K7), `PositionF`/`PositionRound` (K2, K6).

### 5.3 Kolejność aktualizacji i jej skutki

| Sytuacja zależna od kolejności | Remake | Nasza kolejność (sloty rosnąco) | Widoczne? |
|---|---|---|---|
| Dwie jednostki w tym samym ticku chcą na ten sam wolny kafel | wygrywa niższa ręka, w niej nowsza jednostka | wygrywa niższy slot; przegrany wchodzi w interakcję z licznikiem 0 | Nie (rozstrzygnięcie w 0,1 s, bez przewagi ręki) |
| Konwój: tylny i przedni dochodzą do węzłów w tym samym ticku | tylny traci 1 tick, jeśli aktualizowany wcześniej | to samo, zależnie od slotów | Nie (jednorazowy odstęp 1 ticka) |
| Kto inicjuje wymianę | ten, kto pierwszy widzi `fDoesWalking = false` | analogicznie (`tile == next`) | Nie: wymiana i tak w ticku następnym |
| `highest` czyta licznik przeciwnika przed lub po jego aktualizacji | ±1 | ±1 | Nie |
| Rozkaz grupy przejęty przez członka | grupy przed jednostkami → ten sam tick | grupy przed jednostkami → ten sam tick | Tak, zachowane |
| Sekwencja RNG | zależy od kolejności | nie zależy (strumień per jednostka) | – |

Wniosek: przyjmujemy sekwencyjną aktualizację z natychmiastową rezerwacją. Dwufazowe rozwiązywanie (intencje, potem
rezolucja z grafem zależności) odrzucamy: maszyna interakcji mutuje sąsiadów (pchnięcie, `doExchange`), więc
wymagałaby przepisania całej eskalacji, a widoczny zysk jest zerowy. Cel K1 z simulation-core.md (brak przewagi ręki)
spełnia kolejność slotów, bo slot nie zależy od ręki. ADR-0009 powinien zapisać, że dla ruchu K1 jest spełnione w ten
sposób.

### 5.4 RNG

| Losowanie | Domena | `subject` | Rozkład |
|---|---|---|---|
| `getOutOfTheWay` (wybór kafla przy pchnięciu, popchnięty po 10) | `UnitMove` | slot jednostki aktualizowanej (strumień jej aktualizacji) | `below(2000)` per kandydat |
| `trySideStep` (losowy wolny kafel) | `UnitMove` | jw. | `below(liczba kandydatów)` z preferencją jak Remake |
| Steer: decyzja / wybór | `Animal` | slot zwierzęcia | `below(10) < desire`; `below(sumaWag)` |

`RngDomain` dostaje `Animal = 2`, `UnitMove = 3` (append-only). Jeden `RandomStream` na aktualizację encji (ADR-0002 pkt 5).

## 6. Rozkaz grupy (pkt 4)

### 6.1 Przydział członków do miejsc

| Element | Rekomendacja |
|---|---|
| Koszt pary | `cost = (d100² + 50) / 100`, `d100 = 100·max + 41·min`, int64. Równe `Round(Sqr(10·octile))` bez floatów (`d100² mod 100` nigdy nie daje 50, więc nie ma remisu zaokrąglenia) |
| n − 1 ≤ 25 (próg w danych) | Dokładny solver (węgierski O(n³) w int64) na koszcie leksykograficznym `cost·(n+1) + [członek i nie na miejscu i]`. Ta sama minimalna suma co Remake; wśród remisów wybiera przydział z największą liczbą członków na „swoich” indeksach, zgodnie z duchem testu tożsamości Remake'a |
| n − 1 > 25 | Zachłanny Remake'a dokładnie wg opisu (od ostatniego agenta, ściśle `<`, do 4 przebiegów zamian, na końcu tożsamość, jeśli ≤) |
| Czy inny algorytm daje ten sam wynik | Tak dla sumy kosztów. Różnica możliwa tylko przy remisach. Członkowie grupy są tego samego typu, więc remis jest niewidoczny (L7 nieblokująca) |
| Odrzucone: optymalny dla wszystkich n | Dla 26+ członków zmieniłby widoczny przydział (mniej krzyżujących się tras). To zmiana dla samej zmiany |
| Odrzucone: pole przepływu do celu grupy | Członkowie mają różne cele; zmieniłoby trasy |

### 6.2 Kadencja i stan

| Element | Rekomendacja |
|---|---|
| `CheckOrderDone` | gdy `(tick − bornTick) % 7 == 0` i grupa nie w walce (`combatHooks`) |
| `CheckForFight` | `% 5`, pusta funkcja do ADR-u walki |
| Pola `Group` (nowe) | `order` (`None/WalkTo/...`), `orderTile` (+ `direction` istniejące jako kierunek rozkazu), `orderKind` (`Player/Halt/Mission/Script/Ai`), `pushbackCount` (`u16`), `manualFormation` |
| `MemberOrderTask` | `pending` (`u8` rodzaj), `orderTile`, `exact`, `faceDir` |
| Limit korekt | `pushbackLimit(n)` całkowicie (G7); parametry 250 i 107 (×100) w danych |

### 6.3 `SEND_GROUP`

| Aspekt | Rekomendacja |
|---|---|
| Parser | `game` (import misji), lista `{groupIndex, tile, dir}` w kolejności pliku, adresat = ostatni `SET_GROUP`; bez niego ostrzeżenie |
| Współrzędne | `x, y` z pliku to nasz kafel `(x, y)` (Remake `(x+1, y+1)`); poza mapą: pominięcie |
| Kierunek | `dir ∈ 0..7` → N..NW, `−1` → zachowaj poprzedni; inne: ostrzeżenie i pominięcie (Remake: L12) |
| Moment | Po wstawieniu domów, dróg, jednostek i grup (przechodniość i `WalkConnect` końcowe), przed tickiem 1, przez `World::orderGroupWalk(..., Mission)` |
| Replay | Część stanu początkowego (deterministyczna z mapy), nie komenda |

## 7. Zwierzęta (pkt 5)

| Element | Rekomendacja |
|---|---|
| Akcje | `StayAction{ticksLeft u16, locked bool}` (10 ticków, zablokowany), potem `SteerAction{desire u8, stuckFor u16}` |
| Krok | Wspólny z WalkTo: `next/step/stepTotal`, rezerwacja kafla i wierzchołka, `animStep` |
| `canStepTo` | w mapie, wolny w zajętości, przechodni dla typu, `canStepDiagonal`, wierzchołek wolny |
| Losowania | §5.4; `desire` +1 przy każdej próbie (także nieudanej), zerowane przy zmianie kierunku |
| Zakleszczenie | `stuckFor > 200` (dane) → koniec Steera → test „utknęło” (własny kafel nieprzechodni albo żaden z 8 sąsiadów wolny, bez testu wierzchołka) → śmierć albo nowy Steer |
| Śmierć | `VanishTask` z fazami jak `TaskDie` dla zwierząt, potem `dying` i sweep; bez animacji i zdarzenia dźwięku |
| Ludzie a zwierzę | `waitAnimal` (I2): czekanie bez eskalacji |

## 8. Bramka rozkazów i polityka walki (pkt 6)

### 8.1 Interfejs

| Element | Kształt |
|---|---|
| Źródło | `enum class OrderSource : u8 { Player, Ai, Script, Mission }`. `Player`/`Ai` wyprowadza `sim` z typu kontrolera ręki komendy, a nie z pola komendy (w MP nie ufamy klientowi) |
| Kontekst | `GroupOrderContext{ranged, inFight, blockPlayerOrders}` budowany przez `World::groupOrderContext(id)` |
| Reguła (Remake) | `Player`: `(ranged ∨ ¬inFight) ∧ ¬blockPlayerOrders`; `Ai`, `Script`: `ranged ∨ ¬inFight`; `Mission`: zawsze |
| Funkcja | `[[nodiscard]] bool acceptsGroupOrder(const GroupOrderContext&, OrderSource) noexcept` w jednym pliku `group_order_gate.cpp` |
| Wywołania | (1) wykonanie komend `OrderGroup*` w `sim`; (2) skrypty; (3) UI przez `World` (wyszarzanie, kursor). Odrzucona komenda nic nie zmienia |
| Przed walką | `inFight` = fałsz, `blockPlayerOrders` dojdzie ze skryptami; bramka przepuszcza wszystko |

### 8.2 Punkty zaczepienia dla ADR-u walki

| Miejsce Remake'a (Q4) | Punkt w ruchu | Stan teraz |
|---|---|---|
| 1. `CanTakePlayerOrders` | `acceptsGroupOrder` | gotowe |
| 2. Blokada akcji walki | `canAbandon()` akcji: walka zwraca fałsz dla melee | interfejs gotowy, walka później |
| 3. `CheckForFight` + napastnicy | wywołanie co 5 ticków w aktualizacji grupy; `CheckOrderDone` pomijane, gdy `combatHooks.groupInFight` | puste |
| 4. `CheckForEnemy` członka co 6 | wywołanie w aktualizacji jednostki przed akcją, gdy `WalkAction::canBeInterrupted()` (na kaflu, bez wymiany) | puste |

Odstępstwo „wyjście z wymuszonej walki” (kandydat w deviations.md) będzie wtedy zmianą w 1, 2 i 4. Każde z tych miejsc
jest osobną funkcją.

## 9. Granice modułów (pkt 7)

### 9.1 Podział

| Moduł | Zawartość |
|---|---|
| `data` | `assets_src/units/movement.json` + `data::readMovementRules` z walidacją zakresów; `SLIDE_LOOKUP` w sekcji `render` `units.json` |
| `sim` | `Unit` (`next/step/stepTotal/exchanging`), akcje `Walk`, `AbandonWalk`, `Steer`, `Stay` z polami; `MemberOrderTask`, `VanishTask`; `VertexOccupancy`; `JamMeter` w stanie terenu; `Pathfinder`; interakcje; przydział; aktualizacja grup; bramka; komendy |
| `game` | import `SEND_GROUP`; komendy z UI (prawy klik z kierunkiem z przeciągnięcia, minimapa `dir = none`, Stop, obrót i rzędy); slide w liście sprite'ów; kursor „nie dojdzie” (UI pyta `RouteCanBeMade` chorążego, jak Remake; `sim` nie odrzuca rozkazu z tego powodu) |
| AI | te same komendy (ADR-0002 pkt 3) |

### 9.2 `movement.json` (szkic)

| Sekcja | Klucze (wartości Remake'a) |
|---|---|
| `speed` | `divisor 240`, `diagonalPercent 141`, `stormPercent 150` |
| `pathCost` | `straight 10`, `diagonal 14`, `unit 15`, `locked 200`, `offRoad 25` |
| `interaction` | `exchange 0`, `push 1`, `pushed 10`, `dodge [5,8]`, `avoid [10,50]`, `sideStep [10,15]`, `waiting 40` |
| `outOfTheWay` | `free 40000`, `pushable 1000`, `jam 300`, `random 2000`, `badExchangeJam 50` |
| `jam` | `perPush 1`, `decay 3`, `period 200`, `max 255` |
| `walk` | `followNodesDivisor 8`, `attackHouseRetry 40`, `closestTileDepth 256` |
| `group` | `orderDoneEvery 7`, `fightCheckEvery 5`, `pushbackPerMember100 250`, `pushbackExponent100 107`, `turnStay 50`, `exactAssignmentMax 25`, `greedySwapPasses 4` |
| `animal` | `initialStay 10`, `turnRange 10`, `sideWeight 6`, `otherWeight 1`, `stuckTicks 200` |

### 9.3 Komendy (append do wariantu `sim::Command`)

| Komenda | Pola | Walidacja w `sim` |
|---|---|---|
| `OrderGroupWalk` | `group`, `tile`, `dir` (8 albo brak) | grupa żyje, właściciel = ręka komendy, `tile` w mapie, bramka |
| `OrderGroupHalt` | `group` | jw. |
| `OrderGroupFormation` | `group`, `turnSteps i8`, `rowDelta i16` | jw.; `unitsPerRow` przycinane do `1..n` |

## 10. Ukryte sprzężenia

| # | Sprzężenie w Remake'u | Widoczny skutek | Jak zachować efekt bez sprzężenia |
|---|---|---|---|
| H1 | Kolejność aktualizacji (ręka, nowsze pierwsze) rozstrzyga rezerwacje | Przewaga niższej ręki w remisach | Sloty rosnąco, §5.3 |
| H2 | `fDoesWalking` zależy od tego, czy przeciwnik był już aktualizowany | Moment inicjacji wymiany | `tile == next` przy reprezentacji z §3.2 |
| H3 | Cache tras zależny od historii zapytań, w zapisie | Kształt tras zależy od wcześniejszych marszów | Trasa = funkcja stanu (P11) |
| H4 | Globalny RNG | Pchnięcie zmienia losowanie zwierzęcia gdzie indziej | Strumienie per encja (§5.4) |
| H5 | `CheckWalkComplete` z `Round` vs A* bez `Round` | Koniec chodu na sąsiedzie ukośnym przy `d = 1` | Oba predykaty jawnie, test T7 |
| H6 | Akcja przed zadaniem w `UpdateState` | Nowy chód rusza tick później | Ta sama kolejność kroków 2 i 5 w §3.2, test T13 |
| H7 | `SEND_GROUP` przy wczytaniu, komendy gracza w ticku | Członkowie z misji ruszają w ticku 1 | Bezpośrednie wywołanie zamiast `Command` (G11) |
| H8 | Kara +15 czyta zajętość w połowie fazy jednostek | Drobne różnice tras zależne od kolejności | Akceptujemy (deterministyczne). Przy kolejce z §4.5 trasy zmienią się nieznacznie |
| H9 | Zanik `JamMeter` w skanie terenu z fazą `f(tileIndex)` | Rozkład pchnięć | Leniwy zanik z tą samą fazą (I7, Q-T5) |
| H10 | Spirala: 51 w rozstawieniu, 255 w `GetClosestTile` | Gdzie staje członek „nie-exact” | Jedna funkcja, głębokość parametrem (P17) |
| H11 | `wcRoad` 4-sąsiedzki vs A* 8-kierunkowy po drogach | Cywil schodzi z drogi przy styku dróg rogiem | Zachować przy ADR-ze zadań, L8 |
| H12 | Wierzchołek zwalniany przy wykryciu przybycia (następny tick) | Kto pierwszy wchodzi na przeciwną przekątną | Wierzchołek zajęty, dopóki `tile ≠ next` (`step == stepTotal` jeszcze go trzyma) |

## 11. Propozycje (wg wpływu) i wycinki (pkt 8)

### 11.1 Propozycje

| # | Propozycja | Wpływ | Koszt | Ryzyko |
|---|---|---|---|---|
| R1 | Całkowity postęp z „nieprzetworzonym przybyciem” (`step == stepTotal`), zajętość i wierzchołki pochodne od `next` | Wysoki: cały ruch, dokładne liczby ticków, usuwa `fDoesWalking` i `fVertexOccupied` | Niski | Niski; test T2–T4 |
| R2 | Własny A* (klucz `(f, h, seq)`, bufory z generacją, kopiec rosnący), bez cache tras, dokładny pre-check | Wysoki: determinizm bez historii, mniejszy zapis i hash, skala 1024² | Średni | Średni: kształt przy remisach (L1) |
| R3 | Eskalacja jako lista funkcji + progi w `movement.json` | Wysoki: decyzja o miękkich regułach, testowalność pojedynczych reguł | Średni | Niski |
| R4 | Strumienie RNG per aktualizacja (`UnitMove`, `Animal`) i całkowite wagi `getOutOfTheWay` | Średni | Niski | Niski; test rozkładu T9 |
| R5 | `acceptsGroupOrder` w `sim` + UI | Średni: miejsce na regułę walki, jeden autorytet w MP | Niski | Niski; kandydat C3 |
| R6 | Przydział: dokładny solver z kosztem leksykograficznym + zachłanny Remake'a powyżej 25 | Średni | Średni | Niski |
| R7 | Leniwy zanik `JamMeter` | Niski–średni: brak skanu co tick | Niski | Niski; zależy od Q-T5 |
| R8 | Trasa jako kody kierunków `u8` | Niski–średni: 8× mniej bajtów w zapisie i hashu co tick | Niski | Niski |
| R9 | Kolejka żądań tras w fazie 6, równoległa | Niski teraz, średni przy 1024² | Średni | Średni (H8) |
| R10 | Wariant hierarchiczny (HPA* 32×32) tylko dla map > 256 | Zależny od deviations #3 | Wysoki | Średni |

### 11.2 Wycinki implementacji (~600 linii z testami)

| W | Zakres | Co daje | Testy |
|---|---|---|---|
| W1 | `movement.json` + czytnik; tabela `N/D/Ns/Ds` w `UnitDefinitions`; pola `StayAction` | Liczby z oryginału w kodzie | T1 |
| W2 | `Unit::next/step/stepTotal/exchanging`; `WalkAction` po zadanej trasie (kody kierunków); zajętość od `next`; `VertexOccupancy`; `logicalTile`; snapshot; zapis i hash; asercja zgodności cache w debug | Jednostka idzie zadaną trasą (test, scena debug) | T2–T5 |
| W3 | `SteerAction`, `LockedStay` 10, zakleszczenie 200, `VanishTask`, domena `Animal`, faza 5 | **Widoczne:** zwierzęta wędrują na mapach kampanii | T14 |
| W4 | `Pathfinder` (koszty, kary, cele, przekątne przez wspólne `canStepDiagonal`, pre-check, remisy); tworzenie `WalkAction` z trasą; `closestTile` 256; wyjście `positionFromIndex` poza 51 | Trasy na prawdziwych mapach (test scenariuszowy) | T6, T7 |
| W5 | Przydział (koszt, solver dokładny, zachłanny) jako czysta funkcja | Testowalny w izolacji | T12 |
| W6 | Stan rozkazu grupy, `orderGroupWalk`, `Exact`, `IsPositioned`, `CheckOrderDone` co 7, obrót + `Stay(50)`, limit korekt, `Halt`, `Formation`; import `SEND_GROUP` w `game` | **Widoczne:** oddziały z `SEND_GROUP` maszerują na start misji | T11, T13 |
| W7 | Komendy `OrderGroup*` + kodek; `acceptsGroupOrder`; `OrderSource` z kontrolera ręki; `combatHooks` (puste) | Rozkazy z UI, gdy będzie zaznaczanie (osobny ADR) | T15, T16 |
| W8 | Interakcje 1: wczesne wyjścia, wymiana (+ slide w `game`), pchnięcie + `getOutOfTheWay` + `JamMeter`, popchnięty, `Waiting`, wymiana wymuszona | **Widoczne:** jednostki mijają się i spychają bezczynnych | T8 (część), T9, T10 |
| W9 | Interakcje 2: `tryDodge`, `tryAvoid`, `trySideStep`, `destBlocked`, przeszkoda i ponowna trasa, `ChangeWalkTo` na węźle, śledzenie celu, `AbandonWalk` | Zatory się rozładowują | T8 (reszta); blokują L2, L3 |

Poza tymi wycinkami (inne ADR-y): drogi cywilów i `ReturnToWalkable` (zadania), szturm i atak (walka), kolejka R9
i wariant R10 (wydajność).

## 12. Testy przypinające liczby oryginału

| T | Co | Liczby |
|---|---|---|
| T1 | Ticki kroku per typ | tabela §3.1; `S = 39` → `D = 9` (powód łatki) |
| T2 | Czas kafla i rezerwacja | kolejne przybycia co 10 (prosto) / 14 (ukośnie) ticków dla `S = 24`, 6 / 8 dla `S = 40`; w ticku startu kroku poprzedni kafel wolny, następny zajęty |
| T3 | Kafel logiczny | przełączenie po 5/10, 7/14, 3/6, 4/8 ruchach |
| T4 | Wierzchołek | przeciwna przekątna czeka do przybycia pierwszej jednostki (H12) |
| T5 | Kierunek i klatki | start z `UNIT_STILL_FRAMES`; `animStep` stoi w czekaniu; kierunek przywrócony przy przeszkodzie |
| T6 | Koszty tras | 10/14; objazd przy +15; brak kary na celu; ścinanie rogu dozwolone poza `DiagonalBlocked`; cel nieosiągalny bez rozwinięcia węzłów |
| T7 | Cele z dystansem | A* dla `d = 1` kończy na ortogonalnym; chód kończy się na ukośnym (`Round(1,41) = 1`) |
| T8 | Progi interakcji | wymiana idących naprzeciw: flaga w ticku `t`, przejście w `t+1`; pchnięcie bezczynnego przy liczniku 1; dodge przy 5, 13, 21; avoid przy 10, 60, 110; sidestep przy 10, 25, 40; `Waiting` przy 40; popchnięty zmienia cel przy 10 |
| T9 | `getOutOfTheWay` | wolny kafel zawsze przed zajętym; `Jam` obniża wybór (test statystyczny na 10⁴ losowań) |
| T10 | `JamMeter` | +1 na obu kaflach przy pchnięciu, −3 na fazę 200 ticków, nasycenie 0..255 |
| T11 | Grupa | limit korekt 1 → 2, 10 → 29, 20 → 62, 100 → 345; `CheckOrderDone` w `(tick − bornTick) % 7 == 0`; obrót ≤ 7 ticków po dojściu; `Halt` na `next` chorążego |
| T12 | Przydział | przesunięcie o 1 kafel daje tożsamość; koszt `Round(Sqr(10·octile))` na wektorach; zachłanny na stałym wejściu 30 agentów |
| T13 | Start ruchu | tick pierwszej zmiany pozycji: chód z zadania, członek z `SEND_GROUP`, zwierzę po `LockedStay` (wartości po L4) |
| T14 | Zwierzęta | P(skręt na k-tym kroku) = `min(k,10)/10`; wagi 6/1 (statystycznie); śmierć po > 200 tickach zakleszczenia; wilk na drodze, krab nie |
| T15 | Bramka | melee w walce (sztuczny `inFight`) odrzuca `Player` i `Script`, łucznicy przyjmują, `Mission` zawsze |
| T16 | Determinizm | ten sam scenariusz dwa razy → ten sam hash co tick; zamiana indeksów rąk dwóch rywalizujących jednostek nie daje przewagi niższej ręce |

## 13. Kandydaci do deviations.md

| # | Obszar | Oryginał | Reimagined | Status propozycji |
|---|---|---|---|---|
| C1 | Kształt trasy przy remisach | Wynik kopca Remake'a (nieustalony) | Stała reguła „przekątne najpierw, potem prosto” | Tylko jeśli L1 pokaże inny kształt Remake'a; inaczej odtwarzamy |
| C2 | Cache tras | Członkowie oddziału mogą powtarzać trasę wcześniej policzoną przez innego (zależnie od historii) | Każdy członek ma własną optymalną trasę | Prawdopodobnie niezauważalne; wpis „Przyjęte” po L11 |
| C3 | Rozkaz tuż przed walką (MP z opóźnieniem) | Komenda wykonana częściowo: niewalczący odchodzą, walczący zostają, potem bywają ściągani z powrotem | Komenda odrzucona w całości, jeśli bramka zamknięta w chwili wykonania | Proponowane (D3) |
| C4 | Remisy rezerwacji kafla | Wygrywa niższa ręka | Wygrywa niższy slot, bez związku z ręką | Niewidoczne w SP; wpis dla porządku MP, „Przyjęte” |

Odstępstwo „wyjście z wymuszonej walki” jest już kandydatem w deviations.md. Ruch daje mu miejsce (§8.2), ale go nie
rozstrzyga.

## 14. Luki researchu

### 14.1 Blokujące (decyzję lub test przypinający)

| L | Pytanie | Blokuje | Adresat |
|---|---|---|---|
| L1 | Jaki kształt mają trasy `AStarNew` przy remisach na pustym terenie (np. przesunięcia (5,2), (2,5), (−5,2), (5,−2)): przekątne na początku, na końcu, przeplatane? | Komparator §4.2, kandydat C1 | `kam-researcher`: obserwacja w grze albo replika kopca `BH:55-144` + kolejność sąsiadów w teście |
| L2 | Czy `SmoothDiagSideStep` jest wołane (`WT:1241-1243` wg unit-walk.md vs „martwy kod” wg pathfinding.md)? | W9 | `kam-researcher` |
| L3 | `ChangeStepTo` przy kroku bocznym i uniku: co, jeśli kafel boczny nie sąsiaduje z węzłem `+2`; jak trasa jest kontynuowana? | W9 | `kam-researcher` |
| L4 | W którym ticku następuje pierwsza zmiana pozycji: (a) chód utworzony przez zadanie, (b) członek grupy z `SEND_GROUP` (przejęcie w ticku 1), (c) zwierzę po `LockedStay(10)` | T13, W2/W3/W6 | `kam-researcher` |
| L5 | Steer: czy krok to `1/StepsPerTile` jak w WalkTo i czy wejście na przekątną kosztuje dodatkowy tick („pierwszy tick służy na zmianę kierunku i rezerwację”)? | T14, W3 | `kam-researcher` |

### 14.2 Nieblokujące

| L | Pytanie | Wpływ |
|---|---|---|
| L6 | Czy członek w `Stay(50)` po obrocie jest „bezczynny” dla `CheckOrderDone`? | Moment zakończenia rozkazu grupy |
| L7 | Remisy `THungarianSolver` | Niewidoczne przy jednym typie w grupie |
| L8 | Skutek 4-sąsiedztwa `wcRoad` w grze | ADR zadań |
| L9 | Fazy `TaskDie` zwierzęcia: kiedy znika sprite i zwalnia się kafel | Test W3 |
| L10 | `f(tileIndex)` fazy terenu (Q-T5 z ADR-0002) | Faza zaniku `JamMeter` |
| L11 | Czy cache tras daje w grze widoczne „gęsiego za liderem” przy długich marszach | Status C2 |
| L12 | `SEND_GROUP` z `dir` poza −1..7 | Komunikat importu |

## 15. Zmiany w istniejących decyzjach (dla architekta)

| Dokument | Zmiana |
|---|---|
| ADR-0002 pkt 4 | Zakres `step`: `[0, stepTotal]`, `step == stepTotal` = przybycie nieprzetworzone |
| ADR-0002 pkt 5 | `RngDomain::Animal = 2`, `UnitMove = 3` |
| ADR-0008 pkt 2 | Zajętość z `Unit::next`; `VertexOccupancy` jako drugi cache pochodny; `StayAction` z polami (zmiana formatu zapisu) |
| ADR-0008 pkt 3 | `positionFromIndex` do indeksu 255, głębokość parametrem |
| `passability.hpp` | `WalkRoad = 4`, `Worker = 5` przy ADR-ze zadań (append-only); `canStepDiagonal` wydzielone z `walk_connect` |
