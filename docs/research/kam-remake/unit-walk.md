# Chód jednostki w KaM Remake (WalkTo)

Repo referencyjne: `D:\Projekty\kam_remake_ref\src` (ścieżki poniżej względem `src`).

Skróty ścieżek: `WT` = `units/actions/KM_UnitActionWalkTo.pas`, `U` = `units/KM_Units.pas`, `RU` = `res/KM_ResUnits.pas`, `T` = `terrain/KM_Terrain.pas`, `P` = `common/KM_Points.pas`. Powiązane: przechodniość/`WalkConnect` w `unit-placement.md`, animacje w `sprites-units.md`. Zasady ogólne: jednostka chodzi po liście węzłów (kafli) z pathfindingu; WalkTo tylko ją wykonuje.

## Q1 Krok między kaflami

### Prędkość

| Ustalenie | Tag | Źródło |
|---|---|---|
| Prędkość pochodzi z `unit.dat` (pole `Speed`, i16, per typ jednostki), nie z kodu. Kafle/tick = `Speed / 240` ("usually 0.1") | Observable | `RU:436-440` |
| Liczba ticków na kafel: `StepsPerTile = Round(1/v)`, po przekątnej `StepsPerTileDiag = Round(1.41/v)`, szturm (storm) `v*1.5` (`STORM_SPEEDUP`) | Observable | `RU:600-606`, `RU:212` |
| Wartości z eksportu instalacji (`Export/units.dat.csv`, po łatkach Remake): `Speed=24` dla wszystkich cywilów i wojska poza jazdą; `Speed=40` dla Scout, Knight, Vagabond. Zwierzęta: Wolf 39, Fish 40, Watersnake 24, Seastar 2, Crab 8, Waterflower 2, Waterleaf 2, Duck 6 (zwierzęta chodzą przez `UnitActionSteer`, nie WalkTo: `WT:156`) | Observable | `D:\Gry\KaM Remake Beta r16397\Export\units.dat.csv:2-37` |
| Łatka: jazda w `unit.dat` ma 39, Remake podnosi do 40, bo 39 daje 9 kroków na przekątną zamiast 8 | Observable | `RU:590-598` |
| Wynik: `Speed=24` -> **10 ticków** na kafel prosty, **14** po przekątnej (0,1 kafla/tick na oś, przekątna 1/14 na oś). `Speed=40` -> **6** prosty, **8** po przekątnej. Szturm: 24 -> 7 / 9, 40 -> 4 / 6 (obliczone z formuł) | Observable | wyliczone z `RU:600-605` |

### Postęp, zajęcie kafla, zmiana kierunku

| Co | Zachowanie | Tag | Źródło |
|---|---|---|---|
| Typ i skala postępu | `PositionF` to para `Single` w jednostkach kafla. Co tick każda oś zmienia się o `dx*Min(dist, \|pozostało\|)`, gdzie `dx = Sign(...)`, `dist = 1/StepsPerTile(proste lub diag)` | Internal (formuła daje wynik Observable) | `WT:1313-1321` |
| Wykrycie dojścia do węzła | obie osie w odległości `< dist_prosty/2` od węzła (0,05 kafla dla 24; 0,083 dla 40). Wtedy `PositionF` jest przyciągane dokładnie do węzła | Internal | `WT:1176-1182` |
| Rytm kroku | W ticku "przybycia" (tick 0) dzieje się wszystko naraz: wykrycie przybycia, decyzje (nowy cel, wróg, koniec chodu, przeszkoda, interakcja), wybór kierunku, zajęcie następnego kafla i pierwszy ruch o `dist`. Kolejne ticki tylko ruszają o `dist`. Po N ruchach pozycja = węzeł, a ruch N+1 wypada w tym samym ticku co przybycie (brak ticka "przerwy"): kafel prosty = dokładnie 10 ticków (24) / 6 (40), przekątna 14 / 8 | Observable | wyliczone z `WT:1178-1326` |
| Zajęcie następnego kafla | **Na początku kroku**: `Walk(prev,next)` zwalnia kafel poprzedni i rezerwuje następny w siatce zajętości (`Land.IsUnit`) w tym samym ticku, zanim jednostka ruszy. Siatka zawsze trzyma kafel `PositionNext`. Poprzedni kafel jest więc wolny dla innych od razu | Observable | `WT:1303`, `T:4266-4274` |
| Kafel "logiczny" (`Position`) | `PositionRound`: bliższy z `prev`/`next` (kwadrat odległości), remis -> `next`, czyli przełączenie w połowie kroku (5. ruch z 10). Aktualizowane przed i po `Execute` | Observable (do wzroku, zasięgów, FOW) | `U:1755-1763`, `U:2650-2669` |
| Wierzchołek przy przekątnej | Krok po przekątnej zajmuje wierzchołek `(max(x1,x2), max(y1,y2))` od początku kroku (`IncVertex`) do przybycia (`DecVertex`). Typ użycia: NWSE albo NESW | Observable (blokuje przeciwną przekątną) | `WT:664-683`, `WT:1184-1186`, `WT:1304`, `P:961-966`, `T:4331-4339` |
| Zmiana kierunku | **Natychmiast**, w ticku przybycia, razem z pierwszym ruchem nowego kroku (`Direction := KMGetDirection(node[i], node[i+1])`); nie ma osobnego ticka na obrót. 8 kierunków, przekątne = indeksy parzyste (`DIAG_DIRECTION`) | Observable | `WT:1251-1254`, `P:858-861`, `P:244` |
| Obrót do celu na końcu | przy `fDistance>0` jednostka zatrzymana przed celem patrzy na cel (`KMGetDirection(node, fWalkTo)`), np. budowniczy | Observable | `WT:1223-1226` |
| Przeszkoda w ticku przybycia | kierunek jest przywracany do poprzedniego (`aDir`) i `AnimStep` także, żeby nie było 1-tickowego obrotu | Observable | `WT:603-604`, `WT:635-636` |

### Animacja chodu

