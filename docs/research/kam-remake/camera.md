# KaM Remake: kamera (zoom, granice, klawisze, przewijanie)

Ścieżki `src/...` dotyczą repo referencyjnego (r16397). Kafel i współrzędne: [terrain.md](terrain.md) §1 (kafel (X,Y) zajmuje `x∈[X-1,X]`, `y∈[Y-1,Y]`; kafle `1..MapX-1`). Wszystkie pola kamery to `Single`, nie ma osobnych wariantów dla edytora i powtórek (p. 1.3).

Oznaczenia: **Obs** = obserwowalne, **Int** = wnętrze Remake'a.

## 0. Skrót liczb (zwykła gra, ustawienia domyślne)

| Wielkość | Wartość | Źródło |
|---|---|---|
| Tryb zoomu (`ZoomBehaviour`) | `zbFull` (domyślny, gdy brak w pliku ustawień) | `settings/KM_GameSettings.pas:432` |
| Zoom początkowy / reset | `DefaultZoom` = 1 (domyślnie) | `KM_GameSettings.pas:431`, `gui/KM_Viewport.pas:104,150-153` |
| Zakres zoomu bezwzględny | 0,01 … 8 | `KM_Viewport.pas:120` |
| Rozmiar kafla przy zoomie 1 | 40 px (szerokość i krok pionowy) | `common/KM_Defaults.pas:13` |
| Zoom kółkiem | ×(1 + kroki·√((S+1)/11)/12) na ząbek; S = `ScrollSpeed` | `gui/KM_InterfaceGame.pas:583` |
| Zoom klawiszami | ×(1 ± (0,2+S/20)·dt/1000) na klatkę | `KM_Viewport.pas:448,469-470` |
| Przewijanie | (0,5+S/5)·dt/100 / zoom^0,8 kafla na klatkę | `KM_Viewport.pas:446` |
| Pas krawędzi ekranu | 4 px | `KM_Viewport.pas:362` |
| Klawisze (domyślne) | strzałki, PgDn = przybliż, PgUp = oddal, Backspace = reset zoomu, środkowy przycisk myszy = przeciąganie | `res/KM_ResKeys.pas:50-52` |

## 1. `SetZoom`: trzy tryby minimalnego zoomu

### 1.1 Który tryb obowiązuje (Obs)
**Wszystkie trzy warianty to jedno ustawienie gracza `ZoomBehaviour`** (enum `zbRestricted | zbFull | zbLoose`, `gui/KM_InterfaceTypes.pas:31-34`), zapisywane w pliku ustawień jako liczba (0/1/2) w węźle `UI` (`KM_GameSettings.pas:432,637`). W kodzie nie ma flagi „gra / edytor / powtórka": `SetZoom` i `SetPosition` czytają tylko `gGameSettings.ZoomBehaviour`. **Dla zwykłej gry obowiązuje `zbFull`**, o ile gracz nie zmienił pliku ustawień. Nie znalazłem kontrolki w GUI opcji, która to ustawia (grep `ZoomBehaviour` w `KM_GUI*.pas`: brak; `DefaultZoom` ma tylko getter, `KM_GameSettings.pas:197`). Tryb da się więc zmienić tylko edycją pliku (unverified, że nie ma ukrytego UI poza przeszukanymi plikami).

Wyjątek wewnętrzny: zapis zrzutu całej mapy wymusza na chwilę `zbRestricted` i zoom 0,01 (`KM_GameApp.pas:1344-1348`, potem przywraca, `:1364-1367`).

### 1.2 Wzory (Obs)
Oznaczenia: `W' = szerokość okna − szerokość paska narzędzi` (`fViewportClip.X`), `H = wysokość okna` (`fViewportClip.Y`), `C = 40`, `sizeY = MapY + TopPad`.
Najpierw `zoom := clamp(zoom, 0.01, 8)`, potem `zoom := max(zoom, mapZoom)` (`KM_Viewport.pas:120-143`). Maksimum zoomu (8 = 320 px/kafel) nie zależy od okna ani mapy.

