# Pathfinding jednostek w KaM Remake

Repo referencyjne: `D:\Projekty\kam_remake_ref\src`. Skróty ścieżek (względem `src`): `PF` = `pathfinding\KM_PathFinding.pas`, `AN` = `pathfinding\KM_PathFindingAStarNew.pas`, `AO` = `pathfinding\KM_PathFindingAStarOld.pas`, `JPS` = `pathfinding\KM_PathFindingJPS.pas`, `PR` = `pathfinding\KM_PathFindingRoad.pas`, `WT` = `units\actions\KM_UnitActionWalkTo.pas`, `T` = `terrain\KM_Terrain.pas`, `D` = `common\KM_Defaults.pas`, `BH` = `utils\algorithms\BinaryHeap.pas`.
Uzupełnia sekcję 5 w [simulation.md](simulation.md) (tam: koszty 10/14, kary 25/15/200, cache 12). Przechodniość kafli (`tpWalk` itd.) i `WalkConnect`: [unit-placement.md](unit-placement.md) (O1, O2). Spirala `GetPositionFromIndex`: tamże §2.
Tagi: **Observable** (widzi gracz), **Internal** (implementacja Remake, kontekst).

## Q1 Algorytm i przełącznik

| Fakt | Tag | Źródło |
|---|---|---|
| Wybór algorytmu to stała kompilacji `PATHFINDER_TO_USE: Byte = 1`, nie opcja gracza ani mapy. 0 = `AStarOld`, 1 = `AStarNew`, 2 = `JPS`, inna wartość = `AStarOld`. **Domyślnie 1 (`AStarNew`)** | Internal (ale wszyscy gracze grają tym samym) | `D:104`, `game\KM_Game.pas:449-455` |
| Jeden obiekt pathfindingu na grę (`gGame.Pathfinding`), wołany synchronicznie z symulacji; `UpdateState` raz na tick | Internal | `game\KM_Game.pas:28, 3111, 3196` |
| Warianty dają **różne trasy**: inny kształt kosztu, heurystyki i remisów (poniżej). `AStarOld` i `AStarNew` mają ten sam `MovementCost`, ale `Old` używa heurystyki Manhattan x10 (nieadmisyjna dla ruchu po przekątnej), `New` oktylnej (dokładnej) | Observable (tylko dla innego wariantu niż domyślny) | `AO:55, 86` vs `PF:310-322` |
| `JPS` ignoruje `MovementCost` (brak kar za jednostki, drogi, blokady), liczy `g` jako `Sqrt(dx²+dy²)` w `Single`, heurystyka Manhattan, cel tylko dokładny kafel (`endNode`), nie wywołuje `DestinationReached`, więc nie obsługuje `fDistance`, domu ani `ReturnToWalkable`. Krok po przekątnej wystarcza, gdy jeden z sąsiadów ortogonalnych jest przechodni (ścinanie rogów). Wygląda na eksperyment; domyślnie nieużywany | Internal | `JPS:99-133, 195-203, 234-306` |
| Dla naszego silnika wzorcem jest wyłącznie `AStarNew` (sekcje Q2-Q5) | - | - |

Pozostałe konsumenci tej samej klasy: wycena dostaw (Q5), `UnitGroup` (ocena dojścia do celu ataku: `units\KM_UnitGroup.pas:1372`), AI (`ai\newAI\KM_ArmyAttackNew.pas:379`). Pathfinder dróg (`PR`) jest osobną klasą dla AI, patrz Q3.

## Q2 Koszt kroku, heurystyka, remisy

### Koszt jednego kroku (`AStarNew` i `AStarOld`)

Koszt = całkowitoliczbowy, jednostka 0,1 kafla. `MovementCost(from,to)` (`PF:274-307`):

| Składnik | Wartość | Warunek | Źródło |
|---|---|---|---|
| Krok prosty | **10** | `DX*10+DY*4` z `DX>DY` | `PF:283-288` |
| Krok po przekątnej | **14** | `DX=DY=1`: `DY*10+DX*4` | `PF:285-288` |
| Kara za jednostkę na kaflu docelowym kroku | +15 (1,5 kafla) | `FEAT_AVOID_UNITS_IN_PATH` (domyślnie True) **i** kafel ma `IsUnit` **i** (`tpWalkRoad in fPass` **lub** `U.PathfindingShouldAvoid`) | `PF:301-302`, `D:85` |
| Kara za kafel zajęty przez pracującą jednostkę ("locked") | +200 (20 kafli) | tryb `palAvoidByMovementCost` (ustawiany w `Route_MakeAvoid` i dla ataku na dom w wariancie "jako koszt") | `PF:304-305`, `PF:203`, `WT:468-477` |
| Kara za zejście z drogi | +25 (2,5 kafla) | tylko `rkAvoid` i kafel nie ma `fPassBest` (`tpWalkRoad`) | `PF:297-298` |
| Brak kar | - | **kafel docelowy** (`fLocB`) nie dostaje żadnej z trzech kar ("może spowodować dłuższą trasę") | `PF:290-291` |
| Wysokość terenu | **brak** | koszt nie zależy od różnicy wysokości; wysokość wpływa tylko binarnie przez `CheckHeightPass` w `tpWalk` | `PF:274-307`; [unit-placement.md](unit-placement.md) O1 |
| Typ terenu / pole / las | **brak** kosztu | tylko binarna przechodniość | `PF:265-270` |

`PathfindingShouldAvoid`: jednostka "stoi" (jej akcja nie jest `WalkTo`) -> trasa ją omija (kara 15); idąca jednostka nie jest karana, bo "się przesunie". Wojownik z rozkazem w kolejce (`fNextOrder<>woNone`) też traktowany jak idący (`units\KM_Units.pas:2399-2402`, `units\KM_UnitWarrior.pas:641-645`). **Observable**: serfowie (`tpWalkRoad in fPass`) omijają nawet idące jednostki na drodze za 1,5 kafla; reszta tylko stojące.

### Heurystyka

`EstimateToFinish` = ta sama metryka oktylna do `fLocB` (`DX>DY ? DX*10+DY*4 : DY*10+DX*4`), dokładna i spójna na pustej siatce (`PF:310-322`). Stosowana także dla celu "przechodniość" (`pdPassability`) i dla `fDistance>0` (nie jest pomniejszana o dystans, więc dla dystansu>0 lekko przeszacowuje, A* jest wtedy zachłanniejszy). `AStarOld`: `(|dx|+|dy|)*10` (`AO:55, 86`).