| Co | Zachowanie | Tag | Źródło |
|---|---|---|---|
| Wzrost `AnimStep` | `Inc(AnimStep)` o 1 w każdym ticku, w którym jednostka się ruszyła (także w `AbandonWalk`). Podczas czekania (interakcja, wymiana w toku) NIE rośnie: klatka zamarza | Observable | `WT:1323`, `units/actions/KM_UnitActionAbandonWalk.pas:111` |
| Klatka | `A.Step[AnimStep mod Count + 1]` pętli `uaWalk` dla kierunku (render). Długość pętli to dane z `unit.dat` (patrz `sprites-units.md`); nie ustalono liczby klatek w pętli chodu | Observable | `render/KM_RenderPool.pas:862` |
| Start | `AnimStep = UNIT_STILL_FRAMES[dir]` = `(0,3,2,2,1,6,7,6,6)` po kierunkach (NA,N,NE,E,SE,S,SW,W,NW), żeby jednostki nie zmieniały klatki równo w 1. ticku. Postój w `uaWalk` ustawia klatkę stojącą tak samo | Observable | `RU:181`, `U:1255`, `U:1806-1813` |
| Przejście akcji | przy przeliczeniu trasy i `AbandonWalk` zachowuje się bieżący `AnimStep` (płynne przejście) | Observable | `WT:604`, `U:1997` |
| Interpolacja klatek | Remake rysuje stany pośrednie (`AnimFraction`, `GetLerp(tickLag)`) - to część renderu, nie symulacji | Internal | `units/KM_UnitVisual.pas:90-164` |

### Pozycja do rysowania i przesunięcia boczne

- **Observable** Pozycja rysowania = `PositionF + (-0.5, -0.4) + Slide` (`UNIT_OFF_X/Y`: `RU:188-189`; `U:503-504`). `PositionF` zmienia się płynnie co tick, bez przesunięć bocznych przy zwykłym chodzie.
- **Observable** `Slide` jest niezerowy tylko gdy `IsExchanging` (wymiana miejsc z drugą jednostką), do końca tego kroku (flaga zdejmowana przy przybyciu: `WT:1191`). Jednostki przechodzą "przez siebie", ale graficznie mijają się bokiem (komentarz `WT:789`).
- **Observable** Skala: `CELL_SIZE_PX = 40` (`common/KM_Defaults.pas:13`). Indeks tabeli `pixelPos = Round(postęp_na_osi * 40 * sqrt(d))`, `d=1` prosty, `d=2` przekątna. Przesunięcie w kaflach = `wartość/40`; X: `+dY*tab/40`, Y: `-dX*tab/40` (przesunięcie prostopadłe do ruchu, po lewej stronie kierunku jazdy na ekranie, gdzie y rośnie w dół; potwierdzone w code review W8c) (`U:2318-2349`, `U:2352-2388`).

Tabela `SLIDE_LOOKUP` (piksele, "dzwonowa", ręcznie strojona; `U:410-417`):

| Wiersz | Wartości (indeks 0..) | Maks. |
|---|---|---|
| 1 (prosty) | `0,0,0,0,0,0,1,1,2,2,3,3,4,5,6,7,7,8,8,9,9,9,9,8,8,7,7,6,5,4,3,3,2,2,1,1,0 ...` (reszta 0, razem 58 pozycji) | 9 px = 0,225 kafla przy indeksach 19-22 |
| 2 (przekątna) | `0,0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,3,3,4,4,4,5,5,5,6,6,6,7,7,7,7,6,6,6,5,5,5,4,4,4,3,3,2,2,2,1,1,1,1,0 ...` | 7 px = 0,175 kafla przy indeksach 27-30 |

Przy wejściu/wyjściu z domu jest osobne "doorway slide" (`GoInOut`) - poza zakresem.

## Q2 Interakcje

### Kiedy sprawdzane

- **Internal** Interakcja jest sprawdzana tylko w ticku przybycia na węzeł, przed rozpoczęciem kroku (`DoUnitInteraction`, `WT:1289`); w trakcie kroku nic się nie dzieje. Krok już rozpoczęty nie jest cofany.
- **Observable** Wejście na kafel zajęty przez jednostkę jest zabronione, dopóki problem nie zostanie rozwiązany (`WT:1030-1032`). Cały mechanizm włączony stałą `FEAT_UNIT_INTERACTION = True` (`common/KM_Defaults.pas:84`).
- **Observable** Kolejność wczesnych wyjść w `DoUnitInteraction` (`WT:1012-1059`), w każdym jednostka stoi i NIE zwiększa licznika `fInteractionCount`:
  1. krok po przekątnej, a wierzchołek zajęty przez kogokolwiek (`HasVertexUnit`, także to samo ukośne użycie) -> czeka;
  2. kafel zajęty rezerwacją, ale nie ma tam jeszcze jednostki (`UnitsHitTest=nil`) -> czeka;
  3. przeciwnik to **zwierzę** -> czeka (zwierząt się nie pcha, nie wymienia);
  4. przeciwnik w akcji `GoInOut` (wchodzi/wychodzi z domu) -> czeka.
  Tylko "dalsza część" (rozwiązania poniżej) zwiększa licznik na końcu (`Inc(fInteractionCount)` `WT:1079`). Licznik zeruje się przy każdym udanym kroku i wymianie (`WT:1285`, `WT:1292`).

### Wspólny licznik i status

- **Internal** `highestInteractionCount = Max(własny, licznik przeciwnika idącego)` (`WT:1050-1052`); dwie zablokowane jednostki eskalują razem. W trybie `fDestBlocked` używany jest tylko własny licznik (priorytet zero).
- **Internal** Statusy `TKMInteractionStatus`: `kisNone` (idzie), `kisPushing` (pcha stojącego), `kisPushed` (został popchnięty), `kisTrying` (utknął), `kisWaiting` (utknął długo, inni mogą go wymusić do zamiany) (`WT:10-16`).

### Rozwiązania, w kolejności sprawdzania (`WT:1065-1076`)

