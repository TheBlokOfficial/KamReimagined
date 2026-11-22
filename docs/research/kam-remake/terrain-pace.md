# Faza skanu terenu (`TERRAIN_PACE`) i `JamMeter`

Odpowiedź na Q-T5 (W8b, lazy zanik `JamMeter`, [movement.md](../../archive/reviews/movement.md) I7). Wzorzec: r16397;
sekcja `KaM Remake Beta r_____` w `Changelog.txt:17-22` nie dotyka terenu dynamicznego ani `JamMeter` (trzy wpisy:
łączność po pędzlach ze skryptu, replay bez AI, zwierzęta na przekątnych), więc wszystko poniżej dotyczy też r16397.

Skróty: `T` = `src/terrain/KM_Terrain.pas`, `G` = `src/game/KM_Game.pas`, `WT` =
`src/units/actions/KM_UnitActionWalkTo.pas`, `TT` = `src/terrain/KM_TerrainTypes.pas`, `D` =
`src/common/KM_Defaults.pas`, `RME` = `src/res/KM_ResMapElements.pas`. Znaczniki: **Obs.** = Observable, **Int.** =
Internal.

## 1. Formuła fazy `f(tileIndex)`

**Reguła (Obs. skutek, Int. mechanizm).** Skan terenu `UpdateState` (`T:5410`) co tick: zwiększa licznik terenu
`fAnimStep` o 1 (`T:5431`), liczy `A = fAnimStep mod 200` (`T:5439`) i obsługuje kafle o indeksach liniowych
`A, A+200, A+400, ...` dopóki `A < W*H` (`T:5440`, `T:5491`). Indeks liniowy kafla to `idx = (y-1)*W + (x-1)`
(`K = A mod W + 1`, `I = A div W + 1`, `T:5442-5443`), czyli 0-based, wiersze po kolei, `x` najszybciej; współrzędne
kafli w grze są 1-based.

| Element | Ustalenie | Znacznik | Źródło |
|---|---|---|---|
| Faza kafla | `r = idx mod 200`; kafel jest obsługiwany w ticku `t` wtedy i tylko wtedy, gdy `t mod 200 = r` | Int. (skutek: Obs.) | `T:5439-5443`, `D:17` |
| Skąd `t` | `fAnimStep` startuje od 0 (`T:358`), rośnie o 1 na tick gry razem z `fParams.Tick` (`G:3081` i `G:3102`, `G:3185` i `G:3191`, w obu pętlach `IncTick` tuż przed `gTerrain.UpdateState`), więc w ticku gry `t` skan widzi `fAnimStep = t`. Pierwszy tick gry to `Tick = 1` (`G:3126`, `G:3162`). Stan jest równy `Tick` także po wczytaniu zapisu: `fAnimStep` jest w zapisie (`T:5235`, `T:5298`) | Int. | j.w. |
| Pierwsza obsługa kafla | `t0 = r` dla `r >= 1`; dla `r = 0` dopiero `t0 = 200` (tick 0 nie jest grany). Potem co 200 ticków | Obs. | wynika z powyższego |
| Liczba obsług w ticks `(a, b]` (a >= 0) | `n = floor((b - r)/200) - floor((a - r)/200)`, dzielenie całkowite w dół (dla `a < r` drugi człon to `-1`) | wyprowadzone | j.w. |
| Mapa, gdzie `W*H` nie dzieli się przez 200 | Brak dopełnienia i brak zawijania: każdy kafel nadal dokładnie raz na 200 ticków, faza zależy od `idx`, nie od `(x, y)` osobno. Fazy `r` większe niż `(W*H - 1) mod 200` mają o jeden kafel mniej (lub zero kafli, gdy `W*H < 200`) | Obs. | `T:5440` |
| Gdy `W` nie dzieli się przez 200 | Faza kafla w następnym wierszu przesuwa się o `W mod 200`; ten sam `x` w kolejnych wierszach ma różne fazy | wyprowadzone | `T:5442` |
| Brak zależności od jednostek, rasy, gracza | Faza jest funkcją samego indeksu | Obs. | `T:5439` |
| Wyłącznik | `DYNAMIC_TERRAIN = True` (stała, `D:74`); przy `False` skan nie biegnie wcale (`T:5426`) | Int. | |
| Tryb edytora map | Edytor tylko zwiększa `fAnimStep` (`T:5218-5221`, `G:3279`), nie skanuje; zapis edytora jest zabroniony (`T:5229`) | Int. | |

Komentarz w `D:17` ("once per 100 ticks") jest nieaktualny; liczy się wartość 200.