### Kolejność sąsiadów i remisy (kształt trasy) - `AStarNew`

| Element | Zachowanie | Źródło |
|---|---|---|
| Kolejność sąsiadów | pętla `Y` zewnętrzna od `Y-1` do `Y+1`, `X` wewnętrzna od `X-1` do `X+1` (w tym środek, pomijany, bo już zamknięty): NW, N, NE, W, E, SW, S, SE | `AN:121-122` |
| Zakres | kafle `1..MapX-1`, `1..MapY-1` (indeks 0 = brak) | `AN:121-122` |
| Priorytet | `f = CostTo + Estim`; komparator ściśle `<` | `AN:77-80` |
| Kopiec | binarny, port `heap.js`; `Push`: wynurzanie tylko gdy ściśle mniejszy; `Pop`: opuszczenie do liścia, przy wyborze dziecka **prawe wygrywa, gdy `not (lewe < prawe)`** (remis -> prawe), potem wynurzenie | `BH:55-61, 65-84, 102-144` |
| Brak decrease-key | gdy węzeł "stary" dostaje tańszy dojazd, zmieniane są tylko `Parent` i `CostTo`, **pozycja w kopcu nie jest korygowana** (`UpdateItem` zakomentowane, "todo") | `AN:144-157` |
| Węzeł jest wkładany do kopca tylko raz | przy pierwszym odkryciu; "zamknięcie" = `Estim := High(Cardinal)` przy `Pop` | `AN:118, 132-137, 164` |
| Węzeł nieprzechodni | oznaczony od razu jako zamknięty, ale **tylko jeśli `CanWalkTo` (blokada przekątnej) pozwala** na wejście z bieżącego węzła; inaczej zostaje "nowy" i może być oceniony z innego sąsiada | `AN:125-140` |
| Zakończenie | węzeł zdjęty z kopca spełnia `DestinationReached` (test przy zdjęciu, nie przy odkryciu) | `AN:116` |
| Trasa | od celu po `Parent`, odwrócona; lista zawiera **każdy kafel** (start i koniec włącznie) | `AN:174-189` |

**Remisy [Observable, nie ustalono dokładnego kształtu]:** na pustym terenie wszystkie permutacje kroków prostych i ukośnych o tej samej liczbie kroków mają równy `f` (heurystyka dokładna). O tym, gdzie trasa wstawia przekątne (na początku, na końcu, w środku), decyduje wyłącznie kolejność sąsiadów + zachowanie kopca przy remisach (powyżej). Dokładnego kształtu nie da się wyprowadzić bez uruchomienia (zabronione); do weryfikacji czytnikiem/symulatorem C++ przez replikę kopca i kolejności sąsiadów (nie wykonano). `AStarOld` wybiera minimum liniowym skanem `OCount downto 1` ze ścisłym `<`, czyli przy remisie wygrywa węzeł **najwcześniej utworzony** (FIFO) (`AO:110-119`).

**Wymuszone zachowanie [Observable]:** trasa preferuje kroki o koszcie 14 zamiast dwóch po 10 tylko wtedy, gdy to skraca drogę (14 < 20); stosunek 1,4 odpowiada ~`sqrt(2)`; `GetLengthDiag` używa 0,41 zamiast 0,4 (patrz Q6).

### Po zbudowaniu trasy

- Brak wygładzania trasy w A*. `SmoothDiagSideStep` (wygładza zbędny uskok ukośny wokół zniknętej jednostki, `WT:415-451`) jest wołane przez chód na początku każdego kroku (`WT:1243`); zob. [unit-walk.md](unit-walk.md), uzupełnienie L2.
- Jednostka w marszu może zmienić następny krok (uskok/omijanie, `ChangeStepTo`), co nie jest pathfindingiem (`WT:404-412`).

## Q3 Tryby i cele

### Przechodniość per typ jednostki (`DesiredPassability`)

| Typ | Passability w `fPass` | Źródło |
|---|---|---|
| Cywile poza budowniczym (serf, kucharz, rzemieślnicy, ...) | `tpWalkRoad` (tylko kafle z drogą) | `res\KM_ResUnits.pas:353-359` |
| Budowniczy, wojownicy | `tpWalk` | `res\KM_ResUnits.pas:322-333, 355` |
| Serf niosący do jednostki (`dkToUnit`) | `tpWalk` | `units\KM_Units.pas:2024-2028` |
| Budowniczy kopiący plac (`TaskBuildHouseArea.Digging`) | `tpWorker` (jak `tpWalk` + place budowy) | `units\KM_Units.pas:2030-2034` |
| Drwal, farmer, rybak, kamieniarz podczas `TaskMining` | `tpWalk` (schodzą z dróg) | `units\KM_Units.pas:2036-2040` |
| Zwierzęta (wilk, ryby, krab) | `tpWolf` / `tpFish` / `tpCrab` wg tabeli | `res\KM_ResUnits.pas:325-329` |

**Zwierzęta nie używają A\*.** `TKMUnitActionWalkTo` ma `Assert` zakazujący zwierząt; chodzą akcją `Steer` (losowy krok w sąsiednie dozwolone kafle przez `CanStepTo`) (`WT:156`, `units\actions\KM_UnitActionSteer.pas:111-118`). Pathfinder teoretycznie obsłuży `tpFish`/`tpWorker` (są w `WalkConnect`), ale gra tego nie wykorzystuje poza `tpWorker`. `tpWolf`/`tpCrab` nie mają `WalkConnect` (`RouteCanBeMade` zwraca `False` lub tylko test A: `T:4092-4098, 4122-4128`).

### Preferencja dróg dla cywilów [Observable]