| # | Rozwiązanie | Warunek / próg | Efekt | Tag | Źródło |
|---|---|---|---|---|---|
| 1 | `IntCheckIfPushing` | ja mam status Pushing | czekam, aż popchnięty zejdzie (jego status Pushed). Jeśli ktoś zajął jego miejsce: licznik=0, status Trying | Obs. | `WT:686-709` |
| 2 | `IntSolutionPush` (pchnięcie) | `highestCount >= PUSH_TIMEOUT=1` i przeciwnik w `UnitActionStay` **nie zablokowanym** (bezczynny cywil lub wojownik). Wróg-wojownik, który widzi wroga (`CheckForEnemy`), nie jest pchany | przeciwnik dostaje `WalkTo` "pushed" do kafla z `GetOutOfTheWay`; ja przechodzę w Pushing i czekam. Czyli bezczynny blokujący jest spychany po 1 ticku czekania | Obs. | `WT:713-751`, `WT:126` |
| 3 | `IntSolutionExchange` (zamiana) | `highestCount >= EXCHANGE_TIMEOUT=0` (od razu), nie w trybie `fDestBlocked`. Przeciwnik ma WalkTo, nie robi już wymiany, **nie jest w ruchu** (`fDoesWalking` false, tj. stoi już na kafelku), moje pole jest dla niego przechodnie, wierzchołek przekątnej wolny, a jego następny węzeł = mój kafel (idzie na przeciw) | oboje dostają `fDoExchange`; w NASTĘPNYM ticku przechodzą przez siebie (swap w siatce zajętości robi ten, kto jeszcze jest na kafelku prev). Wróg w walce nie jest wymieniany | Obs. | `WT:754-813`, `WT:1265-1286` |
| 3b | Zamiana wymuszona | przeciwnik ma status `kisWaiting` (utknął >= 40) i jego następny węzeł to nie mój kafel | do trasy przeciwnika wstawiane są mój kafel (a w razie potrzeby i jego kafel `PositionNext` do cofnięcia); obaj wymieniają się w następnym ticku | Obs. | `WT:798-809`, `WT:376-400` |
| 4 | `IntCheckIfPushed` | jestem popchnięty (`kisPushed`) | tylko czekam (zamiana wolno, wyżej). Gdy własny licznik `>= PUSHED_TIMEOUT=10`, losuję inne miejsce (`GetOutOfTheWay` bez pushera) i zaczynam nowy chód | Obs. | `WT:818-843`, `WT:127` |
| 5 | `IntSolutionDodge` | `highestCount >= 5`, potem co 8 ticków (5, 13, 21...). Na polach po lewej/prawej (±45° względem kierunku do celu) stoi chodząca jednostka, która chce stanąć na moim kafelku | zamiana: ja idę na to pole boczne (`ChangeStepTo`), tamta na moje | Obs. | `WT:846-901`, `WT:128` |
| 6 | `IntSolutionAvoid` (obejście z przeliczeniem) | własny licznik `>= 10`, co 50 ticków (10, 60, 110...), albo `fDestBlocked`. Dotyczy tylko gdy przeciwnik jest **zajęty** (`Action.Locked`) albo już byłem w `fDestBlocked` | `Route_MakeAvoid` (omija kafle z zajętymi jednostkami); jeśli nowa trasa nadal zaczyna się na zajętym kaflu albo blokujący stoi na celu (a cel nie jest domem) -> `fDestBlocked`, status Waiting (patrz niżej); inaczej nowa trasa, `SetInitValues`, nowy chód od następnego ticka | Obs. | `WT:906-960`, `WT:129` |
| 7 | `IntSolutionSideStep` | własny licznik `>= 10`, co 15 (10, 25, 40...); nie gdy blokujący stoi na `fWalkTo`; nie w trakcie wymiany | losowy wolny kafel obok mnie i ortogonalnie obok blokującego; preferowane sąsiadujące z węzłem +2; po kroku bokiem w ostatnich 2 węzłach tylko "najlepsze" (bez losowego z reszty) | Obs. | `WT:964-988`, `WT:999-1002`, `T:4051-4085` |
| 8 | Brak rozwiązania | licznik `>= WAITING_TIMEOUT=40` lub `fDestBlocked` -> status `kisWaiting` (inni mogą mnie wymusić do zamiany); licznik +1 | stoi dalej | Obs. | `WT:1076-1079`, `WT:131` |

`CheckInteractionFreq(count, timeout, freq)` = `count>=timeout` i `(count-timeout) mod freq = 0` (`WT:999-1002`). Progi: `DODGE 5/8`, `AVOID 10/50`, `SIDESTEP 10/15` (timeout/freq) (`WT:128-130`).

### Pierwszeństwo, kto ustępuje

| Sytuacja | Zachowanie | Tag | Źródło |
|---|---|---|---|
| Typ jednostki | WalkTo nie ma priorytetu per typ (wojownik/cywil). Rozróżnia tylko: (a) bezczynny `Stay` bez blokady -> pchany; (b) `Stay` zablokowany (`Locked`, np. pracujący) -> nie pchany, trzeba go obejść; (c) chodzący -> wymiana; (d) zwierzę, wchodzący do domu -> czekanie | Obs. | `WT:723-725`, `WT:917`, `WT:1045-1059` |
| Wojownicy wrogowie | Wojownik widzący wroga (`CheckForEnemy`) nie jest ani pchany, ani wymieniany z wrogiem - wchodzi w walkę | Obs. | `WT:729-732`, `WT:769-772` |
| Idący vs stojący | Stojący bezczynny jest po ~1 ticku spychany. Idący idący na przeciw wymieniają się od razu (0 ticków czekania, wykonanie w następnym ticku). Kierunek zgodny: kolejny czeka za pierwszym, bez wymiany | Obs. | `WT:719-723`, `WT:762-790` |
| `fDestBlocked` | Gdy cel (nie dom) zajmuje zajęty blokujący, jednostka przechodzi w tryb "zero priorytet": nie inicjuje wymian, nie dziedziczy cudzego licznika, od razu Waiting, pozwala innym (np. serf z kamieniem dla blokującego robotnika) przejść i wymuszać zamianę. Czeka bez limitu | Obs. | `WT:760-761`, `WT:917-923`, `WT:1049-1061` |
| Zamiana a przekątna | Zamiana po przekątnej czeka, aż przeciwna przekątna będzie wolna (`VertexUsageCompatible`) - czekają obie jednostki | Obs. | `WT:1269-1272`, `T:4319-4328` |

### Wybór miejsca przy pchnięciu (`GetOutOfTheWay`, `T:3963-4048`)

- **Observable** Kandydaci: 8 sąsiadów, przechodni dla popchniętego, bez blokady kafla (`tlNone`/`tlFenced`), ukośne tylko gdy `CanWalkDiagonally`. Waga: `40*wolny + 1*(da się popchnąć: bezczynny Stay lub pole pushera, gdy pusher nie był pchany) - 0.3*JamMeter + 2*losowa[0,1)`. Wygrywa największa waga. Jeśli jedyną opcją jest wymiana z popchniętym pusherem, pole popchniętego dostaje `JamMeter += 50`.
- **Observable** `JamMeter` (0..255) rośnie o 1 na polu docelowym i bieżącym przy każdym pchnięciu (`WT:204-205`), maleje o 3 co 200 ticków na kafel (`T:5445-5446`, `TERRAIN_PACE=200` `common/KM_Defaults.pas:17`). Robotnik (`TKMUnitWorker`) nie jest spychany w zasięg wrogich wież.
- **Internal** Popchnięty `WalkTo` ma passability `tpWalk` (może zejść z drogi), dystans 0, status `kisPushed` (`WT:201-211`).

