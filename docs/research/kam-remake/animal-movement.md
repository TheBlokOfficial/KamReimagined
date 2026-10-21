# Ruch zwierząt w KaM Remake

Repo referencyjne: `D:\Projekty\kam_remake_ref\src` (ścieżki `path:line` poniżej są względem `src`).
Zakres: `animal` = `utWolf..utDuck` (wilk, ryba, wąż wodny, rozgwiazda, krab, kwiat wodny, liść wodny, kaczka),
`ANIMAL_MIN = utWolf`, `ANIMAL_MAX = utDuck` (`common/KM_Defaults.pas:647-648`). Przechodniość `walk/wolf/fish/crab`
i `WalkConnect`: `unit-placement.md`; stadia ryby w renderze: `unit-render.md`. Tu tego nie powtarzam.

## Streszczenie (najważniejsze)

- **Observable.** Zwierzę nie ma „celu", „postoju" ani „odpoczynku". Po 10 tickach bezruchu po stworzeniu błądzi kafel po kaflu
  w nieskończoność (akcja Steer), bez limitu czasu. Wszystkie gatunki robią to samo; różni je tylko typ przechodniości
  i prędkość z `units.dat`.
- **Observable.** Zwierzęta nie atakują, nie uciekają, nie reagują na ludzi. Dla `CheckAlliance` zwierzę jest zawsze sojusznikiem.
- **Observable.** Ryby nie łączą się ani nie dzielą w ławice. `fishCount` zmienia się tylko przy łowieniu (−1), skryptem i w edytorze.
- **Observable.** Zwierzę, które nie ma gdzie wejść (wszystkie 8 sąsiadów zablokowanych) czeka >200 ticków, po czym albo rusza
  dalej, albo ginie bez animacji.

## Q1 Cykl decyzji zwierzęcia

### Stan po stworzeniu
| Fakt | Opis | Źródło | Tag |
|---|---|---|---|
| Tworzenie | Zwierzęta należą do wspólnej „ręki" `HAND_ANIMAL = -2`, dodawane przez `PlayerAnimals.AddUnit` z autoplacement, kierunek początkowy `dirS` | `hands/KM_Hand.pas:304-308`, `hands/KM_HandTypes.pas:30` | Internal |
| Autoplacement | Jeśli kafel startowy nie pasuje, szuka sąsiedniego miejsca dla danego typu (`FindPlaceForUnit`); brak miejsca = zwierzę nie powstaje | `units/KM_UnitsCollection.pas:98-112` | Observable |
| Początkowy postój | Przez **10 ticków** zwierzę stoi: `SetActionLockedStay(10, uaWalk)`, akcja *Locked* (nie można go odepchnąć), klatka bezruchu `UNIT_STILL_FRAMES[dir]` | `units/KM_Units.pas:1273-1277`, `1831-1841` | Observable |
| Po postoju | `UpdateState`: akcja skończona -> test „czy utknęło" -> `SetActionSteer` | `units/KM_Units.pas:1098-1121` | Observable |
| Skąd się biorą | Tylko z mapy (`ctSetUnit` dla typów zwierząt, niezależnie od gracza), z edytora, ze skryptu. **Brak respawnu i rozmnażania** | `mission/KM_MissionScript_Standard.pas:408-417`, `scripting/KM_ScriptingActions.pas:1982` | Observable |
| Aktualizacja | Co tick, **po** wszystkich graczach: `PlayerAnimals.UpdateState` po pętli rąk. Zwierzęta nie mają AI | `hands/KM_HandsCollection.pas:1249-1256` | Internal |

### Wybór celu
**Nie ma celu.** Brak promienia, liczby prób, czasu postoju między ruchami. Zwierzę wybiera tylko *następny sąsiedni kafel*
(Q2). `TKMUnitAnimal.UpdateState` nie używa `TKMUnitActionStay` poza początkowymi 10 tickami
(`units/KM_Units.pas:1082-1125`), a `TKMUnitActionWalkTo` ma `Assert`, że nie jest używany dla zwierząt
(`units/actions/KM_UnitActionWalkTo.pas:156`). **Observable.**