To **twarde ograniczenie przechodniości, nie kara kosztu**: dla `fPass=tpWalkRoad` `IsWalkableTile` wymaga flagi `tpWalkRoad` kafla (`PF:268`). Mechanizm w `WalkTo`:
1. Jeśli cel nie ma drogi (`GetRoadConnectID(fWalkTo)=0`), `fPass := tpWalk` dla całej trasy ("drogi zalecane, nie konieczne") (`WT:183-186`).
2. Jeśli start jest poza siecią dróg celu (id `wcRoad` start != cel, cel != 0, `fDistance=0` lub cywil): najpierw `Route_ReturnToWalkable` (`tpWalk`) do **najbliższego kafla sieci drogowej celu**, w sensie najniższego `f` (kierunek ku `fLocB` dla szybkości), potem zwykły `Route_Make` po drogach od końca tego odcinka (`WT:461-466, 485-503`, `PF:224-256`, `DestinationReached` `pdPassability`: `PF:329`).
3. Gdy cywil jest "wypchnięty" lub omija pracującą jednostkę, używa `GetEffectivePassability`: `tpWalkRoad` -> `tpWalk` (może zejść z drogi) (`WT:210, 1137-1144`).
4. `KM_PathFindingRoad` **nie dotyczy marszu jednostek**: to pathfinder planowania dróg dla AI i skryptów (`ai\KM_AIMayor.pas:443,489,816`, `ai\newAI\KM_CityPlanner.pas`, `scripting\KM_ScriptingActions.pas:4575`); w kodzie gracza zakomentowany (`hands\KM_Hand.pas:1267-1283`). Jego reguły (Internal, tylko AI): ruch wyłącznie ortogonalny (`PR:78-82`), koszt 0 po istniejącej drodze/planie drogi/`tlRoadWork`, 1 poza, +6 przez pole zboża/winorośli (`PR:85-104`), heurystyka Manhattan (`PR:107-117`), kafel przechodni: `tpMakeRoads`/`tpWalkRoad` bez cudzych pól i planów domów (`PR:120-125`); wariant skrótów AI: 1 / +3 poza drogą / +4 pole (`PR:152-172`).

### Rodzaje celu (`TKMPathDestination`)

| Cel | Kiedy | Warunek `DestinationReached` | Źródło |
|---|---|---|---|
| `pdLocation` | `aTargetHouse=nil` | `fLocB.GetLengthDiag(tile) <= fDistance`, tj. `max+0,41*min <= dystans` | `PF:328`, `KM_Points.pas:273-284` |
| `pdHouse` | podany dom | `TKMHouse.InReach(tile, dystans)`: odległość **euklidesowa** do najbliższego kafla obrysu domu `<= dystans`; szybkie odrzucenie, gdy `GetLengthDiag >= dystans+6` | `PF:330`, `houses\KM_Houses.pas:1046-1073` |
| `pdPassability` | tylko `ReturnToWalkable` | `WalkConnect[wcRoad]` kafla == id sieci celu | `PF:329`, `PF:233-243` |

Interpretacja `fDistance` [Observable]: `0` = dokładnie ten kafel; `1` = tylko kafel ortogonalnie sąsiedni; `>=1,41` (np. `1,5`) obejmuje też przekątne; zasięgi łuczników to większe wartości (`GetFightMaxRange`). "Blisko celu": gra kończy trasę w pierwszym zdjętym z kopca węźle spełniającym warunek, więc kafel docelowy bywa dowolnym z pierścienia dystansu, wybranym wg `f` (nie "najbliższym celowi").

Dodatkowe przekształcenia celu przed A\* (`WT:170-181`): jeśli nie `aUseExactTarget`, cel jest zastępowany przez `GetClosestTile` - pierwszy kafel w spirali `GetPositionFromIndex` (pierścienie Czebyszewa od środka, zaczynając od góry w prawo, indeksy 0..255, czyli promień do 8), który ma daną przechodniość, to samo `WalkConnect` co start i **nie ma jednostki** (lub jest nią sam wędrowiec); gdy brak -> pozycja startowa, czyli brak ruchu (`T:4171-4208`, spirala: `utils\KM_CommonUtils.pas:650-689`). `GetClosestRoad` analogicznie dla sieci dróg, z dodatkowym wymogiem `RouteCanBeMade(tpWalk)` (`T:4211-4240`).

### "Unikanie wskazanego kafla" / tryb omijania

Nie ma parametru "omiń ten kafel". Jest tryb `Route_MakeAvoid` ("omiń zajęte"): `fPass = [Best] + [Alt]` (np. `{tpWalkRoad, tpWalk}`), kara +25 poza `Best`, +200 za kafel zajęty przez pracującą jednostkę, +15 za jednostkę (serfowie: każdą) (`PF:186-220, 274-307`). Wołany przez `IntSolutionAvoid` gdy przeciwnik na trasie jest "locked" (pracuje): po `AVOID_TIMEOUT=10` ticków kolizji, potem co `AVOID_FREQ=50` (ticki 10, 60, 110...) (`WT:129, 906-960, 999-1002`). Jeśli nowa trasa nadal prowadzi przez zajęty kafel, jednostka czeka (priorytet zero, może być odepchnięta) (`WT:937-942`).
Dla wojowników atakujących dom: `palAvoidAsUnwalkable` (zajęte kafle = nieprzechodnie) lub `palAvoidByMovementCost`, zależnie od flagi `aAvoidLockedByMovementCost` (`WT:468-477`, `PF:265-270`).

## Q4 Przeszkody, WalkConnect

### Co jest przeszkodą dla A\* [Observable]

| Przeszkoda | Czy blokuje trasę | Źródło |
|---|---|---|
| Kafel bez flagi `fPass` (`Land.Passability`) | tak, twardo; flagi przeliczane przy zmianie terenu/budowy | `PF:268`, `T:3752` |
| Plac budowy / dom / wykopany kafel (`TileLock` `tlHouse`, `tlDigged`) | tak, bo te locki zerują `tpWalk` (bramka `TileLock in [tlNone,tlFenced,tlFieldWork,tlRoadWork]`); `tlRoadWork`/`tlFieldWork` nie blokują | [unit-placement.md](unit-placement.md) O1; `T:2173-2187` |
| Inna jednostka | **nie blokuje**; tylko kara +15 kosztu (Q2). Trasa przejdzie "przez" stojącą jednostkę, kolizję rozwiązuje dopiero ruch (wymiana miejsc, uskok, omijanie `Route_MakeAvoid`) | `PF:293-302`, `WT:586-609, 1012+` |
| Kafel "locked" (jednostka z `Action.Locked`, pracuje) | blokuje tylko w `palAvoidAsUnwalkable`; w `palAvoidByMovementCost` +200. Uwaga: to **nie** jest `TileLock` terenu, tylko test `IsUnit.Action.Locked` | `T:1775-1786`, `PF:269` |
| Przekątna | blokada, jeśli **obiekt na wspólnym wierzchołku** obu kafli ma `DiagonalBlocked`: ruch w dół-prawo -> obiekt `Land[B]`; w górę-prawo -> `Land[B.Y+1,B.X]`; w dół-lewo -> `Land[A.Y+1,A.X]`; w górę-lewo -> `Land[A]`. Nie sprawdza przechodniości sąsiadów bocznych: ścinanie rogów między dwoma nieprzechodnimi kaflami jest dozwolone, o ile kafel docelowy jest przechodni | `T:2147-2169`, `PF:259-262` |
| Wierzchołek zajęty przez jednostkę idącą po przekątnej (`IsVertexUnit`) | nie wpływa na trasę; to czekanie w ruchu | `WT:1020-1024` |
| Granica mapy | kafle `1..MapX-1`/`1..MapY-1` | `AN:121-122` |