### Zakleszczenia i rezygnacja

- **Observable** Brak jawnego wykrywania zakleszczeń ani rezygnacji z chodu przez timeout. Rozwiązywanie to eskalacja progów powyżej: 0/1 (zamiana/pchnięcie) -> 5 (dodge) -> 10 (obejście, krok boczny, pchnięty zmienia kierunek) -> 40 (Waiting: inni mogą wymusić zamianę). Wprost przy 2 jednostkach idących na przeciw nie ma zakleszczenia, bo zamiana działa od razu.
- **Observable** Chód kończy się "porażką" tylko gdy: trasa nie istnieje (`arActAborted`), nie da się przeliczyć po pojawieniu się przeszkody, cel-jednostka zginął, albo zadanie każe porzucić (`WalkShouldAbandon`, np. dostawa anulowana). Wtedy zadanie decyduje, co dalej (poza zakresem).
- **Observable** Nowa przeszkoda na trasie (drzewo, mur, dom wyrósł na następnym kafelku): próba kroku bokiem (jak SideStep, bez progu), a gdy się nie da pełne przeliczenie trasy od bieżącej pozycji (nowa akcja `WalkTo` od następnego ticka), a gdy trasy nie ma -> przerwanie. Robotnik, któremu następny kafel zbliża go do wrogiej wieży w zasięgu: anulowanie planu budowy i przerwanie (`WT:571-583`, `WT:586-609`).
- **Observable** Wojownik atakujący dom: gdy kafel docelowy (ostatni węzeł) jest zajęty przez kolegę, trasa jest planowana ponownie (nie częściej niż co `TRY_SET_ACTION_WALK_FREQ=40` ticków `U:374`, `U:1857`); jeśli wszystkie kafle wokół domu są zajęte, idzie dalej i czeka ("zachłanni wojownicy") (`WT:613-644`).

### Wygładzenie trasy

- **Observable** `SmoothDiagSideStep`: jeśli trasa idzie prosto, ale następny węzeł to ukośny zygzak (unik po kimś, kto już zszedł), a kafel wprost jest wolny i przechodni, węzeł jest zamieniany na kafel wprost (`WT:415-451`, wywołanie `WT:1241-1243`).

## Q3 Początek i koniec chodu

### Start i użycie pathfindingu (tylko to, co robi WalkTo)

| Kiedy | Co | Tag | Źródło |
|---|---|---|---|
| Utworzenie akcji | Cel: dokładny `aLocB`, albo (`aUseExactTarget=False`) najbliższy przechodni kafel `GetClosestTile`, albo najbliższa droga z zadanego zbioru `WalkConnect` (`GetClosestRoad`). `fWalkTo.X*Y=0` = błąd. Jeśli start = cel, akcja kończy się od razu (`arActDone`) | Obs. | `WT:172-181`, `WT:192-199`, `WT:1158-1159` |
| Trasa liczona raz, na starcie | `Route_Make(from, to, [pass], dystans, dom, ...)` -> lista węzłów (kafli). Jeśli nie powstała: akcja kończy `arActAborted` przy 1. `Execute` | Int./Obs. | `WT:213-227`, `WT:1161-1163`, `WT:480-484` |
| Preferencja dróg | Cywile (`fDistance=0` lub `IsCitizen`) na `tpWalkRoad`, jeśli start i cel są w różnych sieciach dróg, a cel leży na drodze: najpierw dopisany odcinek powrotu do drogi (`Route_ReturnToWalkable`), potem A*. Droga jest tylko zalecana: jeśli kafel docelowy nie ma drogi (`RoadConnectID=0`), `fPass` spada do `tpWalk`; do `Avoid`/przeszkody/popchnięcia używane jest `tpWalk` (`GetEffectivePassability`) | Obs. | `WT:183-186`, `WT:460-466`, `WT:1137-1144` |
| Pass dla typu | `DesiredPassability` z typu jednostki, z wyjątkami: serf niosący do jednostki -> `tpWalk`; budowniczy kopiący plac -> `tpWorker` (może chodzić po placu budowy); górnik/rolnik/rybak/kamieniarz przy pracy -> `tpWalk` | Obs. | `U:2019-2041` |
| Kiedy przeliczana trasa | (1) przeszkoda (nowa akcja, `WT:595-606`); (2) `Route_MakeAvoid` po >=10 tickach blokady zajętym (`WT:935`); (3) nowy cel `ChangeWalkTo` - przeliczenie w następnym przybyciu na węzeł (`WT:509-524`); (4) śledzenie jednostki; (5) wojownik atakujący dom przy zajętym celu | Int. | j.w. |
| Śledzenie jednostki | Gdy `fTargetUnit` żyje i stoi gdzie indziej niż `fWalkTo`, przeliczenie następuje co `Max(Round(dystans_octile) div 8, 1)` węzłów: w odległości do 7 co krok, 8-15 co 2, 16-23 co 3 itd. | Obs. | `WT:1196-1207` |

### Koniec chodu (`CheckWalkComplete`, `WT:654-661`, sprawdzane po każdym przybyciu na węzeł i tylko gdy nie trwa wymiana)

- dojście do ostatniego węzła (bez względu na cel), albo
- cel to pole i `Round(octile(Position, fWalkTo)) <= fDistance`, albo
- cel to dom i `dom.GetDistance(Position) <= fDistance`, albo
- cel to jednostka i `octile(Position, jej Position) <= fDistance`, albo
- zadanie zgłasza `WalkShouldAbandon`.

Odległość "octile" (`GetLengthDiag`): `max(ax,ay) + 0.41*min(ax,ay)` (`P:273-284`). **Observable** Czyli "dojdź blisko" (np. robotnik do pola, łucznik do wroga) kończy chód, gdy zaokrąglona odległość jest `<= fDistance` (liczba kafli, 0 = dokładnie); po zakończeniu jednostka zwraca się twarzą do celu (`WT:1223-1226`).

### Cel zajęty lub nieosiągalny