### Test „utknęło" (po postoju i po przerwaniu Steera)
Zwierzę **ginie** (`Kill(HAND_NONE, True, False)`), jeśli spełnione jest któreś z:
1. Jego kafel nie ma już przechodniości `DesiredPassability` (`units/KM_Units.pas:1114`).
2. `CheckAnimalIsStuck`: żaden z 8 sąsiadów nie jest jednocześnie: w mapie, osiągalny `CanWalkDiagonally`, bez jednostki
   (`IsUnit = nil`) i z potrzebną przechodniością (`terrain/KM_Terrain.pas:3946-3958`). Test **nie** patrzy na wierzchołki
   diagonali, więc może być łagodniejszy niż `CanStepTo`. **Observable.**

Test wykonuje się **tylko** gdy akcja się skończyła, czyli raz po 10 tickach startowych i po przerwaniu Steera z powodu
zakleszczenia (>200 ticków). Zwierzę w ruchu nie jest sprawdzane: jeśli pod nim wyrośnie dom lub pole, idzie dalej i ginie
dopiero przy ewentualnym zakleszczeniu. **Observable** (wniosek z kodu, `units/KM_Units.pas:1098-1121`; w grze niezweryfikowany).

Śmierć zwierzęcia: bez animacji i dźwięku (`fUnit is TKMUnitAnimal` -> `SetActionLockedStay(0, uaWalk, False)`),
`TKMTaskDie` ma fazy 0, 1, 2+ (kolejne ticki), potem `CloseUnit` (`units/tasks/KM_UnitTaskDie.pas:67-109`). **Observable.**

### Różnice per gatunek
| Gatunek | Przechodniość | Źródło |
|---|---|---|
| `utWolf` | `tpWolf` | `res/KM_ResUnits.pas:325-326` |
| `utFish`, `utWatersnake`, `utSeastar`, `utWaterflower`, `utWaterleaf`, `utDuck` | `tpFish` (woda) | `res/KM_ResUnits.pas:325-326` |
| `utCrab` | `tpCrab` (piasek, bez dróg/pól/zablokowanych obiektów) | `res/KM_ResUnits.pas:325-326`, `terrain/KM_Terrain.pas:3821-3828` |

Kolejność tablicy: Wolf, Fish, Watersnake, Seastar, Crab, Waterflower, Waterleaf, Duck. **Observable.**
Reguły kafla `tpWolf` (gleba, bez pól kukurydzy/winorośli; **wilk wchodzi na drogi**) i `tpCrab`:
`terrain/KM_Terrain.pas:3821-3837`. Zwierzę dziedziczy `DesiredPassability` = przechodniość z tej tablicy
(`res/KM_ResUnits.pas:353-359`). Poza tym brak różnic w zachowaniu: jedna klasa `TKMUnitAnimal`, jedna akcja Steer.
Jedyna odrębna klasa to ryba (`TKMUnitFish`, tylko licznik `fishCount`). **Internal.**

Prędkość: z `units.dat` (`Speed / 240` kafli na tick, `StepsPerTile = Round(1/Speed)`, `StepsPerTileDiag = Round(1.41/Speed)`)
(`res/KM_ResUnits.pas:436-462, 600-606`). Wartości dla zwierząt są w pliku binarnym: **nie ustalono** (do odczytu przez nasz loader).
Remake nie łata prędkości zwierząt (`PatchUnitSpec` zmienia tylko Scout/Knight/Vagabond, `res/KM_ResUnits.pas:566-607`).

## Q2 Steer

