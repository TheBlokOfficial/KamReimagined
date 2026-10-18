# KaM Remake: symulacja i silnik

Referencja: commit `c24539f`, rewizja gry 16413, protokół sieciowy 16300. Ścieżki względne do `src\` repo KaM Remake. Analiza polegała wyłącznie na czytaniu kodu.

## 6 faktów najważniejszych dla naszego silnika
1. **Stały tick 10 Hz (100 ms).** Prędkość gry zmienia tylko interwał w czasie rzeczywistym (`SpeedPace / speed`). Przy opóźnieniu gra nadrabia do 100 ticków na aktualizację (`game\KM_Game.pas:1907, 2921-2929`; `KM_Main.pas:147, 593`; `common\KM_Defaults.pas:36`). Czas gry wszędzie liczy się w tickach: głód, pokój (`Peacetime*600`), autozapisy.
2. **Lockstep, przez sieć idą tylko komendy.** Symulacja musi być bit-identyczna na każdej maszynie. Gra ma jeden globalny RNG Park-Miller, a replaye i kontrole MP zależą od dokładnej kolejności i liczby jego wywołań (`utils\KM_CommonUtils.pas:1425-1558`).
3. **Symulacja jest na floatach, nie na fixed-point.** `TKMPointF = Single` (`common\KM_Points.pas:24`) obejmuje pozycje, prędkości, pociski i koszty ofert logistyki. RNG liczy w 80-bitowym `Extended`. Determinizm zapewnia wymuszenie słowa sterującego x87 `$133F` przed każdym tickiem (`KM_Main.pas:589`; `KM_Game.pas:3239`). **U nas: int/fixed-point.**
4. **Encje to obiekty na stercie.** Odwołania idą przez surowe wskaźniki z ręcznym ref-countingiem, a obiekt znika dopiero przy liczniku 0. Każda encja ma też 24-bitowy UID używany w komendach, zapisach i skryptach (`common\KM_Entity.pas`; `hands\KM_HandEntity.pas:48-265`; `game\misc\KM_GameUIDTracker.pas:51-64`).
5. **Ścisła kolejność aktualizacji, iteracja po indeksie.** Szczegóły w §3. Jednostki i budynki są przechodzone od ostatniego indeksu (`units\KM_UnitsCollection.pas:360`).
6. **Render czyta obiekty symulacji bezpośrednio, w tym samym wątku.** Wizualną interpolację jednostek robi `TKMUnitVisual` ze snapshotami prev/curr. Render to OpenGL 1.x w trybie natychmiastowym; VBO tylko dla terenu.

## 1. Determinizm
- **Tick:** `fGameTickInterval := 100` (`KM_Main.pas:147`), przeliczany jako `SpeedPace / fSpeedActual` (`KM_Game.pas:1907-1912`). Ticki liczone od 1 (`IncTick`, :2968).
- **RNG:** Park-Miller „minimal standard” (A = 16807, M = 2^31−1, metoda Schrage), ziarno w globalnym `fKamSeed` (`KM_CommonUtils.pas:1423-1451`).
  - `KaMRandom(aMax) = Trunc(seed/M * aMax)`, liczone w Extended (:1486).
  - `KaMRandomS1(x) = KaMRandom(Round(x*10000))/10000` (:1551).
  - `KaMRandomS2(x) = KaMRandom(Round(x*20000)+1)/10000 - x` (:1540).
  - `Round` w Delphi to zaokrąglanie bankierskie.
  - Generator map losowych ma osobny xorshift (`terrain\KM_RMGUtils.pas:300`).
- **Ziarno:** host losuje je w lobby przez `RandomRange(1, 2^31-2)` (`net\KM_Networking.pas:1008`), ustawia `SetSeed` (`KM_Game.pas:774`). Ładowanie mapy idzie na ziarnie 4 (:434). Ziarno trafia do zapisu (:2159, 2634).
- **Zużycie RNG jest częścią protokołu:**
  - Każdy tick zużywa jedną wartość jako „random check” MP (`KM_GameInputProcess_Multi.pas:449`).
  - SP robi to samo, żeby replaye MP dało się odtwarzać w SP (`KM_GameInputProcess_Single.pas:43, 91`).
  - Każda zapisana komenda zużywa jeszcze jedną wartość (`KM_GameInputProcess.pas:1564`).
  - Kod dźwięków pilnuje, by użycie RNG nie zależało od mgły wojny (`units\actions\KM_UnitActionFight.pas:167-171`).
- **Zabezpieczenia przed desynchronizacją:**
  - (a) Random check co 10 ticków (`tick mod 10 = 1`). Przy niezgodności rzucany jest wyjątek i wysyłany raport crasha (`KM_GameInputProcess_Multi.pas:323-358, 480-489`). Sprawdzany jest **tylko stan RNG, nie hash świata**, więc rozjazd, który nie dotyka RNG, przechodzi niezauważony.
  - (b) Replay sprawdza `Rand` przy każdej komendzie (`KM_GameInputProcess_Single.pas:55-79`).
  - (c) W MP `GetPointer`/`ReleasePointer` wolno wołać tylko w ticku (`AllowPointerOperations`, `hands\KM_HandEntity.pas:237`), więc UI nie zmodyfikuje symulacji.
  - (d) `DBG_RNG_SPY` loguje każde wywołanie RNG z miejscem wywołania (`game\misc\KM_RandomChecks.pas`).
  - (e) `DBG_AGGRESSIVE_REPLAYS` zapisuje pustą komendę w każdym ticku (`KM_Game.pas:3120`).

## 2. Multiplayer
- **Lockstep z buforem pierścieniowym komend:**
  - Parametry: `MAX_SCHEDULE=100`, `MIN_DELAY=2`, `MAX_DELAY=32`, opóźnienie strojone co 40 ticków (`KM_GameInputProcess_Multi.pas:10-13`).
  - Opóźnienie = `Ceil(speed * (maxRTT/200 + 1.2))` ticków (:276-285).
  - Komenda lokalna trafia do pierwszego niewysłanego slotu ≥ `tick+delay` (:207-252).
  - Wysyłane są paczki do `tick+delay` włącznie, także puste (:499-521).
- **Kiedy tick rusza:** dopiero gdy `CommandsReceived(tick+1)` przyszło od wszystkich niezerwanych graczy. W przeciwnym razie gra czeka, a po ~10 kolejnych oczekiwaniach pokazuje ekran oczekiwania (`KM_Game.pas:3259-3269`).
- **Kiedy komenda się wykonuje:** komendy ticku N wykonują się **na końcu ticku N, po aktualizacji świata** (`RunningTimer`, :3114). Komendy zerwanego gracza są honorowane do jego ostatniego wysłanego ticku (:455-475).
- **Komendy (GIP):** ok. 75 typów (`KM_GameInputProcess.pas:43-128`):
  - armia: karmienie, podział, łączenie, atak na jednostkę lub budynek, stop, formacja, marsz, szturm
  - zwolnienie jednostki
  - budowa: plany pól i budynków, usuwanie
  - ok. 30 komend budynków: naprawa, tryb dostaw, zamówienia, rynek, szkoła/koszary/ratusz, flagi magazynu, punkt drwala
  - dystrybucja towarów
  - gra: pauza, prędkość, autozapis, drużyny, skróty, sojusze, porażka
  - konsola skryptów i komendy debugowe
- **Szczegóły wykonania komend:**
  - Ładunek jest typowany (`TKMGameInputCommandParamType`, :137-150, 224-301).
  - Encje są wskazywane przez UID; `GetUnitByUID` to wyszukiwanie liniowe (`units\KM_UnitsCollection.pas:227`).
  - Komenda niesie `HandIndex`, a komenda dla cudzej ręki jest odrzucana, chyba że typ dopuszcza spectatora (:465-468).
  - Część komend jest blokowana w czasie pokoju lub po porażce (:219-232).
- **SP:** komendy wykonują się od razu, między tickami (`KM_GameInputProcess_Single.pas:28-34`).
- **Transport:**
  - TCP klient/serwer z dwoma backendami, ICS (Delphi) i LNet (FPC). UDP służy do wykrywania serwerów w LAN.
  - Serwer tylko przekazuje komunikaty (`NET_ADDRESS_OTHERS`, `KM_Networking.pas:1216-1222`).
  - Host uruchamia serwer w procesie (:262). Istnieje też serwer dedykowany i master-serwer.
  - Lobby, sloty i pokoje: `KM_NetRoom.pas`. Ok. 70 typów wiadomości (`net\KM_NetTypes.pas:63-138`): dołączanie, hasło, sloty, kolory, wybór mapy z transferem pliku, gotowość, reconnect, `mkResyncFromTick`, głosowania, czat, ping.
- **Replaye:**
  - Na starcie powstaje `.bas` (`KM_Game.pas:780-785`), a `.rpl` to zapisana kolejka `{Tick, Rand, komenda}` (`KM_GameInputProcess.pas:353-357, 1417-1440`).
  - Odtwarzanie = normalny tick + `ReplayTimer` (:3148-3229).
  - Przewijanie umożliwiają savepointy w pamięci (`game\KM_GameSavePoints.pas`).

## 3. Model encji
- **Hierarchia:**
  - Bazowa: `TKMEntity`(UID) → `TKMHandEntity`(właściciel, typ) → `TKMHandEntityPointer<T>`(licznik wskaźników).
  - Jednostki (`units\KM_Units.pas:82-353`):
    - `TKMUnit` → `TKMCivilUnit` → `TKMSettledUnit` → Citizen/Recruit
    - obok: `TKMUnitSerf`, `TKMUnitWorker`, `TKMUnitAnimal` → `TKMUnitFish`, `TKMUnitWarrior`
  - Budynki: `TKMHouseSketch` → `TKMHouse` → `TKMHouseWFlagPoint` (Barracks, TownHall, Woodcutters) oraz Tower, Store, Inn, School, Market, SwineStable, ArmorWorkshop.
  - `TKMUnitGroup` też jest encją wskaźnikową.
- **UID:** `(uid + 8765423) mod 16777213 + 1`. To deterministyczna sekwencja mieszcząca się w 24 bitach, więc UID nadaje się też na ID do pickingu kolorem (`KM_GameUIDTracker.pas:51-64`).
- **Cykl życia:** śmierć tylko ustawia flagi. Kolekcja usuwa obiekt, gdy `IsDead` i `PointerCount = 0` (`KM_UnitsCollection.pas:360-390`; `houses\KM_HouseCollection.pas:430-435`). Każdy posiadacz wskaźnika musi przed użyciem sprawdzić `IsDead`.
- **Warstwy zachowania jednostki** (`KM_Units.pas:2560-2683`):
  - **Akcja** to atomowy krok ticku: WalkTo, Stay/LockedStay, GoInOut, Fight, StormAttack, Steer, AbandonWalk. Zwraca Continues/Done/Aborted/CanNotStart (:21).
  - **Zadanie** to maszyna faz (`fPhase: byte`), która tworzy akcje; wykonuje się, gdy akcja się skończy (:50-79). Zadania: Mining, Deliver, Build×6, GoEat, GoHome, SelfTrain, Dismiss, Die, ThrowRock, AttackHouse, GoOutShowHungry.
  - **`UpdateState` klasy** wybiera nowe zadanie, gdy jednostka jest bezczynna.
  - Przykład: `TKMTaskMining.Execute` ma fazy 0–11+ (`units\tasks\KM_UnitTaskMining.pas:220-427`).
- **Budynki:** `TKMHouse.UpdateState` robi mało: tryb dostaw, komunikaty, dźwięk, animacja (`houses\KM_Houses.pas:2334-2392`). Produkcję napędza zadanie pracownika, które ustawia podstany animacji budynku.
- **Kolejność w ticku** (`KM_Game.pas:3101-3114`; `hands\KM_Hand.pas:2099-2135`):
  1. Scripting
  2. Terrain
  3. AIFields
  4. każda ręka po kolei: grupy → jednostki → budynki → FOW → konstrukcje i dostawy (tylko gdy `tick mod liczbaRąk = id`) → AI (co tick)
  5. zwierzęta
  6. pathfinding
  7. pociski
  8. wykonanie komend

## 4. Ekonomia
- **Dane i cykle pracy:**
  - Dane pochodzą z oryginalnych `houses.dat`, `unit.dat`, `mapelem.dat` oraz z `tiles.json`.
  - Cykle pracy są zahardkodowane per typ w `TKMUnitWorkPlan.FindPlan`. Przykład, górnik węgla: Work1×1, Work2×23, Work5×1 (`units\KM_UnitWorkPlan.pas:240-349`).
  - Odpoczynek = `WorkerRest*10` ticków (:250).
- **Pętla produkcji:**
  1. Pracownik wychodzi i zbiera (operacje na terenie: `CutCorn`, `FallTree`).
  2. Wraca i pobiera wejścia (`WareTakeFromIn`).
  3. Animuje pracę budynku.
  4. Oddaje wynik przez `WareAddToOut`, co tworzy ofertę w logistyce.
  5. Odpoczywa (`KM_UnitTaskMining.pas:339-425`).
  - Limity: `MAX_WARES_IN_HOUSE=5`, `MAX_WARES_OUT_WORKSHOP=5` (`KM_Defaults.pas:299`).
- **Logistyka** (`TKMDeliveries`, `hands\KM_HandLogistics.pas`):
  - Struktura: per towar tablice ofert i popytu oraz kolejka zadań tragarzy (:44-98).
  - Ważność popytu, rosnąco: zwykły < materiały dla budowniczych < jedzenie do karczmy < jedzenie dla żołnierzy < złoto do szkoły (:30-36). Popyt bywa jednorazowy albo stały (:24).
  - Przydział (`UpdateState`, :503-611):
    - Gdy zadań jest mniej niż wolnych tragarzy, pętla przechodzi po parach oferta×popyt, bierze najlepszą ofertę z kopca binarnego i przydziela najbliższego tragarza.
    - W przeciwnym razie każdy tragarz woła `AskForDelivery`.
  - Koszt oferty (:1492-1652):
    - podstawa: długość trasy (szybko: odległość w linii prostej po sprawdzeniu WalkConnect; dokładnie: A*)
    - heurystyki:
      - proporcje dystrybucji
      - losowy szum (KaMRandom)
      - kara za magazyn +1000
      - kara za ratusz powyżej 500 złota
      - kara za koszary powyżej 50 sztuk broni
      - preferencja dla prawie ukończonych budów
  - W trakcie dostawy tragarz sprawdza, czy nie ma lepszego popytu (`CheckForBetterDemand`, :1656).
- **Budowa** (`hands\KM_HandConstructions.pas`):
  - Listy: HouseList, HousePlanList, FieldworksList, RepairList.
  - Priorytet: naprawy > plany budynków > prace polowe > budynki.
  - Dopasowanie idzie zadanie→najlepszy pracownik albo odwrotnie, zależnie od tego, czego brakuje (:1389-1418).
  - Postęp budowy zużywa najpierw drewno, potem kamień (`fBuildingProgress/50/WoodCost`, `KM_Houses.pas:2404`).
- **Potrzeby:**
  - Kondycja maks. 2700, −1 co 10 ticków, czyli 45 minut życia (`KM_Defaults.pas:369-375`; `KM_Units.pas:2600-2608`).
  - Poniżej 360 jednostka jest głodna i szuka karczmy (`KM_Units.pas:421-457, 2050`).
  - Jedzenie przywraca: chleb 40%, kiełbasa 60%, wino 30%, ryba 50% maksimum (`KM_Defaults.pas:383-386`).
  - Żołnierzy karmią tragarze, którzy dostarczają jedzenie bezpośrednio do nich (`units\tasks\KM_UnitTaskDelivery.pas:517`).
  - Kondycja startowa to 0,6 ± 0,1, losowo (`KM_Units.pas:1263`).
- **Rekrutacja:**
  - Szkoła zużywa 1 złoto na obywatela, przez kolejkę szkolenia (`houses\KM_HouseSchool.pas:249-276`).
  - Koszary wyposażają rekrutów w broń (`EquipWarrior`, `KM_HouseBarracks.pas:344-385`).
  - Nowi żołnierze startują z 75% kondycji.

## 5. Pathfinding, ruch, teren
- **A\* na siatce:** `TKMPathFindingAStarNew` z kopcem binarnym. JPS i stary A* to alternatywy (`KM_Game.pas:449-455`).
  - Koszt oktylny: 10 prosto, 14 po przekątnej; heurystyka w tej samej metryce.
  - Kary: poza drogą +25, jednostka na kaflu +15, kafel zablokowany +200 (`pathfinding\KM_PathFinding.pas:274-322`).
  - Cache 12 tras oraz cache negatywny „omijaj zablokowane” (:10-17).
  - Tragarze mają osobny A* po drogach (`KM_PathFindingRoad.pas`).
- **Przechodniość:**
  - Zbiór flag per kafel: `tpWalk`, `WalkRoad`, `Build`, `MakeRoads`, `Fish`, `Crab`, `Wolf`, `Worker`, `Elevate`… (`KM_Defaults.pas:558-573`).
  - `WalkConnect` nadaje ID obszarów przez flood fill (wcWalk, wcRoad, wcFish, wcWork) do szybkiego testu osiągalności (`terrain\KM_TerrainWalkConnect.pas`).
  - `TileLock` oznacza blokady: budynek, kopanie, prace polowe (`KM_Defaults.pas:805`).
- **Rekord kafla** (`terrain\KM_TerrainTypes.pas:89-131`):
  - teren: wysokość, warstwa bazowa + 3 warstwy, obiekt, wiek drzewa/pola
  - stan: TileLock, JamMeter, właściciel
  - zajętość: `IsUnit` (jedna jednostka na kafel), `IsVertexUnit` (blokuje przejście po przekątnej)
  - pochodne: przechodniość, WalkConnect
  - Maksymalny rozmiar mapy to 256×256.
- **Ruch:**
  - Jednostka rezerwuje następny kafel i przesuwa się między środkami kafli. Prędkość = `1/StepsPerTile` kafla na tick, zależnie od typu jednostki (`res\KM_ResUnits.pas:443-462`; `units\actions\KM_UnitActionWalkTo.pas:1147-1326`).
  - Interakcje eskalują z czasem: zamiana miejscami → odepchnięcie bezczynnego → unik → objazd → krok w bok → czekanie (timeouty :124-131, logika :1012-1080).
  - Flaga `Locked` na akcji oznacza, że jednostki nie można odepchnąć.
- **NavMesh:** używa go tylko AI (pozycjonowanie armii, obrona, wpływy).
- **Mgła wojny** (`game\KM_FogOfWar.pas:56-57, 148-218`; `KM_Defaults.pas:531-535`):
  - Bajt per kafel per ręka.
  - Progi: 255 = widoczne, zanik o 12, minimum dla odkrytego 80, próg renderu 160.
  - Do rysowania osobna tablica `RenderRevelation`.
  - Aktualizacja przy ruchu jednostek albo co 10 ticków przy dynamicznym FOW.
- **Aktualizacja terenu:** co tick obsługiwany jest co 200. kafel (`TERRAIN_PACE`): wzrost zboża, wina i drzew, zanik JamMeter. Do tego padające drzewa (`terrain\KM_Terrain.pas:5410+`).

## 6. Walka i wojsko
- **Grupy** (`units\KM_UnitGroupTypes.pas:21-27`):
  - Zawartość: członkowie, lista napastników (cele łuczników w pierwszej kolejności), `UnitsPerRow`, ostatni rozkaz (`goWalkTo`, `goAttackHouse`, `goAttackUnit`, `goStorm`).
  - Sloty formacji liczy `GetPositionInGroup2` (`utils\KM_CommonUtils.pas:618`).
  - `UpdateState` (`units\KM_UnitGroup.pas:2258-2286`): walka co 5 ticków, wykonanie rozkazu co 7, plus głód.
- **Wojownicy:**
  - Wrogów szukają na każdym kroku marszu (`CheckForEnemy`, `UnitsHitTestWithinRad`, `units\KM_UnitWarrior.pas:660-718`).
  - **Wręcz:** w kroku animacji 5 trafienie, jeśli `(Attack[+AttackHorse]) div Defence >= Random(101)`; trafienie zabiera 1 HP (`KM_UnitActionFight.pas:289-312`).
  - **Dystans:** po opóźnieniu celowania leci pocisk (`KM_Projectiles.pas`).
    - Lot: balistyka na floatach z losowym rozrzutem; po dolocie test trafienia na kaflu celu.
    - Wynik: szansa maleje z odległością, obrażenia/obrona to kolejny rzut. Kamienie z wież zabijają od razu (:281-341).
  - Regeneracja: 1 HP co 100 ticków.
- **AI:**
  - Klasyczne: `TKMayor` (miasto) i `TKMGeneral` (armia).
  - Nowe: `TKMCityManagement`, `TKMArmyManagement`, Eye, Supervisor, planer i budowniczy miasta (`ai\newAI\`); korzysta z navmesh i map wpływów.
  - Wybierane per ręka (`ai\KM_AI.pas:548-585`).
  - AI działa w ticku na każdym kliencie i woła metody encji bezpośrednio, z pominięciem GIP.

## 7. Render
- **API:** OpenGL 1.x (dglOpenGL), rzut 2D przez `glOrtho` (`render\KM_Render.pas:199-210`).
  - Sprite'y rysowane w trybie natychmiastowym (`glBegin(GL_QUADS)`). Kolor drużyny to drugi quad z maską, barwiony kolorem gracza (`render\KM_RenderPool.pas:1195-1238`).
  - Teren rysowany przez VBO, gdy dostępny jest GL 1.5 (`render\KM_RenderTerrain.pas:14, 159-229`).
- **Kolejność klatki** (`KM_RenderPool.pas:285-365`):
  1. Baza terenu: kafle, woda, warstwy, nakładki, oświetlenie, cienie (test głębi dla cieni wzgórz, :1240-1266).
  2. Płoty i plany.
  3. Zbieranie sprite'ów: obiekty terenu, jednostki i budynki (`gHands.Paint(rect, tickLag)`), pociski, alerty.
  4. **Stabilne sortowanie przez scalanie po Feet.Y** (algorytm malarza; quicksort odrzucono przez migotanie, :1997-2086).
  5. Nakładka FOW.
  6. UI.
  - Sprite jest pomijany, gdy revelation wierzchołka ≤ `FOG_OF_WAR_MIN`.
- **Interpolacja:** `tickLag = 1 - czasOdTicku/interwał` (`KM_Game.pas:1539-1547`).
  - `TKMUnitVisual` trzyma snapshoty PrevPrev/Prev/Curr i interpoluje pozycję i ślizg; klatki animacji też, gdy są spójne (`KM_UnitVisual.pas:90-175`).
  - Budynki i teren nie są interpolowane.
- **Wątki:** pętla jest jednowątkowa, tick ma priorytet nad renderem. Na osobny wątek trafia tylko zapis plików.

## 8. Skrypty
- **Kompilacja:** PascalScript (`TPSExec`) kompilowany przy ładowaniu misji (`scripting\KM_Scripting.pas:218, 1145`).
- **API:** ok. 174 Actions, 240 States, 64 Utils i ok. 50 zdarzeń (`ProcTick`, `ProcHouseBuilt`, `ProcUnitDied`, `ProcWareProduced`, `ProcGroupOrder*`, `ProcPlayerDefeated`…; `KM_ScriptingEvents.pas:57-139`).
- **Wpięcie w tick:** `fScripting.UpdateState` idzie jako pierwszy w ticku (`KM_Game.pas:3101`).
  - Zdarzenia są wołane synchronicznie z kodu symulacji (np. `KM_UnitTaskMining.pas:419`).
  - Akcje modyfikują symulację bezpośrednio.
- **Encje w skryptach:** widoczne jako UID, z 16-elementowym cache UID→wskaźnik (`KM_ScriptingIdCache.pas`). Losowość skryptów korzysta z globalnego strumienia RNG.
- **Zapis:** źródło skryptu i jego zmienne globalne trafiają do zapisu gry (`KM_Scripting.pas:2029-2050`). Komendy konsoli idą przez GIP.

## 9. Zapis i odczyt
- **Format:** `TKMemoryStream` z markerami sekcji. `PlaceMarker` zapisuje marker, `CheckMarker` sprawdza go przy odczycie (`common\KM_CommonClasses.pas:1475-1491`).
- **Układ** (`KM_Game.pas:2042-2191`):
  - nagłówek bez kompresji: GameInfo, opcje, minimapa w SP
  - treść w zlib: UID tracker, ziarno, teren, painter, ręce (wszystkie encje), AI fields, cache pathfindingu, pociski, skrypt, dane zasobów
- **Odczyt dwuprzebiegowy** (`KM_Units.pas:1393-1406, 2537-2538`):
  - najpierw `Load`, potem `SyncLoad`
  - wskaźniki zapisywane jako UID i rozwiązywane w `SyncLoad`
  - `TKMUnitVisual` odtwarzany na nowo
- **Wersjonowanie:** praktycznie brak. `GameInfo.Version` musi równać się `GAME_REVISION` (`game\KM_GameInfo.pas:161-188`), migracji nie ma.
- **Savepointy:** skompresowane snapshoty w pamięci, służą do przewijania (`KM_Game.pas:2719-2754`).

## Wnioski dla Reimagined
| Remake | Reimagined |
|---|---|
| Floaty + słowo sterujące x87 | Int/fixed-point w stanie symulacji |
| Globalny RNG, RNG-only checks | Jawny strumień RNG (Park-Miller dla zgodności liczb) + **pełny hash stanu** co N ticków |
| Surowe wskaźniki + ref-counting | **Uchwyty generacyjne** (indeks + generacja), UID do komend i zapisów |
| Render czyta żywe obiekty | Render dostaje **snapshot/widok** stanu (prev/curr) |
| Zapis bez wersji | Wersjonowany schemat zapisu |
| Tick 10 Hz, ustalona kolejność | **Zachowujemy** (wierność czasów i zachowań) |
| Komendy wykonywane na końcu ticku | **Zachowujemy** jako regułę kolejki komend |