- **Observable** Cel nieosiągalny przed startem: `CanWalkToTarget` (spójność `WalkConnect` w zakresie `fDistance`) fałszywe -> brak trasy -> `arActAborted`; zadanie reaguje (poza zakresem). Test spójności w `unit-placement.md`.
- **Observable** Cel zajęty przez inną jednostkę: stosuje się Q2 (cel jako ostatni węzeł). Blokujący zajęty (`Locked`) na samym celu (nie dom) -> tryb `fDestBlocked`, czekanie bez limitu, zero priorytetu (`WT:917-923`). Cel zajęty przez bezczynnego -> pchnięcie. Cel zajęty chodzącym -> wymiana, jeśli on idzie dalej przez nasz kafel.
- **Observable** Normalnie nieprzechodni kafel na trasie obsługuje przeszkoda (Q2). Przypadek awaryjny: `UpdateState` zabija jednostkę, której `PositionNext` stał się nieprzechodni dla jej `DesiredPassability` ("Shortcut to kill unit in place"; komentarz autorów: zdarza się losowo przy >4000 jednostek) (`U:2618-2642`).

### Nowy rozkaz w trakcie kroku

- **Observable** Krok jest zawsze dokańczany: nowe `SetActionWalk*`/walka/stay mogą zastąpić chód tylko, gdy `CanAbandonExternal`, czyli `PositionF` leży dokładnie na kafelku i nie trwa wymiana (inaczej `Exception`) (`WT:341-346`, `U:1880-1881`). `CanBeInterrupted = CanAbandonExternal and StepDone`, "tylko gdy jednostka czeka w interakcji" (`WT:1377-1380`).
- **Observable** Rozkaz marszu wojownika `woWalk` w trakcie chodu: **bez nowej akcji**, `ChangeWalkTo(loc, 0)` zapisuje `fNewWalkTo`; trasa jest przeliczana dopiero po dojściu do bieżącego węzła ("let the unit arrive on next tile first"), od tego węzła (`WT:1104-1116`, `WT:509-524`, `units/KM_UnitWarrior.pas:884-909`). Jeśli jednostka jest w wymianie, rozkaz poczeka. Popchnięta nie czeka: `ChangeWalkTo` zdejmuje status `kisPushed` (`WT:1107-1108`), więc jednostka przyjmuje rozkaz na kaflu, na który ją zepchnięto (poprawka z sesji 19).
- **Observable** Dla rozkazów szturmu i ataku na dom: `AbandonWalk` (jeśli nie ma wymiany i nie jest popchnięty), potem przejęcie rozkazu (`KM_UnitWarrior.pas:947-968`).

### AbandonWalk

- **Observable** `AbandonWalk` zamienia `WalkTo` na `AbandonWalk(PositionNext)`: jednostka **dokańcza bieżący krok** do kafla `PositionNext` (ta sama prędkość, `AnimStep` rośnie dalej, przy przekątnej zwalnia wierzchołek), po czym akcja się kończy. Po przybyciu `PositionF` jest przyciągane do kafla i znika slide. Nie sprawdza interakcji ani nie planuje dalej (`units/actions/KM_UnitActionAbandonWalk.pas:77-112`, `U:1985-2007`). Używane m.in. przy zwolnieniu jednostki, anulowaniu zwolnienia, rozkazach szturmu/ataku domu (`U:1476`, `U:1513`).
- **Observable** Jeśli `AbandonWalk` wywołany bez WalkTo: blokowany stay 0 (błąd) (`U:2006`).
- **Internal** Własność wierzchołka przekazywana z WalkTo do AbandonWalk (`fVertexOccupied`), by nie zwalniać go dwa razy (`U:1989-1997`).

### Wejście/wyjście z domu (jedno zdanie)

`UnitActionGoInOut` obsługuje przejście przez drzwi (własny slide `GetDoorwaySlide`); blokujące drogę jednostki w tej akcji nie są pchane, WalkTo czeka (`WT:1054-1059`). Szczegóły poza zakresem.

## Q4 Tabela stałych

| Stała | Wartość | Jednostka | Znaczenie | Źródło |
|---|---|---|---|---|
| tick | 10 Hz (100 ms) | - | patrz `simulation.md` | - |
| `Speed` (unit.dat) | 24 (cywile, wojsko), 40 (Scout, Knight, Vagabond po łatce) | /240 kafla na tick | prędkość | `RU:436-440`, `RU:590-598`, `Export/units.dat.csv` |
| `StepsPerTile` | `Round(1/v)` = 10 / 6 | ticki/kafel prosty | `RU:602` |
| `StepsPerTileDiag` | `Round(1.41/v)` = 14 / 8 | ticki/kafel po przekątnej | `RU:603` |
| `STORM_SPEEDUP` | 1,5 | mnożnik | szturm | `RU:212` |
| próg przybycia na węzeł | `dist_prosty/2` na obu osiach | kafle | `WT:1176-1179` |
| `EXCHANGE_TIMEOUT` | 0 | ticki licznika | zamiana od razu | `WT:125` |
| `PUSH_TIMEOUT` | 1 | ticki licznika | pchnięcie bezczynnego | `WT:126` |
| `PUSHED_TIMEOUT` | 10 | ticki licznika | popchnięty zmienia kierunek | `WT:127` |
| `DODGE_TIMEOUT`/`FREQ` | 5 / 8 | ticki | uskok do sąsiada (5, 13, 21...) | `WT:128` |
| `AVOID_TIMEOUT`/`FREQ` | 10 / 50 | ticki | obejście z przeliczeniem (10, 60, ...) | `WT:129` |
| `SIDESTEP_TIMEOUT`/`FREQ` | 10 / 15 | ticki | krok boczny (10, 25, ...) | `WT:130` |
| `WAITING_TIMEOUT` | 40 | ticki licznika | status Waiting (można wymusić zamianę) | `WT:131` |
| `TRY_SET_ACTION_WALK_FREQ` | 40 | ticki | min. odstęp przeliczeń trasy wojownika atakującego dom | `U:374` |
| odstęp śledzenia jednostki | `Max(Round(dist) div 8, 1)` | węzły | co ile krok. przeliczać trasę do celu-jednostki | `WT:1203` |
| długość oktylowa | `max + 0.41*min` | kafle | `P:273-284` |
| `GetOutOfTheWay` waga | `+40` wolny, `+1` pchalny, `-0.3*JamMeter`, `+2*rand` | - | `T:4030-4034` |
| `JamMeter` | +1 (pchnięcie), +50 (zła wymiana), -3 / 200 ticków, 0..255 | - | `WT:204-205`, `T:4047`, `T:5446`, `common/KM_Defaults.pas:17` |
| `CELL_SIZE_PX` | 40 | px | skala slide | `common/KM_Defaults.pas:13` |
| `SLIDE_LOOKUP` | maks. 9 px (prosty), 7 px (przekątna) | px | `U:415-417` |
| `UNIT_OFF_X/Y` | -0,5 / -0,4 | kafle | offset sprite'a | `RU:188-189` |
| `UNIT_STILL_FRAMES` | (0,3,2,2,1,6,7,6,6) | indeks klatki | klatka stojąca/start | `RU:181` |
| dozwolony krok | `KMLength(prev,next) <= 1.5` | kafle | walidacja | `WT:1297` |