| Tryb | `mapZoom` (minimalny zoom) | Skutek wizualny |
|---|---|---|
| `zbRestricted` (l. 126-130) | `max( W'/(C·(MapX−1)), H/(C·(sizeY−1)) )` | Mapa zawsze zakrywa cały obszar widoku, nigdy nie widać pustki. Wymaga większego zoomu (mapa „wypełnia" okno w obu osiach). |
| **`zbFull`** (l. 132-136) | `min( W'/(C·(MapX−1)), H/(C·(sizeY−1)) )` | Oddalasz, aż cała mapa zmieści się w **obu** osiach; oś, w której zmieściła się ostatnia, wypełnia widok, w drugiej widać pustkę, a mapa jest wycentrowana (p. 2). Nigdy nie widać pustki po obu osiach naraz. |
| `zbLoose` (l. 138-143) | `min( min(W'/(C·(MapX−1)), H/(C·(sizeY−1))) / 1.1, 1 )` | Jak `zbFull`, jeszcze o 10% dalej (`BORDER_MARGIN = 1.1`), a minimum nigdy nie przekracza 1 (dla małej mapy w dużym oknie dozwolony zoom ≤ 1 nawet, gdy `min(...)/1.1 > 1`). |

Komentarz w kodzie: „−1, żeby nie pokazywać ostatniej kolumny/wiersza pod mgłą (poza mapą)" (l. 128). Kafle to `1..MapX−1`, więc szerokość mapy w kaflach to `MapX−1` (nie `MapX`).

Zależność od rozmiaru: mapZoom skaluje się liniowo z rozmiarem okna (`W'`, `H`) i odwrotnie z wymiarem mapy. Po każdej zmianie rozmiaru okna `Resize` woła `SetZoom(fZoom)` (l. 166), po zmianie mapy `ResizeMap` woła tylko `SetPosition` (l. 175, **bez** ponownego przycięcia zoomu; zoom jest przywracany przez `ResetZoom` w `SyncUI`, `KM_InterfaceGame.pas:649-650`).

Przykład (obliczony, nie z gry): okno 1920×1080, pasek 224 → `W'=1696`; `MapX=MapY=64`, `TopPad=0,75` (TopHill=0): rX = 1696/(40·63) = 0,673; rY = 1080/(40·63,75) = 0,4235. Min zoom: Restricted 0,673; **Full 0,4235**; Loose 0,385.

### 1.3 Edytor / powtórka / kinematografia (Obs)
- Powtórka i spektator używają tego samego `TKMGamePlayInterface` (unverified dla powtórek, brak osobnej ścieżki w `KM_Viewport.pas`). Edytor map: `fViewport.UpdateStateIdle(aFrameTime, not fDragScrolling, False)` (`gui/KM_InterfaceMapEditor.pas:546`), te same wzory zoomu i granic. Różni się tylko szerokość paska: `TOOLBAR_WIDTH = 224` w grze, `MAPED_TOOLBAR_WIDTH = 284` w edytorze (`KM_Defaults.pas:15-16`; użycie w edytorze: unverified).
- Zmiana zoomu kółkiem zablokowana (`ZoomChangeBlocked`, `KM_InterfaceGamePlay.pas:3081-3085`), gdy: ręka w kinematografii (skrypt) albo gra czeka na gracza (`IsPlayerWaiting`) i klawisz `kfZoomReset` jest zablokowany w pauzie.
- Kinematografia: ręczne przewijanie i zoom wyłączone (`KM_InterfaceGame.pas:372-376`, `KM_Viewport.pas:384-399`); kamera jedzie liniowo (`KMLerp`) z `fPanFrom` do `fPanTo` przez `ticks · TickDuration` ms (`:343,396`); zmiana prędkości gry przelicza czas (`:315-327`).

## 2. `SetPosition`: granice przewijania

Pozycja `fPosition` to środek widoku w współrzędnych mapy (ułamkowe kafle, `x` w `[0, MapX−1]`), środek widoku na ekranie leży w punkcie `(Right/2 + ToolbarWidth/2, Bottom/2)` px (`KM_Viewport.pas:332-333`, `KM_InterfaceGame.pas:673-674`). `tilesX = W'/2/(40·zoom)`, `tilesY = H/2/(40·zoom)` (połowa widoku w kaflach).

### 2.1 Który wariant
Ten sam przełącznik co w p. 1: zwykła gra = **`zbFull`** (`KM_Viewport.pas:221-234`). Wszystkie warianty są tylko clampem pozycji (`KM_Viewport.pas:201-246`); po zapisie wywoływane jest `OnPositionSet` (:248-249).

### 2.2 Formuły (w kaflach)

| Tryb | `pos.X ∈` | `pos.Y ∈` | `tiles*` |
|---|---|---|---|
| `zbRestricted` (l. 207-220) | `[tilesX, MapX−1−tilesX]` | `[tilesY−TopPad, MapY−1−tilesY]` | pół widoku |
| **`zbFull`** (l. 222-234) | `[tilesX, MapX−1−tilesX]` | `[tilesY−TopPad, MapY−1−tilesY]` | `tilesX = min(W'/2/(40z), (MapX−1)/2)`, `tilesY = min(H/2/(40z), (MapY−1+TopPad)/2)` |
| `zbLoose` (l. 236-245) | `[0, MapX−1]` | `[0, MapY−1]` | brak (środek może dojść do krawędzi, TopPad pominięte) |

Znaczenie (Obs):
- Widoczny zakres `x` to dokładnie `[0, MapX−1]`, czyli **kafle `1 … MapX−1` w całości; kolumna `MapX` (tylko wierzchołki) nigdy nie jest widoczna, kafel 1 jest widoczny w całości**. Brzeg jest przycięty „na styk": bez marginesu, bez czarnej obwódki, bez przewijania poza mapę (Restricted i Full, gdy mapa jest większa niż widok).
- W `zbFull` gdy widok jest szerszy (lub wyższy) niż mapa w danej osi, `tiles*` = połowa mapy, przedział zawęża się do jednego punktu (`x = (MapX−1)/2`; `y = (MapY−1−TopPad)/2`), więc mapa jest wycentrowana w tej osi i nie da się jej przesunąć. Pustka (tło poza mapą) widoczna po bokach.
- **`TopPad`** (`KM_Viewport.pas:195-198`) `= fTopHill + 0.75`, gdzie `fTopHill = TopHill/40` kafla, a `TopHill` to największe wzniesienie ponad górną krawędzią mapy w pikselach: `max(RenderHeight − (Y−1)·40)` po całej mapie (`terrain/KM_Terrain.pas:5199-5214`; aktualizowane na bieżąco przy zmianie wysokości, `:4515-4527`). Daje to zapas u góry, żeby wierzchołki wzgórz z górnych wierszy dały się pokazać w całości („najwyższe wzgórza + 1 jednostka" wg komentarza). Wartość minimalna to 0,75 kafla (gdy TopHill=0); typowa wartość zależy od mapy i **nie jest stała** (unverified liczba dla typowych map). Pozycja Y może więc być ujemna: do `tilesY − TopPad`, widok sięga `y = −TopPad` nad górną krawędzią mapy. Dół i boki: bez zapasu.
- Wzór na `sizeY` w zoomie (p. 1) używa tego samego `TopPad`, więc w `zbRestricted` mapa z zapasem u góry dokładnie wypełnia widok.
- Getter `Position` zwraca dodatkowo clamp `[1, MapX]×[1, MapY]` (`:179-183`), luźniejszy niż zapis; w praktyce bez wpływu na granice powyżej (`fPosition` zawsze przycięte przy zapisie, o ile ścieżka idzie przez `SetPosition`; klawisze modyfikują `fPosition` bezpośrednio, ale na końcu `SetZoom` + `SetPosition`, `:488-489`).
- Pozycja jest zapisywana w save'ie, zoom nie (zawsze startuje od `DefaultZoom`) (`KM_Viewport.pas:493-512`).

### 2.3 Widoczne kafle (Int/Obs dla culling)
`GetClip` (`:261-277`): kafle `Round(pos ± pół widoku) `; lewo `max(…,1)`, prawo `min(…+1, MapX−1)`, góra `Round(...)−1`, dół `Round(...)+5` (zapas na wysokie drzewa/wzgórza). Minimapa używa `GetMinimapClip` (`:281-287`) i rysuje prostokąt kamery; w trybach ≠ Restricted rysuje ramkę z linii przyciętych do mapy (`controls/KM_ControlsMinimapView.pas:275-290`).

## 3. Zoom kółkiem i klawiszami

### 3.1 Kółko myszy (Obs) — `KM_InterfaceGame.pas:564-590`
| Cecha | Wartość |
|---|---|
| Typ kroku | **mnożnikowy**: `zoom := zoom · (1 + n·√((S+1)/11)/12)`, `n` = liczba „ząbków" ze znakiem (WheelDelta div 120, `forms/KM_FormMain.pas:2159-2162`) |
| Przybliżanie (n=+1) | ×(1 + a), `a = √((S+1)/11)/12`; dla S=10: a=0,0833 (×1,083); dla S=5: a=0,0615 (×1,0615); dla S=0: a=0,0252; dla S=50: a=0,1795 |
| Oddalanie (n=−1) | ×(1 − a), **nie** odwrotność przybliżenia (np. S=10: ×0,9167, nie ×0,923). Przy co najmniej 1/a ząbkach naraz zoom spadłby do ≤ 0 (clamp 0,01); nierealne dla zwykłego kółka |
| `S` | `ScrollSpeed` z ustawień (p. 5.2); komentarz w kodzie: „11 = 10+1, 10 to domyślna prędkość" |
| Punkt pod kursorem | **Tak.** Zapamiętuje współrzędną mapy pod kursorem przed zoomem, po zoomie przesuwa `Position` o różnicę, tak by ten sam punkt terenu pozostał pod kursorem (l. 579-587). Liczone na współrzędnej z uwzględnieniem wysokości terenu (`ConvertCursorToMapCoord`, `:675`), więc przybliżone na wzgórzach. Gdy `SetPosition` przytnie pozycję (przy granicy / mapa mniejsza niż widok), pivot nie jest zachowany. |
| Gdzie działa | tylko gdy kursor jest nad mapą (kontrolki GUI przechwytują kółko same, `aHandled`), `X,Y ≥ 0`, `ZoomChangeBlocked = False` (p. 1.3) |
| Min/max | jak p. 1 (clamp w `SetZoom`) |
| Brak zaokrąglania | zoom nie jest przyciągany do wartości całkowitych ani krokowych |

### 3.2 Klawisze (Obs)
| Funkcja | Klawisz domyślny | Efekt |
|---|---|---|
| Zoom In | Page Down (kod 34) | `ZoomKeyIn` aktywny, dopóki wciśnięty; co klatkę `zoom ·= (1 + zoomAdv)` |
| Zoom Out | Page Up (kod 33) | `zoom ·= (1 − zoomAdv)` |
| Reset zoomu | Backspace (kod 8) | `ResetZoom` → `Zoom := DefaultZoom` (1); wykonywany **przy wciśnięciu i przy puszczeniu** klawisza; pozycja nie jest centrowana, tylko przycinana |
| Przeciąganie mapy | środkowy przycisk (kod 4) | `pos = pos_start + (kursor_start − kursor)/(40·zoom)`; wyłącza przewijanie krawędzią |

Źródła: `res/KM_ResKeys.pas:47-52`, `gui/KM_InterfaceGame.pas:379-392,454-459,543-554`. Klawisze są przypisywalne w opcjach (`gResKeys`, `kfZoomIn/Out/Reset`, `res/KM_ResTypes.pas:68-77`). Klawisze zoomu **nie** mają pivotu: zoom wokół środka widoku (pozycja bez zmiany).
- `zoomAdv = (0,2 + S/20)·dt/1000` (dt w ms), czyli ciągły wzrost ≈ `e^((0,2+S/20)·t)`: S=5 → ok. 0,45/s (zoom ×1,57 na sekundę), S=10 → 0,7/s (×2,01/s), S=0 → 0,2/s. Zależy od czasu klatki, więc niezależne od FPS (z dokładnością do przyrostu mnożnikowego na klatkę).
- Reset zoomu jest też wołany przy załadowaniu mapy (`SyncUI`, `:650`) i `SyncUIView` (`:659`).
- Po zoomie klawiszem: `SetZoom(fZoom)` + `SetPosition(fPosition)` (`KM_Viewport.pas:488-489`), więc granice p. 1-2 obowiązują.

## 4. Piksele: rozmiar kafla, przeliczenie zoomu

| Fakt | Wartość | Źródło |
|---|---|---|
| `CELL_SIZE_PX` | 40 (komentarz: „szerokość pojedynczej komórki w pikselach") | `common/KM_Defaults.pas:13` |
| Piksele na kafel | `ZoomedCellSizePX = 40 · zoom` w obu osiach | `KM_Viewport.pas:253-256` |
| Zoom 1 | 40 px/kafel; zoom 0,5 → 20 px; zoom 8 → 320 px | wynika z wyżej |
| Mapa → ekran | `sx = round((x − pos.X)·40z + Right/2 + Toolbar/2)`, `sy = round((y − pos.Y)·40z + Bottom/2)` | `KM_Viewport.pas:330-334` |
| Ekran → mapa | `x = pos.X + (px − Right/2 − Toolbar/2)/(40z)`, `y = pos.Y + (py − Bottom/2)/(40z)`, potem korekta wysokości | `KM_InterfaceGame.pas:671-676` |

Zaokrąglanie: `Position` i `Zoom` to `Single`, **nie są przyciągane do pikseli ani do kroków** w `KM_Viewport.pas`. `Round` występuje tylko w `MapToScreen` (nakładki GUI, np. linie obrony) i w `GetClip` (zakres kafli do rysowania). Czy renderer terenu/sprite'ów przyciąga do pikseli, nie sprawdzałem (unverified; poza zakresem).

## 5. Przewijanie

### 5.1 Reguły (Obs) — `KM_Viewport.pas:359-490`
- Źródła: klawisze strzałek (`ScrollKey*`, p. 3.2) oraz **krawędź ekranu**: kursor w pasie `SCROLL_FLEX = 4 px` przy krawędzi **ekranu** (granice z `gMain.GetScreenBounds`, nie okna; `:412-416,428-431`; dokładne granice monitora vs okna unverified). Kursor jest ograniczony do granic ekranu (wielomonitorowość).
- Prędkość od krawędzi rośnie liniowo: mnożnik `1 + (głębokość krawędzi)/4` → w praktyce od 0 (4 px od krawędzi) do 1 (na krawędzi): `Left: scrollAdv·(1 + (Left − cursor.X)/4)`, `Right: scrollAdv·(1 − (Right−1 − cursor.X)/4)` itd. (`:474-477`). Klawisze i krawędź sumują się; ruch po przekątnej nie jest normalizowany (√2 szybciej).
- Przewijanie jest wyłączone (`ReleaseScrollKeys`, zeruje też klawisze zoomu), gdy: okno nieaktywne, trwa przeciąganie środkowym przyciskiem, gra spauzowana lub czeka na sieć i klawisz `kfScrollUp` zablokowany w pauzie (`KM_InterfaceGamePlay.pas:4361-4368`), w kinematografii (p. 1.3). Reguła pauzy: czy przewijanie działa w pauzie zależy od `IsKeyFuncBlockedOnPause` (wartości nie sprawdzałem, unverified).
- Kursor graficzny: osiem kursorów `kmcScroll0..7` zależnie od kierunku (tablica bitowa `DIRECTIONS_BITFIELD`, `:363-367`), wraca do domyślnego po zakończeniu.
- Akceleracja (`SCROLL_ACCEL_TIME = 400 ms`) jest wyłączona: `FEAT_SCROLL_ACCEL = False` (`common/KM_Defaults.pas:103`). `IGNORE_MOUSE_SCROLLING = False` (flaga debug, `:157`).

### 5.2 Prędkość
`dt` = czas od poprzedniego renderu w ms (`KM_Main.pas:516-523`, bez ograniczenia z góry w kodzie kamery, ograniczone tylko przez cap FPS ustawiany przez gracza). Aktualizacja kamery dzieje się w klatce renderu, nie w ticku symulacji (**niezależnie od prędkości gry i pauzy**). `S` = `ScrollSpeed`.

| Wielkość | Formuła | S=5 (domyślna z pliku) | S=10 | S=25 | S=50 |
|---|---|---|---|---|---|
| Przewijanie, kafle/s przy zoomie 1 | `(0,5 + S/5)·10` | 15 | 25 | 55 | 105 |
| to samo w px/s (×40) | | 600 | 1000 | 2200 | 4200 |
| Zależność od zoomu | dzielone przez `zoom^0,8` (empiryczne wg komentarza, `:445`) | zoom 0,5: ×1,74; zoom 2: ×0,57 | | | |

Prędkość w px/s ekranu = `40·z · tiles/s / z^0,8 = 40·z^0,2 · tiles/s` (rośnie powoli z zoomem). Wartość `S`: suwak w opcjach ma 0…20 (`OPT_SLIDER_MIN/MAX`, `gui/KM_InterfaceTypes.pas:39-40`) razy `SCROLL_SPEED_MULTIPLIER = 2,5`, więc `S ∈ {0; 2,5; …; 50}` (`pages_common/KM_GUICommonOptions.pas:134,585,664`). Wartość domyślna przy braku w pliku: **5** (`KM_GameSettings.pas:439`, suwak na pozycji 2), choć komentarz w kółku myszy zakłada „10 to domyślna" (rozbieżność; wartość w dostarczanym pliku ustawień gry nieznana, unverified).
`S` wpływa też na kółko myszy i zoom klawiszami (p. 3).

## 6. Wnioski dla odtworzenia (Obs)
1. Zoom mnożnikowy, ciągły, 0,01…8 (praktycznie od minimum zależnego od mapy i okna do 8). Domyślny tryb `zbFull`: minimum = zoom, przy którym cała mapa mieści się w obu osiach, mapa wycentrowana w osi z pustką.
2. Granice: widok od `x=0` do `x=MapX−1` bez marginesu; u góry zapas `TopPad = TopHill/40 + 0,75` kafla; dół i boki bez zapasu.
3. Kółko: ×(1 ± √((S+1)/11)/12) na ząbek, pivot pod kursorem, który przestaje działać przy przycięciu pozycji.
4. Klawisze zoomu i przewijania ciągłe, zależne od czasu klatki; Backspace resetuje zoom do `DefaultZoom` (1).
5. Kafel 40 px · zoom, bez zaokrąglania zoomu i pozycji w warstwie kamery.

## Otwarte pytania
- Czy renderer przyciąga pozycję do pikseli (poza zakresem; plik `render/`).
- Typowe wartości `TopHill` na mapach oficjalnych (zależy od wysokości terenu).
- Faktyczna wartość `ScrollSpeed` i `ZoomBehaviour` w standardowej instalacji (5 vs 10; `zbFull` vs wartość w pliku z paczki).
- Dokładne granice kursora (`GetScreenBounds`) dla krawędzi ekranu: cały monitor czy okno.
- Rozmiar `MapX` dla „mapy 64×64" (konwencja: [terrain.md](terrain.md) §1), wpływa na liczby przykładowe w p. 1.2.