Zwierzęta używają **wyłącznie** `TKMUnitActionSteer` (`units/actions/KM_UnitActionSteer.pas:40`, `units/KM_Units.pas:1824-1827`,
akcja jako `uaWalk`, *Locked*). Komentarz „for set time" jest nieaktualny: **nie ma licznika czasu**, akcja trwa, dopóki nie
przerwie jej zakleszczenie. **Observable.**

### Algorytm wyboru kolejnego kafla (`ChooseNextStep`, `...Steer.pas:99-133`)
Wywoływany, gdy zwierzę dotarło do bieżącego `fNextPos` (w obrębie `efektywna_prędkość/2` po obu osiach, `...Steer.pas:152-154`).
1. `fDesireToSteer += 1` (Byte, start 0). Dotyczy też prób nieudanych (patrz zakleszczenie).
2. Kandydat domyślny: kafel w kierunku, w którym zwierzę patrzy (`KMGetPointInDir`).
3. **Zmiana kierunku**, jeśli `KaMRandom(10) < fDesireToSteer` **lub** kafel przed zwierzęciem nie spełnia `CanStepTo`.
   Wtedy `fDesireToSteer := 0` i losowanie z listy:
   - Wszyscy 8 sąsiedzi (bez własnego kafla), którzy spełniają `CanStepTo`.
   - Sąsiedzi o kierunku **±1 (45 stopni)** od bieżącego dodawani są **6 razy** (`for J := 0 to 5*Byte(goodSpot)`), pozostali **1 raz**.
   - Wylosowanie jednego wpisu `KaMRandom(licznik listy)`.
4. Inaczej: idzie prosto (`aPoint := loc`).
5. Brak kandydatów (lista pusta) = zwierzę zakleszczone (niżej).

**`CanStepTo`** (`units/KM_Units.pas:2144-2152`): kafel w mapie, brak jednostki (`IsUnit = nil`, czyli kafel *zajęty lub
zarezerwowany* przez kogokolwiek), przechodniość `DesiredPassability`, przy kroku po przekątnej wierzchołek nie jest zajęty
(`HasVertexUnit`), oraz `CanWalkDiagonally` (obiekty o fladze `DiagonalBlocked`, `terrain/KM_Terrain.pas:2150-2169`).

### Rozkłady (**Observable**)
- Prawdopodobieństwo skrętu na kroku nr *k* (od ostatniej zmiany kierunku, licząc od k = 1) = `min(k,10)/10` pod warunkiem dojścia
  do tego kroku: k=1: 10%, k=2: 20%, ..., k=9: 90%, k=10: pewne. Maksymalnie 10 kroków prosto. Średnia długość odcinka ok. 4 kroki
  (obliczone z wzoru; unverified numerycznie).
- Jeśli kafel przed zwierzęciem jest zablokowany, skręt jest wymuszony niezależnie od losowania.
- Po wylosowaniu zmiany kierunku, przy 8 wolnych sąsiadach: każdy z dwóch kierunków ±45 stopni ma 6/18 = 1/3, każdy z pozostałych
  sześciu (w tym **kierunek prosto i do tyłu**) po 1/18. Zatem „skręt" może skończyć się dalej prosto (1/18) lub zawróceniem (1/18).
  Gdy część sąsiadów jest zablokowana, wagi liczone są z samych dostępnych (suma wag = 6·(liczba dostępnych ±45) + (liczba pozostałych dostępnych)).
- `fDesireToSteer` startuje od 0 przy każdej nowej akcji Steer i jest zerowany tylko przy zmianie kierunku (nie przy dojściu do kafla).

### Ruch (**Observable**, liczby z `units.dat` – nie ustalono)
- Ruch płynny: co tick `PositionF` przesuwa się o `GetEffectiveWalkSpeed(diag)` po każdej osi, w kierunku `fNextPos`,
  nie dalej niż do kafla (`...Steer.pas:198-206`). Krok po przekątnej używa osobnej, wolniejszej prędkości (`StepsPerTileDiag`).