## Q5 Internal: stan akcji, kolejność aktualizacji

### Pola stanu `TKMUnitActionWalkTo` zapisywane w grze (`WT:1329-1354`, ładowanie `WT:272-296`)

`fWalkFrom`, `fWalkTo`, `fNewWalkTo` (punkty), `fDistance` (Single), `fTargetUnit`/`fTargetHouse` (UID, odtwarzane w `SyncLoad`), `fPass`, `fDoesWalking`, `fWaitingOnStep`, `fDestBlocked`, `fDoExchange`, `fInteractionCount` (Integer), `fLastSideStepNodePos` (Integer), `fInteractionStatus`, `fAvoidLockedAsMovementCost`, `fVertexOccupied` (punkt), lista węzłów `fNodeList` i `fNodePos`. Pola bazowe akcji: typ akcji, `Locked`, `StepDone`. Stan jednostki istotny dla chodu: `PositionF` (Single x2), `PositionRound`, `PositionPrev`, `PositionNext`, `Direction`, `AnimStep`, `IsExchanging`, `fTicker`, `fLastTimeTrySetActionWalk`. Siatka: `IsUnit`, `IsVertexUnit`, `JamMeter` na kaflu (`T:5259`). Pola tylko debug: `fExplanation`, logi.

### Kolejność aktualizacji (wpływa na wynik)

- **Observable (w grze wieloosobowej/replay)** W ticku: `gHands.UpdateState` -> ręce w kolejności indeksów `0..Count-1`, potem zwierzęta (`PlayerAnimals`) (`hands/KM_HandsCollection.pas:1249-1256`). W ręce: najpierw `UnitGroups.UpdateState`, potem jednostki (`inherited`), potem domy, AI (`hands/KM_Hand.pas:2107-2123`). W kolekcji jednostek ręki: indeksy **od końca do początku** (`Count-1 downto 0`), czyli nowsze jednostki idą pierwsze (`units/KM_UnitsCollection.pas:360-365`).
- **Observable** Skutek: gdy dwie jednostki chcą w tym samym ticku wejść na ten sam wolny kafel, wygrywa ta, która jest wcześniej w tej kolejności (ręka o niższym indeksie, w jej obrębie jednostka dodana później), bo `Walk` rezerwuje kafel natychmiast (`WT:1303`); druga zobaczy `HasUnit` i wejdzie w interakcję. Warunek `fDoesWalking` przy zamianie zależy od tego, czy przeciwnik już się dziś zaktualizował (flaga zerowana na początku jego `Execute`, `WT:1155`).
- **Internal** Losowość chodu używa globalnego `KaMRandom` (wybór kroku bocznego `T:4078`, `GetOutOfTheWay` `T:4034`); kolejność wywołań wpływa więc na sekwencję RNG.
- **Internal** `UpdateVisualState` jednostki jest wywoływane zaraz po jej `UpdateState` (`KM_UnitsCollection.pas:363-364`).
- **Internal** `UpdateState` jednostki: licznik, głód, widoczność, kontrola przechodności `PositionNext`, `SetPositionRoundByPosF`, `fAction.Execute`, wynik (`Continues`/`Aborted`/`Done`), potem `fTask.Execute` w tym samym ticku (`U:2560-2683`). Czyli nowa akcja chodu stworzona przez zadanie wykona pierwszy `Execute` dopiero w następnym ticku (opóźnienie startu o 1 tick).

## Nie ustalono / do weryfikacji

- Liczba klatek pętli chodu (`uaWalk`) i zależność od 10 ticków na kafel: dane z `unit.dat` (binarne), zob. `sprites-units.md`.
- Zweryfikowane: `Speed` w `RU:602` to `GetSpeed` = `Speed/240` (`RU:89`, `RU:436-440`). Akcja `Fight` jest tworzona jako `Locked=True` (`units/actions/KM_UnitActionFight.pas:66`), więc walczący blokujący nie jest pchany ani wymieniany; WalkTo obchodzi go jak zajętego robotnika (rozwiązanie Avoid, Q2 pkt 6).
- Algorytm pathfindingu i `Route_MakeAvoid` - inny agent.
- Zachowanie `UnitActionSteer` zwierząt - poza zakresem.

## Uzupełnienia (sesja 12)

### L2 Czy `SmoothDiagSideStep` jest wołane

**Tak, jest wołane.** `unit-walk.md` ma rację; zdanie "martwy kod" w `pathfinding.md` Q2 "Po zbudowaniu trasy" jest błędne (Grep po `src` daje jedno wywołanie).

| Fakt | Tag | Źródło |
|---|---|---|
| Wywołanie: `if not fDoExchange then SmoothDiagSideStep;` w `Execute`, wewnątrz bloku "jednostka dotarła na kafel" (`KMSamePointF(PositionF, węzeł, speed/2)`), po sprawdzeniu końca trasy i po pominięciu zdublowanego węzła, **przed** ustaleniem kierunku, `CheckForObstacle` i `DoUnitInteraction`. Czyli przy każdym rozpoczęciu kroku, a także w każdym ticku oczekiwania na wolny kafel (jednostka stoi na węźle, blok powtarza się) | Internal | `WT:1179, 1242-1243, 1307` |
| Warunek 1: istnieje węzeł `+2` (`fNodePos+2 <= Count-1`) | Observable | `WT:427` |
| Warunek 2: A=węzeł[pos], B=węzeł[pos+1], C=węzeł[pos+2]; A i C leżą w jednej kolumnie (`A.X=C.X`, `|A.Y-C.Y|=2`) i B ma inne X **albo** w jednym wierszu (`A.Y=C.Y`, `|A.X-C.X|=2`) i B ma inne Y, czyli B to "uskok" po przekątnej wokół środka | Observable | `WT:433-441` |
| Kandydat = środek odcinka A-C (`(A.X,B.Y)` lub `(B.X,A.Y)`). Zamiana B := kandydat, gdy `fPass` (nie `GetEffectivePassability`) jest w `Passability` kafla **i** `not HasUnit(kandydat)`. Nie sprawdza `CanWalkDiagonally` ani blokad (kroki ortogonalne) | Observable | `WT:443-449` |
| Efekt w grze: po uskoku wokół jednostki (`ChangeStepTo`, L3) trasa wraca do prostej linii, gdy tylko kafel zniknie z jednostką. Zwykły A* na pustym terenie takiego uskoku nie tworzy (28 > 20), więc to wygładzanie dotyczy wyłącznie tras zmienionych w marszu | Observable | `WT:419-426` |