**Przykłady** (idx = `(y-1)*W + (x-1)`, `r = idx mod 200`):

| Mapa | Kafel `(x, y)` | `idx` | `r` | Obsługiwany w tickach |
|---|---|---|---|---|
| 3x3 (9 kafli) | (1,1) | 0 | 0 | 200, 400, 600... |
| 3x3 | (2,1) | 1 | 1 | 1, 201, 401... |
| 3x3 | (3,3) | 8 | 8 | 8, 208, 408... |
| 3x3 | każdy | 0..8 | 0..8 | w tickach z `t mod 200` w 9..199 skan nic nie robi |
| 128x128 (16384 kafli = 81*200 + 184) | (1,1) | 0 | 0 | 200, 400... |
| 128x128 | (1,2) | 128 | 128 | 128, 328... |
| 128x128 | (73,2) | 200 | 0 | 200, 400... (ten sam tick co (1,1)) |
| 128x128 | (1,3) | 256 | 56 | 56, 256... |
| 128x128 | (128,128) | 16383 | 183 | 183, 383... |
| 128x128 | liczba kafli na fazę | | | 82 dla `r` 0..183, 81 dla `r` 184..199 |

Liczba obsług, przykład: kafel 128x128 (1,2), `r = 128`, ticki `(100, 700]`: `floor(572/200) - floor(-28/200) =
2 - (-1) = 3` (ticki 128, 328, 528).

## 2. Co skan robi z `JamMeter`

| Element | Ustalenie | Znacznik | Źródło |
|---|---|---|---|
| Zanik | Przy każdej obsłudze kafla `JamMeter -= 3` | Obs. | `T:5445-5446` |
| Granice | `IncJamMeter` obcina wynik do 0..255 po każdej operacji (`EnsureRange`); pole to `Byte` | Obs. | `TT:305-308`, `TT:111` |
| Złożenie zaników | `max(0, J - 3n)` równa się n kolejnym obcięciom, więc zanik leniwy daje wynik identyczny z eager, o ile przed każdym zapisem dodającym zanik zaległy zostanie zmaterializowany | wyprowadzone | |
| Skala czasu | Pełny zanik z 255 trwa 85 obsług (17000 ticków); skok +50 ginie po 17 obsługach (3400 ticków) | Obs. | wyprowadzone |
| Kolejność w ticku | `IncTick` -> skrypty -> **`gTerrain.UpdateState`** -> `gAIFields` -> **`gHands.UpdateState`** (jednostki) -> spectator -> pathfinding -> pociski; skan terenu biegnie **przed** jednostkami tego samego ticku. Jednostka w ticku `t` czyta już wartość po zaniku z ticku `t` | Int. (skutek: Obs.) | `G:3101-3112`, `G:3190-3197` |
| Konsekwencja dla epoki | Zapis w ticku `t` (podczas jednostek) może przyjąć epokę `t` i liczyć obsługi z przedziału `(epoka, t']` włącznie z tickiem `t`; to odpowiada eager | wyprowadzone | |
| Inicjalizacja | `JamMeter = 0` przy tworzeniu mapy i przy nowym terenie | Int. | `T:417`, `T:511` |

## 3. Gdzie `JamMeter` rośnie

| Zdarzenie | Efekt | Znacznik | Źródło |
|---|---|---|---|
| Utworzenie akcji chodu "popchnięty" (`SetActionWalkPushed` -> `WalkTo` z `aSetPushed`) | `+1` na kafel docelowy `aLocB` oraz `+1` na bieżący kafel popchniętego; tylko popchniętego, nie pchającego. Nie występuje, gdy start = cel (brak wolnej opcji, `GetOutOfTheWay` zwróciło własną pozycję), bo `Exit` jest wcześniej | Obs. | `WT:198-205`, `src/units/KM_Units.pas:1972-1979` |
| Zła wymiana: jedyną wygraną opcją jest pole pusher'a, który sam był pchany (`aPusherWasPushed`) | `+50` na **bieżący kafel popchniętego** (`loc`), nie na pole pusher'a. Warunek dotyczy zwycięskiego kandydata (flaga resetuje się, gdy wygra inny kandydat) | Obs. | `T:4016-4022`, `T:4040`, `T:4044-4047` |
| Kolejność dwóch powyższych | `+50` dzieje się w `GetOutOfTheWay`, zanim powstanie akcja chodu, więc kafel popchniętego dostaje potem jeszcze `+1`: razem `+51` | Obs. | `WT:740`, `WT:204-205` |
| Nasycenie | Górna granica 255 (obcięcie przy każdym dodawaniu) | Obs. | `TT:307` |
| Zapis gry | Tak. Tryb tekstowy zapisuje `JamMeter` wprost (`T:5259`); tryb binarny zrzuca rekord kafla (z `JamMeter`) wierszami (`T:5279-5280`), wczytywanie czyta te same rekordy (`T:5302-5303`). `fAnimStep` też jest w zapisie, więc faza nie zmienia się po wczytaniu | Int. (skutek: Obs.) | `T:5235`, `T:5259`, `T:5279-5280`, `T:5298-5303` |