- Kierunek patrzenia ustawiany przy wyborze kafla: `KMGetDirection(PositionPrev, PositionNext)` (`...Steer.pas:179`).
- Kafel docelowy rezerwuje się z wyprzedzeniem (`Walk(prev,next)` = pre-occupy, `...Steer.pas:177`), czyli zwierzę zajmuje dwa kafle
  (bieżący i docelowy) w trakcie kroku. **Observable** pośrednio: blokuje innym oba.
- Diagonale: zwierzę zajmuje „wierzchołek" przekątnej (`IncVertex`/`DecVertex`), by nikt nie przeszedł tą samą przekątną. Przy wejściu na
  przekątną pierwszy tick służy tylko na zmianę kierunku i rezerwację; jeśli wierzchołek jest zajęty przez niezgodną jednostkę, zwierzę **czeka
  w miejscu** bez limitu (nie liczy do `fStuckFor`) (`...Steer.pas:181-196`). **Internal/Observable**: czekanie na przekątnej jest widoczne jako postój.
- Animacja `AnimStep` rośnie co tick podczas ruchu (`...Steer.pas:208`).

### Zakończenie
Steer nie kończy się sam. Jedyny wyjątek: zakleszczenie.
- Gdy `ChooseNextStep` zwróci `False` (żaden z 8 sąsiadów nie spełnia `CanStepTo`), zwierzę stoi i **co tick** ponawia próbę;
  `fStuckFor += 1`. Gdy `fStuckFor > STUCK_MAX_TIME = 200` ticków, akcja zwraca `arActAborted`
  (`...Steer.pas:137-138, 164-172`). Licznik zeruje się po udanym wyborze (`...Steer.pas:173`).
- Po przerwaniu `UpdateState` wykonuje test „utknęło" (Q1): zwierzę ginie albo zaczyna nową akcję Steer (nowe `fDesireToSteer = 0`).
- Każda próba nieudana także inkrementuje `fDesireToSteer` (Byte; po 255 zawija się, w praktyce nieistotne). **Internal.**

## Q3 Interakcje