### L3 `ChangeStepTo` przy kroku bocznym i uniku

Wywołania `ChangeStepTo`: tylko dwa, unik z wymianą (`IntSolutionDodge`, `WT:893`) i krok boczny (`IntSolutionSideStep`, `WT:985`). Inne zmiany trasy (Avoid, przeliczenie) budują nową listę.

| Fakt | Tag | Źródło |
|---|---|---|
| Reguła: jeśli istnieje węzeł `+2` i `aPos.GetLengthDiag(węzeł[pos+2]) < 1.5` (czyli aPos sąsiaduje z nim, także po przekątnej), **węzeł[pos+1] jest zastępowany** przez aPos (trasa omija zablokowany kafel); w przeciwnym razie aPos jest **wstawiany** przed węzeł[pos+1] (`Insert(pos+1)`), a stary następny kafel zostaje kolejnym krokiem. Kierunek jednostki: natychmiast `KMGetDirection(PositionNext, aPos)` | Internal/Observable (jednostka obraca się twarzą do kafla bocznego od razu) | `WT:404-412` |
| Ciągłość trasy (brak skoku > 1,5): **gwarantowana z konstrukcji kandydata**. Krok boczny: `FindSideStepPosition(Position, blokujący, węzeł[pos+2] lub 0,0, ...)` zwraca kafle (a) sąsiednie (8) względem `Position`, (b) w odległości `GetLengthDiag <= 1` od kafla blokującego (czyli ortogonalnie z nim sąsiednie; blokujący stoi na węźle[pos+1], `IntSolutionSideStep(opponent.Position)`), (c) przechodnie dla `GetEffectivePassability`, `CanWalkDiagonally`, `TileLock in [tlNone,tlFenced]` i **bez jednostki**. Zatem aPos sąsiaduje z `Position` i ze starym węzłem[pos+1], więc `Insert` zawsze daje ciągłą trasę `Position -> aPos -> stary następny -> ...` | Observable (jednostka robi krok w bok, potem wraca na trasę) | `WT:975-985`, `T:4051-4085`, `WT:1073` |
| Wybór kafla: lista "najlepszych" = kandydaci sąsiadujący (<1,5) z węzłem `+2`; losowy element (`GetRandom`, RNG gry). Jeśli brak najlepszych: gdy `aOnlyTakeBest` (= ostatni krok boczny był mniej niż 2 węzły temu: `fNodePos - fLastSideStepNodePos < 2`) **brak kroku**, w przeciwnym razie losowy z wszystkich kandydatów (wtedy aPos nie sąsiaduje z `+2` i następuje `Insert`). Bez węzła `+2` lista najlepszych jest pusta (trzeci argument = 0,0), więc przy `fNodePos - fLastSideStepNodePos >= 2` wybierany jest losowy kandydat i wstawiany | Observable | `T:4071-4080`, `WT:975-978` |
| Warunki podjęcia kroku bocznego: licznik kolizji `>= SIDESTEP_TIMEOUT=10`, nie w trakcie wymiany, blokujący nie stoi na `fWalkTo`, i co `SIDESTEP_FREQ=15` ticków od progu (`CheckInteractionFreq`); wariant "prawdziwa przeszkoda" (kafel nieprzechodni) wymusza próbę zawsze (timeout podany jako próg) | Observable | `WT:130, 970-972, 586-591` |
| Po zmianie trasy `DoUnitInteraction` zwraca `False` i `Execute` kończy się w tym ticku **bez ruchu**; krok w bok zaczyna się w następnym ticku. W następnym ticku `SmoothDiagSideStep` (L2) może od razu cofnąć uskok, jeśli blokujący już zniknął z węzła | Observable | `WT:1071-1073, 1289-1290, 1243` |
| Unik z wymianą (`IntSolutionDodge`): kandydat = kafel `Position + kierunek poprzedni/następny względem kierunku do węzła[pos+1]` (czyli dwa kafle przylegające do kierunku marszu, ukośne dla kroku prostego i ortogonalne dla przekątnego); stoi na nim jednostka idąca (`WalkTo`, nie w wymianie, nie w ruchu), której następny-następny punkt to nasz kafel (chce się z nami zamienić), wierzchołek wolny przy kroku ukośnym. Kandydat zawsze sąsiaduje z węzłem[pos+1] (±1 kierunek), więc `Replace/Insert` jest ciągłe. Wykonuje się wymiana (`fDoExchange=True`, przeciwnik też), a `ChangeStepTo(tempPos)` kieruje nas na jego kafel | Observable | `WT:862-895` |
| Brak ochrony przed degeneracją: gdyby `aPos` = węzeł[pos+1] (duplikat), `Execute` pomija go (`Inc(fNodePos)`) | Internal | `WT:1235-1239` |

### L4 Pierwsza zmiana pozycji (a) chód z zadania, (b) SEND_GROUP, (c) zwierzę po LockedStay(10)

Numeracja: tick 1 = pierwszy `UpdateState` gry. "Zmiana pozycji" = pierwsza zmiana `PositionF` (sprite zaczyna się przesuwać). Zmiana zaokrąglonego kafla `Position` następuje później: `SetPositionRoundByPosF` wybiera `PositionNext`, gdy `|Next-PosF|² <= |Prev-PosF|²`, czyli po `k >= StepsPerTile/2` tickach ruchu (remis idzie do Next) (`U:1755-1763`). Rezerwacja kafla `PositionNext` (`Walk`) następuje w tym samym `Execute`, co pierwszy ruch (`WT:1303`).