Wywołujący `GetOutOfTheWay` (każdy ostatecznie tworzy `SetActionWalkPushed`, poza budową): `WT:740` (jednostka pcha
przeciwnika podczas interakcji; `aPusherLoc` = pozycja pchającego, `aPusherWasPushed` = czy pchający sam był pchany),
`WT:834` (popchnięty po `PUSHED_TIMEOUT` pcha się ponownie), `KM_UnitActionGoInOut.pas:243` (wychodzący z domu pcha
blokującego), `KM_UnitTaskBuild.pas:749` (robotnik odchodzi z placu; wynik służy tylko jako cel zwykłego
`SetActionWalkToSpot`, więc `+1` nie jest dodawane; `+50` też nie, bo `aPusherLoc` jest zerowe i
`aPusherWasPushed` fałszywe). Ścieżki `WT:834` i `GoInOut:243` również przekazują zerowe `aPusherLoc`, więc `+50`
występuje tylko przy `WT:740`.

## 4. Gdzie `JamMeter` jest czytany

| Miejsce | Użycie | Znacznik | Źródło |
|---|---|---|---|
| `GetOutOfTheWay` | Waga kandydata: `40*wolny + 1*(popchalny) - 0.3*JamMeter + 2*losowa[0,1)`; wygrywa największa. Jedyne czytanie w symulacji | Obs. | `T:4030-4034` |
| Debug render | Nakładka diagnostyczna `SHOW_JAM_METER` (liczba i słupki `JAM_DRAW_STEP`); nie część rozgrywki | Int. | `src/render/KM_RenderGameAux.pas:212-227`, `KM_FormMain.pas:1611` |
| Wpływ na RNG | Każdy kandydat zużywa jedno `KaMRandom` niezależnie od `JamMeter`, więc `JamMeter` zmienia wybór, nie liczbę wywołań RNG (ale zmienia późniejszy przebieg, więc rozjazd wartości rozjeżdża replay) | Int. | `T:4034` |

Czytanie w `GetOutOfTheWay` odbywa się w fazie jednostek (po skanie terenu tego ticku), więc leniwy odczyt w ticku
`t` musi liczyć obsługi `<= t`.

## 5. Co jeszcze obsługuje ten sam skan

| Co | Kiedy | Zachowanie | Źródło |
|---|---|---|---|
| Padające drzewa | **Co tick**, przed skanem fazowym, nie w fazie kafla | Gdy `fAnimStep >=` tick ścięcia + długość animacji - 1, drzewo zamienia się w pień (`ChopTree`) | `T:5434-5436`, `T:3243` |
| Wzrost pól (zboże, winorośl) | Faza kafla | `FieldAge` 1..254 rośnie o 1 na obsługę; progi (w obsługach = ticki / 200): zboże 7, 11, 22, 32 (pełne -> `FieldAge = 255`); winorośl 8, 17, 25 (pełne -> 255); wymiana kafla i obiektu, a przy zmianie blokady przekątnej przeliczenie łączności | `T:5448-5473`, `RME:89-101` |
| Wzrost drzew | Faza kafla | `TreeAge` 1..40 rośnie o 1 na obsługę; zmiana obiektu przy 12, 25, 40 (2400, 5000, 8000 ticków / 200) | `T:5475-5489`, `RME:81-83` |
| Siew / sadzenie | Poza skanem | `FieldAge := 1` i `TreeAge := 1` ustawiane przy zasiewie/sadzeniu, pierwszy przyrost przy najbliższej fazie kafla, więc faktyczny czas do progu ma rozrzut do 200 ticków zależnie od fazy kafla | `T:3164`, `T:3344`, `T:3366` |

Poza zakresem: wartości progów wzrostu i ich rozrzutu fazowego zasługują na osobny wpis przy projekcie wzrostu
pól i drzew (te same stałe `*_AGE_*` zależą od `TERRAIN_PACE`).