Start musi być przechodni dla `fPass`, inaczej `MakeRoute` zwraca `False` od razu (`AN:92`); `AStarOld` tego nie sprawdza. Kafel docelowy musi być przechodni, aby być osiągalnym; wywołujący sprawdza to wcześniej przez `CanWalkToTarget`.

### WalkConnect jako szybkie "brak drogi" [Observable/Internal]

- Przed każdym zleceniem trasy `WalkTo` woła `CanWalkToTarget` -> `RouteCanBeMade(from, to, pass, dystans)`. Jeśli nie, **A\* w ogóle się nie uruchamia**, trasa pusta, akcja kończy się jako "brak trasy" (`WT:482-483, 490-491, 505`; `units\KM_Units.pas:2095-2141`; `T:4088-4153`). Dzięki temu płaskie przeszukanie całej wyspy na nieosiągalny cel nie występuje (A\* nie ma limitu węzłów, patrz Q5).
- `RouteCanBeMade` (dystans=0): start i cel mają daną przechodniość **i** to samo `WalkConnect` typu odpowiadającego `fPass` (`tpWalk->wcWalk`, `tpWalkRoad->wcRoad`, `tpFish->wcFish`, `tpWorker->wcWork`) (`T:4092-4102, 4130-4131`).
- Z dystansem>0: musi istnieć kafel w kole promienia `dystans` wokół celu, który jest przechodni, oraz kafel w kole z tym samym id `WalkConnect` co start (dwa oddzielne warunki OR, nie jeden kafel spełniający oba; uwaga: może przepuścić nieosiągalne przypadki, wtedy A\* zawiedzie) (`T:4133-4152`). Dla domu: pętla po wszystkich kaflach obrysu (`units\KM_Units.pas:2126-2141`).
- Spójność: `wcRoad` jest 4-sąsiedzki, a A\* po drogach używa ruchu 8-kierunkowego (`CanWalkDiagonally` nie wymaga drogi na kaflach bocznych). Więc dwa kafle dróg stykające się tylko rogiem są jednym pasem A\*, ale **różnymi id** `wcRoad`; trasa między nimi nie zostanie podjęta (unverified w grze, wynik z porównania `WC:54` w [unit-placement.md](unit-placement.md) O2 z `AN:121-127`).
- `WalkConnect` jest również argumentem `GetClosestTile` (wymóg tego samego id), więc nieosiągalny cel jest podmieniany na najbliższy osiągalny wolny kafel lub w ogóle na pozycję startową (`T:4181-4207`).
- Aktualizacja `WalkConnect` przy blokadzie/odblokowaniu kafla: `SetTileLock`/`UnlockTile` (`T:2173-2205`); algorytm: [unit-placement.md](unit-placement.md) O2.

### Pozostałe