| Sytuacja | Zachowanie | Źródło | Tag |
|---|---|---|---|
| Zwierzę a zajęty kafel | Nie wchodzi na kafel z jednostką (także zwierzęciem lub zarezerwowany); wybiera innego sąsiada. Brak „czekania" na zwolnienie poza zakleszczeniem | `units/KM_Units.pas:2144-2152` | Observable |
| Zwierzę a człowiek (zwierzę na drodze człowieka) | Człowiek **nie może** go odepchnąć ani się z nim wymienić: `if opponent.IsAnimal then Exit` w interakcji, `Result := False`, czyli człowiek czeka, aż zwierzę zejdzie z kafla | `units/actions/KM_UnitActionWalkTo.pas:1030-1047` | Observable |
| Wyjście z domu na kafel ze zwierzęciem | `TileHasIdleUnitToPush`: zwierząt nie da się odepchnąć (`not U.IsAnimal`) | `units/actions/KM_UnitActionGoInOut.pas:264-270` | Observable |
| Początkowe 10 ticków | Akcja *Locked*: żadne żądanie „zejdź z drogi" nie działa | `units/KM_Units.pas:1273-1275` | Observable |
| Człowiek ścinający drzewo | Zwierzę na kaflu drzewa **nie blokuje** (`TileIsGoodToCutTree`: `U.IsAnimal` -> OK) | `terrain/KM_Terrain.pas:1761-1772` | Observable |
| Drogi | Wilk chodzi po drogach (`tpWolf` nie wyklucza dróg, komentarz „big enough to run over roads"). Krab **nie** (drogi, pola, domy wykluczone). Ryby tylko woda | `terrain/KM_Terrain.pas:3821-3837` | Observable |
| Domy / pola | Wilk: nie wchodzi na pole kukurydzy/winorośli ani kafle `AllBlocked`; kafle zajęte pod dom (`tlHouse`/przejściowa blokada) wg `TileLock` w nadrzędnym warunku. Zbudowany dom pod zwierzęciem go nie zabija natychmiast (patrz Q1) | `terrain/KM_Terrain.pas:3830-3837` | Observable |
| Atak / ucieczka | **Brak**. Zwierzę nie ma żadnego kodu reakcji. `CheckAlliance` zwraca `atAlly` dla każdej pary z zwierzęciem (zwierzęta nigdy nie są wrogiem) | `hands/KM_HandsCollection.pas:867-871` | Observable |
| Strzały | Bełty nie trafiają zwierząt (`not (U is TKMUnitAnimal)`) | `KM_Projectiles.pas:311, 333` | Observable |
| Walka wręcz | `KM_UnitActionFight` ma tylko komentarz, że zwierzęta mają obronę 0 (`damage div max(def,1)`). Czy wojownik może zaatakować zwierzę: **nie ustalono** (sojusznik wg `CheckAlliance`, więc automatyczny wybór celu go pomija; nie sprawdzano kodu wyboru celu) | `units/actions/KM_UnitActionFight.pas:298` | unverified |
| Zaznaczenie | Zwierzę nie jest wybieralne | `units/KM_Units.pas:1076-1079` | Observable |
| Mgła wojny | Zwierzę nie odkrywa mapy (`Owner <> HAND_ANIMAL`) | `units/KM_Units.pas:1744-1749` | Observable |

## Q4 Ryby

| Fakt | Opis | Źródło | Tag |
|---|---|---|---|
| Ruch | Identyczny jak pozostałych zwierząt (Steer, `tpFish`). Wiele grup (jednostek `utFish`) pływa niezależnie; dwie grupy nie wchodzą na ten sam kafel | `units/KM_Units.pas:1164-1170`, Q2 | Observable |
| Ławice | `TKMUnitFish` = jedna jednostka z licznikiem `fFishCount` (1..255). Domyślnie **10** (`UNIT_FISH_COUNT_DEFAULT`), mapa może nadać inną wartość (`UNIT_FISH_COUNT_MAX`) | `units/KM_Units.pas:353-371, 1169`, `res/KM_ResUnits.pas:197`, `mission/KM_MissionScript_Standard.pas:415-416` | Observable |
| Łączenie/dzielenie | **Brak.** Nic nie scala ani nie dzieli grup, nic nie zwiększa licznika. Licznik zmienia się tylko: łowienie (−1), skrypt `UnitFishCountSet`, edytor map, wczytanie misji | `terrain/KM_Terrain.pas:3129-3139`, `scripting/KM_ScriptingActions.pas:4930-4944`, `maped/KM_MapEditor.pas:869` | Observable |
| Łowienie: wybór grupy | `CatchFish` -> `GetFishInWaterBody(WalkConnect[wcFish], FindHighestCount = not aTestOnly)`: spośród żywych grup w tym samym zbiorniku wodnym (`WalkConnect[wcFish]` pozycji ryby = zbiornik kafla przed rybakiem) wybierana jest grupa o **największym** `fishCount` (przy remisie pierwsza na liście). Ryba nie musi być blisko rybaka. Test bez połowu (`WaterHasFish`) bierze dowolną grupę | `terrain/KM_Terrain.pas:3123-3139`, `hands/KM_Hand.pas:2280-2305` | Observable |
| Ubywanie | `ReduceFish`: `fishCount -= 1`; dla 0 grupa jest zabijana (`Kill(HAND_NONE, True, False)`, bez animacji) | `units/KM_Units.pas:1204-1219` | Observable |
| Stadia wizualne | Wg `fishCount`: >8, 7-8, 5-6, 3-4, 1-2 (`GetFishActionType`); szczegóły w `unit-render.md` | `units/KM_Units.pas:1182-1195` | Observable |
| Zakleszczona ławica | Jak każde zwierzę: ginie po >200 ticków zakleszczenia (Q1), czyli np. gdy rybak lub grupa zamkną jej oczko wodne | `units/KM_Units.pas:1113-1119` | Observable |
| Pozycja a zbiornik | Zbiornik grupy wyznacza `Land[Position].WalkConnect[wcFish]` w danej chwili, nie miejsce stworzenia | `hands/KM_Hand.pas:2296` | Internal |

## Q5 Losowania

Wszystkie wywołania RNG w ruchu zwierząt (jedyne; `UpdateState`, `Stay`, `TaskDie` nie losują):

| # | Miejsce | Wywołanie | Zakres | Znaczenie | Źródło |
|---|---|---|---|---|---|
| 1 | Steer, decyzja o skręcie | `KaMRandom(10)` | 0..9 | Skręć, jeśli wynik `< fDesireToSteer` (P = min(k,10)/10) | `...Steer.pas:110` |
| 2 | Steer, wybór kafla | `TKMPointList.GetRandom` = `KaMRandom(licznik)` | 0..N-1, N = suma wag (6 dla sąsiadów ±45 stopni, 1 dla reszty) | Wybór nowego kafla | `...Steer.pas:116-125`, `common/KM_CommonClasses.pas:854-859` |
| 3 | Stworzenie jednostki | `KaMRandomS2(UNIT_CONDITION_RANDOM)` w `TKMUnit.Create` | – | Losowa „kondycja"; dla zwierząt bez znaczenia (zwierzęta nie głodnieją) | `units/KM_Units.pas:1263` |

Kolejność decyzji w jednym kroku: (1) losowanie 1 (zawsze wywołane, także gdy kafel przed zwierzęciem zablokowany, bo `or` w Pascalu
liczy lewą stronę pierwszą), (2) jeśli skręt, losowanie 2. Dla nas liczy się rozkład, nie sekwencja. **Internal.**

## Q6 Stałe

| Stała | Wartość | Znaczenie | Źródło |
|---|---|---|---|
| Postój początkowy | 10 ticków | `SetActionLockedStay(10, uaWalk)` po stworzeniu | `units/KM_Units.pas:1275` |
| `STUCK_MAX_TIME` | 200 ticków | Zakleszczenie, po którym Steer się przerywa | `units/actions/KM_UnitActionSteer.pas:138` |
| Zakres losu skrętu | `KaMRandom(10)` | 0..9, porównanie `< fDesireToSteer` | `...Steer.pas:110` |
| Waga kierunków sąsiednich | 6 (1 + 5) | Kierunki ±1 od bieżącego | `...Steer.pas:122` |
| Waga pozostałych | 1 | Pozostałe z 8 sąsiadów | `...Steer.pas:122-123` |
| Liczba sąsiadów | 8 | `I,K ∈ [-1,1]` bez (0,0) | `...Steer.pas:116-118` |
| Tolerancja dojścia do kafla | `speed/2` | Odległość od `fNextPos` uznawana za „dotarło" | `...Steer.pas:153-154` |
| `UNIT_FISH_COUNT_DEFAULT` | 10 | Początkowa liczność ławicy | `res/KM_ResUnits.pas:197` |
| `fFishCount` zakres | 1..255 (Byte; 0 = ginie) | | `units/KM_Units.pas:355, 1213-1219` |
| Kroki: `Speed` | `dat.Speed / 240` kafla/tick | Prędkość z `units.dat` | `res/KM_ResUnits.pas:436-440` |
| `StepsPerTile` | `Round(1 / Speed)` | Ticki na kafel prosto | `res/KM_ResUnits.pas:602` |
| `StepsPerTileDiag` | `Round(1.41 / Speed)` | Ticki na kafel po przekątnej | `res/KM_ResUnits.pas:603` |
| Wartości `Speed` zwierząt | nie ustalono (plik `units.dat`) | | – |
| Faza śmierci | 3 fazy `TKMTaskDie` bez animacji | `LockedStay(0)` | `units/tasks/KM_UnitTaskDie.pas:69-108` |
| Tick | 10 ticków/s w KaM (unverified, nie sprawdzano w tej sesji) | Do przeliczeń na sekundy | – |

## Otwarte pytania
1. Prędkości `Speed` poszczególnych zwierząt w `units.dat` (binarne): wyczyta nasz loader.
2. Jak długo człowiek czeka za zwierzęciem, zanim przeliczy trasę (kod w `DoUnitInteraction`/`CheckForObstacle`, tu niesprawdzany poza `IsAnimal`-exit).
3. Czy wojownik może atakować zwierzę (tylko komentarz w `KM_UnitActionFight.pas:298`; nie badano wyboru celu).
4. Skutek postawienia domu/pola pod chodzącym zwierzęciem w grze (z kodu: brak natychmiastowej śmierci; `tpCrab` komentarz sugeruje, że zablokowane kafle domu „fenced" pozwalają zwierzęciu przeżyć), `terrain/KM_Terrain.pas:3827`.
5. Dokładna semantyka `KMSamePointF(a, b, eps)` (tolerancja po osi vs promień).

## Uzupełnienia (sesja 12)

### L9 Fazy TaskDie zwierzęcia

Ustalone (fragment Pascala zweryfikowany; źródła przy każdym kroku).

| Tick | Co się dzieje dla zwierzęcia | Tag | Źródło |
|---|---|---|---|
| T (wywołanie `Kill`) | Zakleszczenie: `Kill(HAND_NONE, True, False)` wykonuje `DoKill` od razu (bez `fKillASAP`). Dla widocznej jednostki (`aUnit.Visible`) konstruktor `TKMTaskDie` pomija fazę 0: `fPhase := 1` i od razu `Execute` (faza 1) | Observable | `KM_UnitTaskDie.pas:35-38`; `KM_Units.pas:1117, 1556-1575` |
| T | Faza 1: `SetActionLockedStay(0, uaWalk, False)`; zwierzę nie ma animacji ani dźwięku śmierci; `fPhase := 2` | Observable | `KM_UnitTaskDie.pas:80-82, 115` |
| T+1 | `Stay(0).Execute`: `Dec` -> `<= 0` -> `arActDone`, `FreeAndNil(fAction)`. Ten sam `UpdateState` wykonuje fazę 2 | Observable | `KM_UnitActionStay.pas:117-121`; `KM_Units.pas:1098-1111` |
| T+1 | Faza 2: `CloseUnit` zwalnia kafel, jeśli `IsUnit = Self` (`UnitRem(PositionNext)`), ustawia `fVisible := False` i `fIsDead`, zwalnia zadanie; potem `EventUnitAfterDied` | Observable | `KM_UnitTaskDie.pas:98-112`; `KM_Units.pas:1416-1435` |

Wnioski:
- Zwierzę znika (sprite i jednostka) w ticku T+1, czyli 1 tick po `Kill`. Brak animacji.
- Kafel jest zajęty do końca ticku T i zwolniony w T+1. Gracze są aktualizowani przed zwierzętami
  (`hands/KM_HandsCollection.pas:1249-1256`), więc w T+1 widzą kafel jeszcze zajęty; wolny od T+2 (wniosek z kolejności, Internal).
- Przykład zakleszczenia: pierwsza nieudana próba Steera w ticku S daje `fStuckFor = 201` w ticku S+200 (`arActAborted`,
  `KM_UnitActionSteer.pas:164-172`), wtedy śmierć w S+200 i zwolnienie kafla w S+201. Dla S = 11 (po 10 tickach postoju,
  `KM_Units.pas:1275`) to śmierć w ticku 211 i zwolnienie w ticku 212. Przy innym S przesunięcie o S−11. Nie mierzono w grze.
- TODO: czy zwierzę na mapie zawsze ma `Visible = True` (nie sprawdzano; od tego zależy pominięcie fazy 0).