| Przypadek | Tick pierwszego ruchu `PositionF` | Uzasadnienie | Tag | Źródło |
|---|---|---|---|---|
| (a) chód utworzony przez zadanie (`fTask.Execute` woła `SetActionWalk...`) w ticku T | **T+1** | trasa liczona w konstruktorze akcji (`AssembleTheRoute`) w ticku T, w `UpdateState` zadanie wykonuje się **po** `fAction.Execute`, więc nowa akcja ma pierwszy `Execute` w następnym ticku. Pierwszy `Execute`: jednostka stoi na węźle 0 (test "dotarła" prawdziwy), `Inc(fNodePos)`, `Walk`, w tym samym wywołaniu `PositionF += 1/StepsPerTile` (lub `1/StepsPerTileDiag`, bez dodatkowego ticku na przekątną). Zakończenie `Stay`/innej akcji i start chodu zadania w tym samym ticku T (zadanie wykonuje się w tym samym `UpdateState`) nie dodaje opóźnienia. Jeśli zadanie tworzone jest dopiero w pierwszym `Execute` zadania po jego utworzeniu (np. nowe zadanie z poziomu `UpdateState` podklasy), dochodzi do tego tick opóźnienia zadania, czego tu nie badano (unverified) | Observable | `U:2652-2678`, `WT:196-213, 1179-1186, 1294-1323` |
| (b) członek grupy po `SEND_GROUP` z misji | **tick 1** (jeśli `loc <> Position`; dla strzelców zawsze) | rozkaz jest wydawany po wczytaniu misji, przed tickiem 1 (`Group.OrderWalk(Target, True, wtokMissionScript, Dir)`), ustawia `fNextOrder`. W `TKMUnitWarrior.UpdateState` `TakeNextOrder` jest **przed** `inherited UpdateState`, więc `SetActionWalkToSpot` tworzy akcję i ta sama aktualizacja wywołuje jej pierwszy `Execute`: ruch w ticku 1. Tak samo każdy rozkaz marszu wydany przed ticku `UpdateState` jednostki w tym ticku (np. komenda gracza) idzie z ruchem w tym samym ticku. Uwaga: `UpdateState` jednostki wywołuje też `UpdateOrderTargets`, wcześniejsze kontrole stanu itd.; nie badano, czy w ticku 1 któraś z nich wychodzi wcześniej (unverified). Wariant: gdy bieżąca akcja nie daje się przerwać (`CanBeInterrupted`), rozkaz czeka. Wariant: jeśli akcja to już `WalkTo`, tylko `ChangeWalkTo` (bez nowej akcji) | Observable | `mission\KM_MissionScript_Standard.pas:161-166`, `units\KM_UnitWarrior.pas:888-927, 1098-1120` |
| (c) zwierzę po `LockedStay(10)` | **tick 11** dla pierwszego kroku prostego, **tick 12** dla pierwszego kroku po przekątnej (zwierzę stworzone przed ticku 1) | `LockedStay(10)` ustawiany w konstruktorze zwierzęcia (`U:1274-1275`). `Stay.Execute` zmniejsza licznik i zwraca `Done` przy 10. wywołaniu (tick 10); w tym samym `UpdateState` `TKMUnitAnimal` tworzy `Steer` (`U:1098-1121`), ale go nie wykonuje; pierwszy `Execute` Steera w ticku 11: `firstStep`, `ChooseNextStep`, krok prosty rusza w tym samym wywołaniu (`SK:188-209`), krok ukośny kończy się `Exit` bez ruchu (L5) | Observable | `units\actions\KM_UnitActionStay.pas:97-122`, `units\KM_Units.pas:1098-1121, 1274-1275`, `units\actions\KM_UnitActionSteer.pas:144-209` |

Dodatkowo: zwierzęta aktualizują się po wszystkich rękach (`simulation.md`, sekcja kolejności), więc w jednym ticku wygrywają o kafel z ręką `HAND_ANIMAL` ostatnie. `SK` = `units\actions\KM_UnitActionSteer.pas`.

### L5 Steer: długość kroku i koszt wejścia na przekątną

(Zwierzęta chodzą `Steer`, patrz też [unit-animal-movement.md](unit-animal-movement.md).)

| Fakt | Tag | Źródło |
|---|---|---|
| Krok to dokładnie to samo co w `WalkTo`: `distance = GetEffectiveWalkSpeed(isDiag)` = `1/StepsPerTile` (prosto) lub `1/StepsPerTileDiag` (po przekątnej) **na osi**, `StepsPerTile = Round(1/Speed)`, `StepsPerTileDiag = Round(1,41/Speed)`, `Speed = dat.Speed/240`. Ruch ograniczony `Min(distance, |pozostało|)` na każdej osi, więc dojście jest dokładne | Observable | `SK:198-206`, `WT:1313-1321`, `res\KM_ResUnits.pas:446-461, 602-603` |
| Test "dotarł" używa zawsze tolerancji prostego kroku/2 (`GetEffectiveWalkSpeed(False)/2`) | Internal | `SK:153-154` |
| **Wejście na kafel ukośny kosztuje jeden dodatkowy tick** (tylko w `Steer`): w ticku dotarcia na kafel `ChooseNextStep` wybiera cel, `Walk` rezerwuje kafel, ustawia się kierunek, a gdy krok jest ukośny `Exit(arActContinues)` **bez ruchu**; wierzchołek (`IncVertex`) i pierwszy ruch są w następnym ticku. Krok prosty rusza w tym samym wywołaniu co dotarcie | Observable | `SK:176-196` |
| Ticki na kafel (Steer): prosto = `StepsPerTile`; po przekątnej = `StepsPerTileDiag + 1`. Przykład `Speed=0,1` (`unit.dat` 24): 10 i `Round(14,1)+1 = 15`. W `WalkTo` krok ukośny kosztuje `StepsPerTileDiag` (bez +1), bo blok dotarcia nie wychodzi po wyborze kroku | Observable | `SK:184-185` vs `WT:1294-1323` |
| Jeśli wierzchołek zajęty przez inną jednostkę (`not VertexUsageCompatible`), `Steer` czeka tick po ticku (`Exit(arActContinues)`, bez ruchu) | Observable | `SK:188-193` |
| Kierunek zwierzęcia ustawiany natychmiast po wyborze celu (`KMGetDirection(Prev, Next)`), w ticku dotarcia | Observable | `SK:179` |
| Uwaga: komentarz w tym kodzie (`SK:181-183`) wskazuje na poprawkę odbiegającą od typowego Remake (zwolnienie i ponowne zajęcie wierzchołka w jednym `Execute`); wartość "+1 tick" dotyczy tej wersji referencyjnej, zamrożonej wersji Remake'a nie sprawdzono (unverified) | Internal | `SK:181-185` |

Wartości `Speed` zwierząt nadal z `units.dat` (poza zakresem).