- Wycena dostaw (Hand Logistics) używa tego samego A\* jako kosztu: `Route_Make(from, to, [pass], dystans=1)`, koszt oferty = `KMPathLength(trasa) * 0,9`, gdzie długość to suma `GetLengthDiag` (0,41) kroków; używane tylko gdy odległość `GetLengthDiag < 40`, inaczej sama odległość; brak trasy = `MaxSingle` (oferta odrzucona) (`hands\KM_HandLogistics.pas:377-379, 2782-2806`, `utils\KM_Utils.pas:53-60`). **Observable** pośrednio: który serf zabierze towar zależy od długości drogi, nie linii prostej.
- NavMesh (`navmesh\`) służy tylko AI do planowania ruchu armii (`ArmyAttackNew.pas:528-532`); jednostki zawsze chodzą trasą A\* z `KM_PathFinding`, NavMesh daje im najwyżej punkty pośrednie.

## Q5 Wydajność, cache, przeliczanie

### Limity i struktury [Internal]

| Element | Wartość | Źródło |
|---|---|---|
| Rozmiar mapy | `MAX_MAP_SIZE = 256`; `fOpenRef` statyczna tablica `[0..256,0..256]` rekordów (id trasy, x, y, CostTo, Estim, Parent) | `D:11`, `AN:26, 52-57` |
| Brak limitu węzłów / limitu czasu | A\* biegnie do znalezienia celu lub opróżnienia kopca | `AN:116-165` |
| Kopiec | tablica `High(Word)=65535` pozycji, licznik `Word`: ponad 65535 jednocześnie otwartych węzłów = przepełnienie (nie obsłużone). Przy mapach 1024x1024 trzeba to zastąpić | `AN:49`, `BH:11-19, 33-38` |
| Unikalne id trasy zamiast czyszczenia | `fRouteID` rośnie; reset co 2^32 tras | `AN:94-104` |
| `AStarOld` | koszty `Word` (65535 = zamknięty), alokacja listy co 128 | `AO:41, 76-78` |

### Cache tras (`FEAT_CACHE_PATHFINDING = True`) [Observable w skutkach]

| Reguła | Szczegół | Źródło |
|---|---|---|
| Zapis | tylko trasy dłuższe niż `PATH_CACHE_NODES_MIN_CNT = 30` węzłów, w `ReturnRoute` (także trasy omijania i `ReturnToWalkable`); 12 slotów; zastępowany slot o najmniejszej wadze (pierwszy najmniejszy); waga startowa 5 | `AN:191-193`, `PF:10-13, 338-352` |
| Waga | `UpdateState` zmniejsza o 1 na tick do 0. **Waga nie jest sprawdzana przy odczycie** (`TryRouteFromCache` patrzy tylko na `Route.Count>0` i zgodność `Pass`), więc wpis żyje do wyparcia lub unieważnienia. Komentarz "TEMP" o wymuszaniu przeliczeń nie ma efektu (zwiększanie wagi przy użyciu zakomentowane) | `PF:413-414, 481-483, 544-564` |
| Użycie | tylko gdy `GetLengthDiag(A,B) - fDistance > PATH_CACHE_MIN_DIST_TO_USE = 3` | `PF:161-163` |
| Dopasowanie | `fPass` identyczne; **start dokładnie na kaflu trasy** w indeksach `0..max(10, Count-1-30)`; koniec: węzeł trasy w odległości `<1` lub `<2` z `CanWalkDiagonally` od celu; spośród spełniających wybierany ten o **najniższym indeksie** (pętla w dół nadpisuje), chyba że trafia dokładnie w cel (`NewL=0`, break) | `PF:416-449` |
| Walidacja | każdy kafel odcinka sprawdzany `IsWalkableTile` (z bieżącym `fPass`/`fAvoidLocked`); niepoprawny wpis dostaje `Weight=0, Pass=[]` (martwy). Kary za jednostki nie są ponownie liczone; kafel `fLocB` doklejany na końcu bez sprawdzenia przechodniości; `fDistance`, dom i `AvoidLocked` nie wchodzą do klucza | `PF:451-479` |
| Cel cache | oddział idący za liderem po tej samej trasie, bez bocznych uskoków; komentarz "żeby uniknąć dziwnych tras" | `PF:14-16, 421-423` |
| Zapis gry | cache (12 tras + wagi) i cache negatywny są w zapisie, więc ładowanie gry odtwarza dokładnie tę samą trasę; **stan cache wpływa na kształt tras** | `PF:492-541`, [simulation.md](simulation.md) §zapis |
| Wyłączenie | AI CityPlanner nadpisuje `Route_Make`, aby nie używać cache | `ai\newAI\KM_CityPlanner.pas:2829-2834` |

### Cache negatywny "omiń zajęte jako nieprzechodnie" (`FEAT_CACHE_PATHFINDING_AVOID_LOCKED = True`)

24 sloty; wpis (`Pass`, `LocA`, `LocB`, `TTL=100` ticków) dodawany, gdy trasa w trybie `palAvoidAsUnwalkable` nie istnieje. Kolejne żądanie z tym samym `Pass`, tym samym `LocB` i startem w odległości `<=1` (lub `<2` z `CanWalkDiagonally`) od `LocA` zwraca "brak trasy" bez A\*; TTL maleje o 1 na tick (`PF:11, 17, 152-158, 173-175, 355-393, 556-558`). Dotyczy tylko ataku wojowników na dom.

### Kiedy trasa jest (prze)liczana [Observable]

| Zdarzenie | Efekt | Źródło |
|---|---|---|
| Utworzenie akcji marszu | pełna trasa do celu od razu (cała lista kafli) | `WT:213` |
| Zmiana celu w marszu (np. cel-jednostka się przesunęła) | `CheckForNewDestination`: nowa trasa od bieżącego węzła; brak = `dcNoRoute` | `WT:509-524` |
| Następny kafel stał się nieprzechodni lub przekątna zablokowana (np. postawiono budowę/obiekt) | uskok na sąsiedni wolny kafel, a jeśli się nie da i `CanWalkToTarget` -> pełne przeliczenie od pozycji jednostki ("ReRoute"), zachowując kierunek i klatkę animacji; brak -> "brak trasy" | `WT:586-609` |
| Cel ataku na dom (wojownik) zajęty ("locked") | przeliczenie, chyba że wszystkie kafle wokół domu są zajęte (wtedy idzie dalej) | `WT:613-634` |
| Przeciwnik "locked" na trasie | `Route_MakeAvoid` po 10 tickach, potem co 50 | `WT:906-960` |
| Zwykła stojąca jednostka na trasie | **bez przeliczania trasy**: wymiana miejsc, unik (`DODGE_TIMEOUT=5, FREQ=8`), uskok (`SIDESTEP_TIMEOUT=10, FREQ=15`) | `WT:128-130, 855-893, 962-985` |
| Brak okresowego przeliczania | trasa nie jest odświeżana w czasie marszu bez powyższych zdarzeń | `WT:454-524` |

## Q6 Tabela stałych

| Stała | Wartość | Znaczenie | Źródło |
|---|---|---|---|
| `PATHFINDER_TO_USE` | 1 | wybór A\* New | `D:104` |
| `FEAT_AVOID_UNITS_IN_PATH` | True | kara za jednostki na kaflach | `D:85` |
| `FEAT_CACHE_PATHFINDING` | True | cache tras | `D:94` |
| `FEAT_CACHE_PATHFINDING_AVOID_LOCKED` | True | cache negatywny | `D:95` |
| `FEAT_DELIVERY_BID_CALC_USE_PATHFINDING` | True | wycena dostaw trasą | `D:96` |
| `MAX_MAP_SIZE` | 256 | maks. rozmiar mapy / tablica A\* | `D:11` |
| koszt prosty | 10 | krok ortogonalny | `PF:283-288` |
| koszt ukośny | 14 (=10+4) | krok po przekątnej | `PF:283-288` |
| `AVOID_ROAD_PENALTY` | 25 | zejście z `fPassBest` (tylko `rkAvoid`) | `PF:276` |
| `AVOID_LOCKED_PENALTY` | 200 | kafel z pracującą jednostką, tryb "jako koszt" | `PF:277` |
| `AVOID_UNIT_PENALTY` | 15 | jednostka na kaflu | `PF:278` |
| `PATH_CACHE_MAX` | 12 | sloty cache | `PF:10` |
| `PATH_CACHE_INIT_WEIGHT` | 5 | startowa waga wpisu | `PF:12` |
| `PATH_CACHE_NODES_MIN_CNT` | 30 | min. węzłów trasy do zapisu; też zakres szukania startu | `PF:13, 418` |
| `PATH_CACHE_MIN_DIST_TO_USE` | 3 | min. odległość `GetLengthDiag - dystans` do użycia cache | `PF:16` |
| `MIN_POINTS_TO_CHECK_START` | 10 | min. liczba początkowych węzłów trasy sprawdzanych na start | `PF:398` |
| `PATH_CACHE_NO_ROUTES_AVOID_LOCKED_MAX` | 24 | sloty cache negatywnego | `PF:11` |
| `PATH_CACHE_NO_ROUTES_AVOID_LOCKED_TTL` | 100 ticków | życie wpisu negatywnego | `PF:17` |
| `GetLengthDiag` | `max + 0,41*min` | metryka "dystansu" (cel, cache, wycena) | `KM_Points.pas:273-284` |
| `AVOID_TIMEOUT` / `AVOID_FREQ` | 10 / 50 | przeliczenie omijania zajętych | `WT:129` |
| `DODGE_TIMEOUT` / `FREQ` | 5 / 8 | unik (nie pathfinding) | `WT:128` |
| `SIDESTEP_TIMEOUT` / `FREQ` | 10 / 15 | uskok (nie pathfinding) | `WT:130` |
| `TEST_DEPTH` (`GetClosestTile`/`GetClosestRoad`) | 255 | indeksów spirali (promień ~8) | `T:4173, 4213` |
| `BID_CALC_MAX_DIST_FOR_PATHF` | 40 | max odległość wyceny dostawy trasą | `hands\KM_HandLogistics.pas:377` |
| `BID_CALC_PATHF_COMPENSATION` | 0,9 | mnożnik kosztu trasy dostawy | `hands\KM_HandLogistics.pas:379` |
| Kopiec: pojemność | 65535 | `High(Word)` | `AN:49` |
| Droga AI: koszt kafla poza drogą / na drodze / pole | 1 / 0 / +6 (skróty: 1, +3, +4) | tylko AI | `PR:95-103, 158-171` |

## Wnioski dla odtworzenia (obserwowalne minimum)

1. Koszt oktylny 10/14, heurystyka oktylna, brak kosztu wysokości/terenu; przechodniość binarna z `Passability` kafla.
2. Przekątna blokowana wyłącznie przez `DiagonalBlocked` obiektu na wspólnym wierzchołku (dane obiektów), nie przez sąsiadów bocznych.
3. Cywile: ograniczenie do kafli z drogą, fallback do `tpWalk` gdy cel poza siecią drogową; odcinek dojścia do sieci drogowej to osobne zapytanie.
4. Jednostki nie blokują trasy; stojące są omijane kosztem +15 (serfowie: każde), pracujące +200 w trybie omijania (przeliczanie po 10 tickach kolizji, potem co 50).
5. Brak drogi wykrywany przed A\* przez `WalkConnect`.
6. Wybór kształtu trasy przy remisach wymaga decyzji projektowej (D3, jeśli odbiegnie): oryginał zależy od kopca i kolejności sąsiadów, a po cache od historii zapytań.

## Otwarte pytania

- **Dokładny kształt tras przy remisach** (gdzie wstawiane są przekątne na pustym terenie): zależy od kolejności sąsiadów NW,N,NE,W,E,SW,S,SE i zachowania kopca; nie ustalono, bo nie wolno uruchamiać. Wymaga symulatora/porównania z grą (hipoteza: replika kopca z `BH:102-144` odtwarza dokładnie).
- Dane `DiagonalBlocked` per obiekt (tabela `gMapElements`) - czyta reader zasobów, nie ten raport.
- Czy rozjazd 4-sąsiedztwa `wcRoad` i 8-kierunkowego A\* po drogach powoduje w grze odmowę ruchu po przekątnym styku dróg (unverified).
- `TryRouteFromCache` ignoruje wiek wpisu; czy to zamierzone (komentarz "TEMP") - bez znaczenia dla zachowania, ale cache wpływa na kształt (zachowanie zależne od historii zapytań). Dla naszego silnika decyzja: cache jako optymalizacja bez wpływu na wynik albo odtwarzanie efektu.
- `RouteCanBeMade` z dystansem>0 sprawdza dwa warunki niezależnie (może przepuścić nieosiągalny cel): do potwierdzenia w grze (unverified).
- Dla map 1024x1024: kopiec `Word`, tablica statyczna i brak limitu węzłów nie skalują się; wybór algorytmu (np. hierarchiczny) poza zakresem, ale kształt trasy musi zachować Q2.

## Uzupełnienia (sesja 12)

### L1 Kształt tras A* New przy remisach

> **Zastąpione przez [L1b](#l1b-kształt-trasy-a-wersja-zweryfikowana-z-kodem)**: reguła „najpierw prosto, ukosy na końcu” jest fałszywa w ogólności (np. cel (-5,-2) daje NW,NW,W,W,W).

Skróty: `BH` = `utils\algorithms\BinaryHeap.pas`, `AN`, `PF` jak wyżej. Współrzędne: x w prawo, y w dół (jak kafle), start A = (0,0), cel B = przesunięcie. Prześledzenie wykonane **ręcznie** (bez uruchamiania kodu), na pustej, otwartej mapie, `fDistance=0`, bez kar, bez cache (cache tylko dla `GetLengthDiag - dystans > PATH_CACHE_MIN_DIST_TO_USE`, `PF:162`; na pierwszym zapytaniu pusty).

**Dokładne reguły (pewne, z kodu):**

| Element | Zachowanie | Tag | Źródło |
|---|---|---|---|
| Komparator | `HeapCmp(A,B) = A.Estim + A.CostTo < B.Estim + B.CostTo`, ściśle `<`, **bez drugiego klucza** (remis po H, po g i po kolejności wstawienia nie są rozróżniane). Wartości liczone na żywo z pól węzła | Internal | `AN:77-80` |
| Wstawianie (`Push`) | element na końcu tablicy, wynurza się tylko gdy ściśle mniejszy od rodzica (rodzic `(pos-1) shr 1`) => nowy remisowy węzeł **nie wyprzedza** starszego | Internal | `BH:55-61, 102-120` |
| Zdjęcie (`Pop`) | ostatni element trafia na korzeń, schodzi do liścia, **zawsze do mniejszego dziecka; przy remisie dzieci wygrywa PRAWE** (`not Cmp(lewe,prawe)`), potem wynurza się ściśle `<` | Internal | `BH:65-84, 123-144` |
| Start | węzeł startowy nie trafia do kopca; jest `fMinN` pierwszej iteracji i od razu "zamknięty" | Internal | `AN:106-118` |
| Sąsiedzi | `Y` zewnętrzna -1..+1, `X` wewnętrzna -1..+1: NW, N, NE, W, E, SW, S, SE; nowy węzeł dostaje `Parent` = rozwijany i jest wstawiany od razu w tej kolejności | Internal | `AN:121-137` |
| Aktualizacja otwartego | tylko gdy `g(rozwijany)+koszt kroku < N.CostTo` (**ściśle**); zmieniane `Parent` i `CostTo`; **pozycja w kopcu nie jest korygowana** (`UpdateItem` zakomentowane) => klucz węzła w kopcu staje się nieaktualny i niższy niż jego miejsce, kopiec traci niezmiennik | Internal | `AN:144-157` |
| Koniec | test `DestinationReached` na węźle zdjętym z kopca. Rodzic celu = **pierwszy rozwinięty** sąsiad dający optymalne `g` (remis kosztu nie zmienia rodzica) | Internal | `AN:116, 149` |
| Heurystyka | dokładna (oktylna) na pustym terenie, więc każdy węzeł leżący na jakiejś optymalnej trasie ma `f = h(start)`; wszystkie takie węzły remisują | Internal | `PF:310-322` |

**Wyniki prześledzenia:**

| Cel | Trasa (kolejność kroków od startu) | Koszt | Pewność |
|---|---|---|---|
| (5,2) | E,E,E,SE,SE: `(0,0),(1,0),(2,0),(3,0),(4,1),(5,2)` | 58 | wysoka (ręczny ślad 11 zdjęć z kopca, w całości bez stale-kluczy: żadna aktualizacja otwartego węzła nie zaszła) |
| (2,5) | S,S,S,SE,SE: `(0,0),(0,1),(0,2),(0,3),(1,4),(2,5)` | 58 | wysoka (ślad 9 zdjęć do `(1,4)`, bez aktualizacji otwartych węzłów; wynik rozstrzygają ściśle `<` i to, że `(1,4)` zostaje zdjęty przed `(2,4)`) |
| (5,-2) | E,E,E,NE,NE: `(0,0),(1,0),(2,0),(3,0),(4,-1),(5,-2)` | 58 | **niska**: tu zachodzą aktualizacje otwartych węzłów (`(2,0)`, `(3,0)`, `(3,-1)`, `(4,-1)` dostają niższe `g` bez przesunięcia w kopcu), kopiec ma stale-klucze i zdjęto z niego węzły o `f=64` przed `f=58`. Wynik zależy od tego, że `(4,-1)` (zaktualizowany) został zdjęty przed `(4,-2)` (trasa alternatywna: NE,NE,E,E,E). Błąd arytmetyki w ~14 zdjęciach jest realny |
| (-5,2) | nie prześledzono; ekstrapolacja: W,W,W,SW,SW (prosty sąsiad W jest wstawiany przed SW, jak E przed SE w (5,2)) | 58 | unverified |

**Wniosek [Observable, z zastrzeżeniem]:** w śladach (5,2) i (2,5) trasa idzie **najpierw prosto po dłuższej osi, a przekątne są na końcu** (dwie ostatnie). Reguła mechaniczna: przy remisie `f` węzeł wstawiony wcześniej nie jest wyprzedzany (ściśle `<`), a prosty sąsiad (E=5., S=7.) jest wstawiany przed przekątnym (SE=8.). Nie jest to "przeplatanie". Dla celów w górę (NE=3. wstawiany przed E=5.) reguła ta działałaby odwrotnie (przekątne najpierw), ale w śladzie (5,-2) wygrywa przecież prosta gałąź przez stale-klucze; **kształt trasy dla celów w górę nie jest ustalony z pewnością**. **Pewne:** koszt trasy jest zawsze optymalny (58 w każdym śladzie), liczba kroków przekątnych = `min(|dx|,|dy|)`, a kształt jest deterministyczny (zależy tylko od kolejności sąsiadów i kopca, nie od RNG).

**Rekomendacja dla testu:** kształt = funkcja repliki kopca (`BH`) + kolejności sąsiadów; jeśli silnik nie replikuje kopca, test powinien przypinać tylko koszt i liczbę przekątnych, a kształt zostawić jako decyzję projektową (C1). Dokładne potwierdzenie (5,-2) i (-5,2) wymaga uruchomienia repliki kopca w C++ (czytnik/test), nie ręcznego śladu.

### L1b Kształt trasy A*: wersja zweryfikowana z kodem

Skróty: `AN` = `pathfinding\KM_PathFindingAStarNew.pas`, `BH` = `utils\algorithms\BinaryHeap.pas`, `PF` = `pathfinding\KM_PathFinding.pas`, `UW` = `units\actions\KM_UnitActionWalkTo.pas`. Współrzędne: x w prawo, y w dół.

**Algorytm krokami**

| # | Zachowanie | Tag | Źródło |
|---|---|---|---|
| 1 | **Szuka od jednostki do celu**: `fLocA` = pozycja jednostki, `fLocB` = cel (`Route_Make(fWalkFrom, fWalkTo, ...)`); brak zamiany stron. Trasę składa się od węzła końcowego przez `Parent` i odwraca. Trasa zawiera kafel startu i końca | Internal | `UW:483`, `AN:116, 181-189` |
| 2 | Start musi być przechodni dla `fPass` (komentarz mówi „destination”, kod sprawdza `fLocA`); inaczej brak trasy | Observable | `AN:91-92` |
| 3 | Start nie trafia do kopca; jest pierwszym rozwijanym węzłem, g=0 | Internal | `AN:106-114` |
| 4 | Pętla: jeśli rozwijany węzeł spełnia `DestinationReached`, koniec (test na węźle zdjętym, więc start też może być celem: trasa 1-kaflowa). Cel to kafel `GetLengthDiag(kafel, B) <= dystans` / dowolny kafel domu w zasięgu / kafel sieci | Observable | `AN:116`, `PF:325-334` |
| 5 | Rozwijany węzeł zamykany (`Estim := High(Cardinal)`); zamknięty nigdy nie jest otwierany ponownie ani aktualizowany | Internal | `AN:118, 145` |
| 6 | Sąsiedzi: Y -1..+1 (zewn.), X -1..+1 (wewn.), indeksy obcięte do 1..MapX-1 / 1..MapY-1: **NW, N, NE, W, (pomija siebie), E, SW, S, SE** | Internal | `AN:121-122` |
| 7 | Sąsiad nowy i `CanWalkTo` (tylko blokada przekątnej obiektem): ustaw `Parent`; jeśli przechodni: g = g(rozw.) + koszt, h, **wstaw do kopca od razu**; jeśli nieprzechodni: oznacz zamknięty (nie rozwijany). Nowy sąsiad z `CanWalkTo=false` zostaje nieodwiedzony i inny węzeł może go jeszcze odkryć | Internal | `AN:125-140` |
| 8 | Sąsiad otwarty: jeśli `CanWalkTo` i g(rozw.)+koszt kroku **ściśle <** g sąsiada: zmień `Parent` i g. **Pozycja w kopcu nie jest poprawiana** (`UpdateItem` zakomentowane): klucz węzła staje się nieaktualny (patrz kopiec) | Internal | `AN:145-157` |
| 9 | Po rozwinięciu: pusty kopiec = brak trasy; inaczej `fMinN := Pop` | Internal | `AN:161-164` |
| 10 | Wynik = `DestinationReached(fMinN)`; przy braku trasy kopiec czyszczony | Internal | `AN:168-170` |

**Koszt i heurystyka** (`PF:274-322`, Observable): krok = `10*max(dx,dy) + 4*min(dx,dy)` czyli 10 prosto, 14 po przekątnej; h identyczna wzorem do celu `fLocB` (dokładna na pustym terenie, więc każdy węzeł na jakiejś optymalnej trasie ma f = h(start)). Kary dolicza się za **wchodzony kafel, poza kaflem celu**: jednostka na kaflu +15 (gdy `tpWalkRoad` w `fPass` albo jednostka nie idzie, `KM_Units.pas:2399-2402`), tryb Avoid: +25 kafel poza najlepszą przechodniością, +200 kafel zablokowany (tryb `palAvoidByMovementCost`). Kary są w g, nie w h.

**Kopiec** (`BH`, binarny kopiec min w tablicy; komparator `less(A,B) = f(A) < f(B)`, f liczone **na żywo** z `CostTo + Estim`, **bez drugiego klucza**; `AN:77-80`):

| Operacja | Dokładna semantyka |
|---|---|
| Wstawienie | element na koniec (indeks n); dopóki poz>0: rodzic = `(poz-1) div 2`; jeśli `less(nowy, rodzic)` (ściśle) rodzic schodzi na poz, poz = rodzic; inaczej stop. Remis nie wyprzedza starszego (`BH:55-61, 102-120`) |
| Zdjęcie | zwracany jest korzeń; ostatni element idzie na korzeń; potem **bez porównania z elementem schodzi do liścia**: w każdym kroku wybór dziecka `lewe`, chyba że prawe istnieje i `not less(lewe, prawe)` (**przy remisie wygrywa prawe**); wybrane dziecko wchodzi na poz; na końcu element wstawiony na liść i **przesiany w górę** jak przy wstawieniu (ściśle `<`). Dla n=1 po zdjęciu zwraca się ten element (`BH:65-84, 123-144`) |
| Poprawa kosztu węzła otwartego | brak: zmieniają się tylko pola węzła; kopiec nie jest ruszany. Węzeł z obniżonym g ma żywy klucz niższy niż jego miejsce, więc inne węzły z f wyższym mogą być zdjęte przed nim (w śladach: zdjęcia węzłów f=64/66 przed f=58) |

Zweryfikowane z kodem: wszystkie trzy wnioski z sesji 53 (ścisłe `<` na żywym f, przesiewanie w górę przy wstawieniu, prawe dziecko wygrywa remis przy zdejmowaniu, brak ponownego przesiewania przy poprawie) są zgodne z `BH`/`AN`. Uściślenie: przy zdejmowaniu element jest najpierw sprowadzany do liścia bez porównań, a dopiero potem przesiewany w górę.

**Ślady ręczne** (pusta mapa, bez kar i cache, start (0,0), pełna symulacja kopca; „aktualizacje” = węzły otwarte z obniżonym g bez przesiewania). Koszt trasy: 58 dla czterech celów ukośnych, 60 dla (0,6) i (6,0).

| Cel | Trasa od startu | Kroki | Zdjęć | Pewność |
|---|---|---|---|---|
| (5,2) | (0,0),(1,0),(2,0),(3,0),(4,1),(5,2) | E,E,E,SE,SE | 11 | wysoka: brak aktualizacji |
| (5,-2) | (0,0),(1,0),(2,0),(3,0),(4,-1),(5,-2) | E,E,E,NE,NE | 14 | średnio-wysoka: 6 aktualizacji ((2,0),(3,-1),(0,-2),(1,-3),(3,0),(4,-1)), liczone dwa razy. Wynik zależy od nich: (4,-1) zdjęty przed (4,-2) |
| (-5,2) | (0,0),(-1,0),(-2,0),(-3,0),(-4,1),(-5,2) | W,W,W,SW,SW | 10 | wysoka: aktualizacje tylko poza trasą |
| (-5,-2) | (0,0),(-1,-1),(-2,-2),(-3,-2),(-4,-2),(-5,-2) | NW,NW,W,W,W | 10 | średnio-wysoka: liczone dwa razy; 6 aktualizacji; cel odkryty przez (-4,-2), zanim zdjęto (-4,-1) |
| (0,6) | (0,0)...(0,6) | S×6 | 7 | wysoka: jedyna trasa optymalna (60), ślad niepotrzebny |
| (6,0) | (0,0)...(6,0) | E×6 | 7 | wysoka: jak wyżej |

**Wniosek [Observable]:** kształt zależy od pozycji celu względem **kolejności sąsiadów** (NW,N,NE,W,E,SW,S,SE) i od kopca; „najpierw prosto, ukosy na końcu” zachodzi dla (5,2), (5,-2), (-5,2), ale **nie** dla (-5,-2) (ukosy najpierw). Pewne: koszt optymalny we wszystkich śladach, liczba ukosów = `min(|dx|,|dy|)`, brak losowości.

**Dwie jednostki z sąsiednich kafli (start A=(0,0), B=(0,1), ten sam cel):** każda szuka od swojego startu, trasy nie są współdzielone, kształt zależy od startu (to inny offset celu).

| Cel (absolutny) | Offset B | Trasa B | Relacja z A |
|---|---|---|---|
| (0,6) | (0,5) | S×5 po tej samej kolumnie | **wspólna** (B stoi na trasie A): gęsiego. Wysoka |
| (5,2) | (5,1) | hipoteza: E,E,E,E,SE | **równoległe** (wiersze 0 i 1), zbiegają w (4,1) i (5,2). Niesprawdzone, analogia do (5,2) |
| (-5,2) | (-5,1) | hipoteza: W×4,SW | równoległe, zbieg w (-4,1) i (-5,2). Niesprawdzone |
| (5,-2) | (5,-3) | nieustalone (zależy od aktualizacji kopca) | nieustalone |
| (-5,-2) | (-5,-3) | nieustalone | nieustalone |
| (6,0) | (6,-1) | nieustalone | A idzie wierszem 0; B na pewno kończy w (6,0) |

Nie śledzono ręcznie śladów B (pracochłonne); do potwierdzenia przez replikę kopca w C++.

**Dla repliki:** (a) szukać **od jednostki**, nie od celu: kształt zależy od startu; (b) dokładny kształt wymaga repliki kopca z tabeli wyżej łącznie z brakiem przesiewania po poprawie kosztu (wynik (5,-2) i (-5,-2) od tego zależy); (c) test przypiąć do 6 tras wyżej, z (5,2) i (-5,2) jako pewnymi; (d) kolejność (f,h,seq) naszego A* od celu da jedną wspólną formę dla całej grupy, czyli efekt „gęsiego”, którego oryginał w tej postaci nie ma.

